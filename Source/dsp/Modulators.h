#pragma once

#include <juce_core/juce_core.h>
#include <cmath>
#include <cstdint>

namespace rj
{

inline float hashNoise (int n) noexcept
{
    uint32_t x = (uint32_t) n * 747796405u + 2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
    x = (x >> 22u) ^ x;
    return (float) x / 2147483648.0f - 1.0f;
}

inline float lfoShapeValue (int shape, double phase, int lineSeed) noexcept
{
    const double cyc = std::floor (phase);
    const float f    = (float) (phase - cyc);

    switch (shape)
    {
        case 0:  return std::sin (juce::MathConstants<float>::twoPi * f);
        case 1:  return f < 0.5f ? 4.0f * f - 1.0f : 3.0f - 4.0f * f;
        case 2:  return 2.0f * f - 1.0f;
        case 3:  return f < 0.5f ? 1.0f : -1.0f;
        default:
        {
            const int c   = (int) cyc;
            const float a = hashNoise (c * 7 + lineSeed * 131);
            const float b = hashNoise ((c + 1) * 7 + lineSeed * 131);
            const float t = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * f);
            return a + (b - a) * t;
        }
    }
}

struct SmoothRandomWalk
{
    void reset (uint32_t seed = 42u) noexcept
    {
        rng.setSeed ((juce::int64) seed);
        a = b = phase = val = 0.0f;
    }

    inline float tick (float rateHz, double dt) noexcept
    {
        phase += rateHz * (float) dt;
        while (phase >= 1.0f)
        {
            phase -= 1.0f;
            a = b;
            b = rng.nextFloat() * 2.0f - 1.0f;
        }
        const float t = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * phase);
        val = a + (b - a) * t;
        return val;
    }

    juce::Random rng;
    float a = 0.0f, b = 0.0f, phase = 0.0f, val = 0.0f;
};

} // namespace rj
