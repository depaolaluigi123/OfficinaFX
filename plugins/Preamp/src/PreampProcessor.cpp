#include "PreampProcessor.h"

#include "PreampEditor.h"
#include "PreampIds.h"
#include "PreampPresets.h"
#include "PreampStrings.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::preamp
{
using namespace core;

namespace
{
    constexpr double kLimit = 16.0;         // safety bound (+24 dBFS)
    constexpr double kColourRampSeconds = 0.030;
    constexpr double kFadeSeconds = 0.010;  // style / quality change: 10 ms down, hold, 10 ms up
    constexpr double kHpFadeSeconds = 0.010;
    constexpr double kHpGlideSeconds = 0.020;
    constexpr double kDcHz = 4.0;
    constexpr double kButterQ = 0.7071067811865476;
    constexpr double kMatchMaxGain = 7.943282347242815; // +18 dB
    constexpr double kMatchMinGain = 0.12589254117941673; // -18 dB
    constexpr double kMatchStartSeconds = 0.05, kMatchEndSeconds = 1.5;
    constexpr double kMatchFreezePower = 1.0e-6; // reference below -60 dBFS: the match gain stays where it is

    /** Applies d = c (s (e) - e) in place to `numBase * factor` samples; cc holds one amount per base sample. */
    template <class Shape>
    void shapePass (float* data, const double* cc, int numBase, int factor, Shape shape) noexcept
    {
        int j = 0;
        for (int i = 0; i < numBase; ++i)
        {
            const double amount = cc[i];
            for (int r = 0; r < factor; ++r, ++j)
            {
                const double e = (double) data[j];
                data[j] = (float) (amount * (shape (e) - e));
            }
        }
    }
} // namespace

juce::AudioProcessor::BusesProperties PreampProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout PreampProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::input, "Input", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::output, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeFloat (ids::color, "Color", linearRange (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (makeChoice (ids::style, "Style", { "British", "Tape", "American", "Clipper", "German" }, kMidForward));
    l.add (makeFloat (ids::highPass, "High-pass", logRange (15.0f, 500.0f), 15.0f, {}, 0,
                      [] (float v, int) { return v < kHighPassOffBelow ? juce::String ("Off") : formatFrequency (v); },
                      [] (const juce::String& t) { return t.containsIgnoreCase ("off") ? 15.0f : parseFrequency (t); }));
    l.add (makeBool (ids::matchLevel, "Match level", false));
    l.add (makeFloat (ids::drift, "Drift", linearRange (0.0f, 100.0f, 1.0f), 25.0f, "%", 0));
    l.add (makeChoice (ids::quality, "Quality", { "1x", "2x", "4x" }, kQuality2x));
    return l;
}

PreampProcessor::PreampProcessor()
    : OfxProcessor (makeBuses(), "Preamp", createLayout()),
      presets (apvts, "Preamp", makeFactoryPresets())
{
    registerStrings();
    pInput = apvts.getRawParameterValue (ids::input);
    pOutput = apvts.getRawParameterValue (ids::output);
    pColor = apvts.getRawParameterValue (ids::color);
    pStyle = apvts.getRawParameterValue (ids::style);
    pHighPass = apvts.getRawParameterValue (ids::highPass);
    pMatch = apvts.getRawParameterValue (ids::matchLevel);
    pDrift = apvts.getRawParameterValue (ids::drift);
    pQuality = apvts.getRawParameterValue (ids::quality);
    for (auto& t : latencyTable)
        t.store (0);

    // one seed per instance, saved with the state, never changed by presets
    driftSeed.store ((std::uint32_t) juce::Random::getSystemRandom().nextInt());
    apvts.state.setProperty (kDriftSeedProperty, (juce::int64) driftSeed.load(), nullptr);

    apvts.addParameterListener (ids::quality, this);
    startTimerHz (20);
}

PreampProcessor::~PreampProcessor()
{
    stopTimer();
    apvts.removeParameterListener (ids::quality, this);
}

juce::AudioProcessorEditor* PreampProcessor::createEditor()
{
    return new PreampEditor (*this);
}

int PreampProcessor::getLatencyFor (int quality) const noexcept
{
    return latencyTable[std::clamp (quality, 0, (int) kNumQualities - 1)].load();
}

void PreampProcessor::parameterChanged (const juce::String&, float value)
{
    // The reported latency follows the quality. Host automation may call this on the audio thread, where
    // setLatencySamples must not run: publish the value and let the timer apply it.
    const int lat = getLatencyFor ((int) std::lround ((double) value));
    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        pendingLatency.store (-1);
        setLatencySamples (lat);
    }
    else
        pendingLatency.store (lat);
}

void PreampProcessor::timerCallback()
{
    const int lat = pendingLatency.exchange (-1);
    if (lat >= 0)
        setLatencySamples (lat);
}

void PreampProcessor::setDriftSeed (std::uint32_t seed)
{
    driftSeed.store (seed);
    apvts.state.setProperty (kDriftSeedProperty, (juce::int64) seed, nullptr);
}

void PreampProcessor::syncSeedFromState()
{
    if (apvts.state.hasProperty (kDriftSeedProperty))
        driftSeed.store ((std::uint32_t) ((juce::int64) apvts.state.getProperty (kDriftSeedProperty) & 0xffffffffLL));
    else // an older or foreign state without a seed: keep our own and store it again
        apvts.state.setProperty (kDriftSeedProperty, (juce::int64) driftSeed.load(), nullptr);
}

void PreampProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    OfxProcessor::setStateInformation (data, sizeInBytes);
    syncSeedFromState();
}

// ------------------------------------------------------------------------------------------ prepare
void PreampProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    maxBlock = juce::jmax (1, maxBlockSize);

    for (int q = 0; q < kNumQualities; ++q)
    {
        os[q].prepare (maxBlock, q);
        latencyTable[q].store (juce::jlimit (0, 1000, os[q].getLatencySamples()));
    }

    ringSize = juce::nextPowerOfTwo (maxBlock + 2048);
    ringMask = ringSize - 1;
    ringPos = 0;
    for (int k = 0; k < 2; ++k)
    {
        ring[k].assign ((size_t) ringSize, 0.0);
        xin[k].assign ((size_t) maxBlock, 0.0);
        yv[k].assign ((size_t) maxBlock, 0.0);
        ccArr[k].assign ((size_t) maxBlock, 0.0);
    }
    cArr.assign ((size_t) maxBlock, 0.0);
    fArr.assign ((size_t) maxBlock, 1.0);
    eBuf.setSize (2, maxBlock);
    eBuf.clear();

    dcCoef = std::exp (-dsp::kTwoPi * kDcHz / fs);
    cStep = 1.0 / (kColourRampSeconds * fs);
    fadeStep = 1.0 / (kFadeSeconds * fs);
    hpStep = 1.0 / (kHpFadeSeconds * fs);
    sIn.reset (fs, 0.02);
    sOut.reset (fs, 0.02);
    sMatch.reset (fs, 0.05);

    readParams();
    sIn.setCurrentAndTargetValue (dsp::dbToGain ((double) pInput->load()));
    sOut.setCurrentAndTargetValue (dsp::dbToGain ((double) pOutput->load()));
    sMatch.setCurrentAndTargetValue (1.0);

    curStyle = tgtStyle;
    curQuality = tgtQuality;
    latency = latencyTable[curQuality].load();
    cCur = cTgt;
    fade = 1.0;
    fadeMode = 0;
    holdLeft = 0;
    idleCountdown = cCur == 0.0 ? 0 : latency + 128;
    wasIdle = false;
    hpMix = hpOnTgt ? 1.0 : 0.0;
    hpFreqCur = hpFreqTgt;
    hpCoefFreq = -1.0;
    hpRunning = false;
    matchWasOn = false;
    refAvg = measAvg = matchAge = 0.0;
    matchTgt = 1.0;
    monoState = isMonoOn();
    nProc = monoState ? 1 : 2;
    seedUsed = driftSeed.load();
    driftVals[0] = deriveDrift (seedUsed, 0);
    driftVals[1] = deriveDrift (seedUsed, 1);
    snapDrift = true;
    coefDirty = true;
    resetAll();

    pendingLatency.store (-1);
    setLatencySamples (latency);
}

void PreampProcessor::resetAll() noexcept
{
    for (auto& c : chan)
        c.resetStates();
    for (auto& o : os)
        o.reset();
    hpRunning = false;
    hpCoefFreq = -1.0;
    fade = 1.0;
    fadeMode = 0;
    holdLeft = 0;
    wasIdle = false;
    coefDirty = true;
}

void PreampProcessor::readParams() noexcept
{
    cTgt = std::clamp ((double) pColor->load() * 0.01, 0.0, 1.0);
    driftAmt = std::clamp ((double) pDrift->load() * 0.01, 0.0, 1.0);
    tgtStyle = std::clamp ((int) std::lround ((double) pStyle->load()), 0, (int) kNumStyles - 1);
    tgtQuality = std::clamp ((int) std::lround ((double) pQuality->load()), 0, (int) kNumQualities - 1);
    const float hp = pHighPass->load();
    hpOnTgt = hp >= kHighPassOffBelow;
    hpFreqTgt = (double) hp;
    sIn.setTargetValue (dsp::dbToGain ((double) pInput->load()));
    sOut.setTargetValue (dsp::dbToGain ((double) pOutput->load()));
    matchOn = pMatch->load() > 0.5f;
}

bool PreampProcessor::isMoving() const noexcept
{
    return cCur != cTgt || fadeMode != 0 || tgtStyle != curStyle || tgtQuality != curQuality
           || hpMix != (hpOnTgt ? 1.0 : 0.0) || (hpOnTgt && hpFreqCur != hpFreqTgt);
}

void PreampProcessor::switchTo (int style, int quality) noexcept
{
    curStyle = style;
    if (quality != curQuality)
    {
        curQuality = quality;
        os[curQuality].reset();
        latency = latencyTable[curQuality].load();
    }
    for (auto& c : chan)
        c.resetColour();
    coefDirty = true;
}

void PreampProcessor::refreshCoefs (double c0, double fac) noexcept
{
    const StyleDef& def = styleDef (curStyle);
    for (int k = 0; k < 2; ++k)
    {
        Channel& cs = chan[k];
        const DriftValues& dv = driftVals[k];
        if (def.hasPre)
        {
            const double f = def.preFreq * (1.0 + kDriftPreFreq * dv.pre * fac);
            const auto c = dsp::makeBiquadCoeffs (def.preType, fs, f, def.preQ, def.preGainDb);
            cs.pre.setCoeffs (c);
            cs.post.setCoeffs (invertCoeffs (c));
        }
        for (int s = 0; s < 3; ++s)
        {
            double gainDb;
            dsp::BiquadType type = dsp::BiquadType::HighShelf;
            double f = 10000.0, q = kShelfQ;
            if (s < 2)
            {
                const VoiceDef& vd = def.voice[s];
                gainDb = vd.gainDb * c0;
                type = vd.type;
                f = vd.freq;
                q = vd.q;
            }
            else
                gainDb = kDriftShelfDb * dv.shelf * fac;
            cs.voiceOn[s] = gainDb != 0.0;
            if (cs.voiceOn[s])
                cs.voice[s].setCoeffs (dsp::makeBiquadCoeffs (type, fs, f, q, gainDb));
        }
        cs.gdTgt = std::pow (10.0, kDriftGainDb * dv.gain * fac * 0.05);
        if (snapDrift)
            cs.gd = cs.gdTgt;
    }
    snapDrift = false;
}

void PreampProcessor::runShape (float* data, const double* cc, int numBase, int factor) const noexcept
{
    switch (curStyle)
    {
        case kLowWarm: shapePass (data, cc, numBase, factor, [] (double x) { return shapeLowWarm (x); }); break;
        case kTape: shapePass (data, cc, numBase, factor, [] (double x) { return shapeTape (x); }); break;
        case kClipper: shapePass (data, cc, numBase, factor, [] (double x) { return shapeClipper (x); }); break;
        case kBrightFirm: shapePass (data, cc, numBase, factor, [] (double x) { return shapeBrightFirm (x); }); break;
        default: shapePass (data, cc, numBase, factor, [] (double x) { return shapeMidForward (x); }); break;
    }
}

// ------------------------------------------------------------------------------------------ process
void PreampProcessor::onHostReset() noexcept
{
    // Back to the state right after prepareDsp for the current parameters (style / quality / drift seed are kept).
    for (int k = 0; k < 2; ++k)
        std::fill (ring[k].begin(), ring[k].end(), 0.0);
    ringPos = 0;
    eBuf.clear();
    resetAll();

    readParams();
    sIn.setCurrentAndTargetValue (sIn.getTargetValue());
    sOut.setCurrentAndTargetValue (sOut.getTargetValue());
    sMatch.setCurrentAndTargetValue (1.0);

    cCur = cTgt;
    idleCountdown = cCur == 0.0 ? 0 : latency + 128;
    hpMix = hpOnTgt ? 1.0 : 0.0;
    hpFreqCur = hpFreqTgt;
    matchWasOn = false;
    refAvg = measAvg = matchAge = 0.0;
    matchTgt = 1.0;
    snapDrift = true; // the drift gain starts at its target, as after prepareDsp
}

void PreampProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2 || maxBlock <= 0)
        return;
    const int n = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    readParams();
    const bool mono = isMonoOn();
    if (mono != monoState)
    {
        if (! mono) // the right channel has been idle: start it clean
        {
            chan[1].resetStates();
            os[curQuality].reset();
        }
        monoState = mono;
        coefDirty = true;
    }
    nProc = mono ? 1 : 2;

    const std::uint32_t seed = driftSeed.load();
    if (seed != seedUsed) // a different instance seed (state loaded): the values change at once, no glide
    {
        seedUsed = seed;
        driftVals[0] = deriveDrift (seed, 0);
        driftVals[1] = deriveDrift (seed, 1);
        snapDrift = true;
        coefDirty = true;
    }

    peakIn[0] = peakIn[1] = peakOut[0] = peakOut[1] = 0.0;

    int pos = 0;
    while (pos < n)
    {
        const int len = juce::jmin (n - pos, isMoving() ? kSubBlock : maxBlock);
        processChunk (left + pos, right + pos, len);
        pos += len;
    }

    meters.holdMax (kMeterInL, (float) dsp::gainToDb (peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peakOut[1]));
}

void PreampProcessor::processChunk (float* left, float* right, int len) noexcept
{
    // ---------------------------------------------------------------- control: idle state, style / quality switch
    bool idle = false;
    if (cCur == 0.0 && cTgt == 0.0)
    {
        idle = idleCountdown <= 0; // after colour 0 has been reached the oversampler tail drains first
        if (! idle)
            idleCountdown -= len;
    }
    else
        idleCountdown = latency + 128;

    const int fadeSamples = (int) std::lround (kFadeSeconds * fs);
    if (idle)
    {
        if (! wasIdle)
        {
            for (auto& c : chan)
                c.resetColour();
            os[curQuality].reset();
            wasIdle = true;
        }
        if (tgtStyle != curStyle || tgtQuality != curQuality)
            switchTo (tgtStyle, tgtQuality);
        fade = 1.0;
        fadeMode = 0;
        holdLeft = 0;
    }
    else
    {
        wasIdle = false;
        const bool change = tgtStyle != curStyle || tgtQuality != curQuality;
        if (fadeMode == 0 && change)
        {
            fadeMode = 1;
            holdLeft = latency + 64 + fadeSamples;
        }
        else if (fadeMode == 1 && ! change)
            fadeMode = 2;
        else if (fadeMode == 2 && change)
        {
            fadeMode = 1;
            holdLeft = latency + 64 + fadeSamples;
        }
        if (fadeMode == 1 && fade <= 0.0 && holdLeft <= 0)
        {
            switchTo (tgtStyle, tgtQuality);
            fadeMode = 2;
        }
    }

    // ---------------------------------------------------------------- control: colour ramp and fade, per sample
    const double c0 = cCur;
    double* cArrP = cArr.data();
    double* fArrP = fArr.data();
    for (int i = 0; i < len; ++i)
    {
        if (cCur < cTgt)
            cCur = std::min (cTgt, cCur + cStep);
        else if (cCur > cTgt)
            cCur = std::max (cTgt, cCur - cStep);
        cArrP[i] = cCur;

        if (fadeMode == 1)
            fade = std::max (0.0, fade - fadeStep);
        else if (fadeMode == 2)
        {
            fade += fadeStep;
            if (fade >= 1.0)
            {
                fade = 1.0;
                fadeMode = 0;
            }
        }
        fArrP[i] = fade;
    }
    if (fadeMode == 1)
        holdLeft -= len;

    // ---------------------------------------------------------------- control: coefficients (only when something changed)
    const double fac = std::min (1.0, c0 * 10.0) * driftAmt; // drift amount, zero at colour 0
    if (coefDirty || c0 != coefC || driftAmt != coefDrift)
    {
        refreshCoefs (c0, fac);
        coefC = c0;
        coefDrift = driftAmt;
        coefDirty = false;
    }

    // high-pass: glide of the corner frequency, 10 ms cross-fade when switched on or off
    if (hpOnTgt)
    {
        if (hpMix <= 0.0 && ! hpRunning)
            hpFreqCur = hpFreqTgt; // switching on: no glide from an old value
        else if (hpFreqCur != hpFreqTgt)
        {
            hpFreqCur += (hpFreqTgt - hpFreqCur) * (1.0 - std::exp (-(double) len / (kHpGlideSeconds * fs)));
            if (std::abs (hpFreqCur / hpFreqTgt - 1.0) < 1.0e-4)
                hpFreqCur = hpFreqTgt;
        }
    }
    else if (hpMix <= 0.0)
        hpFreqCur = hpFreqTgt;
    if ((hpOnTgt || hpMix > 0.0) && hpFreqCur != hpCoefFreq)
    {
        const auto c = dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, hpFreqCur, kButterQ);
        chan[0].hp.setCoeffs (c);
        chan[1].hp.setCoeffs (c);
        hpCoefFreq = hpFreqCur;
    }

    // match level: the reference and the measured power share one averaging constant
    double alpha = 0.0;
    if (matchOn)
    {
        if (! matchWasOn)
        {
            refAvg = measAvg = matchAge = 0.0;
            matchTgt = 1.0;
            matchWasOn = true;
        }
        if (refAvg > kMatchFreezePower && measAvg > 1.0e-12)
            matchTgt = std::clamp (std::sqrt (refAvg / measAvg), kMatchMinGain, kMatchMaxGain);
        sMatch.setTargetValue (matchTgt);
        alpha = 1.0 / std::clamp (matchAge + 1.0, kMatchStartSeconds * fs, kMatchEndSeconds * fs);
    }
    else
    {
        matchWasOn = false;
        sMatch.setTargetValue (1.0);
    }

    // ---------------------------------------------------------------- stage A: sanitise, mono, high-pass, input gain
    double* x0p = xin[0].data();
    double* x1p = xin[1].data();
    double* r0p = ring[0].data();
    double* r1p = ring[1].data();
    const double hpTgtMix = hpOnTgt ? 1.0 : 0.0;
    const bool mono = nProc == 1;
    for (int i = 0; i < len; ++i)
    {
        double v0 = std::isfinite (left[i]) ? (double) left[i] : 0.0;
        double v1 = std::isfinite (right[i]) ? (double) right[i] : 0.0;
        if (mono)
            v0 = v1 = 0.5 * (v0 + v1);

        if (hpMix < hpTgtMix)
            hpMix = std::min (hpTgtMix, hpMix + hpStep);
        else if (hpMix > hpTgtMix)
            hpMix = std::max (hpTgtMix, hpMix - hpStep);
        if (hpMix > 0.0 || hpOnTgt)
        {
            hpRunning = true;
            const double h0 = chan[0].hp.process (v0);
            if (mono)
            {
                v0 += hpMix * (h0 - v0);
                v1 = v0;
            }
            else
            {
                const double h1 = chan[1].hp.process (v1);
                v0 += hpMix * (h0 - v0);
                v1 += hpMix * (h1 - v1);
            }
        }

        if (matchOn)
            refAvg += alpha * (0.5 * (v0 * v0 + v1 * v1) - refAvg);

        const double g = sIn.getNextValue();
        const double a0 = v0 * g, a1 = v1 * g;
        x0p[i] = a0;
        x1p[i] = a1;
        const int ri = (ringPos + i) & ringMask;
        r0p[ri] = a0;
        r1p[ri] = a1;
        peakIn[0] = std::max (peakIn[0], std::abs (a0));
        peakIn[1] = std::max (peakIn[1], std::abs (a1));
    }
    if (! hpOnTgt && hpMix <= 0.0 && hpRunning)
    {
        chan[0].hp.reset();
        chan[1].hp.reset();
        hpRunning = false;
    }

    // ---------------------------------------------------------------- stages B-D: colour (skipped at colour 0)
    const int numColour = nProc;
    if (idle)
    {
        for (int k = 0; k < numColour; ++k)
        {
            const double* src = ring[k].data();
            double* dst = yv[k].data();
            for (int i = 0; i < len; ++i)
                dst[i] = src[(ringPos + i - latency + ringSize) & ringMask];
        }
    }
    else
    {
        const StyleDef& def = styleDef (curStyle);
        const int factor = 1 << curQuality;

        // B: weighting filter, per-channel colour amount
        for (int k = 0; k < numColour; ++k)
        {
            Channel& cs = chan[k];
            const double cmulScale = kDriftColourMul * driftAmt * driftVals[k].cmul;
            const double* x = xin[k].data();
            double* cc = ccArr[k].data();
            float* e = eBuf.getWritePointer (k);
            for (int i = 0; i < len; ++i)
            {
                const double cb = cArrP[i];
                cc[i] = cb * (1.0 + cmulScale * std::min (1.0, cb * 10.0));
                e[i] = (float) (def.hasPre ? cs.pre.process (x[i]) : x[i]);
            }
        }

        // C: shaper at the oversampled rate (only d = c (s (e) - e) is kept)
        if (factor == 1)
        {
            for (int k = 0; k < numColour; ++k)
                runShape (eBuf.getWritePointer (k), ccArr[k].data(), len, 1);
        }
        else
        {
            juce::dsp::AudioBlock<float> block (eBuf.getArrayOfWritePointers(), (size_t) numColour, (size_t) len);
            auto up = os[curQuality].upsample (block);
            for (int k = 0; k < numColour; ++k)
                runShape (up.getChannelPointer ((size_t) k), ccArr[k].data(), len, factor);
            os[curQuality].downsample (up, block);
        }

        // D: inverse weighting, DC blocker, delayed input + d, voicing difference
        for (int k = 0; k < numColour; ++k)
        {
            Channel& cs = chan[k];
            const float* d = eBuf.getReadPointer (k);
            const double* src = ring[k].data();
            double* dst = yv[k].data();
            const bool anyVoice = cs.voiceOn[0] || cs.voiceOn[1] || cs.voiceOn[2];
            for (int i = 0; i < len; ++i)
            {
                double dd = (double) d[i];
                if (def.hasPre)
                    dd = cs.post.process (dd);
                const double dc = dd - cs.dcX + dcCoef * cs.dcY;
                cs.dcX = dd;
                cs.dcY = dc;

                const double f = fArrP[i];
                const double y = src[(ringPos + i - latency + ringSize) & ringMask] + f * dc;
                double out = y;
                if (anyVoice)
                {
                    double v = y;
                    for (int s = 0; s < 3; ++s)
                        if (cs.voiceOn[s])
                            v = cs.voice[s].process (v);
                    out = y + f * (v - y);
                }
                dst[i] = out;
            }
        }
    }

    // ---------------------------------------------------------------- stage E: match gain, drift gain, output gain, limit
    double gdStep[2] = { 0.0, 0.0 };
    for (int k = 0; k < numColour; ++k)
        gdStep[k] = (chan[k].gdTgt - chan[k].gd) / (double) len;
    const double* y0p = yv[0].data();
    const double* y1p = yv[nProc - 1].data();
    bool bad = false;
    for (int i = 0; i < len; ++i)
    {
        const double go = sOut.getNextValue() * sMatch.getNextValue();
        const double s0 = y0p[i];
        const double s1 = y1p[i];
        if (matchOn)
            measAvg += alpha * (0.5 * (s0 * s0 + s1 * s1) - measAvg);

        double o0 = s0 * go * chan[0].gd;
        double o1 = o0;
        if (! mono)
            o1 = s1 * go * chan[1].gd;
        chan[0].gd += gdStep[0];
        chan[1].gd += gdStep[1];

        if (! std::isfinite (o0))
        {
            o0 = 0.0;
            bad = true;
        }
        if (! std::isfinite (o1))
        {
            o1 = 0.0;
            bad = true;
        }
        o0 = std::clamp (o0, -kLimit, kLimit);
        o1 = mono ? o0 : std::clamp (o1, -kLimit, kLimit);
        left[i] = (float) o0;
        right[i] = (float) o1;
        peakOut[0] = std::max (peakOut[0], std::abs (o0));
        peakOut[1] = std::max (peakOut[1], std::abs (o1));
    }
    for (int k = 0; k < numColour; ++k)
        chan[k].gd = chan[k].gdTgt;

    ringPos = (ringPos + len) & ringMask;
    if (matchOn)
        matchAge += (double) len;
    if (bad) // never let a non-finite value live in the filters
        resetAll();
}
} // namespace ofx::preamp
