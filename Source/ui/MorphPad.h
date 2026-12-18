#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"
#include <cmath>

class MorphPad : public juce::Component
{
public:
    MorphPad (juce::RangedAudioParameter& paramX, juce::RangedAudioParameter& paramY)
        : attX (paramX, [this] (float v) { curX = juce::jlimit (0.0f, 1.0f, v); repaint(); }),
          attY (paramY, [this] (float v) { curY = juce::jlimit (0.0f, 1.0f, v); repaint(); })
    {
        attX.sendInitialUpdate();
        attY.sendInitialUpdate();
    }

    void setLivePos (float lx, float ly) noexcept
    {
        if (std::fabs (lx - liveX) > 0.004f || std::fabs (ly - liveY) > 0.004f)
        {
            liveX = lx;
            liveY = ly;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (ui::kBg);
        g.fillRoundedRectangle (r, 6.0f);

        const float wA = (1.0f - liveX) * (1.0f - liveY);
        const float wB = liveX * (1.0f - liveY);
        const float wC = (1.0f - liveX) * liveY;
        const float wD = liveX * liveY;

        auto drawCornerGlow = [&] (float cx, float cy, juce::Colour col, float w)
        {
            if (w < 0.02f) return;
            juce::ColourGradient grad (col.withAlpha (0.28f * w), cx, cy,
                                       col.withAlpha (0.0f), r.getCentreX(), r.getCentreY(), true);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r, 6.0f);
        };

        drawCornerGlow (r.getX(),     r.getY(),      ui::sceneColours[0], wA);
        drawCornerGlow (r.getRight(), r.getY(),      ui::sceneColours[1], wB);
        drawCornerGlow (r.getX(),     r.getBottom(), ui::sceneColours[2], wC);
        drawCornerGlow (r.getRight(), r.getBottom(), ui::sceneColours[3], wD);

        g.setColour (ui::kBorder);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        g.setColour (ui::kBorder.withAlpha (0.5f));
        g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + 6.0f, r.getRight() - 6.0f);
        g.drawVerticalLine   ((int) r.getCentreX(), r.getY() + 6.0f, r.getBottom() - 6.0f);

        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        const int pad = 6;
        g.setColour (ui::sceneColours[0].withAlpha (0.45f + 0.55f * wA));
        g.drawText ("A", (int) r.getX() + pad, (int) r.getY() + 3, 20, 14, juce::Justification::centredLeft);
        g.setColour (ui::sceneColours[1].withAlpha (0.45f + 0.55f * wB));
        g.drawText ("B", (int) r.getRight() - 26, (int) r.getY() + 3, 20, 14, juce::Justification::centredRight);
        g.setColour (ui::sceneColours[2].withAlpha (0.45f + 0.55f * wC));
        g.drawText ("C", (int) r.getX() + pad, (int) r.getBottom() - 17, 20, 14, juce::Justification::centredLeft);
        g.setColour (ui::sceneColours[3].withAlpha (0.45f + 0.55f * wD));
        g.drawText ("D", (int) r.getRight() - 26, (int) r.getBottom() - 17, 20, 14, juce::Justification::centredRight);

        const float inset = 10.0f;
        const float px = r.getX() + inset + curX * (r.getWidth() - 2.0f * inset);
        const float py = r.getY() + inset + curY * (r.getHeight() - 2.0f * inset);
        const float lx = r.getX() + inset + liveX * (r.getWidth() - 2.0f * inset);
        const float ly = r.getY() + inset + liveY * (r.getHeight() - 2.0f * inset);

        if (std::fabs (lx - px) > 1.0f || std::fabs (ly - py) > 1.0f)
        {
            g.setColour (ui::kYellow.withAlpha (0.65f));
            g.drawLine (px, py, lx, ly, 1.0f);
            g.drawEllipse (lx - 5.0f, ly - 5.0f, 10.0f, 10.0f, 1.5f);
        }

        g.setColour (ui::kText.withAlpha (0.25f));
        g.fillEllipse (px - 9.0f, py - 9.0f, 18.0f, 18.0f);
        g.setColour (ui::kText);
        g.fillEllipse (px - 5.0f, py - 5.0f, 10.0f, 10.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        attX.beginGesture();
        attY.beginGesture();
        updateFromMouse (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override { updateFromMouse (e); }

    void mouseUp (const juce::MouseEvent&) override
    {
        attX.endGesture();
        attY.endGesture();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const float nx = e.position.x < getWidth() * 0.5f ? 0.0f : 1.0f;
        const float ny = e.position.y < getHeight() * 0.5f ? 0.0f : 1.0f;
        attX.setValueAsCompleteGesture (nx);
        attY.setValueAsCompleteGesture (ny);
    }

private:
    void updateFromMouse (const juce::MouseEvent& e)
    {
        const float inset = 10.0f;
        const float w = juce::jmax (1.0f, (float) getWidth() - 2.0f * inset);
        const float h = juce::jmax (1.0f, (float) getHeight() - 2.0f * inset);
        const float nx = juce::jlimit (0.0f, 1.0f, (e.position.x - inset) / w);
        const float ny = juce::jlimit (0.0f, 1.0f, (e.position.y - inset) / h);
        attX.setValueAsPartOfGesture (nx);
        attY.setValueAsPartOfGesture (ny);
    }

    juce::ParameterAttachment attX, attY;
    float curX = 0.0f, curY = 0.0f;
    float liveX = 0.0f, liveY = 0.0f;
};
