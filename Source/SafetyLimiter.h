#pragma once
#include <JuceHeader.h>
#include <cmath>
#include <algorithm>

// Output safety stage: NaN/Inf/denormal sanitizer -> fast peak limiter -> soft clipper -> hard ceiling.
class SafetyLimiter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        release = (float) std::exp (-1.0 / (0.080 * sr)); // 80 ms release
        env = 1.0f;
    }
    void reset() { env = 1.0f; }

    static inline float sanitize (float x) noexcept
    {
        if (! std::isfinite (x)) return 0.0f;
        if (std::abs (x) < 1.0e-15f) return 0.0f;
        return x;
    }

    void process (juce::AudioBuffer<float>& buffer) noexcept
    {
        const int nCh = buffer.getNumChannels(), n = buffer.getNumSamples();
        const float threshold = 0.891f; // -1 dBFS
        bool hadBad = false;
        for (int s = 0; s < n; ++s)
        {
            float peak = 0.0f;
            for (int c = 0; c < nCh; ++c)
            {
                float x = buffer.getSample (c, s);
                if (! std::isfinite (x)) hadBad = true;
                x = sanitize (x);
                buffer.setSample (c, s, x);
                peak = juce::jmax (peak, std::abs (x));
            }
            float target = peak > threshold ? threshold / peak : 1.0f;
            env = target < env ? target : target + release * (env - target); // instant attack
            for (int c = 0; c < nCh; ++c)
            {
                float x = buffer.getSample (c, s) * env;
                x = std::tanh (x * 1.05f) / std::tanh (1.05f);          // soft clip
                x = juce::jlimit (-0.98f, 0.98f, x);                     // hard ceiling
                buffer.setSample (c, s, sanitize (x));
            }
        }
        if (! std::isfinite (env)) env = 1.0f;
        badFlag = hadBad;
    }
    bool lastBlockHadInvalid() const noexcept { return badFlag; }
    float getGainReduction() const noexcept { return env; }

private:
    double sr = 44100.0;
    float release = 0.999f, env = 1.0f;
    bool badFlag = false;
};
