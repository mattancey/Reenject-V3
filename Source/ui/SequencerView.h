#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../Params.h"
#include "Theme.h"
#include <array>
#include <memory>

class SequencerView : public juce::Component
{
public:
    explicit SequencerView (juce::AudioProcessorValueTreeState& apvts)
    {
        for (int i = 0; i < ids::kNumSteps; ++i)
        {
            if (auto* prm = apvts.getParameter (ids::step (i)))
            {
                atts[(size_t) i] = std::make_unique<juce::ParameterAttachment> (
                    *prm,
                    [this, i] (float v) { values[(size_t) i] = juce::jlimit (0.0f, 1.0f, v); repaint(); });
                atts[(size_t) i]->sendInitialUpdate();
            }
        }
    }

    void setState (int step, int len, bool enabled) noexcept
    {
        if (step != curStep || len != seqLen || enabled != isSeqOn)
        {
            curStep = step;
            seqLen  = len;
            isSeqOn = enabled;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (ui::kBg);
        g.fillRoundedRectangle (area, 6.0f);
        g.setColour (ui::kBorder);
        g.drawRoundedRectangle (area, 6.0f, 1.0f);

        const auto inner = area.reduced (6.0f, 6.0f);
        const float colW = inner.getWidth() / (float) ids::kNumSteps;
        const float barH = inner.getHeight() - 12.0f;

        g.setColour (ui::kBorder.withAlpha (0.6f));
        g.drawHorizontalLine ((int) (inner.getY() + barH * 0.5f), inner.getX(), inner.getRight());

        g.setFont (juce::FontOptions (9.5f));
        for (int i = 0; i < ids::kNumSteps; ++i)
        {
            const bool activeLen = i < seqLen;
            const bool isCurrent = isSeqOn && (i == curStep);
            const float v = values[(size_t) i];

            const auto slot = juce::Rectangle<float> (inner.getX() + (float) i * colW + 2.0f,
                                                      inner.getY(),
                                                      colW - 4.0f,
                                                      barH);

            g.setColour (isCurrent ? ui::kRose.withAlpha (0.20f) : ui::kCardHi.withAlpha (activeLen ? 0.85f : 0.35f));
            g.fillRoundedRectangle (slot, 3.0f);

            const float fillH = v * slot.getHeight();
            const auto fill = slot.withTop (slot.getBottom() - fillH);
            const float a = (isSeqOn ? 1.0f : 0.35f) * (activeLen ? 1.0f : 0.25f);
            g.setColour ((isCurrent ? ui::kRose.brighter (0.25f) : ui::kRose).withAlpha (0.78f * a));
            g.fillRoundedRectangle (fill, 3.0f);

            if (isCurrent)
            {
                g.setColour (ui::kRose);
                g.drawRoundedRectangle (slot, 3.0f, 1.2f);
            }

            g.setColour (isCurrent ? ui::kRose : (activeLen ? ui::kMuted : ui::kBorder));
            g.drawText (juce::String (i + 1),
                        (int) slot.getX(), (int) (inner.getY() + barH + 1.0f),
                        (int) slot.getWidth(), 11, juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStep = stepAtX (e.position.x);
        if (dragStep >= 0 && atts[(size_t) dragStep] != nullptr)
            atts[(size_t) dragStep]->beginGesture();
        paintAt (e.position);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int idx = stepAtX (e.position.x);
        if (idx != dragStep)
        {
            if (dragStep >= 0 && atts[(size_t) dragStep] != nullptr)
                atts[(size_t) dragStep]->endGesture();
            dragStep = idx;
            if (dragStep >= 0 && atts[(size_t) dragStep] != nullptr)
                atts[(size_t) dragStep]->beginGesture();
        }
        paintAt (e.position);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragStep >= 0 && atts[(size_t) dragStep] != nullptr)
            atts[(size_t) dragStep]->endGesture();
        dragStep = -1;
    }

private:
    int stepAtX (float x) const noexcept
    {
        const float innerX = 7.0f;
        const float innerW = juce::jmax (1.0f, (float) getWidth() - 14.0f);
        const int idx = (int) (((x - innerX) / innerW) * (float) ids::kNumSteps);
        return juce::jlimit (0, ids::kNumSteps - 1, idx);
    }

    void paintAt (juce::Point<float> pos)
    {
        const int idx = stepAtX (pos.x);
        const float top = 7.0f;
        const float barH = juce::jmax (1.0f, (float) getHeight() - 26.0f);
        const float v = juce::jlimit (0.0f, 1.0f, 1.0f - (pos.y - top) / barH);
        if (atts[(size_t) idx] != nullptr)
            atts[(size_t) idx]->setValueAsPartOfGesture (v);
    }

    std::array<std::unique_ptr<juce::ParameterAttachment>, ids::kNumSteps> atts;
    std::array<float, ids::kNumSteps> values {};
    int curStep = 0, seqLen = 16, dragStep = -1;
    bool isSeqOn = false;
};
