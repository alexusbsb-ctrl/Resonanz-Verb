#pragma once
#include <JuceHeader.h>
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>

// Physical-modeling reverb: a digital waveguide network (DWN).
// N bidirectional waveguides (simulated air paths between room surfaces) meet at a
// lossless scattering junction (Householder matrix, energy-preserving). Each waveguide
// carries frequency-dependent wall/air absorption (one-pole lowpass + exact T60 gain),
// input diffusion models early scattering off rough surfaces, and slow modulation of
// path lengths emulates air turbulence to avoid metallic ringing.
class WaveguideReverb
{
public:
    static constexpr int numLines = 8;

    void prepare (double sampleRate, int maxBlock);
    void reset();
    void setParameters (float size, float decaySeconds, float damping, float predelayMs, float width);
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

private:
    struct Delay
    {
        std::vector<float> buf; int w = 0; int mask = 0;
        void init (int maxLen) { int n = 1; while (n < maxLen + 4) n <<= 1; buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0; }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
        void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
        float readFrac (float d) const
        {
            int i = (int) d; float f = d - (float) i;
            // cubic (Hermite) interpolation for smooth modulated reads
            auto at = [this] (int k) { return buf[(size_t) ((w - 1 - k) & mask)]; };
            float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
            float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
        float read (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    };

    struct Allpass
    {
        Delay d; int len = 1; float g = 0.6f;
        float process (float x) { float v = d.read (len - 1); float u = x + g * v; d.push (u); return v - g * u; }
    };

    double sr = 44100.0;
    std::array<Delay, numLines> lines;
    std::array<float, numLines> baseLen {}, curLen {}, targetLen {}, lpState {}, fbGain {}, modPhase {}, modRate {};
    std::array<Allpass, 4> diffL, diffR;
    Delay preL, preR;
    float predelaySamples = 0.0f, lpCoef = 0.3f, widthAmt = 1.0f;
    float dcXL = 0, dcYL = 0, dcXR = 0, dcYR = 0;
};
