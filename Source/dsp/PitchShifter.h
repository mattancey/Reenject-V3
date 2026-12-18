#pragma once

#include "DelayUtils.h"
#include <juce_core/juce_core.h>
#include <cmath>

namespace rj
{

//==============================================================================
// Smooth dual-head time-domain pitch shifter with per-line window sizing (prevents
// unison 20 Hz metallic flamming across FDN lines) and built-in wet/dry mix.
struct PitchShifter
{
    void prepare (int windowSamples, double sr)
    {
        W = (float) juce::jmax (256, windowSamples);
        line.prepare (windowSamples * 2 + 32);
        mixCoef = 1.0f - std::exp (-1.0f / (0.025f * (float) sr));
        clear();
    }

    void clear() noexcept
    {
        line.clear();
        p   = 0.0f;
        mix = 0.0f;
    }

    inline float process (float x, float ratio, float mixTarget) noexcept
    {
        line.push (x);
        mix += mixCoef * (mixTarget - mix);

        if (mix < 1.0e-4f && mixTarget <= 0.0f)
        {
            mix = 0.0f;
            return x;
        }

        p += (1.0f - ratio) / W;
        p -= std::floor (p);
        float p2 = p + 0.5f;
        p2 -= std::floor (p2);

        const float ga = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * p);
        const float gb = 1.0f - ga;
        const float y  = ga * line.read (2.0f + p * W) + gb * line.read (2.0f + p2 * W);
        return x + mix * (y - x);
    }

    DelayLine line;
    float W = 1600.0f, p = 0.0f, mix = 0.0f, mixCoef = 0.001f;
};

} // namespace rj
