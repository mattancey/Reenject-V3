#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "PluginProcessor.h"
#include "ui/Theme.h"
#include "ui/MorphPad.h"
#include "ui/Visualizer.h"
#include "ui/SequencerView.h"

class ReInjectEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit ReInjectEditor (ReInjectAudioProcessor&);
    ~ReInjectEditor() override;

    void resized() override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Panel : public juce::Component
    {
        std::function<void (juce::Graphics&)> onPaint;
        void paint (juce::Graphics& g) override { if (onPaint) onPaint (g); }
    };

    struct Knob   { juce::Slider slider; juce::Label label; std::unique_ptr<SliderAtt> att; };
    struct Combo  { juce::ComboBox box;  juce::Label label; std::unique_ptr<ComboAtt> att; };
    struct Toggle { juce::TextButton button; std::unique_ptr<ButtonAtt> att; };

    void addKnob (const juce::String& id, const juce::String& text, juce::Colour colour, int x, int y, int w = 64, int h = 76);
    void addCombo (const juce::String& id, const juce::String& text, int x, int y, int w);
    void addToggle (const juce::String& id, const juce::String& text, juce::Colour colour, int x, int y, int w, int h);

    void selectSceneTab (int s);
    void randomiseActiveScene();
    void undoRandomise();
    void loadPattern (int index);
    void refreshDynamicStates();
    void timerCallback() override;
    void drawCard (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title);

    static constexpr int kW = 980;
    static constexpr int kH = 700;

    ReInjectAudioProcessor& proc;
    ui::ReInjectLookAndFeel laf;
    Panel root;

    std::vector<std::unique_ptr<Knob>>   knobs;
    std::vector<std::unique_ptr<Combo>>  combos;
    std::vector<std::unique_ptr<Toggle>> toggles;
    std::map<juce::String, Knob*>        knobById;
    std::map<juce::String, Combo*>       comboById;

    int activeScene = 0;
    std::array<juce::TextButton, ids::kNumScenes> sceneTabs;
    std::array<std::unique_ptr<Knob>, ids::kNumSceneParams> sceneKnobs;
    juce::TextButton randomButton { "RND" };
    juce::TextButton undoButton   { "UNDO" };
    std::array<float, ids::kNumSceneParams> undoValues {};
    int undoScene = -1;

    MorphPad morphPad;
    EngineVisualizer visualizer;
    SequencerView sequencerView;
    juce::TextButton scopeModeBtn { "VIEW: FDN" };

    juce::TextButton panicButton { "PANIC" };
    std::array<juce::TextButton, 5> patternButtons;
    juce::Label rootNoteLabel;
    juce::TooltipWindow tooltipWindow { this, 500 };

    int lastRoot = -999;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReInjectEditor)
};
