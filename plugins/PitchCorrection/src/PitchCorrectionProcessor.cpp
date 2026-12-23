#include "PitchCorrectionProcessor.h"

#include "PitchCorrectionEditor.h"
#include "PitchCorrectionPresets.h"
#include "PitchCorrectionStrings.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::pitchcorrection
{
using namespace core;

namespace
{
    constexpr double kLimit = 32.0;
    const char* const kKeyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* const kCustomNames[12] = { "Custom C", "Custom C#", "Custom D", "Custom D#", "Custom E", "Custom F",
                                           "Custom F#", "Custom G", "Custom G#", "Custom A", "Custom A#", "Custom B" };
} // namespace

juce::AudioProcessor::BusesProperties PitchCorrectionProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout PitchCorrectionProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    juce::StringArray keys;
    for (auto* k : kKeyNames)
        keys.add (k);
    l.add (makeChoice (ids::key, "Key", keys, 0));
    l.add (makeChoice (ids::scale, "Scale",
                       { "Chromatic", "Major", "Natural Minor", "Harmonic Minor", "Melodic Minor", "Major Pentatonic",
                         "Minor Pentatonic", "Blues", "Custom" },
                       kChromatic));
    for (int i = 0; i < 12; ++i)
        l.add (makeBool (ids::custom[i], kCustomNames[i], true));
    l.add (makeFloat (ids::speed, "Speed", linearRange (0.0f, 400.0f, 1.0f), 40.0f, "ms", 0));
    l.add (makeFloat (ids::amount, "Amount", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeFloat (ids::humanize, "Humanize", linearRange (0.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::vibrato, "Vibrato", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeChoice (ids::range, "Range", { "Low Voice", "Mid Voice", "High Voice", "Instrument" }, kMidVoice));
    l.add (makeBool (ids::formant, "Preserve formant", true));
    l.add (makeFloat (ids::transpose, "Transpose", linearRange (-12.0f, 12.0f, 0.01f), 0.0f, "st", 2));
    l.add (makeFloat (ids::reference, "Reference", linearRange (430.0f, 450.0f, 0.1f), 440.0f, "Hz", 1));
    l.add (makeBool (ids::midi, "MIDI target", false));
    l.add (makeFloat (ids::mix, "Mix", linearRange (0.0f, 100.0f, 0.1f), 100.0f, "%", 0));
    l.add (makeFloat (ids::outGain, "Output gain", linearRange (-24.0f, 12.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

PitchCorrectionProcessor::PitchCorrectionProcessor()
    : OfxProcessor (makeBuses(), "PitchCorrection", createLayout()),
      presets (apvts, "PitchCorrection", makeFactoryPresets())
{
    registerStrings();
    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pSpeed = raw (ids::speed);
    pAmount = raw (ids::amount);
    pHumanize = raw (ids::humanize);
    pVibrato = raw (ids::vibrato);
    pRange = raw (ids::range);
    pFormant = raw (ids::formant);
    pTranspose = raw (ids::transpose);
    pReference = raw (ids::reference);
    pMidi = raw (ids::midi);
    pMix = raw (ids::mix);
    pOut = raw (ids::outGain);
    pKey = raw (ids::key);
    pScale = raw (ids::scale);
    for (int i = 0; i < 12; ++i)
        pCustom[i] = raw (ids::custom[i]);
}

juce::AudioProcessorEditor* PitchCorrectionProcessor::createEditor()
{
    return new PitchCorrectionEditor (*this);
}

void PitchCorrectionProcessor::rangeLimits (int range, double& minHz, double& maxHz) noexcept
{
    static const double lo[kNumRanges] = { 75.0, 100.0, 150.0, 75.0 };
    static const double hi[kNumRanges] = { 400.0, 700.0, 1100.0, 1500.0 };
    const int r = std::clamp (range, 0, (int) kNumRanges - 1);
    minHz = lo[r];
    maxHz = hi[r];
}

void PitchCorrectionProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    engine.prepare (fs);
    for (int r = 0; r < kNumRanges; ++r)
    {
        double lo, hi;
        rangeLimits (r, lo, hi);
        ofx::dsp::PitchDetector::Config c;
        c.minHz = lo;
        c.maxHz = hi;
        c.hopSeconds = 0.005;
        const double w = std::min (2.2 / lo, 2.0 * (0.65 * 0.025 - 0.001));
        c.periodsInWindow = w * lo;
        detectors[r].prepare (fs, c);
    }
    smoothCoef = 1.0 - std::exp (-1.0 / (0.02 * fs));
    curRange = -1;
    numEvents = numHeld = 0;
    monoState = isMonoOn();
    readParams();
    mixCur = mixTgt;
    gainCur = gainTgt;
    resetAll();
    setLatencySamples (engine.getLatency());
}

void PitchCorrectionProcessor::resetAll() noexcept
{
    engine.reset();
    for (auto& d : detectors)
        d.reset();
    selectRange ((int) std::lround ((double) pRange->load()));
    logic.prepare (detectors[curRange].getHopSeconds());
    analysisDelay = detectors[curRange].getAnalysisDelaySeconds() * fs;
    detMidi.store (-1.0f);
    corMidi.store (-1.0f);
    targetNote.store (-1);
}

void PitchCorrectionProcessor::selectRange (int r) noexcept
{
    r = std::clamp (r, 0, (int) kNumRanges - 1);
    if (r == curRange)
        return;
    curRange = r;
    detectors[r].reset();
    logic.prepare (detectors[r].getHopSeconds());
    analysisDelay = detectors[r].getAnalysisDelaySeconds() * fs;
}

void PitchCorrectionProcessor::readParams() noexcept
{
    bool custom[12];
    for (int i = 0; i < 12; ++i)
        custom[i] = pCustom[i]->load() > 0.5f;
    lp.notes = makeNoteSet ((int) std::lround ((double) pKey->load()), (int) std::lround ((double) pScale->load()), custom);
    lp.speedMs = (double) pSpeed->load();
    lp.amount = (double) pAmount->load() * 0.01;
    lp.humanize = (double) pHumanize->load() * 0.01;
    lp.vibrato = (double) pVibrato->load() * 0.01;
    lp.transposeSemis = (double) pTranspose->load();
    lp.reference = (double) pReference->load();
    lp.midi = pMidi->load() > 0.5f;
    rangeLimits ((int) std::lround ((double) pRange->load()), lp.minHz, lp.maxHz);
    engine.setFormantPreserve (pFormant->load() > 0.5f);
    mixTgt = std::clamp ((double) pMix->load() * 0.01, 0.0, 1.0);
    gainTgt = dsp::dbToGain ((double) pOut->load());
}

void PitchCorrectionProcessor::applyEvent (const Event& e) noexcept
{
    if (e.note < 0)
    {
        numHeld = 0;
        return;
    }
    int w = 0;
    for (int k = 0; k < numHeld; ++k)
        if (held[k] != e.note)
            held[w++] = held[k];
    numHeld = w;
    if (e.on && numHeld < 16)
        held[numHeld++] = e.note;
}

void PitchCorrectionProcessor::processMidi (const juce::MidiBuffer& midi) noexcept
{
    // events of a block that was not processed (bypass), or more than fit, take effect at once
    auto flush = [this]
    {
        for (int i = 0; i < numEvents; ++i)
            applyEvent (events[(size_t) i]);
        numEvents = 0;
    };
    flush();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (numEvents >= (int) events.size())
            flush();
        if (m.isNoteOn())
            events[(size_t) numEvents++] = { meta.samplePosition, m.getNoteNumber(), true };
        else if (m.isNoteOff())
            events[(size_t) numEvents++] = { meta.samplePosition, m.getNoteNumber(), false };
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            events[(size_t) numEvents++] = { meta.samplePosition, -1, false };
    }
}

void PitchCorrectionProcessor::onHostReset() noexcept
{
    resetAll();
    numEvents = numHeld = 0;
    readParams();
    mixCur = mixTgt;
    gainCur = gainTgt;
}

void PitchCorrectionProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2)
        return;
    const int n = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);

    readParams();
    const int range = std::clamp ((int) std::lround ((double) pRange->load()), 0, (int) kNumRanges - 1);
    if (range != curRange)
        selectRange (range);
    const bool mono = isMonoOn();
    monoState = mono;
    auto& det = detectors[curRange];

    double peakIn[2] = { 0.0, 0.0 }, peakOut[2] = { 0.0, 0.0 };
    int ev = 0;
    bool bad = false;
    for (int i = 0; i < n; ++i)
    {
        while (ev < numEvents && events[(size_t) ev].offset <= i)
        {
            applyEvent (events[(size_t) ev++]);
        }
        lp.midiNote = numHeld > 0 ? held[numHeld - 1] : -1;

        double a = std::isfinite (left[i]) ? (double) left[i] : 0.0;
        double b = std::isfinite (right[i]) ? (double) right[i] : 0.0;
        if (mono)
            a = b = 0.5 * (a + b);
        peakIn[0] = std::max (peakIn[0], std::abs (a));
        peakIn[1] = std::max (peakIn[1], std::abs (b));
        const double guide = 0.5 * (a + b);

        if (det.push (guide))
        {
            const double t = (double) engine.getNextIndex() - analysisDelay;
            const auto res = logic.update (det.get(), t, lp);
            engine.pushControl (res.control);
            detMidi.store ((float) res.detectedMidi, std::memory_order_relaxed);
            corMidi.store ((float) res.correctedMidi, std::memory_order_relaxed);
            targetNote.store (res.targetNote, std::memory_order_relaxed);
        }
        const auto o = engine.step (a, b, guide);

        mixCur += (mixTgt - mixCur) * smoothCoef;
        gainCur += (gainTgt - gainCur) * smoothCoef;
        if (std::abs (mixTgt - mixCur) < 1.0e-9)
            mixCur = mixTgt;
        if (std::abs (gainTgt - gainCur) < 1.0e-9)
            gainCur = gainTgt;
        double yl = (o.dryL * (1.0 - mixCur) + o.wetL * mixCur) * gainCur;
        double yr = (o.dryR * (1.0 - mixCur) + o.wetR * mixCur) * gainCur;
        if (! std::isfinite (yl) || ! std::isfinite (yr))
        {
            yl = yr = 0.0;
            bad = true;
        }
        yl = std::clamp (yl, -kLimit, kLimit);
        yr = mono ? yl : std::clamp (yr, -kLimit, kLimit);
        left[i] = (float) yl;
        right[i] = (float) yr;
        peakOut[0] = std::max (peakOut[0], std::abs (yl));
        peakOut[1] = std::max (peakOut[1], std::abs (yr));
    }
    numEvents = 0;
    if (bad)
        resetAll();
    meters.holdMax (kMeterInL, (float) dsp::gainToDb (peakIn[0]));
    meters.holdMax (kMeterInR, (float) dsp::gainToDb (peakIn[1]));
    meters.holdMax (kMeterOutL, (float) dsp::gainToDb (peakOut[0]));
    meters.holdMax (kMeterOutR, (float) dsp::gainToDb (peakOut[1]));
}
} // namespace ofx::pitchcorrection
