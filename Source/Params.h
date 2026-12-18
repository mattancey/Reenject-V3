#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>

namespace ids
{
constexpr int kNumScenes      = 4;
constexpr int kNumSceneParams = 12;
constexpr int kNumSteps       = 16;

inline const char* const sceneKeys[kNumSceneParams] = {
    "fb", "dens", "spread", "damp", "cut", "res", "drive", "comb", "pitch", "shift", "smear", "hold"
};
inline const char* const sceneNames[kNumSceneParams] = {
    "Feedback", "Density", "Spread", "Damping", "Cutoff", "Reso", "Drive", "Resonator", "Pitch", "Shift", "Smear", "Hold"
};

inline juce::String scene (int param, int sceneIdx)
{
    return juce::String (sceneKeys[param]) + "_" + juce::String ("ABCD").substring (sceneIdx, sceneIdx + 1);
}

inline juce::String step (int i) { return "step" + juce::String (i + 1); }

// Factory defaults for Scenes A-D
// Order: fb, dens, spread, damp, cut, res, drive, comb, pitch, shift, smear, hold
inline constexpr float sceneDefaults[kNumScenes][kNumSceneParams] =
{
    // A: PULSE      - crisp polyrhythmic delay with subtle damping
    { 0.56f, 0.15f, 0.85f, 0.20f, 6500.f, 0.15f, 0.05f, 0.00f,  0.0f,   0.0f, 0.00f, 0.00f },
    // B: SHIMMER    - ascending fifth shimmer cloud
    { 0.80f, 0.72f, 0.55f, 0.30f, 8000.f, 0.20f, 0.10f, 0.00f,  7.0f,   2.5f, 0.28f, 0.25f },
    // C: RESONATOR  - tuned chord drone
    { 0.88f, 0.50f, 0.35f, 0.45f, 3800.f, 0.35f, 0.12f, 0.90f,  0.0f,   0.0f, 0.12f, 0.20f },
    // D: SPIRAL     - dark frequency-shifted spectral feedback
    { 0.86f, 0.82f, 0.65f, 0.55f, 1800.f, 0.45f, 0.28f, 0.25f, -5.0f, -18.0f, 0.45f, 0.65f },
};

inline constexpr float stepDefaults[kNumSteps] =
    { 1.0f, 0.2f, 0.7f, 0.0f, 1.0f, 0.3f, 0.8f, 0.1f, 1.0f, 0.25f, 0.6f, 0.0f, 0.9f, 0.4f, 0.7f, 0.15f };

inline const juce::StringArray divNames { "1/16", "1/8T", "1/8", "1/4T", "1/8.", "1/4", "1/4.", "1/2", "1/2.", "1 bar" };
inline constexpr double divQN[10] = { 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 0.75, 1.0, 1.5, 2.0, 3.0, 4.0 };

inline const juce::StringArray lfoDivNames { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars" };
inline constexpr double lfoDivQN[8] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };

inline const juce::StringArray seqDivNames { "1/32", "1/16", "1/8", "1/4" };
inline constexpr double seqDivQN[4] = { 0.125, 0.25, 0.5, 1.0 };

inline const juce::StringArray filterNames { "Low-pass", "High-pass", "Band-pass" };

inline const juce::StringArray patternNames { "Dotted 1:.75:1.5:.5", "Triplet", "Fifth 4:5:6:3", "Unison", "Long 1:2:3:4" };
inline constexpr float patternRatios[5][4] = {
    { 1.0f, 0.75f, 1.5f, 0.5f },
    { 1.0f, 0.6667f, 1.3333f, 0.3333f },
    { 1.0f, 1.25f, 1.5f, 0.75f },
    { 1.0f, 1.0f, 1.0f, 1.0f },
    { 1.0f, 2.0f, 3.0f, 4.0f }
};

inline const juce::StringArray chordNames { "Fifth", "Octaves", "Minor", "Major", "Sus4", "Fourths", "Unison" };
inline constexpr float chordSemis[7][4] = {
    { 0, 7, 12, 19 },
    { 0, 12, 24, -12 },
    { 0, 3, 7, 12 },
    { 0, 4, 7, 12 },
    { 0, 5, 7, 12 },
    { 0, 5, 10, 15 },
    { 0, 0, 0, 0 }
};

inline const juce::StringArray lfoShapeNames { "Sine", "Triangle", "Saw", "Square", "Smooth Rnd" };
} // namespace ids

//==============================================================================
inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    using FP   = AudioParameterFloat;
    using Attr = AudioParameterFloatAttributes;

    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto pct  = [] (float v, int) { return String ((int) std::round (v * 100.0f)) + "%"; };
    auto spct = [] (float v, int) { return String (v >= 0.0f ? "+" : "") + String ((int) std::round (v * 100.0f)) + "%"; };
    auto hz   = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String ((int) std::round (v)) + " Hz"; };
    auto hz2  = [] (float v, int) { return String (v, 2) + " Hz"; };
    auto db   = [] (float v, int) { return v <= -59.5f ? String ("-inf") : String (v, 1) + " dB"; };
    auto ms   = [] (float v, int) { return String ((int) std::round (v)) + " ms"; };
    auto semis = [] (float v, int) { return String (v, 1) + " st"; };
    auto shz  = [] (float v, int) { return std::fabs (v) < 10.0f ? String (v, 1) + " Hz" : String ((int) std::round (v)) + " Hz"; };
    auto num2 = [] (float v, int) { return String (v, 2); };
    auto offs = [] (float v, int) { return String (v >= 0.0f ? "+" : "") + String (v * 100.0f, 1) + "%"; };
    auto noteName = [] (float v, int)
    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const int midi = (int) std::round (v);
        return String (names[((midi % 12) + 12) % 12]) + String (midi / 12 - 1);
    };

    auto addF = [&] (const String& id, const String& name, float lo, float hi, float def, float skewCentre,
                     std::function<String (float, int)> fmt)
    {
        NormalisableRange<float> r (lo, hi);
        if (skewCentre > 0.0f)
            r.setSkewForCentre (skewCentre);
        p.push_back (std::make_unique<FP> (ParameterID { id, 1 }, name, r, def,
                                           Attr().withStringFromValueFunction (fmt)));
    };

    auto makeSymRange = [] (float maxAbs) -> NormalisableRange<float>
    {
        return NormalisableRange<float> (
            -maxAbs, maxAbs,
            [maxAbs] (float, float, float n)
            {
                const float s = n * 2.0f - 1.0f;
                return maxAbs * s * s * s;
            },
            [maxAbs] (float, float, float v)
            {
                const float u = juce::jlimit (-1.0f, 1.0f, v / maxAbs);
                const float s = std::cbrt (u);
                return 0.5f * (s + 1.0f);
            },
            nullptr);
    };

    auto addB = [&] (const String& id, const String& name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto addC = [&] (const String& id, const String& name, const StringArray& choices, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def));
    };

    // ---- Global IO & Clock
    addF ("mix",     "Mix",         0.0f, 1.0f, 0.5f, 0.0f, pct);
    addF ("out",     "Wet Out",   -60.0f, 12.0f, 0.0f, -12.0f, db);
    addF ("inject",  "Inject",      0.0f, 1.0f, 0.85f, 0.0f, pct);
    addB ("sync",    "Sync",        true);
    addC ("div",     "Division",    ids::divNames, 2);
    addF ("time",    "Free Time",  10.0f, 2500.0f, 375.0f, 350.0f, ms);
    addC ("pattern", "Polyrhythm",  ids::patternNames, 0);
    addF ("width",   "Width",       0.0f, 1.0f, 0.65f, 0.0f, pct);

    // ---- Global Character & Resonator
    addC ("ftype",   "Filter Type", ids::filterNames, 0);
    addF ("resroot", "Reso Root",  24.0f, 84.0f, 57.0f, 0.0f, noteName);
    addF ("resdec",  "Reso Decay",  0.0f, 1.0f, 0.65f, 0.0f, pct);
    addC ("chord",   "Reso Chord",  ids::chordNames, 0);
    addB ("quant",   "Snap Notes",  true);
    addF ("pitchmix","Pitch Mix",   0.0f, 1.0f, 0.5f, 0.0f, pct);
    addF ("drift",   "Drift",       0.0f, 1.0f, 0.15f, 0.0f, pct);
    addF ("duck",    "Duck",       -1.0f, 1.0f, 0.0f, 0.0f, spct);

    // ---- Global Spectral
    addF ("gate",    "Spec Gate",   0.0f, 1.0f, 0.0f, 0.0f, pct);
    addF ("tilt",    "Spec Tilt",  -1.0f, 1.0f, 0.0f, 0.0f, spct);
    addF ("holdlo",  "Hold Lo",    40.0f, 18000.0f, 80.0f, 1000.0f, hz);
    addF ("holdhi",  "Hold Hi",    40.0f, 18000.0f, 12000.0f, 1000.0f, hz);
    addB ("fine",    "Fine 2048",   false);

    // ---- Performance & Mod enables
    addB ("seqon",   "Seq On",      false);
    addB ("lfoon",   "LFO On",      false);
    addB ("rndon",   "Rnd On",      false);
    addB ("freeze",  "Freeze",      false);
    addB ("runaway", "Runaway",     false);
    addB ("panic",   "Panic",       false);

    // ---- 2D XY Morph
    addF ("morphx",  "Morph X",     0.0f, 1.0f, 0.0f, 0.0f, pct);
    addF ("morphy",  "Morph Y",     0.0f, 1.0f, 0.0f, 0.0f, pct);

    // ---- Scenes A-D (12 params each)
    for (int s = 0; s < ids::kNumScenes; ++s)
    {
        const String suffix = String (" ") + String ("ABCD").substring (s, s + 1);
        const auto* d = ids::sceneDefaults[s];
        addF (ids::scene (0, s),  String (ids::sceneNames[0])  + suffix, 0.0f, 1.0f, d[0],  0.0f, pct);
        addF (ids::scene (1, s),  String (ids::sceneNames[1])  + suffix, 0.0f, 1.0f, d[1],  0.0f, pct);
        addF (ids::scene (2, s),  String (ids::sceneNames[2])  + suffix, 0.0f, 1.0f, d[2],  0.0f, pct);
        addF (ids::scene (3, s),  String (ids::sceneNames[3])  + suffix, 0.0f, 1.0f, d[3],  0.0f, pct);
        addF (ids::scene (4, s),  String (ids::sceneNames[4])  + suffix, 40.0f, 18000.0f, d[4], 1000.0f, hz);
        addF (ids::scene (5, s),  String (ids::sceneNames[5])  + suffix, 0.0f, 1.0f, d[5],  0.0f, pct);
        addF (ids::scene (6, s),  String (ids::sceneNames[6])  + suffix, 0.0f, 1.0f, d[6],  0.0f, pct);
        addF (ids::scene (7, s),  String (ids::sceneNames[7])  + suffix, 0.0f, 1.0f, d[7],  0.0f, pct);
        addF (ids::scene (8, s),  String (ids::sceneNames[8])  + suffix, -12.0f, 12.0f, d[8], 0.0f, semis);

        p.push_back (std::make_unique<FP> (
            ParameterID { ids::scene (9, s), 1 },
            String (ids::sceneNames[9]) + suffix,
            makeSymRange (250.0f), d[9],
            Attr().withStringFromValueFunction (shz)));

        addF (ids::scene (10, s), String (ids::sceneNames[10]) + suffix, 0.0f, 1.0f, d[10], 0.0f, pct);
        addF (ids::scene (11, s), String (ids::sceneNames[11]) + suffix, 0.0f, 1.0f, d[11], 0.0f, pct);
    }

    // ---- Sequencer
    addC ("seqdiv",    "Seq Div",      ids::seqDivNames, 1);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "seqlen", 1 }, "Seq Len", 1, 16, 16));
    addF ("seqglide",  "Seq Glide",    0.0f, 1.0f, 0.15f, 0.0f, pct);
    addF ("seqoffset", "Seq Offset",  -0.25f, 0.25f, 0.0f, 0.0f, offs);
    addF ("seqgate",   "Seq > Inject", 0.0f, 1.0f, 0.65f, 0.0f, pct);
    addF ("seqout",    "Seq > Out",    0.0f, 1.0f, 0.0f, 0.0f, pct);
    addF ("seqcut",    "Seq > Cutoff",-1.0f, 1.0f, 0.50f, 0.0f, spct);
    addF ("seqshift",  "Seq > Shift", -1.0f, 1.0f, 0.35f, 0.0f, spct);
    for (int i = 0; i < ids::kNumSteps; ++i)
        addF (ids::step (i), "Step " + String (i + 1), 0.0f, 1.0f, ids::stepDefaults[i], 0.0f, pct);

    // ---- LFO
    addC ("lfoshape",  "LFO Shape",    ids::lfoShapeNames, 0);
    addB ("lfosync",   "LFO Sync",     true);
    addC ("lfodiv",    "LFO Div",      ids::lfoDivNames, 4);
    addF ("lforate",   "LFO Rate",     0.01f, 20.0f, 0.4f, 1.0f, hz2);
    addF ("lfooffset", "LFO Offset",  -0.25f, 0.25f, 0.0f, 0.0f, offs);
    addF ("lfocut",    "LFO > Cutoff",-1.0f, 1.0f, 0.30f, 0.0f, spct);
    addF ("lfoshift",  "LFO > Shift", -1.0f, 1.0f, 0.0f, 0.0f, spct);
    addF ("lfotime",   "LFO > Time",  -1.0f, 1.0f, 0.15f, 0.0f, spct);
    addF ("lfomorph",  "LFO > Morph", -1.0f, 1.0f, 0.0f, 0.0f, spct);

    // ---- Random Walk
    addF ("rndrate",   "Rnd Rate",     0.02f, 5.0f, 0.35f, 0.5f, num2);
    addF ("rndcut",    "Rnd > Cutoff",-1.0f, 1.0f, 0.0f, 0.0f, spct);
    addF ("rndshift",  "Rnd > Shift", -1.0f, 1.0f, 0.20f, 0.0f, spct);
    addF ("rndtime",   "Rnd > Time",  -1.0f, 1.0f, 0.0f, 0.0f, spct);
    addF ("rndmorph",  "Rnd > Morph", -1.0f, 1.0f, 0.0f, 0.0f, spct);

    return { p.begin(), p.end() };
}
