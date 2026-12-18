#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>

#include "Params.h"
#include "dsp/DelayUtils.h"
#include "dsp/Filters.h"
#include "dsp/HilbertShifter.h"
#include "dsp/PitchShifter.h"
#include "dsp/SpectralStage.h"
#include "dsp/Modulators.h"

class ReInjectAudioProcessor : public juce::AudioProcessor
{
public:
    ReInjectAudioProcessor();
    ~ReInjectAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Reenject V3"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // UI telemetry (lock-free atomics)
    std::atomic<int>   currentStep { 0 };
    std::atomic<float> morphPosX   { 0.0f };
    std::atomic<float> morphPosY   { 0.0f };
    std::atomic<int>   rootMidi    { 57 };
    std::atomic<float> modCutOct   { 0.0f };
    std::atomic<float> modShiftNorm { 0.0f };
    std::atomic<float> modTimeNorm  { 0.0f };
    std::array<std::atomic<float>, 4>  lineLevels {};
    std::array<std::atomic<float>, 4>  lineRatios {};
    std::array<std::atomic<float>, 32> specBins {};

private:
    static constexpr int   kNumLines    = 4;
    static constexpr int   kCtrlBlock   = 32;
    static constexpr float kMaxDelaySec = 10.0f;

    void clearAll() noexcept;
    void controlTick (int n, double qn) noexcept;

    std::atomic<float>* P (const juce::String& id) const { return apvts.getRawParameterValue (id); }

    std::atomic<float>* pMix = nullptr;     std::atomic<float>* pOut = nullptr;     std::atomic<float>* pInject = nullptr;
    std::atomic<float>* pSync = nullptr;    std::atomic<float>* pDiv = nullptr;     std::atomic<float>* pTime = nullptr;
    std::atomic<float>* pPattern = nullptr; std::atomic<float>* pWidth = nullptr;
    std::atomic<float>* pFType = nullptr;   std::atomic<float>* pResRoot = nullptr; std::atomic<float>* pResDec = nullptr;
    std::atomic<float>* pChord = nullptr;   std::atomic<float>* pQuant = nullptr;   std::atomic<float>* pPitchMix = nullptr;
    std::atomic<float>* pDrift = nullptr;   std::atomic<float>* pDuck = nullptr;
    std::atomic<float>* pGate = nullptr;    std::atomic<float>* pTilt = nullptr;
    std::atomic<float>* pHoldLo = nullptr;  std::atomic<float>* pHoldHi = nullptr;  std::atomic<float>* pFine = nullptr;
    std::atomic<float>* pSeqOn = nullptr;   std::atomic<float>* pLfoOn = nullptr;   std::atomic<float>* pRndOn = nullptr;
    std::atomic<float>* pFreeze = nullptr;  std::atomic<float>* pRunaway = nullptr; std::atomic<float>* pPanic = nullptr;
    std::atomic<float>* pMorphX = nullptr;  std::atomic<float>* pMorphY = nullptr;

    std::atomic<float>* pScene[ids::kNumScenes][ids::kNumSceneParams] {};

    std::atomic<float>* pSeqDiv = nullptr;  std::atomic<float>* pSeqLen = nullptr;  std::atomic<float>* pSeqGlide = nullptr;
    std::atomic<float>* pSeqOffset = nullptr; std::atomic<float>* pSeqGate = nullptr; std::atomic<float>* pSeqOut = nullptr;
    std::atomic<float>* pSeqCut = nullptr;  std::atomic<float>* pSeqShift = nullptr;
    std::atomic<float>* pStep[ids::kNumSteps] {};

    std::atomic<float>* pLfoShape = nullptr; std::atomic<float>* pLfoSync = nullptr; std::atomic<float>* pLfoDiv = nullptr;
    std::atomic<float>* pLfoRate = nullptr;  std::atomic<float>* pLfoOffset = nullptr;
    std::atomic<float>* pLfoCut = nullptr;   std::atomic<float>* pLfoShift = nullptr;
    std::atomic<float>* pLfoTime = nullptr;  std::atomic<float>* pLfoMorph = nullptr;

    std::atomic<float>* pRndRate = nullptr;  std::atomic<float>* pRndCut = nullptr;  std::atomic<float>* pRndShift = nullptr;
    std::atomic<float>* pRndTime = nullptr;  std::atomic<float>* pRndMorph = nullptr;

    double sr = 48000.0;
    float maxDelaySamples = 400000.0f;

    std::array<rj::DelayLine, kNumLines>        delays;
    std::array<rj::TunedComb, kNumLines>        combs;
    std::array<rj::PitchShifter, kNumLines>     pitchers;
    std::array<rj::HilbertShifter, kNumLines>   hilberts;
    std::array<rj::AllPass, kNumLines>          ap1, ap2;
    std::array<rj::SVF, kNumLines>              svf;
    std::array<rj::LoopDamping, kNumLines>      damping;
    std::array<rj::DCBlocker, kNumLines>        dcBlock;
    std::array<rj::SpectralStageT<10>, kNumLines> specN;
    std::array<rj::SpectralStageT<11>, kNumLines> specF;

    bool fineMode = false, lastFine = false;

    std::array<float, kNumLines> dtTarget {}, dtSmooth {}, modCur {}, modStep {};
    std::array<float, kNumLines> combDelay {}, combDelaySm {}, pitchRatio {}, pitchMixArr {}, shiftHzArr {};
    std::array<float, kNumLines> fbGi {}, fbStepi {}, panL {}, panLCur {}, panR {}, panRCur {};
    std::array<float, kNumLines> linePeak {};
    std::array<double, kNumLines> driftPh {};

    float dtCoef = 0.001f, panCoef = 0.002f;
    float rotC = 1.0f, rotS = 0.0f, apG = 0.0f;
    float injG = 0.85f, injStep = 0.0f, outG = 1.0f, outStep = 0.0f;
    float combC = 0.8f, combMix = 0.0f, combGain = 1.0f, driveGain = 1.0f;
    float wetNorm = 1.0f;
    float duckAmt = 0.0f, duckSm = 0.0f, envFollow = 0.0f, envAtk = 0.01f, envRel = 0.0001f;
    float mixSm = 0.5f, outGainSm = 1.0f;
    int filterType = 0;
    bool isFrozen = false;

    float sFb = 0.56f, sDens = 0.15f, sSpread = 0.85f, sDamp = 0.2f;
    float sCut = 6500.0f, sRes = 0.15f, sDrive = 0.05f, sComb = 0.0f;
    float sPitch = 0.0f, sShift = 0.0f, sSmear = 0.0f, sHold = 0.0f;
    bool firstTick = true;

    double lfoFree = 0.0;
    float seqSm = 0.0f;
    rj::SmoothRandomWalk rndX, rndY;

    double internalQN = 0.0, bpm = 120.0;
    float lastPanic = 0.0f;
    int panicFadeSamples = 0, panicTotalSamples = 1;
};
