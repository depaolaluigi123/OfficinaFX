#include "VocoderProcessor.h"

#include "VocoderEditor.h"
#include "VocoderPresets.h"
#include "VocoderStrings.h"

#include <ofx/dsp/Math.h>

namespace ofx::vocoder
{
using namespace core;

namespace
{
    constexpr double kLoHz = 100.0;
    double highEdge (double fs) { return std::min (12000.0, 0.42 * fs); }

    juce::String freqText (float v, int) { return formatFrequency (v); }

    juce::String noteName (float v, int)
    {
        const int n = (int) std::lround (v);
        if (n <= 0)
            return "Off";
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (names[n % 12]) + juce::String (n / 12 - 1);
    }
} // namespace

juce::AudioProcessor::BusesProperties VocoderProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout VocoderProcessor::createLayout()
{
    APVTS::ParameterLayout layout;
    layout.add (makeFloat (ids::bands, "Bands", linearRange (8.0f, 40.0f, 1.0f), 20.0f, "", 0));
    layout.add (makeFloat (ids::formantShift, "Formant shift", linearRange (-12.0f, 12.0f, 0.1f), 0.0f, "st", 1));
    layout.add (makeFloat (ids::smoothing, "Smoothing", linearRange (1.0f, 50.0f, 0.1f), 5.0f, "ms", 1));
    layout.add (makeFloat (ids::release, "Release", logRange (10.0f, 1000.0f), 100.0f, "ms", 0));
    layout.add (makeFloat (ids::spread, "Spread", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    layout.add (makeChoice (ids::synthWave, "Synth wave", { "Saw", "Square", "Pulse", "Supersaw" }, kSaw));
    layout.add (makeFloat (ids::tune, "Tune", linearRange (-12.0f, 12.0f, 0.01f), 0.0f, "st", 2));
    layout.add (makeFloat (ids::detune, "Detune", linearRange (0.0f, 50.0f, 0.1f), 15.0f, "ct", 1));
    layout.add (makeFloat (ids::pulseWidth, "Pulse width", linearRange (5.0f, 50.0f, 1.0f), 25.0f, "%", 0));
    layout.add (makeFloat (ids::synthLevel, "Synth level", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    layout.add (makeFloat (ids::scLevel, "Sidechain level", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    layout.add (makeFloat (ids::noiseMix, "Noise mix", linearRange (0.0f, 100.0f, 1.0f), 8.0f, "%", 0));
    layout.add (makeFloat (ids::noiseFilter, "Noise high-pass", logRange (500.0f, 16000.0f), 4000.0f, "Hz", 0, freqText, parseFrequency));
    layout.add (makeFloat (ids::carrierMix, "Carrier mix", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    layout.add (makeFloat (ids::modulatorMix, "Voice Mix", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    layout.add (makeFloat (ids::vocoderMix, "Vocoder mix", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    layout.add (makeBool (ids::muteMod, "Voice Off", false));
    layout.add (makeBool (ids::soloMod, "Voice Only", false));
    layout.add (makeBool (ids::muteCar, "Carrier Off", false));
    layout.add (makeBool (ids::soloCar, "Carrier Only", false));
    layout.add (makeBool (ids::muteVoc, "Mute vocoder", false));
    layout.add (makeBool (ids::soloVoc, "Solo vocoder", false));
    layout.add (makeFloat (ids::sustain, "Sustain", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    layout.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    static const float defNote[kFixedVoices] = { 48, 55, 64, 0, 0, 0, 0, 0 };
    for (int k = 1; k <= kFixedVoices; ++k)
        layout.add (makeFloat (ids::voicePitch (k), ("Voice pitch " + juce::String (k)).toRawUTF8(),
                               linearRange (0.0f, 96.0f, 1.0f), defNote[k - 1], "", 0, noteName));
    static const float defFreq[kEqBands] = { 120.0f, 400.0f, 1200.0f, 3500.0f, 8000.0f };
    for (int k = 1; k <= kEqBands; ++k)
    {
        const auto n = juce::String (k);
        layout.add (makeFloat (ids::eqGain (k), ("EQ gain " + n).toRawUTF8(), linearRange (-18.0f, 18.0f, 0.1f), 0.0f, "dB", 1));
        layout.add (makeFloat (ids::eqFreq (k), ("EQ frequency " + n).toRawUTF8(), logRange (40.0f, 16000.0f), defFreq[k - 1], "Hz", 0, freqText, parseFrequency));
        layout.add (makeFloat (ids::eqQ (k), ("EQ Q " + n).toRawUTF8(), logRange (0.3f, 8.0f), 0.8f, "", 2));
    }
    return layout;
}

VocoderProcessor::VocoderProcessor()
    : OfxProcessor (makeBuses(), "Vocoder", createLayout()),
      presets (apvts, "Vocoder", makeFactoryPresets())
{
    registerStrings();
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pBands = get (ids::bands); pFormant = get (ids::formantShift); pSmoothing = get (ids::smoothing);
    pRelease = get (ids::release); pSpread = get (ids::spread); pWave = get (ids::synthWave);
    pTune = get (ids::tune); pDetune = get (ids::detune); pPulse = get (ids::pulseWidth);
    pSynthLevel = get (ids::synthLevel); pScLevel = get (ids::scLevel); pNoiseMix = get (ids::noiseMix);
    pNoiseFilter = get (ids::noiseFilter); pCarMix = get (ids::carrierMix); pModMix = get (ids::modulatorMix);
    pVocMix = get (ids::vocoderMix); pSustain = get (ids::sustain); pOutGain = get (ids::outGain);
    pMute[0] = get (ids::muteMod); pMute[1] = get (ids::muteCar); pMute[2] = get (ids::muteVoc);
    pSolo[0] = get (ids::soloMod); pSolo[1] = get (ids::soloCar); pSolo[2] = get (ids::soloVoc);
    for (int k = 1; k <= kFixedVoices; ++k)
        pVoicePitch[k - 1] = get (ids::voicePitch (k));
    for (int k = 1; k <= kEqBands; ++k)
    {
        pEqGain[k - 1] = get (ids::eqGain (k)); pEqFreq[k - 1] = get (ids::eqFreq (k)); pEqQ[k - 1] = get (ids::eqQ (k));
    }
    for (auto& l : bandLevel)
        l.store (-120.0f);
}

juce::AudioProcessorEditor* VocoderProcessor::createEditor()
{
    return new VocoderEditor (*this);
}

double VocoderProcessor::bandCentreHz (int b, int n, double sampleRate) noexcept
{
    const double hi = highEdge (sampleRate);
    return kLoHz * std::pow (hi / kLoHz, (double) b / std::max (1, n - 1));
}

void VocoderProcessor::handleMidi (const juce::MidiBuffer& midi) noexcept
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
            synth.noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff())
            synth.noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            synth.allNotesOff();
    }
}

void VocoderProcessor::updateFilters (int bands, double formantSt)
{
    const double spacingOct = std::log2 (highEdge (fs) / kLoHz) / std::max (1, bands - 1);
    const double q = 1.0 / (2.0 * std::sinh (0.5 * std::log (2.0) * spacingOct));
    const double shift = std::pow (2.0, formantSt / 12.0);
    for (int b = 0; b < bands; ++b)
    {
        const double fc = bandCentreHz (b, bands, fs);
        const auto a = dsp::makeBiquadCoeffs (dsp::BiquadType::BandPass, fs, fc, q);
        const auto s = dsp::makeBiquadCoeffs (dsp::BiquadType::BandPass, fs, std::min (fc * shift, 0.45 * fs), q);
        for (int i = 0; i < 2; ++i)
        {
            band[(size_t) b].an[i].setCoeffs (a);
            band[(size_t) b].syn[i].setCoeffs (s);
        }
    }
}

void VocoderProcessor::updateEq()
{
    static const dsp::BiquadType types[kEqBands] = { dsp::BiquadType::LowShelf, dsp::BiquadType::Peak, dsp::BiquadType::Peak,
                                                     dsp::BiquadType::Peak, dsp::BiquadType::HighShelf };
    bool changed = false, active = false;
    for (int k = 0; k < kEqBands; ++k)
    {
        const float v[3] = { pEqGain[k]->load(), pEqFreq[k]->load(), pEqQ[k]->load() };
        for (int j = 0; j < 3; ++j)
            if (eqCache[k * 3 + j] != v[j])
                changed = true, eqCache[k * 3 + j] = v[j];
        active = active || std::abs (v[0]) > 0.05f;
    }
    eqActive = active;
    if (changed)
        for (int k = 0; k < kEqBands; ++k)
            eq[(size_t) k].setCoeffs (dsp::makeBiquadCoeffs (types[k], fs, eqCache[k * 3 + 1], eqCache[k * 3 + 2], eqCache[k * 3]));
}

void VocoderProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    synth.prepare (sampleRate);
    curBands = -1;
    curFormant = 1000.0f;
    for (auto& e : eqCache)
        e = -1.0e9f;
    for (auto& b : band)
        b = {};
    for (auto& e : eq)
        e.reset();
    noiseHp.reset();
    gMod = gCar = gVoc = 0.0f;
    gOut = (float) dsp::dbToGain (pOutGain->load());
    activeBands.store ((int) std::lround (pBands->load()));
}

void VocoderProcessor::onHostReset() noexcept
{
    synth.reset();
    // filter states and envelopes back to zero; curBands = -1 makes processDsp recompute the coefficients
    curBands = -1;
    curFormant = 1000.0f;
    for (auto& e : eqCache)
        e = -1.0e9f;
    for (auto& b : band)
        b = {};
    for (auto& e : eq)
        e.reset();
    noiseHp.reset();
    gMod = gCar = gVoc = 0.0f;
    gOut = (float) dsp::dbToGain (pOutGain->load());
}

void VocoderProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2)
        return;
    float* bl = buffer.getWritePointer (0);
    float* br = buffer.getWritePointer (1);
    const float* sc0 = isSidechainActive() && buffer.getNumChannels() >= 4 ? buffer.getReadPointer (2) : nullptr;
    const float* sc1 = sc0 != nullptr ? buffer.getReadPointer (3) : nullptr;

    const int bands = juce::jlimit (8, kMaxBands, (int) std::lround (pBands->load()));
    const float formant = pFormant->load();
    if (bands != curBands || formant != curFormant)
    {
        if (bands != curBands)
            for (auto& b : band)
                b = {};
        updateFilters (bands, formant);
        curBands = bands;
        curFormant = formant;
        activeBands.store (bands);
    }
    const float spreadV = pSpread->load();
    {
        for (int b = 0; b < bands; ++b)
        {
            const float pos = spreadV * 0.01f * ((b & 1) ? 1.0f : -1.0f);
            const float th = (pos + 1.0f) * 0.7853982f;
            band[(size_t) b].gL = 1.4142135f * std::cos (th);
            band[(size_t) b].gR = 1.4142135f * std::sin (th);
        }
    }
    updateEq();
    noiseHp.setCoeffs (dsp::makeBiquadCoeffs (dsp::BiquadType::HighPass, fs, pNoiseFilter->load(), 0.707));

    int fixedNotes[kFixedVoices];
    for (int k = 0; k < kFixedVoices; ++k)
        fixedNotes[k] = (int) std::lround (pVoicePitch[k]->load());
    synth.setParams ((int) std::lround (pWave->load()), pTune->load(), pDetune->load(), pPulse->load() * 0.01);
    synth.setFixed (fixedNotes);
    synth.updateBlock();
    const bool holdActive = synth.anyHeld();

    const double attCoef = dsp::timeToCoefficient (pSmoothing->load(), fs);
    const double relCoef = dsp::timeToCoefficient (pRelease->load(), fs);
    const double carRel = dsp::timeToCoefficient (60.0, fs);
    const double holdDecay = dsp::timeToCoefficient (3000.0, fs);
    const float sustain = pSustain->load() * 0.01f;
    const float synthLevel = pSynthLevel->load() * 0.01f, scLevel = pScLevel->load() * 0.01f;
    const float noiseLevel = pNoiseMix->load() * 0.005f;

    // path gains: mute / solo
    const float mixes[3] = { pModMix->load() * 0.01f, pCarMix->load() * 0.01f, pVocMix->load() * 0.01f };
    const bool anySolo = pSolo[0]->load() > 0.5f || pSolo[1]->load() > 0.5f || pSolo[2]->load() > 0.5f;
    float tg[3];
    for (int i = 0; i < 3; ++i)
    {
        const bool audible = pMute[i]->load() < 0.5f && (! anySolo || pSolo[i]->load() > 0.5f);
        tg[i] = audible ? mixes[i] : 0.0f;
    }
    const float tOut = (float) dsp::dbToGain (pOutGain->load());
    const float sm = 1.0f - std::exp (-1.0f / (0.005f * (float) fs));
    const bool mono = isMonoOn();
    constexpr double kMakeup = 1.5707963267948966; // average |x| of a sine -> peak amplitude

    for (int i = 0; i < n; ++i)
    {
        float l = bl[i], r = br[i];
        if (! std::isfinite (l)) l = 0.0f;
        if (! std::isfinite (r)) r = 0.0f;
        gMod += (tg[0] - gMod) * sm;
        gCar += (tg[1] - gCar) * sm;
        gVoc += (tg[2] - gVoc) * sm;
        gOut += (tOut - gOut) * sm;

        // carrier
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float white = (float) (int32_t) rng * (1.0f / 2147483648.0f);
        float c = synth.process() * synthLevel + (float) noiseHp.process (white) * noiseLevel;
        if (sc0 != nullptr)
            c += 0.5f * (sc0[i] + sc1[i]) * scLevel;
        if (! std::isfinite (c))
            c = 0.0f;

        // modulator (through the pre-EQ)
        double m = 0.5 * ((double) l + (double) r);
        if (eqActive)
            for (auto& e : eq)
                m = e.process (m);

        double voiceL = 0.0, voiceR = 0.0;
        for (int b = 0; b < bands; ++b)
        {
            auto& bd = band[(size_t) b];
            const double mb = bd.an[1].process (bd.an[0].process (m));
            const double a = std::abs (mb);
            bd.modEnv = a + (bd.modEnv < a ? attCoef : relCoef) * (bd.modEnv - a);
            bd.modEnv = dsp::flushTiny (bd.modEnv);
            bd.peakHold = std::max (bd.modEnv, bd.peakHold * holdDecay);
            bd.peakHold = dsp::flushTiny (bd.peakHold);
            const double env = holdActive ? std::max (bd.modEnv, (double) sustain * bd.peakHold) : bd.modEnv;

            const double cb = bd.syn[1].process (bd.syn[0].process ((double) c));
            const double ac = std::abs (cb);
            bd.carEnv = ac > bd.carEnv ? ac : dsp::flushTiny (bd.carEnv * carRel);
            const double o = cb / (bd.carEnv + 1.0e-12) * env * kMakeup;
            voiceL += o * bd.gL;
            voiceR += o * bd.gR;
        }

        float oL = gMod * l + gCar * c + gVoc * (float) voiceL;
        float oR = gMod * r + gCar * c + gVoc * (float) voiceR;
        oL *= gOut;
        oR *= gOut;
        if (mono)
            oL = oR = 0.5f * (oL + oR);
        bl[i] = std::clamp (std::isfinite (oL) ? oL : 0.0f, -8.0f, 8.0f);
        br[i] = std::clamp (std::isfinite (oR) ? oR : 0.0f, -8.0f, 8.0f);
    }

    for (int b = 0; b < bands; ++b)
    {
        const auto& bd = band[(size_t) b];
        const double env = holdActive ? std::max (bd.modEnv, (double) sustain * bd.peakHold) : bd.modEnv;
        bandLevel[(size_t) b].store ((float) dsp::gainToDb (env * kMakeup), std::memory_order_relaxed);
    }
    float pk[2] = { 0.0f, 0.0f };
    for (int i = 0; i < n; ++i)
        pk[0] = std::max (pk[0], std::abs (bl[i])), pk[1] = std::max (pk[1], std::abs (br[i]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (pk[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (pk[1]));
}
} // namespace ofx::vocoder
