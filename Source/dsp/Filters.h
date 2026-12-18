#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

namespace rj
{

//==============================================================================
// True Zavalishin TPT State-Variable Filter with per-sample coefficient smoothing
// and gentle internal resonance limiting for loop stability.
struct SVF
{
    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        smoothCoef = 1.0f - std::exp (-1.0f / (0.005f * (float) sr));
        reset();
        setTarget (3000.0f, 0.2f);
        g = gTarget;
        k = kTarget;
    }

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    void setTarget (float fc, float res01) noexcept
    {
        const float fLim = juce::jlimit (25.0f, 0.44f * (float) sr, fc);
        gTarget = (float) std::tan (juce::MathConstants<double>::pi * (double) fLim / sr);
        const float q = 0.7071f * std::pow (8.5f, res01 * res01);
        kTarget = 1.0f / q;
    }

    // type: 0 = LP, 1 = HP, 2 = BP
    inline float process (float v0, int type) noexcept
    {
        g += smoothCoef * (gTarget - g);
        k += smoothCoef * (kTarget - k);

        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;

        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;

        ic1 = std::tanh (0.5f * (2.0f * v1 - ic1)) * 2.0f;
        ic2 = std::tanh (0.5f * (2.0f * v2 - ic2)) * 2.0f;

        if (type == 0) return v2;
        if (type == 1) return v0 - k * v1 - v2;
        return k * v1;
    }

    double sr = 48000.0;
    float smoothCoef = 0.004f;
    float g = 0.1f, k = 1.414f;
    float gTarget = 0.1f, kTarget = 1.414f;
    float ic1 = 0.0f, ic2 = 0.0f;
};

//==============================================================================
// Dedicated feedback loop damping: gentle 1-pole LP (user-controlled) + fixed 30 Hz sub-cleanup HP.
struct LoopDamping
{
    void prepare (double sampleRate) noexcept
    {
        sr = sampleRate;
        hpCoef = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 30.0f / (float) sr);
        setDamping (0.25f);
        reset();
    }

    void reset() noexcept { lp = hp = 0.0f; }

    void setDamping (float damp01) noexcept
    {
        const float d  = juce::jlimit (0.0f, 1.0f, damp01);
        const float fc = 18000.0f * std::pow (0.05f, d);
        lpCoef = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);
    }

    inline float process (float x) noexcept
    {
        lp += lpCoef * (x - lp);
        hp += hpCoef * (lp - hp);
        return lp - hp;
    }

    double sr = 48000.0;
    float lpCoef = 0.8f, hpCoef = 0.004f;
    float lp = 0.0f, hp = 0.0f;
};

} // namespace rj
