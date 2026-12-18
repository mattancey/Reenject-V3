#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
ReInjectAudioProcessor::ReInjectAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createParameterLayout())
{
    pMix = P ("mix");       pOut = P ("out");         pInject = P ("inject");
    pSync = P ("sync");     pDiv = P ("div");         pTime = P ("time");
    pPattern = P ("pattern"); pWidth = P ("width");

    pFType = P ("ftype");   pResRoot = P ("resroot"); pResDec = P ("resdec");
    pChord = P ("chord");   pQuant = P ("quant");     pPitchMix = P ("pitchmix");
    pDrift = P ("drift");   pDuck = P ("duck");

    pGate = P ("gate");     pTilt = P ("tilt");
    pHoldLo = P ("holdlo"); pHoldHi = P ("holdhi");   pFine = P ("fine");

    pSeqOn = P ("seqon");   pLfoOn = P ("lfoon");     pRndOn = P ("rndon");
    pFreeze = P ("freeze"); pRunaway = P ("runaway"); pPanic = P ("panic");
    pMorphX = P ("morphx"); pMorphY = P ("morphy");

    for (int s = 0; s < ids::kNumScenes; ++s)
        for (int k = 0; k < ids::kNumSceneParams; ++k)
            pScene[s][k] = P (ids::scene (k, s));

    pSeqDiv = P ("seqdiv");     pSeqLen = P ("seqlen");   pSeqGlide = P ("seqglide");
    pSeqOffset = P ("seqoffset"); pSeqGate = P ("seqgate"); pSeqOut = P ("seqout");
    pSeqCut = P ("seqcut");     pSeqShift = P ("seqshift");
    for (int i = 0; i < ids::kNumSteps; ++i)
        pStep[i] = P (ids::step (i));

    pLfoShape = P ("lfoshape"); pLfoSync = P ("lfosync");   pLfoDiv = P ("lfodiv");
    pLfoRate = P ("lforate");   pLfoOffset = P ("lfooffset");
    pLfoCut = P ("lfocut");     pLfoShift = P ("lfoshift");
    pLfoTime = P ("lfotime");   pLfoMorph = P ("lfomorph");

    pRndRate = P ("rndrate");   pRndCut = P ("rndcut");     pRndShift = P ("rndshift");
    pRndTime = P ("rndtime");   pRndMorph = P ("rndmorph");

    for (auto& v : lineLevels) v.store (0.0f);
    for (auto& v : lineRatios) v.store (1.0f);
    for (auto& v : specBins)   v.store (0.0f);
}

bool ReInjectAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    const auto inSet = layouts.getMainInputChannelSet();
    if (inSet == juce::AudioChannelSet::stereo())
        return true;

    if (wrapperType == wrapperType_Standalone
        && (inSet == juce::AudioChannelSet::mono() || inSet == juce::AudioChannelSet::disabled()))
        return true;

    return false;
}

void ReInjectAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    envAtk = 1.0f - std::exp (-1.0f / (0.008f * (float) sr));
    envRel = 1.0f - std::exp (-1.0f / (0.280f * (float) sr));
    maxDelaySamples = (float) (kMaxDelaySec * sr) - 16.0f;

    static constexpr double pitchMs[kNumLines] = { 31.0, 37.0, 41.0, 43.0 };
    static constexpr double apMs1[kNumLines]   = { 4.7, 5.3, 6.1, 7.1 };
    static constexpr double apMs2[kNumLines]   = { 8.3, 9.7, 10.9, 12.7 };

    for (int i = 0; i < kNumLines; ++i)
    {
        delays[(size_t) i].prepare ((int) (kMaxDelaySec * sr) + 16);
        combs[(size_t) i].prepare ((int) (sr / 20.0) + 16, sr);
        pitchers[(size_t) i].prepare ((int) (pitchMs[i] * 0.001 * sr), sr);
        hilberts[(size_t) i].prepare (sr);
        ap1[(size_t) i].prepare ((int) (apMs1[i] * 0.001 * sr));
        ap2[(size_t) i].prepare ((int) (apMs2[i] * 0.001 * sr));
        svf[(size_t) i].prepare (sr);
        damping[(size_t) i].prepare (sr);
        dcBlock[(size_t) i].prepare (sr);
        specN[(size_t) i].prepare (sr);
        specF[(size_t) i].prepare (sr);
        linePeak[(size_t) i] = 0.0f;
    }

    dtCoef  = 1.0f - std::exp (-1.0f / (0.065f * (float) sr));
    panCoef = 1.0f - std::exp (-1.0f / (0.015f * (float) sr));
    panicTotalSamples = juce::jmax (64, (int) (0.030 * sr));

    rndX.reset (101u);
    rndY.reset (709u);

    clearAll();
    firstTick = true;
    lastPanic = pPanic->load();
    panicFadeSamples = 0;
}

void ReInjectAudioProcessor::clearAll() noexcept
{
    for (int i = 0; i < kNumLines; ++i)
    {
        delays[(size_t) i].clear();
        combs[(size_t) i].clear();
        pitchers[(size_t) i].clear();
        hilberts[(size_t) i].reset();
        ap1[(size_t) i].clear();
        ap2[(size_t) i].clear();
        svf[(size_t) i].reset();
        damping[(size_t) i].reset();
        dcBlock[(size_t) i].reset();
        specN[(size_t) i].reset();
        specF[(size_t) i].reset();
        lineLevels[(size_t) i].store (0.0f);
        linePeak[(size_t) i] = 0.0f;
    }
    for (auto& b : specBins)
        b.store (0.0f);
}

//==============================================================================
void ReInjectAudioProcessor::controlTick (int n, double qn) noexcept
{
    const double dt = (double) n / sr;
    const float  nf = (float) n;

    const bool seqOn = pSeqOn->load() > 0.5f;
    const bool lfoOn = pLfoOn->load() > 0.5f;
    const bool rndOn = pRndOn->load() > 0.5f;

    // ------------------------------------------------ Sequencer
    const int len = juce::jlimit (1, ids::kNumSteps, (int) std::lround (pSeqLen->load()));
    const double stepQN = ids::seqDivQN[juce::jlimit (0, 3, (int) pSeqDiv->load())];
    const double qnSeq  = qn - (double) pSeqOffset->load();
    const long long si  = (long long) std::floor (qnSeq / stepQN);
    const int step      = (int) (((si % len) + len) % len);
    currentStep.store (step);

    const float stepTarget = pStep[step]->load();
    const float glide      = pSeqGlide->load();
    const float tau        = 0.002f + glide * glide * 0.25f;
    const float seqCoef    = 1.0f - std::exp (-(float) dt / tau);
    seqSm = firstTick ? stepTarget : (seqSm + seqCoef * (stepTarget - seqSm));

    const float seqBi  = seqOn ? (2.0f * seqSm - 1.0f) : 0.0f;
    const float seqLow = seqOn ? (1.0f - seqSm) : 0.0f;

    // ------------------------------------------------ LFO
    double lfoPhase;
    if (pLfoSync->load() > 0.5f)
        lfoPhase = (qn - (double) pLfoOffset->load()) / ids::lfoDivQN[juce::jlimit (0, 7, (int) pLfoDiv->load())];
    else
    {
        lfoFree = std::fmod (lfoFree + (double) pLfoRate->load() * dt, 65536.0);
        lfoPhase = lfoFree;
    }
    const int shape = (int) pLfoShape->load();
    std::array<float, kNumLines> lfo {};
    for (int i = 0; i < kNumLines; ++i)
        lfo[(size_t) i] = lfoOn ? rj::lfoShapeValue (shape, lfoPhase + 0.25 * (double) i, i) : 0.0f;

    // ------------------------------------------------ Smooth Random Walk (2D)
    const float rndRate = pRndRate->load();
    const float rValX   = rndX.tick (rndRate, dt);
    const float rValY   = rndY.tick (rndRate * 0.87f, dt);
    const float rndEff  = rndOn ? rValX : 0.0f;
    const float rndEffY = rndOn ? rValY : 0.0f;

    // ------------------------------------------------ 2D Bilinear Scene Morph
    const float mx = juce::jlimit (0.0f, 1.0f, pMorphX->load() + 0.5f * (pLfoMorph->load() * lfo[0] + pRndMorph->load() * rndEff));
    const float my = juce::jlimit (0.0f, 1.0f, pMorphY->load() + 0.5f * (pLfoMorph->load() * lfo[1] + pRndMorph->load() * rndEffY));
    morphPosX.store (mx);
    morphPosY.store (my);

    const float wA = (1.0f - mx) * (1.0f - my);
    const float wB = mx * (1.0f - my);
    const float wC = (1.0f - mx) * my;
    const float wD = mx * my;

    float v[ids::kNumSceneParams];
    for (int k = 0; k < ids::kNumSceneParams; ++k)
    {
        const float va = pScene[0][k]->load();
        const float vb = pScene[1][k]->load();
        const float vc = pScene[2][k]->load();
        const float vd = pScene[3][k]->load();
        if (k == 4)
        {
            const float l = wA * std::log2 (va) + wB * std::log2 (vb) + wC * std::log2 (vc) + wD * std::log2 (vd);
            v[k] = std::exp2 (l);
        }
        else
        {
            v[k] = wA * va + wB * vb + wC * vc + wD * vd;
        }
    }

    const float sm = firstTick ? 1.0f : 0.25f;
    sFb     += sm * (v[0]  - sFb);
    sDens   += sm * (v[1]  - sDens);
    sSpread += sm * (v[2]  - sSpread);
    sDamp   += sm * (v[3]  - sDamp);
    sCut    += sm * (v[4]  - sCut);
    sRes    += sm * (v[5]  - sRes);
    sDrive  += sm * (v[6]  - sDrive);
    sComb   += sm * (v[7]  - sComb);
    sPitch  += sm * (v[8]  - sPitch);
    sShift  += sm * (v[9]  - sShift);
    sSmear  += sm * (v[10] - sSmear);
    sHold   += sm * (v[11] - sHold);
    duckSm  += sm * (pDuck->load() - duckSm);

    const bool runaway = pRunaway->load() > 0.5f;
    isFrozen = pFreeze->load() > 0.5f;

    // ------------------------------------------------ Gentle clock Drift
    static constexpr double driftRate[kNumLines] = { 0.11, 0.17, 0.23, 0.29 };
    const float drift = pDrift->load();
    std::array<float, kNumLines> driftVal {};
    for (int i = 0; i < kNumLines; ++i)
    {
        driftPh[(size_t) i] = std::fmod (driftPh[(size_t) i] + driftRate[i] * dt, 1.0);
        driftVal[(size_t) i] = std::sin (juce::MathConstants<float>::twoPi * (float) driftPh[(size_t) i]);
    }

    // ------------------------------------------------ Shimmer Pitch
    static constexpr float pitchMult[kNumLines] = { 1.0f, 1.0f, 0.0f, 2.0f };
    const float globalPitchMix = pPitchMix->load();
    for (int i = 0; i < kNumLines; ++i)
    {
        const float st = juce::jlimit (-24.0f, 24.0f, sPitch * pitchMult[i]);
        pitchRatio[(size_t) i] = std::exp2 (st / 12.0f);
        const bool active = std::fabs (st) > 0.02f;
        pitchMixArr[(size_t) i] = active ? globalPitchMix : 0.0f;
    }

    // ------------------------------------------------ Spectral Resolution
    fineMode = pFine->load() > 0.5f;
    if (fineMode != lastFine)
    {
        lastFine = fineMode;
        for (int i = 0; i < kNumLines; ++i)
        {
            specN[(size_t) i].reset();
            specF[(size_t) i].reset();
        }
    }
    const int fftN   = fineMode ? 2048 : 1024;
    const int fftHop = fftN / 4;

    // ------------------------------------------------ Polyrhythmic Delay Times
    const bool sync = pSync->load() > 0.5f;
    const double T  = sync ? ids::divQN[juce::jlimit (0, 9, (int) pDiv->load())] * 60.0 / bpm
                           : (double) pTime->load() / 1000.0;

    const float* ratios   = ids::patternRatios[juce::jlimit (0, 4, (int) pPattern->load())];
    const float timeMod   = 0.015f * (float) sr;
    const float driftMod  = 0.0025f * (float) sr;
    const float timeModV  = pLfoTime->load() * lfo[0] + pRndTime->load() * rndEff;
    modTimeNorm.store (juce::jlimit (-1.0f, 1.0f, timeModV));

    std::array<float, kNumLines> actualLoopSec {};
    for (int i = 0; i < kNumLines; ++i)
    {
        const float ratio = 1.0f + sSpread * (ratios[i] - 1.0f);
        lineRatios[(size_t) i].store (ratio);

        const float desiredSamples = (float) (T * (double) ratio * sr);
        const float fixedLatency   = (float) fftN + (float) (ap1[(size_t) i].d + ap2[(size_t) i].d);
        const float target         = desiredSamples - fixedLatency;

        dtTarget[(size_t) i]      = juce::jlimit (16.0f, maxDelaySamples - 2000.0f, target);
        actualLoopSec[(size_t) i] = (dtTarget[(size_t) i] + fixedLatency) / (float) sr;

        const float mt = (pLfoTime->load() * lfo[(size_t) i] + pRndTime->load() * rndEff) * timeMod
                         + drift * driftVal[(size_t) i] * driftMod;
        if (firstTick)
        {
            dtSmooth[(size_t) i] = dtTarget[(size_t) i];
            modCur[(size_t) i]   = mt;
            modStep[(size_t) i]  = 0.0f;
        }
        else
        {
            modStep[(size_t) i] = (mt - modCur[(size_t) i]) / nf;
        }
    }

    // ------------------------------------------------ SVF + Tuned Resonator + Damping
    filterType = juce::jlimit (0, 2, (int) pFType->load());
    const float modOct = 2.5f * (pLfoCut->load() * lfo[0] + pRndCut->load() * rndEff + pSeqCut->load() * seqBi);
    modCutOct.store (juce::jlimit (-1.0f, 1.0f, modOct / 2.5f));

    static constexpr float cutOff[kNumLines] = { 0.0f, 0.35f, -0.35f, 0.7f };

    float rootMidiF = pResRoot->load();
    if (pQuant->load() > 0.5f)
        rootMidiF = std::round (rootMidiF);
    rootMidi.store ((int) std::lround (rootMidiF));
    const float rootHz = 440.0f * std::exp2 ((rootMidiF - 69.0f) / 12.0f);
    const float* chord = ids::chordSemis[juce::jlimit (0, 6, (int) pChord->load())];

    const float resDec = pResDec->load();
    combC    = 0.45f + 0.51f * std::sqrt (resDec);
    combMix  = juce::jlimit (0.0f, 1.0f, sComb);
    combGain = juce::jmin (1.85f, std::sqrt ((1.0f + combC) / (1.0f - combC)));

    for (int i = 0; i < kNumLines; ++i)
    {
        const float fc = juce::jlimit (30.0f, 0.43f * (float) sr,
                                       sCut * std::exp2 (modOct + sSpread * cutOff[i] + drift * 0.25f * driftVal[(size_t) i]));
        svf[(size_t) i].setTarget (fc, sRes);
        damping[(size_t) i].setDamping (isFrozen ? 0.0f : sDamp);

        const float fcComb = juce::jlimit (25.0f, 0.25f * (float) sr,
                                           rootHz * std::exp2 ((chord[i] + drift * 0.12f * driftVal[(size_t) i]) / 12.0f));
        combDelay[(size_t) i] = juce::jlimit (4.0f, (float) (sr / 20.0), (float) sr / fcComb);
        if (firstTick)
            combDelaySm[(size_t) i] = combDelay[(size_t) i];
    }

    // ------------------------------------------------ Hilbert Frequency Shift
    const float shiftHz = juce::jlimit (-400.0f, 400.0f,
        sShift + 120.0f * (pLfoShift->load() * lfo[0] + pRndShift->load() * rndEff + pSeqShift->load() * seqBi));
    modShiftNorm.store (juce::jlimit (-1.0f, 1.0f, (shiftHz - sShift) / 120.0f));

    static constexpr float shiftSpread[kNumLines] = { 0.0f, 0.15f, -0.15f, 0.30f };
    for (int i = 0; i < kNumLines; ++i)
        shiftHzArr[(size_t) i] = shiftHz * (1.0f + sSpread * shiftSpread[i]);

    // ------------------------------------------------ Spectral Stage
    const float binsPerHz = (float) fftN / (float) sr;
    float persist = 0.0f;
    if (isFrozen)
    {
        persist = 0.9997f;
    }
    else if (sHold >= 0.001f)
    {
        const float tauHold = 0.04f * std::pow (250.0f, sHold);
        persist = juce::jmin (0.9997f, std::exp (-(float) fftHop / ((float) sr * tauHold)));
    }
    const float holdMixV = isFrozen ? 1.0f : (sHold < 0.001f ? 0.0f : juce::jmin (1.0f, 0.15f + 0.85f * sHold));

    const float loHz   = pHoldLo->load();
    const float hiHz   = juce::jmax (loHz + 20.0f, pHoldHi->load());
    const int   holdLo = (int) (loHz * binsPerHz);
    const int   holdHi = (int) (hiHz * binsPerHz);

    rj::SpectralParams sp;
    sp.smear   = sSmear;
    sp.gate    = pGate->load();
    sp.tilt    = pTilt->load();
    sp.persist = persist;
    sp.holdMix = holdMixV;
    sp.holdLo  = holdLo;
    sp.holdHi  = holdHi;

    for (int i = 0; i < kNumLines; ++i)
    {
        specN[(size_t) i].setParams (sp);
        specF[(size_t) i].setParams (sp);
    }

    // ------------------------------------------------ Matrix, Stereo & Feedback
    {
        const float theta = sDens * 0.78539816f;
        rotC = std::cos (theta);
        rotS = std::sin (theta);
        apG  = 0.62f * std::pow (sDens, 1.5f);
    }

    driveGain = 1.0f + 0.55f * sDrive;
    duckAmt   = isFrozen ? 0.0f : duckSm;

    static constexpr float panPos[kNumLines] = { -0.90f, 0.90f, 0.40f, -0.40f };
    const float wdt = pWidth->load();
    for (int i = 0; i < kNumLines; ++i)
    {
        const float a = (juce::jlimit (-1.0f, 1.0f, panPos[i] * wdt) + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        panL[(size_t) i] = std::cos (a);
        panR[(size_t) i] = std::sin (a);
    }

    std::array<float, kNumLines> fbTarget {};
    float gSum = 0.0f;
    for (int i = 0; i < kNumLines; ++i)
    {
        const float rt60 = 0.15f * std::pow (300.0f, sFb);
        float g = std::pow (10.0f, -3.0f * actualLoopSec[(size_t) i] / rt60);
        g *= juce::jlimit (0.0f, 1.0f, sFb / 0.03f);
        g  = juce::jmin (g, 0.985f);
        gSum += g;
        if (runaway)
            g *= 1.0f + 0.20f * sFb * sFb * sFb;
        fbTarget[(size_t) i] = isFrozen ? (runaway ? 1.0f : 0.9996f) : g;
    }

    const float gAvg = juce::jmin (0.985f, gSum / (float) kNumLines);
    wetNorm = 1.35f * std::sqrt (juce::jmax (0.10f, 1.0f - gAvg * gAvg));

    const float injTarget = isFrozen ? 0.0f : pInject->load() * (1.0f - pSeqGate->load() * seqLow);
    const float outTarget = 1.0f - pSeqOut->load() * seqLow;

    if (firstTick)
    {
        for (int i = 0; i < kNumLines; ++i)
        {
            fbGi[(size_t) i]    = fbTarget[(size_t) i];
            fbStepi[(size_t) i] = 0.0f;
            panLCur[(size_t) i] = panL[(size_t) i];
            panRCur[(size_t) i] = panR[(size_t) i];
        }
        injG = injTarget;
        outG = outTarget;
        injStep = outStep = 0.0f;
    }
    else
    {
        for (int i = 0; i < kNumLines; ++i)
            fbStepi[(size_t) i] = (fbTarget[(size_t) i] - fbGi[(size_t) i]) / nf;
        injStep = (injTarget - injG) / nf;
        outStep = (outTarget - outG) / nf;
    }

    const auto& specRef0 = fineMode ? specF[0].vizMag : specN[0].vizMag;
    const auto& specRef1 = fineMode ? specF[1].vizMag : specN[1].vizMag;
    for (int b = 0; b < 32; ++b)
        specBins[(size_t) b].store (0.5f * (specRef0[(size_t) b] + specRef1[(size_t) b]));

    for (int i = 0; i < kNumLines; ++i)
    {
        lineLevels[(size_t) i].store (juce::jlimit (0.0f, 1.0f, linePeak[(size_t) i]));
        linePeak[(size_t) i] *= 0.85f;
    }

    firstTick = false;
}

//==============================================================================
void ReInjectAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || numSamples == 0)
        return;

    const int totalIn = getTotalNumInputChannels();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    // ---- Transport
    bool playing = false, havePpq = false;
    double ppq = 0.0;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())
                bpm = *b;
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition())
            {
                ppq = *q;
                havePpq = true;
            }
        }
    }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    const double qnPerSample = bpm / 60.0 / sr;
    const double qnBase      = (playing && havePpq) ? ppq : internalQN;
    internalQN = qnBase + (double) numSamples * qnPerSample;

    // ---- Panic with smooth fade
    const float panic = pPanic->load();
    if (panic != lastPanic)
    {
        lastPanic = panic;
        panicFadeSamples = panicTotalSamples;
    }

    const float mixTarget = pMix->load();
    const float outDb     = pOut->load();
    const float outTarget = outDb <= -59.5f ? 0.0f : juce::Decibels::decibelsToGain (outDb);

    bool bad = false;
    int done = 0;

    while (done < numSamples)
    {
        const int n = juce::jmin (kCtrlBlock, numSamples - done);
        controlTick (n, qnBase + (double) done * qnPerSample);
        const float combOutMult = 1.0f + combMix * (combGain - 1.0f);

        for (int s = 0; s < n; ++s)
        {
            const int idx    = done + s;
            const float inL  = totalIn > 0 ? L[idx] : 0.0f;
            const float inR  = totalIn > 1 ? R[idx] : inL;

            for (int i = 0; i < kNumLines; ++i)
            {
                fbGi[(size_t) i]    += fbStepi[(size_t) i];
                panLCur[(size_t) i] += panCoef * (panL[(size_t) i] - panLCur[(size_t) i]);
                panRCur[(size_t) i] += panCoef * (panR[(size_t) i] - panRCur[(size_t) i]);
            }
            injG += injStep;
            outG += outStep;
            mixSm     += panCoef * (mixTarget - mixSm);
            outGainSm += panCoef * (outTarget - outGainSm);

            const float dryG = std::cos (mixSm * juce::MathConstants<float>::halfPi);
            const float wetG = std::sin (mixSm * juce::MathConstants<float>::halfPi);

            float panicMult = 1.0f;
            if (panicFadeSamples > 0)
            {
                panicMult = (float) panicFadeSamples / (float) panicTotalSamples;
                --panicFadeSamples;
                if (panicFadeSamples == 0)
                    clearAll();
            }

            const float inLevel = juce::jmax (std::fabs (inL), std::fabs (inR));
            envFollow += (inLevel > envFollow ? envAtk : envRel) * (inLevel - envFollow);
            const float envNorm  = juce::jlimit (0.0f, 1.0f, envFollow * 1.8f);
            const float duckGain = duckAmt >= 0.0f
                                       ? (1.0f - duckAmt * envNorm)
                                       : (1.0f + duckAmt * (1.0f - envNorm) * 0.85f);

            float v[kNumLines], m[kNumLines];
            for (int i = 0; i < kNumLines; ++i)
            {
                dtSmooth[(size_t) i] += (dtTarget[(size_t) i] - dtSmooth[(size_t) i]) * dtCoef;
                modCur[(size_t) i]   += modStep[(size_t) i];
                const float d = juce::jlimit (2.0f, maxDelaySamples, dtSmooth[(size_t) i] + modCur[(size_t) i]);
                v[i] = delays[(size_t) i].read (d);
            }

            {
                const float a0 = rotC * v[0] - rotS * v[1];
                const float a1 = rotS * v[0] + rotC * v[1];
                const float a2 = rotC * v[2] - rotS * v[3];
                const float a3 = rotS * v[2] + rotC * v[3];
                m[0] = rotC * a0 - rotS * a2;  m[2] = rotS * a0 + rotC * a2;
                m[1] = rotC * a1 - rotS * a3;  m[3] = rotS * a1 + rotC * a3;
            }

            for (int i = 0; i < kNumLines; ++i)
                m[i] = ap2[(size_t) i].process (ap1[(size_t) i].process (m[i], apG), apG);

            float wetL = 0.0f, wetR = 0.0f;

            for (int i = 0; i < kNumLines; ++i)
            {
                const float ps = pitchers[(size_t) i].process (m[i], pitchRatio[(size_t) i], pitchMixArr[(size_t) i]);
                const float hs = hilberts[(size_t) i].process (ps, shiftHzArr[(size_t) i]);
                const float dmp  = isFrozen ? hs : damping[(size_t) i].process (hs);
                const float fsvf = svf[(size_t) i].process (dmp, filterType);

                combDelaySm[(size_t) i] += 0.004f * (combDelay[(size_t) i] - combDelaySm[(size_t) i]);
                const float fcomb  = combs[(size_t) i].process (fsvf, combDelaySm[(size_t) i], combC);
                const float resOut = fsvf + combMix * (fcomb - fsvf);

                const float sp  = fineMode ? specF[(size_t) i].process (resOut) : specN[(size_t) i].process (resOut);
                const float sat = isFrozen ? rj::safetyLimit (sp, 1.4f)
                                           : rj::softClip (sp, sDrive);

                linePeak[(size_t) i] = juce::jmax (linePeak[(size_t) i], std::fabs (sat));

                const float tap = sat * combOutMult * driveGain * wetNorm;
                wetL += tap * panLCur[(size_t) i];
                wetR += tap * panRCur[(size_t) i];

                const float fbSig = dcBlock[(size_t) i].process (sat * fbGi[(size_t) i]);
                const float inCh  = (i & 1) ? inR : inL;
                const float inMix = inCh * injG * (duckAmt >= 0.0f ? (1.0f - 0.5f * duckAmt * envNorm) : 1.0f);

                delays[(size_t) i].push (rj::safetyLimit (inMix + fbSig, 1.5f));
            }

            wetL = rj::safetyLimit (0.55f * wetL * outG * duckGain * panicMult, 2.0f);
            wetR = rj::safetyLimit (0.55f * wetR * outG * duckGain * panicMult, 2.0f);

            const float oL = inL * dryG + wetL * wetG * outGainSm;
            const float oR = inR * dryG + wetR * wetG * outGainSm;

            if (! (std::isfinite (oL) && std::isfinite (oR)))
                bad = true;

            L[idx] = oL;
            R[idx] = oR;
        }

        done += n;
    }

    if (bad)
    {
        clearAll();
        buffer.clear();
        firstTick = true;
    }
}

//==============================================================================
juce::AudioProcessorEditor* ReInjectAudioProcessor::createEditor()
{
    return new ReInjectEditor (*this);
}

void ReInjectAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ReInjectAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ReInjectAudioProcessor();
}
