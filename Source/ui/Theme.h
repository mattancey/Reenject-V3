#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace ui
{
inline const juce::Colour kBg      (0xff101217);
inline const juce::Colour kCard    (0xff171a22);
inline const juce::Colour kCardHi  (0xff1d212b);
inline const juce::Colour kBorder  (0xff2a2f3b);
inline const juce::Colour kText    (0xffe1e5ee);
inline const juce::Colour kMuted   (0xff7c8394);

inline const juce::Colour kTeal    (0xff35d6c4);
inline const juce::Colour kAmber   (0xfff5a542);
inline const juce::Colour kViolet  (0xffa78bfa);
inline const juce::Colour kRose    (0xffff6b8b);
inline const juce::Colour kYellow  (0xffe6d253);

inline const juce::Colour sceneColours[4] = { kTeal, kAmber, kViolet, kRose };
inline const char* const  sceneTitles[4]  = { "A  PULSE", "B  SHIMMER", "C  RESONATOR", "D  SPIRAL" };

class ReInjectLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ReInjectLookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, kCardHi);
        setColour (juce::ComboBox::outlineColourId, kBorder);
        setColour (juce::ComboBox::textColourId, kText);
        setColour (juce::ComboBox::arrowColourId, kMuted);
        setColour (juce::PopupMenu::backgroundColourId, kCardHi);
        setColour (juce::PopupMenu::textColourId, kText);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, kBorder);
        setColour (juce::TextButton::buttonColourId, kCardHi);
        setColour (juce::TextButton::textColourOffId, kText);
        setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        setColour (juce::Slider::textBoxTextColourId, kText);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId, kMuted);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const float radius = juce::jmin ((float) width, (float) height) * 0.42f;
        const float cx = (float) x + (float) width * 0.5f;
        const float cy = (float) y + (float) height * 0.5f;
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        const auto accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
        const float alpha = slider.isEnabled() ? slider.getAlpha() : 0.35f;

        g.setColour (kBg.withAlpha (alpha));
        g.fillEllipse (cx - radius * 0.80f, cy - radius * 0.80f, radius * 1.60f, radius * 1.60f);
        g.setColour (kBorder.withAlpha (0.85f * alpha));
        g.drawEllipse (cx - radius * 0.80f, cy - radius * 0.80f, radius * 1.60f, radius * 1.60f, 1.0f);

        juce::Path track;
        track.addCentredArc (cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (kBorder.withAlpha (alpha));
        g.strokePath (track, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (slider.getProperties().contains ("modNorm"))
        {
            const float modN = (float) slider.getProperties()["modNorm"];
            if (std::fabs (modN) > 0.005f)
            {
                const float span = (rotaryEndAngle - rotaryStartAngle) * 0.35f * modN;
                const float a0 = juce::jlimit (rotaryStartAngle, rotaryEndAngle, angle);
                const float a1 = juce::jlimit (rotaryStartAngle, rotaryEndAngle, angle + span);
                if (std::fabs (a1 - a0) > 0.01f)
                {
                    juce::Path modArc;
                    modArc.addCentredArc (cx, cy, radius + 3.5f, radius + 3.5f, 0.0f,
                                          juce::jmin (a0, a1), juce::jmax (a0, a1), true);
                    g.setColour (kYellow.withAlpha (0.75f * alpha));
                    g.strokePath (modArc, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
            }
        }

        if (sliderPos > 0.001f)
        {
            juce::Path valArc;
            valArc.addCentredArc (cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
            g.setColour (accent.withAlpha (alpha));
            g.strokePath (valArc, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float px0 = cx + std::sin (angle) * (radius * 0.25f);
        const float py0 = cy - std::cos (angle) * (radius * 0.25f);
        const float px1 = cx + std::sin (angle) * (radius * 0.72f);
        const float py1 = cy - std::cos (angle) * (radius * 0.72f);
        g.setColour (kText.withAlpha (alpha));
        g.drawLine (px0, py0, px1, py1, 2.0f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        auto bounds = b.getLocalBounds().toFloat().reduced (0.5f);
        const bool isOn = b.getToggleState();
        auto base = isOn ? b.findColour (juce::TextButton::buttonOnColourId) : backgroundColour;
        if (shouldDrawButtonAsDown)
            base = base.darker (0.18f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter (0.10f);

        g.setColour (base);
        g.fillRoundedRectangle (bounds, 5.0f);
        g.setColour (isOn ? base.brighter (0.25f) : kBorder);
        g.drawRoundedRectangle (bounds, 5.0f, 1.0f);
    }
};
} // namespace ui
