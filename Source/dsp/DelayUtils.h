#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>
#include <algorithm>

namespace rj
{

//==============================================================================
// Musical asymmetric soft saturator with C1 continuity at 0 and slope <= 1 everywhere.
// Guaranteed never to amplify loop energy.
inline float softClip (float x, float drive) noexcept
{
    const float gNeg = 0.5f + 4.5f * drive * drive;
    const float gPos = gNeg * (1.0f + 0.25f * drive);
    if (x >= 0.0f)
        return std::tanh (gPos * x) / gPos;
    return std::tanh (gNeg * x) / gNeg;
}

// Hard safety guard (transparent below 0.75 * limit)
inline float safetyLimit (float x, float limit) noexcept
{
    const float ax = std::fabs (x);
    const float t  = 0.75f * limit;
    if (ax <= t)
        return x;
    const float span = juce::jmax (1.0e-5f, limit - t);
    const float y    = t + span * std::tanh ((ax - t) / span);
    return x < 0.0f ? -y : y;
}

//==============================================================================
// DC Blocker (~10 Hz high-pass)
struct DCBlocker
{
    void prepare (double sr) noexcept
    {
        r = 1.0f - juce::MathConstants<float>::twoPi * 10.0f / (float) sr;
        reset();
    }

    void reset() noexcept { x1 = y1 = 0.0f; }

    inline float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }

    float r = 0.9985f, x1 = 0.0f, y1 = 0.0f;
};

//==============================================================================
// Fractional delay line with 4-point cubic Hermite interpolation.
// Requires delay >= 2.0f samples.
struct DelayLine
{
    void prepare (int maxSamples)
    {
        size = juce::nextPowerOfTwo (maxSamples + 16);
        mask = size - 1;
        buf.assign ((size_t) size, 0.0f);
        pos = 0;
    }

    void clear() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); }

    inline void push (float x) noexcept
    {
        buf[(size_t) pos] = x;
        pos = (pos + 1) & mask;
    }

    inline float read (float delay) const noexcept
    {
        const float d  = juce::jmax (2.0f, delay);
        const int   di = (int) d;
        const float fr = d - (float) di;

        const float ym1 = buf[(size_t) ((pos - di + 1) & mask)];
        const float y0  = buf[(size_t) ((pos - di)     & mask)];
        const float y1  = buf[(size_t) ((pos - di - 1) & mask)];
        const float y2  = buf[(size_t) ((pos - di - 2) & mask)];

        const float c0 = y0;
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * fr + c2) * fr + c1) * fr + c0;
    }

    std::vector<float> buf;
    int size = 0, mask = 0, pos = 0;
};

//==============================================================================
// Schroeder All-Pass diffuser (unity magnitude across all frequencies).
struct AllPass
{
    void prepare (int delaySamples)
    {
        d = juce::jmax (1, delaySamples);
        buf.assign ((size_t) d, 0.0f);
        pos = 0;
    }

    void clear() noexcept
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        pos = 0;
    }

    inline float process (float x, float g) noexcept
    {
        const float vd = buf[(size_t) pos];
        const float v  = x + g * vd;
        buf[(size_t) pos] = v;
        if (++pos >= d)
            pos = 0;
        return vd - g * v;
    }

    std::vector<float> buf;
    int d = 1, pos = 0;
};

//==============================================================================
// Tuned normalized Comb resonator with Hermite fractional delay and internal HF damping.
// Peak gain is strictly <= 1.0 so it never self-oscillates uncontrollably.
struct TunedComb
{
    void prepare (int maxSamples, double sr)
    {
        line.prepare (maxSamples);
        dampCoef = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 9000.0f / (float) sr);
        lp = 0.0f;
    }

    void clear() noexcept
    {
        line.clear();
        lp = 0.0f;
    }

    inline float process (float x, float delaySamples, float c) noexcept
    {
        const float yd = line.read (delaySamples);
        lp += dampCoef * (yd - lp);
        const float y = (1.0f - c) * x + c * lp;
        line.push (y);
        return y;
    }

    DelayLine line;
    float dampCoef = 0.5f;
    float lp = 0.0f;
};

} // namespace rj
