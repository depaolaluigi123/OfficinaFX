#include "AmpProcessor.h"

#include "AmpEditor.h"
#include "AmpIds.h"
#include "AmpIr.h"
#include "AmpPresets.h"
#include "AmpStrings.h"

#include <ofx/dsp/Math.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>

namespace ofx::amp
{
using namespace core;

namespace
{
    constexpr double kFadeSeconds = 0.008;
    constexpr double kHoldSeconds = 0.008;
    constexpr double kSmoothMs = 20.0;

    inline int toIndex (const std::atomic<float>* p, int count) noexcept
    {
        return std::clamp ((int) std::lround ((double) p->load()), 0, count - 1);
    }

} // namespace

// ------------------------------------------------------------------------------------------ impulse response loader
class AmpProcessor::IrLoader : public juce::Thread
{
public:
    explicit IrLoader (AmpProcessor& p) : juce::Thread ("Amp IR loader"), owner (p) {}

    void run() override
    {
        int done = 0;
        while (! threadShouldExit())
        {
            int serial = 0;
            juce::String path;
            {
                const juce::ScopedLock sl (owner.irLock);
                serial = owner.irSerial;
                path = owner.irPath;
            }
            const double rate = owner.hostRate.load();
            if (serial == done || rate <= 0.0)
            {
                wait (150);
                continue;
            }
            done = serial;
            if (path.isEmpty())
            {
                owner.irStatus.store (kIrNone);
                continue;
            }

            std::vector<double> taps;
            const bool ok = decodeImpulseResponse (juce::File (path), rate, taps);
            if (! ok)
            {
                if (isCurrent (serial))
                    owner.irStatus.store (kIrMissing);
                continue;
            }
            bool submitted = false;
            while (! threadShouldExit() && isCurrent (serial) && ! submitted)
            {
                {
                    const juce::ScopedLock sl (owner.cabLock);
                    submitted = owner.hostRate.load() == rate && owner.cab.submitKernel (taps.data(), (int) taps.size());
                }
                if (! submitted)
                    wait (10);
            }
            if (submitted && isCurrent (serial))
                owner.irStatus.store (kIrReady);
        }
    }

private:
    bool isCurrent (int serial) const
    {
        const juce::ScopedLock sl (owner.irLock);
        return owner.irSerial == serial;
    }

    AmpProcessor& owner;
};

// ------------------------------------------------------------------------------------------ layout
juce::AudioProcessor::BusesProperties AmpProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout AmpProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeFloat (ids::input, "Input", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeBool (ids::gateOn, "Gate", false));
    l.add (makeFloat (ids::gateThreshold, "Gate threshold", linearRange (-80.0f, -20.0f, 0.1f), -60.0f, "dB", 1));
    l.add (makeBool (ids::compOn, "Compressor", false));
    l.add (makeFloat (ids::compAmount, "Compressor amount", linearRange (0.0f, 100.0f, 0.1f), 40.0f, "%", 0));
    l.add (makeChoice (ids::wahMode, "Wah mode", { "Off", "Pedal", "Auto", "MIDI" }, kWahOff));
    l.add (makeFloat (ids::wahPosition, "Wah position", linearRange (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (makeFloat (ids::wahSens, "Wah sensitivity", linearRange (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (makeChoice (ids::pedal, "Pedal", { "Off", "Boost", "Overdrive", "Fuzz" }, kPedalOff));
    l.add (makeFloat (ids::pedalDrive, "Pedal drive", linearRange (0.0f, 100.0f, 0.1f), 40.0f, "%", 0));
    l.add (makeFloat (ids::pedalTone, "Pedal tone", linearRange (0.0f, 100.0f, 0.1f), 50.0f, "%", 0));
    l.add (makeFloat (ids::pedalLevel, "Pedal level", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    l.add (makeChoice (ids::channel, "Channel", { "Clean", "Crunch", "Lead", "Bass" }, kCrunch));
    l.add (makeFloat (ids::gain, "Gain", linearRange (0.0f, 10.0f, 0.1f), 5.0f, {}, 1));
    l.add (makeFloat (ids::bass, "Bass", linearRange (0.0f, 10.0f, 0.1f), 5.0f, {}, 1));
    l.add (makeFloat (ids::mid, "Mid", linearRange (0.0f, 10.0f, 0.1f), 5.0f, {}, 1));
    l.add (makeFloat (ids::treble, "Treble", linearRange (0.0f, 10.0f, 0.1f), 5.0f, {}, 1));
    l.add (makeFloat (ids::presence, "Presence", linearRange (0.0f, 10.0f, 0.1f), 5.0f, {}, 1));
    l.add (makeFloat (ids::master, "Master", linearRange (0.0f, 10.0f, 0.1f), 5.0f, {}, 1));
    l.add (makeFloat (ids::sag, "Sag", linearRange (0.0f, 100.0f, 0.1f), 30.0f, "%", 0));
    l.add (makeBool (ids::bright, "Bright", false));
    l.add (makeChoice (ids::cabinet, "Cabinet", { "Off", "Open 1x12", "Combo 2x10", "Closed 4x12", "Bass 4x10", "File" }, kCabClosed4x12));
    l.add (makeFloat (ids::micPosition, "Mic position", linearRange (0.0f, 100.0f, 0.1f), 35.0f, "%", 0));
    l.add (makeFloat (ids::micDistance, "Mic distance", linearRange (0.0f, 100.0f, 0.1f), 15.0f, "%", 0));
    l.add (makeChoice (ids::quality, "Quality", { "2x", "4x", "8x" }, kQuality4x));
    l.add (makeBool (ids::tunerOn, "Tuner", false));
    l.add (makeFloat (ids::output, "Output", linearRange (-24.0f, 24.0f, 0.1f), 0.0f, "dB", 1));
    return l;
}

AmpProcessor::AmpProcessor()
    : OfxProcessor (makeBuses(), "Amp", createLayout()),
      presets (apvts, "Amp", makeFactoryPresets())
{
    registerStrings();
    presets.setExcludedIds ({ "mono", "bypass", ids::tunerOn });
    raw.input = apvts.getRawParameterValue (ids::input);
    raw.gateOn = apvts.getRawParameterValue (ids::gateOn);
    raw.gateThreshold = apvts.getRawParameterValue (ids::gateThreshold);
    raw.compOn = apvts.getRawParameterValue (ids::compOn);
    raw.compAmount = apvts.getRawParameterValue (ids::compAmount);
    raw.wahMode = apvts.getRawParameterValue (ids::wahMode);
    raw.wahPosition = apvts.getRawParameterValue (ids::wahPosition);
    raw.wahSens = apvts.getRawParameterValue (ids::wahSens);
    raw.pedal = apvts.getRawParameterValue (ids::pedal);
    raw.pedalDrive = apvts.getRawParameterValue (ids::pedalDrive);
    raw.pedalTone = apvts.getRawParameterValue (ids::pedalTone);
    raw.pedalLevel = apvts.getRawParameterValue (ids::pedalLevel);
    raw.channel = apvts.getRawParameterValue (ids::channel);
    raw.gain = apvts.getRawParameterValue (ids::gain);
    raw.bass = apvts.getRawParameterValue (ids::bass);
    raw.mid = apvts.getRawParameterValue (ids::mid);
    raw.treble = apvts.getRawParameterValue (ids::treble);
    raw.presence = apvts.getRawParameterValue (ids::presence);
    raw.master = apvts.getRawParameterValue (ids::master);
    raw.sag = apvts.getRawParameterValue (ids::sag);
    raw.bright = apvts.getRawParameterValue (ids::bright);
    raw.cabinet = apvts.getRawParameterValue (ids::cabinet);
    raw.micPosition = apvts.getRawParameterValue (ids::micPosition);
    raw.micDistance = apvts.getRawParameterValue (ids::micDistance);
    raw.quality = apvts.getRawParameterValue (ids::quality);
    raw.tunerOn = apvts.getRawParameterValue (ids::tunerOn);
    raw.output = apvts.getRawParameterValue (ids::output);

    loader = std::make_unique<IrLoader> (*this);
    loader->startThread();
}

AmpProcessor::~AmpProcessor()
{
    loader->stopThread (10000);
}

juce::AudioProcessorEditor* AmpProcessor::createEditor()
{
    return new AmpEditor (*this);
}

// ------------------------------------------------------------------------------------------ state and impulse response
void AmpProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    {
        const juce::ScopedLock sl (irLock);
        apvts.state.setProperty (kIrPathProperty, irPath, nullptr);
    }
    OfxProcessor::getStateInformation (destData);
}

void AmpProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    OfxProcessor::setStateInformation (data, sizeInBytes);
    const juce::String path = apvts.state.getProperty (kIrPathProperty).toString();
    bool changed = false;
    {
        const juce::ScopedLock sl (irLock);
        changed = path != irPath;
        irPath = path;
    }
    if (changed)
        requestIrLoad();
}

void AmpProcessor::requestIrLoad()
{
    {
        const juce::ScopedLock sl (irLock);
        ++irSerial;
        irStatus.store (irPath.isEmpty() ? kIrNone : kIrLoading);
    }
    loader->notify();
}

void AmpProcessor::loadImpulseResponse (const juce::File& file)
{
    {
        const juce::ScopedLock sl (irLock);
        irPath = file == juce::File() ? juce::String() : file.getFullPathName();
    }
    requestIrLoad();
    if (file != juce::File())
        if (auto* p = apvts.getParameter (ids::cabinet))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) kCabFile));
}

juce::File AmpProcessor::getImpulseResponseFile() const
{
    const juce::ScopedLock sl (irLock);
    return irPath.isEmpty() ? juce::File() : juce::File (irPath);
}

bool AmpProcessor::waitForIrLoad (int timeoutMs) const
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (irStatus.load() == kIrLoading)
    {
        if (juce::Time::getMillisecondCounter() > end)
            return false;
        juce::Thread::sleep (5);
    }
    return true;
}

// ------------------------------------------------------------------------------------------ prepare
void AmpProcessor::prepareDsp (double sampleRate, int maxBlockSize)
{
    fs = sampleRate;
    maxBlock = juce::jmax (1, maxBlockSize);

    osLatencyMax = 0;
    for (int q = 0; q < kNumQualities; ++q)
    {
        os[q].prepare (1, kGrid, 2 << q, dsp::Oversampler::Filter::PolyphaseIir, true);
        osLatency[q] = os[q].getLatencySamples();
        osLatencyMax = std::max (osLatencyMax, osLatency[q]);
    }
    totalLatency = osLatencyMax + kCabinetDelay;

    gate.prepare (fs);
    comp.prepare (fs);
    wah.prepare (fs);
    dsp::PitchDetector::Config pc;
    pitch.prepare (fs, pc);
    {
        const juce::ScopedLock sl (cabLock);
        cab.prepare (fs);
    }
    fadeStep = 1.0 / std::ceil (kFadeSeconds * fs / (double) kGrid);
    holdTicksMax = (int) std::ceil (kHoldSeconds * fs / (double) kGrid);

    const double tick = fs / (double) kGrid;
    for (Smooth* s : { &sIn, &sOut, &sGateThr, &sCompAmt, &sCompMix, &sWahPos, &sWahMix, &sPedDrive, &sPedTone, &sPedLevel, &sGain,
                       &sBass, &sMid, &sTreble, &sPresence, &sMaster, &sSag, &sMicPos, &sMicDist, &sTuner })
        s->prepare (kSmoothMs, tick);

    readParams();
    for (Smooth* s : { &sIn, &sOut, &sGateThr, &sCompAmt, &sCompMix, &sWahPos, &sWahMix, &sPedDrive, &sPedTone, &sPedLevel, &sGain,
                       &sBass, &sMid, &sTreble, &sPresence, &sMaster, &sSag, &sMicPos, &sMicDist, &sTuner })
        s->snap (s->t);

    curChannel = tgtChannel;
    curPedal = tgtPedal;
    curCab = tgtCab;
    curQuality = tgtQuality;
    fadePhase = 0;
    freshStart = true;
    fadeStart = fadeEnd = 1.0;
    gridPos = 0;
    badState = false;
    inStart = inEnd = sIn.v;
    outStart = outEnd = sOut.v * sTuner.v;

    const double osRate = osRateFor (fs, curQuality);
    head.prepare (osRate);
    head.setChannel (curChannel);
    pedals.prepare (osRate);
    pedals.setType (curPedal);
    power.prepare (fs, curChannel);
    cab.setType (curCab);
    cab.setMic (sMicPos.v, sMicDist.v);
    padLen = std::clamp (osLatencyMax - osLatency[curQuality], 0, 31);
    resetAll();

    hostRate.store (fs);
    {
        const juce::ScopedLock sl (irLock);
        if (irPath.isNotEmpty())
        {
            ++irSerial;
            irStatus.store (kIrLoading);
        }
    }
    loader->notify();

    setLatencySamples (totalLatency);
}

void AmpProcessor::resetAll() noexcept
{
    gate.reset();
    comp.reset();
    wah.reset();
    pedals.reset();
    head.reset();
    power.reset();
    for (auto& o : os)
        o.reset();
    cab.reset();
    pitch.reset();
    std::fill (std::begin (padLine), std::end (padLine), 0.0);
    padPos = 0;
}

void AmpProcessor::onHostReset() noexcept
{
    resetAll(); // gate, compressor, wah, pedal, head, power stage, oversamplers, cabinet convolver, pitch detector, cabinet delay pad
}

// ------------------------------------------------------------------------------------------ control
int AmpProcessor::effectiveCabinet() const noexcept
{
    const int c = toIndex (raw.cabinet, kNumCabinets);
    return c == kCabFile && irStatus.load() != kIrReady ? (int) kCabClosed4x12 : c;
}

void AmpProcessor::readParams() noexcept
{
    sIn.t = dsp::dbToGain ((double) raw.input->load());
    sOut.t = dsp::dbToGain ((double) raw.output->load());
    sGateThr.t = (double) raw.gateThreshold->load();
    sCompAmt.t = (double) raw.compAmount->load() * 0.01;
    sCompMix.t = raw.compOn->load() > 0.5f ? 1.0 : 0.0;
    wahModeNow = toIndex (raw.wahMode, 4);
    sWahMix.t = wahModeNow != kWahOff ? 1.0 : 0.0;
    wahBase01 = (double) raw.wahPosition->load() * 0.01;
    wahSens01 = (double) raw.wahSens->load() * 0.01;
    sPedDrive.t = (double) raw.pedalDrive->load() * 0.01;
    sPedTone.t = (double) raw.pedalTone->load() * 0.01;
    sPedLevel.t = (double) raw.pedalLevel->load();
    sGain.t = (double) raw.gain->load();
    sBass.t = (double) raw.bass->load();
    sMid.t = (double) raw.mid->load();
    sTreble.t = (double) raw.treble->load();
    sPresence.t = (double) raw.presence->load();
    sMaster.t = (double) raw.master->load();
    sSag.t = (double) raw.sag->load() * 0.01;
    sMicPos.t = (double) raw.micPosition->load() * 0.01;
    sMicDist.t = (double) raw.micDistance->load() * 0.01;
    sTuner.t = raw.tunerOn->load() > 0.5f ? 0.0 : 1.0;
    gateEngaged = raw.gateOn->load() > 0.5f;
    brightOn = raw.bright->load() > 0.5f;
    tgtChannel = toIndex (raw.channel, kNumChannels);
    tgtPedal = toIndex (raw.pedal, kNumPedals);
    tgtQuality = toIndex (raw.quality, kNumQualities);
    tgtCab = effectiveCabinet();
}

bool AmpProcessor::switchPending() const noexcept
{
    return tgtChannel != curChannel || tgtPedal != curPedal || tgtCab != curCab || tgtQuality != curQuality;
}

void AmpProcessor::applySwitch() noexcept
{
    if (tgtQuality != curQuality)
    {
        curQuality = tgtQuality;
        os[curQuality].reset();
        const double osRate = osRateFor (fs, curQuality);
        head.prepare (osRate);
        head.setChannel (curChannel);
        pedals.prepare (osRate);
        pedals.setType (curPedal);
        padLen = std::clamp (osLatencyMax - osLatency[curQuality], 0, 31);
        std::fill (std::begin (padLine), std::end (padLine), 0.0);
        padPos = 0;
        power.reset();
    }
    if (tgtChannel != curChannel)
    {
        curChannel = tgtChannel;
        head.setChannel (curChannel);
        power.prepare (fs, curChannel);
        os[curQuality].reset();
    }
    if (tgtPedal != curPedal)
    {
        curPedal = tgtPedal;
        pedals.setType (curPedal);
        pedals.reset();
    }
    if (tgtCab != curCab)
    {
        curCab = tgtCab;
        cab.setType (curCab);
        cab.reset();
    }
}

void AmpProcessor::controlTick() noexcept
{
    readParams();
    for (Smooth* s : { &sIn, &sOut, &sGateThr, &sCompAmt, &sCompMix, &sWahMix, &sPedDrive, &sPedTone, &sPedLevel, &sGain, &sBass,
                       &sMid, &sTreble, &sPresence, &sMaster, &sSag, &sMicPos, &sMicDist, &sTuner })
        s->tick();

    // wah position: pedal / MIDI follow the control, Auto follows the input level
    double wp = wahBase01;
    if (wahModeNow == kWahMidi)
    {
        const float m = midiWah.load();
        wp = m >= 0.0f ? (double) m : wahBase01;
    }
    else if (wahModeNow == kWahAuto)
        wp = std::clamp (0.35 * wahBase01 + wah.getEnvelopeNorm() * (0.2 + 1.3 * wahSens01), 0.0, 1.0);
    sWahPos.t = wp;
    sWahPos.tick();
    wahOn = sWahMix.v > 0.0 || sWahMix.t > 0.0;
    wah.setPosition (sWahPos.v);
    wahShown.store ((float) sWahPos.v);
    comp.setAmount (sCompAmt.v);
    gate.setThresholdDb (sGateThr.v);

    const bool tunerNow = raw.tunerOn->load() > 0.5f;
    if (tunerNow && ! tunerActive)
        pitch.reset();
    if (! tunerNow && tunerActive)
    {
        tunerHz.store (0.0f);
        tunerVoiced.store (false);
    }
    tunerActive = tunerNow;

    // switching: fade out, switch while silent, fade in
    if (fadePhase == 0 && switchPending())
    {
        if (freshStart) // nothing has been heard yet: the first settings of a session apply at once
            applySwitch();
        else
            fadePhase = 1;
    }
    freshStart = false;
    if (fadePhase == 1 && fadeEnd <= 0.0)
    {
        applySwitch();
        fadePhase = 3;
        holdTicks = holdTicksMax;
    }
    fadeStart = fadeEnd;
    if (fadePhase == 1)
        fadeEnd = std::max (0.0, fadeEnd - fadeStep);
    else if (fadePhase == 3)
    {
        if (--holdTicks <= 0) // the new settings run silently for a few milliseconds before the fade in
            fadePhase = 2;
    }
    else if (fadePhase == 2)
    {
        fadeEnd = std::min (1.0, fadeEnd + fadeStep);
        if (fadeEnd >= 1.0)
            fadePhase = 0;
    }

    HeadControls hc;
    hc.gain = sGain.v;
    hc.bass = sBass.v;
    hc.mid = sMid.v;
    hc.treble = sTreble.v;
    hc.master = sMaster.v;
    hc.sag = sSag.v;
    hc.bright = brightOn;
    head.tick (hc);
    pedals.set (sPedDrive.v, sPedTone.v, sPedLevel.v);
    cab.setMic (sMicPos.v, sMicDist.v);

    inStart = inEnd;
    inEnd = sIn.v;
    outStart = outEnd;
    outEnd = fadeEnd * sTuner.v * sOut.v;
}

void AmpProcessor::processMidi (const juce::MidiBuffer& midi) noexcept
{
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isController() && (m.getControllerNumber() == 11 || m.getControllerNumber() == 4))
            midiWah.store ((float) m.getControllerValue() / 127.0f);
    }
}

// ------------------------------------------------------------------------------------------ process
void AmpProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2 || maxBlock <= 0)
        return;
    const int n = buffer.getNumSamples();
    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);
    peakIn = peakOut = 0.0;

    int pos = 0;
    while (pos < n)
    {
        const int len = std::min (n - pos, kGrid - gridPos);
        if (gridPos == 0)
            controlTick();
        processChunk (left + pos, right + pos, len);
        gridPos += len;
        if (gridPos >= kGrid)
            gridPos = 0;
        pos += len;
    }

    meters.holdMax (kMeterIn, (float) dsp::gainToDb (peakIn));
    meters.holdMax (kMeterOut, (float) dsp::gainToDb (peakOut));
}

void AmpProcessor::processChunk (float* left, float* right, int len) noexcept
{
    const double inStep = (inEnd - inStart) / (double) kGrid;
    const double invGrid = 1.0 / (double) kGrid;

    // ---- base rate: input, gate, compressor, wah
    const bool compRun = sCompMix.v > 0.0 || sCompMix.t > 0.0;
    if (! compRun)
        comp.reset();
    if (! wahOn)
        wah.reset();
    for (int i = 0; i < len; ++i)
    {
        const double l = finiteOr ((double) left[i]), r = finiteOr ((double) right[i]);
        const double mono = 0.5 * (l + r);
        if (tunerActive && pitch.push (mono))
        {
            const auto& res = pitch.get();
            tunerHz.store ((float) res.hz);
            tunerClarity.store ((float) res.clarity);
            tunerVoiced.store (res.voiced);
        }
        double x = std::clamp (mono * (inStart + inStep * (double) (gridPos + i + 1)), -64.0, 64.0);
        peakIn = std::max (peakIn, std::abs (x));
        x = gate.process (x, gateEngaged);
        if (compRun)
        {
            const double c = comp.process (x);
            x += sCompMix.v * (c - x);
        }
        if (wahOn)
        {
            wah.trackEnvelope (x);
            const double w = wah.process (x);
            x += sWahMix.v * (w - x);
        }
        pre[i] = (float) x;
    }

    // ---- oversampled: pedal and head
    const int factor = 2 << curQuality;
    float* chans[1] = { pre };
    juce::dsp::AudioBlock<float> block (chans, 1, (size_t) len);
    auto up = os[curQuality].upsample (block);
    float* u = up.getChannelPointer (0);
    const int total = len * factor;
    for (int j = 0; j < total; ++j)
    {
        const double y = head.process (pedals.process ((double) u[j]));
        u[j] = (float) y;
        if ((j % factor) == factor - 1)
            load[j / factor] = head.getSupplyLoad();
    }
    os[curQuality].downsample (block);

    // ---- base rate: padding (constant latency), power amp aftermath, cabinet, output
    const double presence01 = sPresence.v * 0.1;
    for (int i = 0; i < len; ++i)
    {
        padLine[padPos & 31] = (double) pre[i];
        const double y = padLine[(padPos - padLen) & 31];
        ++padPos;
        cabIn[i] = (float) power.process (y, presence01, load[i]);
    }
    cab.process (cabIn, cabOut, len);

    bool bad = false;
    for (int i = 0; i < len; ++i)
    {
        const double g = outStart + (outEnd - outStart) * (double) (gridPos + i + 1) * invGrid;
        const double o = (double) cabOut[i] * g;
        if (! std::isfinite (o))
        {
            bad = true;
            break;
        }
        const float f = (float) std::clamp (o, -kOutputLimit, kOutputLimit);
        left[i] = f;
        right[i] = f;
        peakOut = std::max (peakOut, (double) std::abs (f));
    }
    if (bad)
    {
        for (int i = 0; i < len; ++i)
            left[i] = right[i] = 0.0f;
        resetAll();
    }
}
} // namespace ofx::amp
