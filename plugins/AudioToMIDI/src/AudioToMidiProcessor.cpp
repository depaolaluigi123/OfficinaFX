#include "AudioToMidiProcessor.h"

#include "AudioToMidiEditor.h"
#include "AudioToMidiPresets.h"
#include "AudioToMidiStrings.h"

#include <ofx/dsp/Math.h>

#include <algorithm>
#include <cmath>

namespace ofx::a2m
{
using namespace core;
using Poly = dsp::PolyPitchDetector;

namespace
{
    // seconds listened after an attack before a note is named
    constexpr double kLiveWait = 0.045, kLiveBassExtra = 0.025, kStudioWait = 0.4;
    constexpr double kTakeSeconds = 600.0;
    constexpr double kGrid[8] = { 0.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    constexpr const char* kOrder[25] = { ids::mode, ids::instrument, ids::rangeLow, ids::rangeHigh, ids::response, ids::sensitivity,
                                         ids::gate, ids::minLength, ids::retrigger, ids::maxNotes, ids::release,
                                         ids::velocityMode, ids::fixedVelocity, ids::velocityCurve, ids::dynamics, ids::octave,
                                         ids::semitone, ids::channel, ids::bend, ids::bendRange, ids::quantise, ids::strength,
                                         ids::tuning, ids::audio, ids::midiTiming };

    juce::String noteText (float v, int)
    {
        const int n = juce::roundToInt (v);
        if (n <= kRangeAuto)
            return "Auto";
        static constexpr const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (names[n % 12]) + juce::String (n / 12 - 1);
    }

    float noteParse (const juce::String& text)
    {
        const auto t = text.trim();
        if (t.startsWithIgnoreCase ("a") && t.startsWithIgnoreCase ("auto"))
            return (float) kRangeAuto;
        for (int n = kRangeAuto + 1; n <= kRangeMax; ++n)
            if (noteText ((float) n, 0).equalsIgnoreCase (t))
                return (float) n;
        return (float) t.getIntValue();
    }
} // namespace

juce::AudioProcessor::BusesProperties AudioToMidiProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

juce::AudioProcessorValueTreeState::ParameterLayout AudioToMidiProcessor::createLayout()
{
    APVTS::ParameterLayout l;
    l.add (makeChoice (ids::mode, "Mode", { "Mono", "Poly" }, kPoly));
    l.add (makeChoice (ids::instrument, "Instrument", { "Guitar", "Bass" }, kGuitar));
    l.add (makeFloat (ids::rangeLow, "Lowest Note", linearRange ((float) kRangeAuto, (float) kRangeMax, 1.0f), (float) kRangeAuto, {}, 0, noteText, noteParse));
    l.add (makeFloat (ids::rangeHigh, "Highest Note", linearRange ((float) kRangeAuto, (float) kRangeMax, 1.0f), (float) kRangeAuto, {}, 0, noteText, noteParse));
    l.add (makeChoice (ids::response, "Response", { "Live", "Studio" }, kLive));
    l.add (makeFloat (ids::sensitivity, "Sensitivity", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::gate, "Noise Gate", linearRange (-80.0f, -20.0f, 0.5f), -60.0f, "dB", 1));
    l.add (makeFloat (ids::minLength, "Minimum Length", linearRange (0.0f, 250.0f, 1.0f), 30.0f, "ms", 0));
    l.add (makeFloat (ids::retrigger, "Retrigger", linearRange (0.0f, 100.0f, 1.0f), 50.0f, "%", 0));
    l.add (makeFloat (ids::maxNotes, "Max Notes", linearRange (1.0f, 6.0f, 1.0f), 6.0f, {}, 0));
    l.add (makeFloat (ids::release, "Release Level", linearRange (12.0f, 60.0f, 1.0f), 34.0f, "dB", 0));
    l.add (makeChoice (ids::velocityMode, "Velocity", { "Dynamic", "Fixed" }, 0));
    l.add (makeFloat (ids::fixedVelocity, "Fixed Velocity", linearRange (1.0f, 127.0f, 1.0f), 100.0f, {}, 0));
    l.add (makeFloat (ids::velocityCurve, "Velocity Curve", linearRange (-100.0f, 100.0f, 1.0f), 0.0f, "%", 0));
    l.add (makeFloat (ids::dynamics, "Velocity Dynamics", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeFloat (ids::octave, "Octave", linearRange (-2.0f, 2.0f, 1.0f), 0.0f, {}, 0));
    l.add (makeFloat (ids::semitone, "Semitones", linearRange (-12.0f, 12.0f, 1.0f), 0.0f, "st", 0));
    juce::StringArray channels;
    for (int i = 1; i <= 16; ++i)
        channels.add (juce::String (i));
    channels.add ("Per voice");
    l.add (makeChoice (ids::channel, "MIDI Channel", channels, 0));
    l.add (makeBool (ids::bend, "Pitch Bend", false));
    l.add (makeFloat (ids::bendRange, "Bend Range", linearRange (1.0f, 24.0f, 1.0f), 2.0f, "st", 0));
    l.add (makeChoice (ids::quantise, "Quantise", { "Off", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 0));
    l.add (makeFloat (ids::strength, "Quantise Strength", linearRange (0.0f, 100.0f, 1.0f), 100.0f, "%", 0));
    l.add (makeFloat (ids::tuning, "Tuning A4", linearRange (430.0f, 450.0f, 0.1f), 440.0f, "Hz", 1));
    l.add (makeChoice (ids::audio, "Audio", { "Pass", "Mute" }, 0));
    l.add (makeChoice (ids::midiTiming, "MIDI Timing", { "Auto", "Standard", "Early" }, kTimingAuto));
    return l;
}

AudioToMidiProcessor::AudioToMidiProcessor()
    : OfxProcessor (makeBuses(), "AudioToMIDI", createLayout()),
      presets (apvts, "AudioToMIDI", makeFactoryPresets())
{
    registerStrings();
    hostSendsLate = juce::PluginHostType().isReaper() && wrapperType == wrapperType_VST3;
    for (int i = 0; i < 25; ++i)
        raw[i] = apvts.getRawParameterValue (kOrder[i]);
    output.reset();
}

AudioToMidiProcessor::~AudioToMidiProcessor()
{
    cancelPendingUpdate();
}

juce::AudioProcessorEditor* AudioToMidiProcessor::createEditor()
{
    return new AudioToMidiEditor (*this);
}

AudioToMidiProcessor::Values AudioToMidiProcessor::read() const noexcept
{
    auto f = [this] (int i) { return (double) raw[i]->load(); };
    auto n = [this] (int i) { return juce::roundToInt (raw[i]->load()); };
    Values v;
    v.mode = n (0);
    v.instrument = juce::jlimit (0, 1, n (1));
    v.rangeLow = n (2);
    v.rangeHigh = n (3);
    v.response = juce::jlimit (0, 1, n (4));
    v.sensitivity = f (5) / 100.0;
    v.gate = f (6);
    v.minLength = f (7) / 1000.0;
    v.retrigger = f (8) / 100.0;
    v.maxNotes = n (9);
    v.release = f (10);
    v.velocityMode = n (11);
    v.fixedVelocity = n (12);
    v.curve = f (13) / 100.0;
    v.dynamics = f (14) / 100.0;
    v.octave = n (15);
    v.semitone = n (16);
    v.channel = n (17);
    v.bend = n (18) != 0;
    v.bendRange = n (19);
    v.tuning = f (22);
    v.mute = n (23) != 0;
    v.midiTiming = n (24);
    return v;
}

int AudioToMidiProcessor::latencyFor (const Values& v) const noexcept
{
    // Live adds none: the audio goes straight through and the notes follow it as soon as they are known
    return v.response == kLive ? 0 : poly[v.instrument].latencySamplesFor (lookAheadFor (v));
}

double AudioToMidiProcessor::lookAheadFor (const Values& v) const noexcept
{
    if (v.response == kStudio)
        return kStudioWait;
    return kLiveWait + (v.instrument == kBass ? kLiveBassExtra : 0.0);
}

int AudioToMidiProcessor::midiShift() const noexcept
{
    const bool early = values.midiTiming == kTimingEarly || (values.midiTiming == kTimingAuto && hostSendsLate);
    return early ? getLatencySamples() : 0;
}

void AudioToMidiProcessor::applySettings (const Values& v) noexcept
{
    const bool bass = v.instrument == kBass;
    const int lowest = bass ? 26 : 38, highest = bass ? 67 : 88;
    const int low = v.rangeLow > kRangeAuto ? v.rangeLow : lowest;
    const int high = v.rangeHigh > kRangeAuto ? v.rangeHigh : highest;
    const double wait = lookAheadFor (v);

    auto& p = poly[v.instrument];
    p.setSensitivity (v.sensitivity);
    p.setGateDb (v.gate);
    p.setRetriggerSensitivity (v.retrigger);
    p.setReleaseDb (v.release);
    p.setTuningA4 (v.tuning);
    p.setLookAheadSeconds (wait);
    p.setMaxNotes (v.mode == kMono ? 1 : bass ? std::min (4, v.maxNotes) : v.maxNotes);
    p.setNoteRange (low, high);

    MonoNoteTracker::Settings m;
    m.a4 = v.tuning;
    m.gateDb = v.gate;
    m.releaseDb = v.release;
    m.sensitivity = v.sensitivity;
    m.retrigger = v.retrigger;
    m.wait = std::min (wait, 0.05);
    m.low = std::max (low, lowest);
    m.high = std::min (high, highest);
    m.bend = v.bend;
    m.bendRange = v.bendRange;
    mono[v.instrument].setSettings (m);
}

void AudioToMidiProcessor::restartTrackers() noexcept
{
    for (auto& p : poly)
        p.reset();
    for (auto& m : mono)
        m.reset();
    trackerStart = now;
}

void AudioToMidiProcessor::forget() noexcept
{
    for (auto& h : held)
        h = Held {};
    freeAt.fill (0);
}

void AudioToMidiProcessor::prepareDsp (double sampleRate, int)
{
    fs = sampleRate;
    for (int i = 0; i < 2; ++i)
    {
        Poly::Config c;
        c.instrument = i == kBass ? Poly::Instrument::Bass : Poly::Instrument::Guitar;
        poly[i].prepare (fs, c);
        mono[i].prepare (fs, i == kBass);
    }
    const int size = juce::nextPowerOfTwo ((int) (0.6 * fs) + 16);
    for (auto& d : delay)
        d.assign ((size_t) size, 0.0f);
    delayMask = size - 1;
    delayPos = 0;

    values = read();
    applySettings (values);
    latency = latencyFor (values);
    pendingLatency.store (latency);
    setLatencySamples (latency);
    muteGain = values.mute ? 0.0 : 1.0;

    // notes that were on when the host stopped are ended at the start of the first block
    flushRequested = output.anythingOn();
    // the clock of the messages restarts with `now`: without this the order kept by the output would push every
    // message of the new run to where the old one ended
    output.rewind();
    now = 0;
    bendCounter = 0;
    restartTrackers();
    restartRequested = false;
    forget();
    take.clear (0);
    wasPlaying = false;
    heardCents = 0.0;
    uiRate.store (fs);
    uiTime.store (0);
    uiHeard.store (values.tuning);
    uiNotes[0].store (0);
    uiNotes[1].store (0);
}

void AudioToMidiProcessor::onHostReset() noexcept
{
    for (auto& d : delay)
        std::fill (d.begin(), d.end(), 0.0f);
    flushRequested = true;
    restartRequested = true;
}

void AudioToMidiProcessor::handleAsyncUpdate()
{
    setLatencySamples (pendingLatency.load());
}

int AudioToMidiProcessor::velocityFor (float heard) const noexcept
{
    if (values.velocityMode != 0)
        return juce::jlimit (1, 127, values.fixedVelocity);
    const double shaped = std::pow (juce::jlimit (0.0, 1.0, (double) heard), std::pow (2.0, -1.5 * values.curve));
    return juce::jlimit (1, 127, juce::roundToInt (100.0 + values.dynamics * (127.0 * shaped - 100.0)));
}

void AudioToMidiProcessor::sendBend (Held& h, double semitones, std::int64_t time) noexcept
{
    const int v = juce::jlimit (0, 16383, juce::roundToInt (8192.0 + 8192.0 * semitones / values.bendRange));
    const auto at = std::max (time, h.onTime);
    output.add (at, at - latency, 0xe0 | h.channel, v & 127, v >> 7);
    h.bend = v;
}

void AudioToMidiProcessor::noteOff (int source, std::int64_t time, std::int64_t takeTime) noexcept
{
    auto& h = held[(size_t) source];
    if (! h.active)
        return;
    const auto at = std::max (time, h.onTime + std::max<std::int64_t> (1, (std::int64_t) (values.minLength * fs)));
    output.add (at, takeTime + (at - time), 0x80 | h.channel, h.out, 0);
    h.active = false;
    if (h.channel < kVoiceChannels)
        freeAt[(size_t) h.channel] = at;
}

void AudioToMidiProcessor::noteOn (const Poly::NoteEvent& e, std::int64_t time, std::int64_t takeTime) noexcept
{
    const int source = juce::jlimit (0, 127, e.note);
    noteOff (source, time, takeTime);
    const int out = source + 12 * values.octave + values.semitone;
    if (out < 0 || out > 127)
        return;

    int channel = juce::jlimit (0, 15, values.channel);
    if (values.channel == kChannelPerVoice)
    {
        std::array<bool, kVoiceChannels> busy {};
        for (const auto& h : held)
            if (h.active && h.channel < kVoiceChannels)
                busy[(size_t) h.channel] = true;
        channel = -1;
        for (int c = 0; c < kVoiceChannels; ++c) // the first free one that has finished, else the one that ends first
            if (! busy[(size_t) c])
            {
                if (freeAt[(size_t) c] <= time)
                {
                    channel = c;
                    break;
                }
                if (channel < 0 || freeAt[(size_t) c] < freeAt[(size_t) channel])
                    channel = c;
            }
        if (channel < 0) // all six in use: the oldest gives way
        {
            int oldest = -1;
            for (int n = 0; n < 128; ++n)
                if (held[(size_t) n].active && (oldest < 0 || held[(size_t) n].onTime < held[(size_t) oldest].onTime))
                    oldest = n;
            channel = held[(size_t) oldest].channel;
            auto& h = held[(size_t) oldest];
            output.add (time, takeTime, 0x80 | h.channel, h.out, 0);
            h.active = false;
        }
    }

    auto& h = held[(size_t) source];
    h.active = true;
    h.out = out;
    h.channel = channel;
    h.onTime = time;
    h.bend = 8192;
    output.hurryOff (channel, out, time);
    if (usesBend())
    {
        if (output.needsBendRange (channel, values.bendRange))
            for (const auto& [controller, value] : { std::pair { 101, 0 }, std::pair { 100, 0 }, std::pair { 6, values.bendRange },
                                                     std::pair { 38, 0 }, std::pair { 101, 127 }, std::pair { 100, 127 } })
                output.add (time, takeTime, 0xb0 | channel, controller, value);
        sendBend (h, e.cents / 100.0, time);
    }
    output.add (time, takeTime, 0x90 | channel, out, velocityFor (e.velocity));
    freeAt[(size_t) std::min (channel, kVoiceChannels - 1)] = time;

    heardCents += 0.15 * (juce::jlimit (-50.0, 50.0, (double) e.cents) - heardCents);
    uiHeard.store (values.tuning * std::pow (2.0, heardCents / 1200.0));
}

void AudioToMidiProcessor::handle (const Poly::NoteEvent& e, std::int64_t current) noexcept
{
    // where the event belongs on the input, and when it is sent: after the compensated latency, or (Live) at once.
    // The take keeps the true place either way
    const auto onInput = trackerStart + e.sample;
    const auto send = values.response == kLive ? current : onInput + latency;
    if (e.on)
        noteOn (e, send, onInput);
    else
        noteOff (juce::jlimit (0, 127, e.note), send, onInput);
}

void AudioToMidiProcessor::processDsp (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0)
        return;

    const auto v = read();
    // changes that would leave notes hanging or misnamed end everything that is on
    const bool trackerChange = v.mode != values.mode || v.instrument != values.instrument;
    const bool mappingChange = v.octave != values.octave || v.semitone != values.semitone || v.channel != values.channel
                               || v.bend != values.bend || v.bendRange != values.bendRange || v.response != values.response
                               || v.midiTiming != values.midiTiming;
    values = v;
    if (trackerChange || mappingChange)
    {
        flushRequested = true;
        restartRequested = true;
    }
    if (restartRequested)
    {
        restartTrackers();
        restartRequested = false;
        forget();
    }
    applySettings (values);
    const int wanted = latencyFor (values);
    if (wanted != latency)
    {
        latency = wanted;
        pendingLatency.store (latency);
        triggerAsyncUpdate();
    }

    float* left = buffer.getWritePointer (0);
    float* right = buffer.getWritePointer (1);
    const bool sum = isMonoOn();
    const double muteTarget = values.mute ? 0.0 : 1.0;
    const double muteStep = 1.0 / (0.01 * fs);
    float peak = 0.0f;

    auto& p = poly[values.instrument];
    auto& m = mono[values.instrument];
    Poly::NoteEvent e;

    for (int i = 0; i < n; ++i)
    {
        const float l = std::isfinite (left[i]) ? juce::jlimit (-32.0f, 32.0f, left[i]) : 0.0f;
        const float r = std::isfinite (right[i]) ? juce::jlimit (-32.0f, 32.0f, right[i]) : 0.0f;
        const float x = 0.5f * (l + r);
        peak = std::max ({ peak, std::abs (l), std::abs (r) });
        const std::int64_t absolute = now + i;

        if (values.mode == kPoly || ! usesBend())
        {
            p.push (&x, 1);
            while (p.popEvent (e))
                handle (e, absolute);
            if (++bendCounter >= (int) (0.01 * fs))
            {
                bendCounter = 0;
                if (usesBend())
                    for (const auto& note : p.notes())
                    {
                        auto& h = held[(size_t) note.note];
                        const double semis = 69.0 + 12.0 * std::log2 (std::max (1.0f, note.hz) / values.tuning) - note.note;
                        const int bend = juce::jlimit (0, 16383, juce::roundToInt (8192.0 + 8192.0 * semis / values.bendRange));
                        if (h.active && std::abs (bend - h.bend) * values.bendRange > 160) // 2 cents
                            sendBend (h, semis, std::max (absolute, absolute + latency - (std::int64_t) (0.07 * fs)));
                    }
            }
        }
        else
        {
            const bool measured = m.push (x);
            while (m.popEvent (e))
                handle (e, absolute);
            if (measured && usesBend() && m.sounding())
            {
                auto& h = held[(size_t) m.currentNote()];
                const int bend = juce::jlimit (0, 16383, juce::roundToInt (8192.0 + 8192.0 * m.deviation() / values.bendRange));
                if (h.active && std::abs (bend - h.bend) * values.bendRange > 80) // 1 cent
                    sendBend (h, m.deviation(), std::max (absolute, absolute + latency - m.measurementDelay()));
            }
        }

        delay[0][(size_t) delayPos] = l;
        delay[1][(size_t) delayPos] = r;
        const int from = (delayPos - latency) & delayMask;
        double ol = delay[0][(size_t) from], orr = delay[1][(size_t) from];
        delayPos = (delayPos + 1) & delayMask;
        if (sum)
            ol = orr = 0.5 * (ol + orr);
        if (muteGain != muteTarget)
            muteGain = muteGain < muteTarget ? std::min (muteTarget, muteGain + muteStep)
                                             : std::max (muteTarget, muteGain - muteStep);
        left[i] = (float) (ol * muteGain);
        right[i] = (float) (orr * muteGain);
    }
    meters.holdMax (kMeterIn, (float) dsp::gainToDb (peak));
}

void AudioToMidiProcessor::writeMidi (juce::MidiBuffer& midi, int numSamples, bool bypassed) noexcept
{
    bool playing = false;
    double ppq = 0.0, barStart = 0.0;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            playing = pos->getIsPlaying();
            if (const auto bpm = pos->getBpm(); bpm && *bpm > 1.0)
                hostBpm.store (*bpm);
            ppq = pos->getPpqPosition().orFallback (0.0);
            barStart = pos->getPpqPositionOfLastBarStart().orFallback (0.0);
            if (const auto signature = pos->getTimeSignature())
            {
                takeNumerator.store (signature->numerator);
                takeDenominator.store (signature->denominator);
            }
        }

    const bool cleared = clearRequested.exchange (false);
    if ((playing && ! wasPlaying) || cleared)
    {
        take.clear (now);
        takeBpm.store (hostBpm.load());
        takeOffset.store (playing ? std::max (0.0, ppq - barStart) : 0.0);
    }
    else if (take.count() == 0 || ! playing)
        takeBpm.store (hostBpm.load());
    wasPlaying = playing;

    if (flushRequested || (bypassed && output.anythingOn()))
    {
        output.flush (midi, now, now - latency, take, midiShift());
        forget();
        flushRequested = false;
        if (bypassed)
            restartRequested = true;
        // notes found in this same block were thrown away with the queue
    }
    if (bypassed)
        restartRequested = true;
    else
        output.write (midi, now, numSamples, take, midiShift());

    now += numSamples;
    uiTime.store (now);

    std::uint64_t bits[2] = {};
    if (! bypassed)
        for (const auto& h : held)
            if (h.active)
                bits[(h.out >> 6) & 1] |= std::uint64_t (1) << (h.out & 63);
    uiNotes[0].store (bits[0]);
    uiNotes[1].store (bits[1]);
}

juce::MidiFile AudioToMidiProcessor::createMidiFile() const
{
    ExportSettings s;
    s.sampleRate = uiRate.load();
    s.end = std::max<std::int64_t> (0, uiTime.load() - getLatencySamples());
    const auto oldest = s.end - (std::int64_t) (kTakeSeconds * s.sampleRate);
    s.start = std::max (take.start(), oldest);
    s.bpm = takeBpm.load();
    s.offsetQuarters = take.start() >= oldest ? takeOffset.load() : 0.0;
    s.numerator = takeNumerator.load();
    s.denominator = takeDenominator.load();
    s.gridQuarters = kGrid[juce::jlimit (0, 7, juce::roundToInt (raw[20]->load()))];
    s.strength = raw[21]->load() / 100.0;
    return makeMidiFile (take.read (oldest), s);
}

bool AudioToMidiProcessor::writeMidiFile (const juce::File& file) const
{
    const auto midi = createMidiFile();
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::FileOutputStream stream (file);
    return stream.openedOk() && midi.writeTo (stream, 0);
}
} // namespace ofx::a2m
