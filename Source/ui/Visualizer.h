#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "Theme.h"
#include <cmath>

class EngineVisualizer : public juce::Component
{
public:
    explicit EngineVisualizer (ReInjectAudioProcessor& p) : proc (p) {}

    void setSpectralView (bool showSpec) noexcept
    {
        spectralMode = showSpec;
        repaint();
    }

    bool isSpectralView() const noexcept { return spectralMode; }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (ui::kBg);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (ui::kBorder);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        if (spectralMode)
            paintSpectrum (g, r.reduced (8.0f, 8.0f));
        else
            paintFDN (g, r.reduced (10.0f, 10.0f));
    }

private:
    void paintFDN (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const float freeze = proc.apvts.getRawParameterValue ("freeze")->load();
        const auto accent  = freeze > 0.5f ? ui::kViolet : ui::kTeal;

        float maxRatio = 1.0f;
        for (int i = 0; i < 4; ++i)
            maxRatio = juce::jmax (maxRatio, proc.lineRatios[(size_t) i].load());

        const float rowH = area.getHeight() / 4.0f;
        g.setFont (juce::FontOptions (10.0f));

        for (int i = 0; i < 4; ++i)
        {
            const auto row    = juce::Rectangle<float> (area.getX(), area.getY() + rowH * (float) i, area.getWidth(), rowH - 5.0f);
            const float lvl   = proc.lineLevels[(size_t) i].load();
            const float rat   = proc.lineRatios[(size_t) i].load();
            const float normR = juce::jlimit (0.1f, 1.0f, rat / maxRatio);

            g.setColour (ui::kMuted);
            g.drawText ("L" + juce::String (i + 1), (int) row.getX(), (int) row.getY(), 20, (int) row.getHeight(),
                        juce::Justification::centredLeft);

            const auto barArea = row.withTrimmedLeft (24.0f).withTrimmedRight (40.0f).reduced (0.0f, 5.0f);
            g.setColour (ui::kCardHi);
            g.fillRoundedRectangle (barArea, 3.0f);

            const float tapX = barArea.getX() + normR * barArea.getWidth();
            g.setColour (ui::kBorder.brighter (0.4f));
            g.drawVerticalLine ((int) tapX, barArea.getY() - 2.0f, barArea.getBottom() + 2.0f);

            const auto fill = barArea.withWidth (barArea.getWidth() * normR * juce::jlimit (0.0f, 1.0f, lvl * 1.4f));
            g.setColour (accent.withAlpha (0.35f + 0.55f * lvl));
            g.fillRoundedRectangle (fill, 3.0f);

            g.setColour (ui::kText.withAlpha (0.85f));
            g.drawText (juce::String (rat, 2) + "x", (int) row.getRight() - 36, (int) row.getY(), 36, (int) row.getHeight(),
                        juce::Justification::centredRight);
        }
    }

    void paintSpectrum (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const float loHz = proc.apvts.getRawParameterValue ("holdlo")->load();
        const float hiHz = juce::jmax (loHz + 20.0f, proc.apvts.getRawParameterValue ("holdhi")->load());
        auto hzToX = [&] (float hz)
        {
            const float t = juce::jlimit (0.0f, 1.0f, std::log10 (juce::jmax (20.0f, hz) / 20.0f) / 3.0f);
            return area.getX() + t * area.getWidth();
        };

        const float xLo = hzToX (loHz);
        const float xHi = hzToX (hiHz);
        g.setColour (ui::kViolet.withAlpha (0.16f));
        g.fillRect (xLo, area.getY(), juce::jmax (2.0f, xHi - xLo), area.getHeight());
        g.setColour (ui::kViolet.withAlpha (0.55f));
        g.drawVerticalLine ((int) xLo, area.getY(), area.getBottom());
        g.drawVerticalLine ((int) xHi, area.getY(), area.getBottom());

        const float bw = area.getWidth() / 32.0f;
        for (int b = 0; b < 32; ++b)
        {
            const float m = proc.specBins[(size_t) b].load();
            const float h = m * area.getHeight();
            const auto bar = juce::Rectangle<float> (area.getX() + (float) b * bw + 1.0f,
                                                     area.getBottom() - h,
                                                     juce::jmax (1.5f, bw - 2.0f),
                                                     h);
            g.setColour (ui::kTeal.withAlpha (0.75f));
            g.fillRect (bar);
        }

        const float gate = proc.apvts.getRawParameterValue ("gate")->load();
        if (gate > 0.005f)
        {
            const float gy = area.getBottom() - (0.10f + 0.70f * std::pow (gate, 0.75f)) * area.getHeight();
            g.setColour (ui::kAmber.withAlpha (0.85f));
            g.drawHorizontalLine ((int) gy, area.getX(), area.getRight());
        }

        const float tilt = proc.apvts.getRawParameterValue ("tilt")->load();
        if (std::fabs (tilt) > 0.005f)
        {
            const float y0 = area.getY() + (tilt > 0.0f ? tilt * area.getHeight() * 0.8f : 0.0f);
            const float y1 = area.getY() + (tilt < 0.0f ? -tilt * area.getHeight() * 0.8f : 0.0f);
            g.setColour (ui::kYellow.withAlpha (0.75f));
            g.drawLine (area.getX(), y0, area.getRight(), y1, 1.5f);
        }
    }

    ReInjectAudioProcessor& proc;
    bool spectralMode = false;
};
