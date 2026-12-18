#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace ui
{
// Matte obsidian / graphite surfaces matching the subtle halo card aesthetic
inline const juce::Colour kBg      (0xff0f1013);
inline const juce::Colour kCard    (0xff191a1e);
inline const juce::Colour kCardHi  (0xff22242a);
inline const juce::Colour kBorder  (0xff2d3038);
inline const juce::Colour kText    (0xffeaecef);
inline const juce::Colour kMuted   (0xff8e929b);

// Iridescent halo palette (Cobalt, Warm Gold, Emerald, Coral) + Violet for Freeze/Spectral
inline const juce::Colour kTeal    (0xff4d94ff);
inline const juce::Colour kAmber   (0xfff4b43a);
inline const juce::Colour kEmerald (0xff38c46b);
inline const juce::Colour kViolet  (0xff9d86ff);
inline const juce::Colour kRose    (0xffec534a);
inline const juce::Colour kYellow  (0xfff6c74c);

inline const juce::Colour sceneColours[4] = { kTeal, kAmber, kEmerald, kRose };
inline const char* const  sceneTitles[4]  = { "A  PULSE", "B  SHIMMER", "C  RESONATOR", "D  SPIRAL" };

//==============================================================================
// Draws a matte rounded card with a diffused ambient glow and hairline iridescent border
inline void drawHaloCard (juce::Graphics& g, juce::Rectangle<int> bounds,
                          const juce::String& title, float haloStrength = 0.85f)
{
    const auto rf = bounds.toFloat().reduced (0.5f);
    const float corner = 11.0f;

    // 1. Subtle outer ambient corner glow (Gold/Coral top-left, Emerald/Blue bottom-right)
    if (haloStrength > 0.01f)
    {
        const auto glowZone = rf.expanded (6.0f);

        juce::ColourGradient glowTL (kAmber.withAlpha (0.14f * haloStrength),
                                     rf.getX() + 18.0f, rf.getY() + 8.0f,
                                     juce::Colours::transparentBlack,
                                     rf.getX() + 140.0f, rf.getY() + 90.0f, true);
        glowTL.addColour (0.35, kRose.withAlpha (0.09f * haloStrength));
        g.setGradientFill (glowTL);
        g.fillRoundedRectangle (glowZone, corner + 5.0f);

        juce::ColourGradient glowBR (kTeal.withAlpha (0.11f * haloStrength),
                                     rf.getRight() - 20.0f, rf.getBottom() - 8.0f,
                                     juce::Colours::transparentBlack,
                                     rf.getRight() - 150.0f, rf.getBottom() - 85.0f, true);
        glowBR.addColour (0.40, kEmerald.withAlpha (0.08f * haloStrength));
        g.setGradientFill (glowBR);
        g.fillRoundedRectangle (glowZone, corner + 5.0f);
    }

    // 2. Crisp matte card body
    g.setColour (kCard);
    g.fillRoundedRectangle (rf, corner);

    // 3. Hairline neutral base border + iridescent edge sweeps
    juce::Path borderPath;
    borderPath.addRoundedRectangle (rf, corner);

    g.setColour (kBorder);
    g.strokePath (borderPath, juce::PathStrokeType (1.0f));

    if (haloStrength > 0.01f)
    {
        // Top-left warm Gold -> Coral edge fade
        juce::ColourGradient edgeTL (kAmber.withAlpha (0.85f * haloStrength),
                                     rf.getX() + 4.0f, rf.getY() + 14.0f,
                                     juce::Colours::transparentBlack,
                                     rf.getX() + juce::jmin (220.0f, rf.getWidth() * 0.65f),
                                     rf.getY() + 28.0f, false);
        edgeTL.addColour (0.38, kRose.withAlpha (0.72f * haloStrength));
        g.setGradientFill (edgeTL);
        g.strokePath (borderPath, juce::PathStrokeType (1.25f));

        // Bottom-left Emerald -> bottom-right Cobalt Blue edge fade
        juce::ColourGradient edgeBR (kEmerald.withAlpha (0.62f * haloStrength),
                                     rf.getX() + 24.0f, rf.getBottom(),
                                     kTeal.withAlpha (0.78f * haloStrength),
                                     rf.getRight() - 12.0f, rf.getBottom() - 10.0f, false);
        edgeBR.addColour (0.0, juce::Colours::transparentBlack);
        edgeBR.addColour (0.18, kEmerald.withAlpha (0.60f * haloStrength));
        edgeBR.addColour (0.78, kTeal.withAlpha (0.78f * haloStrength));
        edgeBR.addColour (1.0, juce::Colours::transparentBlack);
        g.setGradientFill (edgeBR);
        g.strokePath (borderPath, juce::PathStrokeType (1.25f));
    }

    if (title.isNotEmpty())
    {
        g.setColour (kMuted);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (title, bounds.getX() + 12, bounds.getY() + 5, bounds.getWidth() - 24, 14,
                    juce::Justification::centredLeft);
    }
}

//==============================================================================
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
        g.setColour (kBorder.withAlpha (0.90f * alpha));
        g.drawEllipse (cx - radius * 0.80f, cy - radius * 0.80f, radius * 1.60f, radius * 1.60f, 1.0f);

        juce::Path track;
        track.addCentredArc (cx, cy, radius, radius, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (kBorder.withAlpha (alpha));
        g.strokePath (track, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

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
                    g.setColour (kYellow.withAlpha (0.78f * alpha));
                    g.strokePath (modArc, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
            }
        }

        if (sliderPos > 0.001f)
        {
            juce::Path valArc;
            valArc.addCentredArc (cx, cy, radius, radius, 0.0f, rotaryStartAngle, angle, true);
            g.setColour (accent.withAlpha (alpha));
            g.strokePath (valArc, juce::PathStrokeType (2.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
        g.fillRoundedRectangle (bounds, 6.0f);
        g.setColour (isOn ? base.brighter (0.25f) : kBorder);
        g.drawRoundedRectangle (bounds, 6.0f, 1.0f);
    }
};
} // namespace ui
