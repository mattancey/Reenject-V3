#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <cmath>

namespace rj
{

//==============================================================================
// Time-domain Single-Sideband (SSB) Frequency Shifter using Olli Niemitalo / HIIR
// equiripple IIR Hilbert all-pass network (0 latency, zero FFT artifacts).
struct HilbertShifter
{
    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        mixSmoothCoef = 1.0f - std::exp (-1.0f / (0.015f * (float) sr));
        reset();
    }

    void reset() noexcept
    {
        for (int s = 0; s < 4; ++s)
        {
            iX1[s] = iX2[s] = iY1[s] = iY2[s] = 0.0f;
            qX1[s] = qX2[s] = qY1[s] = qY2[s] = 0.0f;
        }
        iDelay = 0.0f;
        phase  = 0.0;
        mix    = 0.0f;
    }

    inline float process (float x, float shiftHz) noexcept
    {
        const float activeTarget = std::fabs (shiftHz) > 0.02f ? 1.0f : 0.0f;
        mix += mixSmoothCoef * (activeTarget - mix);

        if (mix < 1.0e-4f && activeTarget <= 0.0f)
        {
            mix = 0.0f;
            return x;
        }

        static constexpr float cI[4] = {
            0.4794411160829620f, 0.8762435898950486f, 0.9766029691687166f, 0.9974994041220338f
        };
        static constexpr float cQ[4] = {
            0.1617774170636317f, 0.7330669013033557f, 0.9453630196680628f, 0.9906005141670404f
        };

        float vI = x;
        for (int s = 0; s < 4; ++s)
        {
            const float y = cI[s] * (vI + iY2[s]) - iX2[s];
            iX2[s] = iX1[s]; iX1[s] = vI;
            iY2[s] = iY1[s]; iY1[s] = y;
            vI = y;
        }
        const float iOut = iDelay;
        iDelay = vI;

        float vQ = x;
        for (int s = 0; s < 4; ++s)
        {
            const float y = cQ[s] * (vQ + qY2[s]) - qX2[s];
            qX2[s] = qX1[s]; qX1[s] = vQ;
            qY2[s] = qY1[s]; qY1[s] = y;
            vQ = y;
        }

        phase += (double) shiftHz / sr;
        phase -= std::floor (phase);
        const float ang = (float) (phase * juce::MathConstants<double>::twoPi);
        const float shifted = iOut * std::cos (ang) + vQ * std::sin (ang);

        return x + mix * (shifted - x);
    }

    double sr = 48000.0;
    double phase = 0.0;
    float mix = 0.0f, mixSmoothCoef = 0.002f;
    float iDelay = 0.0f;
    std::array<float, 4> iX1 {}, iX2 {}, iY1 {}, iY2 {};
    std::array<float, 4> qX1 {}, qX2 {}, qY1 {}, qY2 {};
};

} // namespace rj
