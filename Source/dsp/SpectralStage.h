#pragma once

#include <juce_core/juce_core.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <cmath>
#include <algorithm>

namespace rj
{

struct SpectralParams
{
    float smear   = 0.0f;
    float gate    = 0.0f;
    float tilt    = 0.0f;
    float persist = 0.0f;
    float holdMix = 0.0f;
    int   holdLo  = 0;
    int   holdHi  = 1 << 20;
};

//==============================================================================
// Zero-phase (fftshift) STFT spectral stage with 4x Hann overlap-add.
// No hidden time-domain AGC; handles Smear, Gate, Tilt, and Spectral Hold cleanly.
template <int Order>
class SpectralStageT
{
public:
    static constexpr int N    = 1 << Order;
    static constexpr int Half = N / 2;
    static constexpr int H    = N / 4;
    static constexpr int B    = N / 2 + 1;

    SpectralStageT() : fft (Order) {}

    void prepare (double /*sampleRate*/)
    {
        for (int n = 0; n < N; ++n)
            window[(size_t) n] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) n / (float) N);

        float s = 0.0f;
        for (int m = 0; m < 4; ++m)
        {
            const float w = window[(size_t) (m * H)];
            s += w * w;
        }
        ola = 1.0f / s;

        for (int k = 0; k < B; ++k)
            logPos[(size_t) k] = juce::jlimit (0.0f, 1.0f,
                                               std::log2 (1.0f + (float) k) / std::log2 (1.0f + (float) (B - 1)));

        std::vector<float> a ((size_t) N * 2, 0.0f), b;
        a[3] = 1.0f; a[17] = 0.5f; a[100] = -0.3f; a[350] = 0.8f;
        b = a;
        fft.performRealOnlyForwardTransform (b.data(), true);
        fft.performRealOnlyInverseTransform (b.data());
        double num = 0.0, den = 0.0;
        for (int n = 0; n < N; ++n)
        {
            num += (double) a[(size_t) n] * a[(size_t) n];
            den += (double) a[(size_t) n] * b[(size_t) n];
        }
        ifftScale = den > 1.0e-9 ? (float) (num / den) : 1.0f;

        reset();
    }

    void reset() noexcept
    {
        inBuf.fill (0.0f);
        outBuf.fill (0.0f);
        holdRe.fill (0.0f);
        holdIm.fill (0.0f);
        smearPhase.fill (0.0f);
        vizMag.fill (0.0f);
        pos = 0;
        hopCount = 0;
    }

    void setParams (const SpectralParams& p) noexcept { params = p; }

    inline float process (float x) noexcept
    {
        inBuf[(size_t) pos] = x;
        const float y = outBuf[(size_t) pos];
        outBuf[(size_t) pos] = 0.0f;
        pos = (pos + 1) & (N - 1);

        if (++hopCount >= H)
        {
            hopCount = 0;
            processFrame();
        }
        return y;
    }

    std::array<float, 32> vizMag {};

private:
    void processFrame() noexcept
    {
        float* d = fftData.data();

        for (int n = 0; n < N; ++n)
        {
            const float v = inBuf[(size_t) ((pos + n) & (N - 1))] * window[(size_t) n];
            d[(n + Half) & (N - 1)] = v;
        }
        for (int n = N; n < 2 * N; ++n)
            d[n] = 0.0f;

        fft.performRealOnlyForwardTransform (d, true);

        for (int k = 0; k < B; ++k)
        {
            re[(size_t) k] = d[2 * k];
            im[(size_t) k] = d[2 * k + 1];
        }

        const SpectralParams p = params;

        // ---- 1. Clean Spectral Smear
        if (p.smear > 0.001f)
        {
            const int R = juce::jmax (1, (int) std::lround (p.smear * 16.0f));
            float e0 = 0.0f;
            pre[0] = 0.0f;
            for (int k = 0; k < B; ++k)
            {
                const float pw = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k];
                pw0[(size_t) k] = pw;
                e0 += pw;
                pre[(size_t) k + 1] = pre[(size_t) k] + pw;
            }

            if (e0 > 1.0e-12f)
            {
                float e1 = 0.0f;
                for (int k = 0; k < B; ++k)
                {
                    const int lo  = std::max (0, k - R);
                    const int hi2 = std::min (B - 1, k + R);
                    blurPw[(size_t) k] = (pre[(size_t) hi2 + 1] - pre[(size_t) lo]) / (float) (hi2 - lo + 1);
                    e1 += blurPw[(size_t) k];
                }
                const float norm = std::sqrt (e0 / std::max (e1, 1.0e-20f));

                for (int k = 0; k < B; ++k)
                {
                    const float m0 = std::sqrt (pw0[(size_t) k]);
                    const float mBlur = std::sqrt (blurPw[(size_t) k]) * norm;
                    const float mTarget = m0 + p.smear * (mBlur - m0);

                    rngState = rngState * 1664525u + 1013904223u;
                    const float jitter = ((float) (rngState >> 16) / 65536.0f - 0.5f) * 0.35f;
                    smearPhase[(size_t) k] += (float) k * juce::MathConstants<float>::halfPi + jitter;
                    smearPhase[(size_t) k] = std::fmod (smearPhase[(size_t) k], juce::MathConstants<float>::twoPi);

                    if (m0 > 1.0e-6f)
                    {
                        const float origScale = (1.0f - 0.7f * p.smear) * (mTarget / m0);
                        const float diffAmp   = (0.7f * p.smear) * mTarget;
                        re[(size_t) k] = re[(size_t) k] * origScale + diffAmp * std::cos (smearPhase[(size_t) k]);
                        im[(size_t) k] = im[(size_t) k] * origScale + diffAmp * std::sin (smearPhase[(size_t) k]);
                    }
                    else
                    {
                        re[(size_t) k] = mTarget * std::cos (smearPhase[(size_t) k]);
                        im[(size_t) k] = mTarget * std::sin (smearPhase[(size_t) k]);
                    }
                }
            }
        }

        // ---- 2. Spectral Gate
        if (p.gate > 0.001f)
        {
            float peak2 = 0.0f;
            for (int k = 0; k < B; ++k)
                peak2 = std::max (peak2, re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);

            const float thrDb = -54.0f + 46.0f * std::pow (p.gate, 0.75f);
            const float thr2  = std::max (peak2 * std::pow (10.0f, thrDb * 0.1f), 1.0e-14f);
            for (int k = 0; k < B; ++k)
            {
                const float m2 = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k];
                if (m2 < thr2)
                {
                    const float g = m2 / thr2;
                    re[(size_t) k] *= g;
                    im[(size_t) k] *= g;
                }
            }
        }

        // ---- 3. Spectral Tilt
        if (std::fabs (p.tilt) > 0.001f)
        {
            const float t = p.tilt;
            for (int k = 0; k < B; ++k)
            {
                const float lp = logPos[(size_t) k];
                const float g  = 1.0f - std::fabs (t) * (t > 0.0f ? (1.0f - lp) : lp);
                re[(size_t) k] *= g;
                im[(size_t) k] *= g;
            }
        }

        // ---- 4. Spectral Hold / Persistence
        if (p.persist > 0.0f && p.holdMix > 0.001f)
        {
            const float ps = p.persist;
            const int lo   = juce::jlimit (0, B - 1, p.holdLo);
            const int hi   = juce::jlimit (lo, B - 1, p.holdHi);
            for (int k = lo; k <= hi; ++k)
            {
                float hr = holdRe[(size_t) k];
                float hi_ = holdIm[(size_t) k];
                switch (k & 3)
                {
                    case 1: { const float t = hr; hr = -hi_; hi_ = t; break; }
                    case 2: { hr = -hr; hi_ = -hi_; break; }
                    case 3: { const float t = hr; hr = hi_; hi_ = -t; break; }
                    default: break;
                }
                hr  *= ps;
                hi_ *= ps;

                const float xr = re[(size_t) k], xi = im[(size_t) k];
                const float xm2 = xr * xr + xi * xi;
                const float hm2 = hr * hr + hi_ * hi_;

                if (xm2 >= hm2)
                {
                    holdRe[(size_t) k] = xr;
                    holdIm[(size_t) k] = xi;
                }
                else
                {
                    holdRe[(size_t) k] = hr;
                    holdIm[(size_t) k] = hi_;
                    const float w = p.holdMix * (1.0f - xm2 / (hm2 + 1.0e-12f));
                    re[(size_t) k] = xr + w * (hr - xr);
                    im[(size_t) k] = xi + w * (hi_ - xi);
                }
            }
        }
        else
        {
            holdRe.fill (0.0f);
            holdIm.fill (0.0f);
        }

        // ---- 32-band UI spectrum
        for (int b = 0; b < 32; ++b)
        {
            const float f0 = (float) b / 32.0f;
            const float f1 = (float) (b + 1) / 32.0f;
            const int k0 = juce::jlimit (1, B - 1, (int) std::round (std::pow ((float) (B - 1), f0)));
            const int k1 = juce::jlimit (k0, B - 1, (int) std::round (std::pow ((float) (B - 1), f1)));
            float pk = 0.0f;
            for (int k = k0; k <= k1; ++k)
                pk = std::max (pk, std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]));
            const float norm = pk / (float) Half;
            vizMag[(size_t) b] += 0.35f * (juce::jlimit (0.0f, 1.0f, norm * 3.0f) - vizMag[(size_t) b]);
        }

        // ---- Inverse FFT + inverse fftshift + OLA
        im[0] = 0.0f;
        im[(size_t) (B - 1)] = 0.0f;
        for (int k = 0; k < B; ++k)
        {
            d[2 * k]     = re[(size_t) k];
            d[2 * k + 1] = im[(size_t) k];
        }

        fft.performRealOnlyInverseTransform (d);

        const float scale = ifftScale * ola;
        for (int n = 0; n < N; ++n)
        {
            const float v = d[(n + Half) & (N - 1)] * window[(size_t) n] * scale;
            outBuf[(size_t) ((pos + n) & (N - 1))] += v;
        }
    }

    juce::dsp::FFT fft;
    SpectralParams params;

    std::array<float, N> inBuf {}, outBuf {}, window {};
    std::array<float, 2 * N> fftData {};
    std::array<float, B> re {}, im {}, holdRe {}, holdIm {}, logPos {}, pw0 {}, blurPw {}, smearPhase {};
    std::array<float, B + 1> pre {};
    uint32_t rngState = 12345u;

    int pos = 0, hopCount = 0;
    float ola = 0.6667f, ifftScale = 1.0f;
};

} // namespace rj
