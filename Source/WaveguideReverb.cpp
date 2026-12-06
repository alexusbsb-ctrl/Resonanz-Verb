#include "WaveguideReverb.h"
#include <cmath>

// Mutually prime-ish path lengths in ms (approx. distances between surfaces of a room)
static constexpr float kPathMs[WaveguideReverb::numLines] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.1f, 73.3f };
static constexpr float kDiffMs[4] = { 4.77f, 3.59f, 12.73f, 9.31f };

void WaveguideReverb::prepare (double sampleRate, int)
{
    sr = sampleRate;
    const float scale = (float) (sr / 1000.0);
    for (int i = 0; i < numLines; ++i)
    {
        lines[(size_t) i].init ((int) (kPathMs[i] * 2.2f * scale) + 64);
        baseLen[(size_t) i] = kPathMs[i] * scale;
        curLen[(size_t) i] = targetLen[(size_t) i] = baseLen[(size_t) i];
        modRate[(size_t) i] = 0.11f + 0.07f * (float) i;
        modPhase[(size_t) i] = 0.79f * (float) i;
    }
    for (int i = 0; i < 4; ++i)
    {
        int l = juce::jmax (2, (int) (kDiffMs[i] * scale));
        int r = juce::jmax (2, (int) (kDiffMs[i] * 1.071f * scale));
        diffL[(size_t) i].d.init (l); diffL[(size_t) i].len = l; diffL[(size_t) i].g = i < 2 ? 0.75f : 0.625f;
        diffR[(size_t) i].d.init (r); diffR[(size_t) i].len = r; diffR[(size_t) i].g = i < 2 ? 0.75f : 0.625f;
    }
    preL.init ((int) (0.25 * sr) + 8);
    preR.init ((int) (0.25 * sr) + 8);
    reset();
}

void WaveguideReverb::reset()
{
    for (auto& l : lines) l.clear();
    for (auto& a : diffL) a.d.clear();
    for (auto& a : diffR) a.d.clear();
    preL.clear(); preR.clear();
    lpState.fill (0.0f);
    dcXL = dcYL = dcXR = dcYR = 0.0f;
}

void WaveguideReverb::setParameters (float size, float decaySeconds, float damping, float predelayMs, float width)
{
    const float sizeScale = 0.35f + 1.65f * size;
    decaySeconds = juce::jmax (0.1f, decaySeconds);
    for (int i = 0; i < numLines; ++i)
    {
        targetLen[(size_t) i] = baseLen[(size_t) i] * sizeScale;
        // exact gain for a T60 of decaySeconds given this path length
        fbGain[(size_t) i] = std::pow (10.0f, -3.0f * (targetLen[(size_t) i] / (float) sr) / decaySeconds);
    }
    // wall/air absorption: higher damping -> darker tail
    lpCoef = juce::jlimit (0.0f, 0.95f, damping * 0.9f);
    predelaySamples = juce::jlimit (0.0f, (float) (0.24 * sr), predelayMs * 0.001f * (float) sr);
    widthAmt = width;
}

void WaveguideReverb::process (const float* inL, const float* inR, float* outL, float* outR, int n)
{
    const float twoPi = juce::MathConstants<float>::twoPi;
    const float modDepth = 0.0009f * (float) sr; // ~0.9 ms of path-length turbulence
    const float invSr = 1.0f / (float) sr;
    std::array<float, numLines> v {};

    for (int s = 0; s < n; ++s)
    {
        preL.push (inL[s]); preR.push (inR[s]);
        float xl = predelaySamples > 1.0f ? preL.readFrac (predelaySamples) : inL[s];
        float xr = predelaySamples > 1.0f ? preR.readFrac (predelaySamples) : inR[s];

        for (auto& a : diffL) xl = a.process (xl);
        for (auto& a : diffR) xr = a.process (xr);

        // read waveguide outputs with absorption
        float sum = 0.0f;
        for (int i = 0; i < numLines; ++i)
        {
            auto ui = (size_t) i;
            curLen[ui] += 0.0005f * (targetLen[ui] - curLen[ui]);
            modPhase[ui] += twoPi * modRate[ui] * invSr;
            if (modPhase[ui] > twoPi) modPhase[ui] -= twoPi;
            float d = curLen[ui] + modDepth * std::sin (modPhase[ui]);
            float y = lines[ui].readFrac (juce::jmax (2.0f, d));
            lpState[ui] = y + lpCoef * (lpState[ui] - y);
            v[ui] = lpState[ui] * fbGain[ui];
            sum += v[ui];
        }

        // lossless scattering junction (Householder): out_i = v_i - 2/N * sum
        const float k = 2.0f / (float) numLines * sum;
        float wl = 0.0f, wr = 0.0f;
        for (int i = 0; i < numLines; ++i)
        {
            auto ui = (size_t) i;
            float inj = (i & 1) ? xr : xl;
            float scattered = v[ui] - k + inj * 0.35f;
            lines[ui].push (scattered);
            if (i & 1) wr += v[ui] * ((i & 2) ? 1.0f : -1.0f);
            else       wl += v[ui] * ((i & 2) ? 1.0f : -1.0f);
        }
        wl *= 0.5f; wr *= 0.5f;

        // stereo width (mid/side)
        float m = 0.5f * (wl + wr), sd = 0.5f * (wl - wr) * widthAmt;
        wl = m + sd; wr = m - sd;

        // DC blocker
        float yl = wl - dcXL + 0.9995f * dcYL; dcXL = wl; dcYL = yl;
        float yr = wr - dcXR + 0.9995f * dcYR; dcXR = wr; dcYR = yr;

        outL[s] = yl; outR[s] = yr;
    }

    // flush denormals in internal states
    for (auto& z : lpState) if (std::abs (z) < 1.0e-20f || ! std::isfinite (z)) z = 0.0f;
    auto fix = [] (float& z) { if (std::abs (z) < 1.0e-20f || ! std::isfinite (z)) z = 0.0f; };
    fix (dcYL); fix (dcYR); fix (dcXL); fix (dcXR);
}
