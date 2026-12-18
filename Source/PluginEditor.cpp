#include "PluginEditor.h"

namespace
{
struct PatternDef { const char* name; int length; float glide; float steps[16]; };

const PatternDef kPatterns[5] =
{
    { "Pulse",     16, 0.15f, { 1.0f, 0.2f, 0.7f, 0.0f,  1.0f, 0.3f, 0.8f, 0.1f,  1.0f, 0.25f, 0.6f, 0.0f,  0.9f, 0.4f, 0.7f, 0.15f } },
    { "Tresillo",  16, 0.10f, { 1.0f, 0.15f, 0.25f, 0.85f, 0.15f, 0.25f, 0.8f, 0.10f, 0.20f, 0.9f, 0.15f, 0.25f, 0.85f, 0.20f, 0.7f, 0.20f } },
    { "Poly 12",   12, 0.15f, { 1.0f, 0.3f, 0.6f, 0.15f, 0.9f, 0.25f, 0.55f, 0.1f, 0.8f, 0.35f, 0.5f, 0.1f, 0.0f, 0.0f, 0.0f, 0.0f } },
    { "Wave",      16, 0.70f, { 0.20f, 0.35f, 0.55f, 0.80f, 1.00f, 0.80f, 0.60f, 0.40f, 0.25f, 0.40f, 0.60f, 0.85f, 0.95f, 0.70f, 0.45f, 0.30f } },
    { "Off-beat",  16, 0.05f, { 0.30f, 0.05f, 1.00f, 0.10f, 0.25f, 0.05f, 0.90f, 0.15f, 0.30f, 0.05f, 1.00f, 0.10f, 0.25f, 0.05f, 0.80f, 0.20f } }
};
} // namespace

//==============================================================================
ReInjectEditor::ReInjectEditor (ReInjectAudioProcessor& p)
    : AudioProcessorEditor (&p),
      proc (p),
      morphPad (*p.apvts.getParameter ("morphx"), *p.apvts.getParameter ("morphy")),
      visualizer (p),
      sequencerView (p.apvts)
{
    root.setLookAndFeel (&laf);
    root.setBounds (0, 0, kW, kH);
    addAndMakeVisible (root);

    // ------------------------------------------------ HEADER BAR
    addToggle ("seqon",   "SEQ",       ui::kRose,   400, 9, 54, 24);
    addToggle ("lfoon",   "LFO",       ui::kTeal,   458, 9, 50, 24);
    addToggle ("rndon",   "RND",       ui::kAmber,  512, 9, 50, 24);

    addToggle ("fine",    "FINE 2048", ui::kYellow, 578, 9, 78, 24);
    addToggle ("sync",    "SYNC",      ui::kTeal,   662, 9, 56, 24);
    addToggle ("freeze",  "FREEZE",    ui::kViolet, 724, 9, 70, 24);
    addToggle ("runaway", "RUNAWAY",   ui::kAmber,  800, 9, 78, 24);

    panicButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff8a1d32));
    panicButton.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    panicButton.setBounds (884, 9, 82, 24);
    panicButton.setTooltip ("Smoothly fade and clear all delay & spectral buffers");
    panicButton.onClick = [this]
    {
        if (auto* prm = proc.apvts.getParameter ("panic"))
            prm->setValueNotifyingHost (prm->getValue() > 0.5f ? 0.0f : 1.0f);
    };
    root.addAndMakeVisible (panicButton);

    // ------------------------------------------------ TOP LEFT: IO & CLOCK
    addKnob ("mix",    "Mix",       ui::kTeal, 18 + 71 * 0, 70, 66, 74);
    addKnob ("out",    "Wet Out",   ui::kTeal, 18 + 71 * 1, 70, 66, 74);
    addKnob ("inject", "Inject",    ui::kTeal, 18 + 71 * 2, 70, 66, 74);
    addKnob ("width",  "Width",     ui::kTeal, 18 + 71 * 3, 70, 66, 74);

    addKnob  ("time",    "Free Time",  ui::kTeal, 18, 152, 66, 74);
    addCombo ("div",     "Division",   94, 160, 98);
    addCombo ("pattern", "Polyrhythm", 200, 160, 102);

    // ------------------------------------------------ TOP CENTER: MORPH XY
    morphPad.setBounds (332, 70, 172, 166);
    root.addAndMakeVisible (morphPad);

    // ------------------------------------------------ TOP RIGHT: ENGINE SCOPE
    scopeModeBtn.setBounds (876, 51, 86, 18);
    scopeModeBtn.onClick = [this]
    {
        visualizer.setSpectralView (! visualizer.isSpectralView());
        scopeModeBtn.setButtonText (visualizer.isSpectralView() ? "VIEW: SPEC" : "VIEW: FDN");
    };
    root.addAndMakeVisible (scopeModeBtn);

    visualizer.setBounds (536, 72, 426, 164);
    root.addAndMakeVisible (visualizer);

    // ------------------------------------------------ MIDDLE LEFT: CHARACTER & SPECTRAL
    addKnob ("drift",    "Drift",      ui::kViolet, 18 + 66 * 0, 282, 62, 74);
    addKnob ("duck",     "Duck",       ui::kViolet, 18 + 66 * 1, 282, 62, 74);
    addKnob ("pitchmix", "Pitch Mix",  ui::kAmber,  18 + 66 * 2, 282, 62, 74);
    addKnob ("resroot",  "Reso Root",  ui::kYellow, 18 + 66 * 3, 282, 62, 74);
    addKnob ("resdec",   "Reso Decay", ui::kYellow, 18 + 66 * 4, 282, 62, 74);

    addCombo ("ftype", "Filter Type", 356, 280, 96);
    addCombo ("chord", "Reso Chord",  356, 326, 96);

    addKnob ("gate",   "Spec Gate", ui::kYellow, 18 + 66 * 0, 384, 62, 74);
    addKnob ("tilt",   "Spec Tilt", ui::kYellow, 18 + 66 * 1, 384, 62, 74);
    addKnob ("holdlo", "Hold Lo",   ui::kViolet, 18 + 66 * 2, 384, 62, 74);
    addKnob ("holdhi", "Hold Hi",   ui::kViolet, 18 + 66 * 3, 384, 62, 74);

    addToggle ("quant", "Snap Notes", ui::kYellow, 356, 382, 96, 24);
    rootNoteLabel.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    rootNoteLabel.setColour (juce::Label::textColourId, ui::kYellow);
    rootNoteLabel.setJustificationType (juce::Justification::centred);
    rootNoteLabel.setBounds (356, 412, 96, 22);
    root.addAndMakeVisible (rootNoteLabel);

    // ------------------------------------------------ MIDDLE RIGHT: ACTIVE SCENE EDITOR
    for (int s = 0; s < ids::kNumScenes; ++s)
    {
        auto& tab = sceneTabs[(size_t) s];
        tab.setButtonText (ui::sceneTitles[s]);
        tab.setBounds (478 + s * 94, 260, 88, 22);
        tab.onClick = [this, s] { selectSceneTab (s); };
        root.addAndMakeVisible (tab);
    }

    randomButton.setColour (juce::TextButton::buttonColourId, ui::kYellow.withAlpha (0.20f));
    randomButton.setColour (juce::TextButton::textColourOffId, ui::kYellow);
    randomButton.setBounds (858, 260, 48, 22);
    randomButton.setTooltip ("Randomise active scene parameters");
    randomButton.onClick = [this] { randomiseActiveScene(); };
    root.addAndMakeVisible (randomButton);

    undoButton.setBounds (910, 260, 52, 22);
    undoButton.setEnabled (false);
    undoButton.onClick = [this] { undoRandomise(); };
    root.addAndMakeVisible (undoButton);

    for (int k = 0; k < ids::kNumSceneParams; ++k)
    {
        auto sk = std::make_unique<Knob>();
        const int col = k % 6;
        const int row = k / 6;
        const int kx  = 482 + col * 80;
        const int ky  = 296 + row * 94;

        sk->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        sk->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 14);
        sk->slider.setBounds (kx, ky + 14, 74, 72);

        sk->label.setText (ids::sceneNames[k], juce::dontSendNotification);
        sk->label.setJustificationType (juce::Justification::centred);
        sk->label.setFont (juce::FontOptions (11.0f));
        sk->label.setBounds (kx - 4, ky, 82, 14);

        root.addAndMakeVisible (sk->slider);
        root.addAndMakeVisible (sk->label);
        sceneKnobs[(size_t) k] = std::move (sk);
    }
    selectSceneTab (0);

    // ------------------------------------------------ BOTTOM LEFT: LFO
    addCombo  ("lfoshape", "Shape", 18, 518, 86);
    addToggle ("lfosync",  "Sync",  ui::kTeal, 110, 533, 46, 22);
    addCombo  ("lfodiv",   "Div",   162, 518, 66);
    addKnob   ("lforate",  "Rate",  ui::kTeal, 234, 516, 60, 68);

    addKnob ("lfooffset", "Offset",  ui::kTeal, 18 + 56 * 0, 598, 54, 72);
    addKnob ("lfocut",    "> Cut",   ui::kTeal, 18 + 56 * 1, 598, 54, 72);
    addKnob ("lfoshift",  "> Shift", ui::kTeal, 18 + 56 * 2, 598, 54, 72);
    addKnob ("lfotime",   "> Time",  ui::kTeal, 18 + 56 * 3, 598, 54, 72);
    addKnob ("lfomorph",  "> Morph", ui::kTeal, 18 + 56 * 4, 598, 54, 72);

    // ------------------------------------------------ BOTTOM CENTER: RANDOM
    addKnob ("rndrate",  "Rate",    ui::kAmber, 318 + 56 * 0, 516, 56, 72);
    addKnob ("rndcut",   "> Cut",   ui::kAmber, 318 + 56 * 1, 516, 56, 72);
    addKnob ("rndshift", "> Shift", ui::kAmber, 318 + 56 * 2, 516, 56, 72);
    addKnob ("rndtime",  "> Time",  ui::kAmber, 344 + 64 * 0, 598, 58, 72);
    addKnob ("rndmorph", "> Morph", ui::kAmber, 344 + 64 * 1, 598, 58, 72);

    // ------------------------------------------------ BOTTOM RIGHT: SEQUENCER
    for (int i = 0; i < 5; ++i)
    {
        auto& pb = patternButtons[(size_t) i];
        pb.setButtonText (juce::String (i + 1));
        pb.setColour (juce::TextButton::buttonColourId, ui::kRose.withAlpha (0.20f));
        pb.setColour (juce::TextButton::textColourOffId, ui::kRose);
        pb.setTooltip (juce::String ("Pattern: ") + kPatterns[i].name);
        pb.setBounds (816 + i * 30, 498, 26, 18);
        pb.onClick = [this, i] { loadPattern (i); };
        root.addAndMakeVisible (pb);
    }

    addCombo ("seqdiv",    "Div",    506, 520, 68);
    addKnob  ("seqlen",    "Len",    ui::kRose, 580 + 54 * 0, 516, 52, 68);
    addKnob  ("seqglide",  "Glide",  ui::kRose, 580 + 54 * 1, 516, 52, 68);
    addKnob  ("seqoffset", "Offset", ui::kRose, 580 + 54 * 2, 516, 52, 68);
    addKnob  ("seqgate",   "> Inj",  ui::kRose, 580 + 54 * 3, 516, 52, 68);
    addKnob  ("seqout",    "> Out",  ui::kRose, 580 + 54 * 4, 516, 52, 68);
    addKnob  ("seqcut",    "> Cut",  ui::kRose, 580 + 54 * 5, 516, 52, 68);
    addKnob  ("seqshift",  "> Shift",ui::kRose, 580 + 54 * 6, 516, 52, 68);

    sequencerView.setBounds (506, 594, 456, 86);
    root.addAndMakeVisible (sequencerView);

    // ------------------------------------------------ BACKGROUND PAINT
    root.onPaint = [this] (juce::Graphics& g)
    {
        g.fillAll (ui::kBg);

        g.setColour (ui::kTeal);
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.drawText ("REENJECT V3", 14, 7, 152, 28, juce::Justification::centredLeft);

        g.setColour (ui::kMuted);
        g.setFont (juce::FontOptions (10.5f));
        g.drawText ("FDN  ·  HILBERT SSB  ·  SPECTRAL", 168, 9, 228, 24, juce::Justification::centredLeft);

        drawCard (g, { 10,  46, 300, 200 }, "IO & CLOCK");
        drawCard (g, { 318, 46, 200, 200 }, "MORPH XY");
        drawCard (g, { 526, 46, 444, 200 }, "ENGINE SCOPE");
        drawCard (g, { 10,  254, 450, 232 }, "CHARACTER & SPECTRAL");
        drawCard (g, { 468, 254, 502, 232 }, "");
        drawCard (g, { 10,  494, 292, 196 }, "LFO");
        drawCard (g, { 310, 494, 180, 196 }, "RANDOM WALK");
        drawCard (g, { 498, 494, 472, 196 }, "STEP SEQUENCER");
    };

    setResizable (true, true);
    setResizeLimits (kW * 6 / 10, kH * 6 / 10, kW * 2, kH * 2);
    getConstrainer()->setFixedAspectRatio ((double) kW / (double) kH);
    setSize (kW, kH);

    startTimerHz (30);
}

ReInjectEditor::~ReInjectEditor()
{
    stopTimer();
    root.setLookAndFeel (nullptr);
}

void ReInjectEditor::resized()
{
    root.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
}

void ReInjectEditor::drawCard (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    g.setColour (ui::kCard);
    g.fillRoundedRectangle (r.toFloat(), 8.0f);
    g.setColour (ui::kBorder);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.0f, 1.0f);

    if (title.isNotEmpty())
    {
        g.setColour (ui::kMuted);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (title, r.getX() + 10, r.getY() + 4, r.getWidth() - 20, 14, juce::Justification::centredLeft);
    }
}

void ReInjectEditor::addKnob (const juce::String& id, const juce::String& text, juce::Colour colour,
                              int x, int y, int w, int h)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, w + 4, 13);
    k->slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    k->slider.setBounds (x, y + 13, w, h - 13);

    if (auto* prm = proc.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));

    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (10.5f));
    k->label.setBounds (x - 4, y, w + 8, 13);

    root.addAndMakeVisible (k->slider);
    root.addAndMakeVisible (k->label);
    k->att = std::make_unique<SliderAtt> (proc.apvts, id, k->slider);
    knobById[id] = k.get();
    knobs.push_back (std::move (k));
}

void ReInjectEditor::addCombo (const juce::String& id, const juce::String& text, int x, int y, int w)
{
    auto c = std::make_unique<Combo>();
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->box.addItemList (choice->choices, 1);

    c->box.setBounds (x, y + 14, w, 22);
    c->label.setText (text, juce::dontSendNotification);
    c->label.setFont (juce::FontOptions (10.5f));
    c->label.setBounds (x - 2, y, w + 10, 13);

    root.addAndMakeVisible (c->box);
    root.addAndMakeVisible (c->label);
    c->att = std::make_unique<ComboAtt> (proc.apvts, id, c->box);
    comboById[id] = c.get();
    combos.push_back (std::move (c));
}

void ReInjectEditor::addToggle (const juce::String& id, const juce::String& text, juce::Colour colour,
                                int x, int y, int w, int h)
{
    auto t = std::make_unique<Toggle>();
    t->button.setButtonText (text);
    t->button.setClickingTogglesState (true);
    t->button.setColour (juce::TextButton::buttonOnColourId, colour);
    t->button.setBounds (x, y, w, h);

    root.addAndMakeVisible (t->button);
    t->att = std::make_unique<ButtonAtt> (proc.apvts, id, t->button);
    toggles.push_back (std::move (t));
}

void ReInjectEditor::selectSceneTab (int s)
{
    activeScene = juce::jlimit (0, ids::kNumScenes - 1, s);
    const auto col = ui::sceneColours[activeScene];

    for (int i = 0; i < ids::kNumScenes; ++i)
    {
        const bool sel = (i == activeScene);
        sceneTabs[(size_t) i].setColour (juce::TextButton::buttonColourId,
                                         sel ? ui::sceneColours[i].withAlpha (0.28f) : ui::kCardHi);
        sceneTabs[(size_t) i].setColour (juce::TextButton::textColourOffId,
                                         sel ? ui::sceneColours[i] : ui::kMuted);
        sceneTabs[(size_t) i].repaint();
    }

    for (int k = 0; k < ids::kNumSceneParams; ++k)
    {
        auto& sk = sceneKnobs[(size_t) k];
        sk->att.reset();
        const juce::String id = ids::scene (k, activeScene);
        sk->slider.setColour (juce::Slider::rotarySliderFillColourId, col);
        if (auto* prm = proc.apvts.getParameter (id))
            sk->slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        sk->att = std::make_unique<SliderAtt> (proc.apvts, id, sk->slider);
        sk->slider.repaint();
    }
}

void ReInjectEditor::randomiseActiveScene()
{
    const int s = activeScene;
    auto& rng = juce::Random::getSystemRandom();

    for (int k = 0; k < ids::kNumSceneParams; ++k)
        if (auto* prm = proc.apvts.getParameter (ids::scene (k, s)))
            undoValues[(size_t) k] = prm->getValue();
    undoScene = s;
    undoButton.setEnabled (true);

    auto setReal = [this, s] (int k, float real)
    {
        if (auto* p = proc.apvts.getParameter (ids::scene (k, s)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (real));
            p->endChangeGesture();
        }
    };
    auto uni = [&rng] (float lo, float hi) { return lo + (hi - lo) * rng.nextFloat(); };
    static constexpr float pitches[] = { -12.0f, -7.0f, -5.0f, 0.0f, 0.0f, 0.0f, 5.0f, 7.0f, 12.0f };

    setReal (0,  uni (0.30f, 0.88f));
    setReal (1,  uni (0.05f, 0.90f));
    setReal (2,  uni (0.10f, 0.95f));
    setReal (3,  uni (0.08f, 0.65f));
    setReal (4,  150.0f * std::pow (65.0f, rng.nextFloat()));
    setReal (5,  uni (0.05f, 0.70f));
    setReal (6,  uni (0.00f, 0.45f));
    setReal (7,  rng.nextFloat() < 0.45f ? 0.0f : uni (0.20f, 0.95f));
    setReal (8,  pitches[rng.nextInt (9)]);
    setReal (9,  rng.nextFloat() < 0.45f ? 0.0f : uni (-40.0f, 40.0f));
    setReal (10, uni (0.00f, 0.60f));
    setReal (11, uni (0.00f, 0.55f));
}

void ReInjectEditor::undoRandomise()
{
    if (undoScene < 0)
        return;

    for (int k = 0; k < ids::kNumSceneParams; ++k)
    {
        if (auto* p = proc.apvts.getParameter (ids::scene (k, undoScene)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (undoValues[(size_t) k]);
            p->endChangeGesture();
        }
    }
    undoButton.setEnabled (false);
    undoScene = -1;
}

void ReInjectEditor::loadPattern (int index)
{
    const auto& pat = kPatterns[juce::jlimit (0, 4, index)];
    auto setReal = [this] (const juce::String& id, float real)
    {
        if (auto* p = proc.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (real));
            p->endChangeGesture();
        }
    };

    for (int i = 0; i < ids::kNumSteps; ++i)
        setReal (ids::step (i), pat.steps[i]);
    setReal ("seqlen", (float) pat.length);
    setReal ("seqglide", pat.glide);
}

void ReInjectEditor::refreshDynamicStates()
{
    auto flag = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load() > 0.5f; };
    auto setDimKnob = [this] (const char* id, bool active)
    {
        if (auto it = knobById.find (id); it != knobById.end())
        {
            it->second->slider.setAlpha (active ? 1.0f : 0.30f);
            it->second->label.setAlpha (active ? 1.0f : 0.45f);
        }
    };
    auto setDimCombo = [this] (const char* id, bool active)
    {
        if (auto it = comboById.find (id); it != comboById.end())
        {
            it->second->box.setAlpha (active ? 1.0f : 0.30f);
            it->second->label.setAlpha (active ? 1.0f : 0.45f);
        }
    };

    const bool sync = flag ("sync");
    setDimKnob  ("time", ! sync);
    setDimCombo ("div", sync);

    const bool lfoOn   = flag ("lfoon");
    const bool lfoSync = flag ("lfosync");
    for (auto* id : { "lfooffset", "lfocut", "lfoshift", "lfotime", "lfomorph" })
        setDimKnob (id, lfoOn);
    setDimKnob  ("lforate", lfoOn && ! lfoSync);
    setDimKnob  ("lfooffset", lfoOn && lfoSync);
    setDimCombo ("lfodiv", lfoOn && lfoSync);
    setDimCombo ("lfoshape", lfoOn);

    const bool rndOn = flag ("rndon");
    for (auto* id : { "rndrate", "rndcut", "rndshift", "rndtime", "rndmorph" })
        setDimKnob (id, rndOn);

    const bool seqOn = flag ("seqon");
    for (auto* id : { "seqlen", "seqglide", "seqoffset", "seqgate", "seqout", "seqcut", "seqshift" })
        setDimKnob (id, seqOn);
    setDimCombo ("seqdiv", seqOn);

    auto updateModRing = [] (juce::Slider& sl, float norm)
    {
        sl.getProperties().set ("modNorm", norm);
        sl.repaint();
    };
    updateModRing (sceneKnobs[4]->slider, proc.modCutOct.load());
    updateModRing (sceneKnobs[9]->slider, proc.modShiftNorm.load());
    if (auto it = knobById.find ("time"); it != knobById.end())
        updateModRing (it->second->slider, proc.modTimeNorm.load());
}

void ReInjectEditor::timerCallback()
{
    refreshDynamicStates();

    morphPad.setLivePos (proc.morphPosX.load(), proc.morphPosY.load());
    visualizer.repaint();

    const int curStep = proc.currentStep.load();
    const int seqLen  = (int) std::lround (proc.apvts.getRawParameterValue ("seqlen")->load());
    const bool seqOn  = proc.apvts.getRawParameterValue ("seqon")->load() > 0.5f;
    sequencerView.setState (curStep, seqLen, seqOn);

    const int rootNote = proc.rootMidi.load();
    const bool quantOn = proc.apvts.getRawParameterValue ("quant")->load() > 0.5f;
    const int packed   = (rootNote << 1) | (quantOn ? 1 : 0);
    if (packed != lastRoot)
    {
        lastRoot = packed;
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const juce::String txt = juce::String ("Root: ")
                               + names[((rootNote % 12) + 12) % 12]
                               + juce::String (rootNote / 12 - 1)
                               + (quantOn ? " (Snap)" : " (Free)");
        rootNoteLabel.setText (txt, juce::dontSendNotification);
    }
}
