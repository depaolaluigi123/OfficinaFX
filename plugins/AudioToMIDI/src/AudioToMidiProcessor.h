// OfficinaFX - Audio to MIDI: processor. GPLv3.
#pragma once

#include "AudioToMidiIds.h"
#include "MidiExport.h"
#include "MonoNoteTracker.h"
#include "NoteOutput.h"
#include "Take.h"

#include <ofx/core/OfxProcessor.h>
#include <ofx/core/PresetManager.h>
#include <ofx/dsp/PolyPitchDetector.h>

#include <atomic>

namespace ofx::a2m
{
/** Listens to (L+R)/2 and writes what is played as MIDI. The audio passes (or is muted) delayed by the reported
    latency; every event is put at its true onset or end plus that latency, so that after the host's delay
    compensation the notes sit on the attacks. */
class AudioToMidiProcessor : public core::OfxProcessor, private juce::AsyncUpdater
{
public:
    AudioToMidiProcessor();
    ~AudioToMidiProcessor() override;

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    core::PresetManager& getPresets() noexcept override { return presets; }
    bool producesMidi() const override { return true; }

    // for the editor (any thread)
    const Take& getTake() const noexcept { return take; }
    void clearTake() noexcept { clearRequested.store (true); }
    std::int64_t getTime() const noexcept { return uiTime.load(); }
    double getRate() const noexcept { return uiRate.load(); }
    bool isSounding (int note) const noexcept { return (uiNotes[(note >> 6) & 1].load() >> (note & 63)) & 1u; }
    /** The player's A4 as heard from the last notes (the reference itself until something was played). */
    double getHeardTuning() const noexcept { return uiHeard.load(); }
    /** The last take as a MIDI file, quantised as set. Not on the audio thread. */
    juce::MidiFile createMidiFile() const;
    bool writeMidiFile (const juce::File& file) const;

protected:
    void prepareDsp (double sampleRate, int maxBlockSize) override;
    void processDsp (juce::AudioBuffer<float>& buffer) override;
    void writeMidi (juce::MidiBuffer& midi, int numSamples, bool bypassed) noexcept override;
    void onHostReset() noexcept override;

private:
    static BusesProperties makeBuses();
    static APVTS::ParameterLayout createLayout();
    void handleAsyncUpdate() override;

    struct Values
    {
        int mode = kPoly, instrument = kGuitar, rangeLow = kRangeAuto, rangeHigh = kRangeAuto, response = kLive, midiTiming = kTimingAuto,
            maxNotes = 6, velocityMode = 0, fixedVelocity = 100, octave = 0, semitone = 0, channel = 0, bendRange = 2;
        double sensitivity = 0.5, gate = -60.0, minLength = 0.03, retrigger = 0.5, release = 34.0, curve = 0.0,
               dynamics = 1.0, tuning = 440.0;
        bool bend = false, mute = false;
    };

    struct Held
    {
        bool active = false;
        int out = 0, channel = 0, bend = 8192;
        std::int64_t onTime = 0;
    };

    Values read() const noexcept;
    void applySettings (const Values& v) noexcept;
    void restartTrackers() noexcept;
    void forget() noexcept;
    void handle (const dsp::PolyPitchDetector::NoteEvent& e, std::int64_t now) noexcept;
    /** How far the events are moved ahead of where they belong, for a host that sends them late by its latency. */
    int midiShift() const noexcept;
    void noteOn (const dsp::PolyPitchDetector::NoteEvent& e, std::int64_t time, std::int64_t takeTime) noexcept;
    void noteOff (int source, std::int64_t time, std::int64_t takeTime) noexcept;
    void sendBend (Held& h, double semitones, std::int64_t time) noexcept;
    double lookAheadFor (const Values& v) const noexcept;
    int velocityFor (float heard) const noexcept;
    int latencyFor (const Values& v) const noexcept;
    bool usesBend() const noexcept { return values.bend && (values.mode == kMono || values.channel == kChannelPerVoice); }

    std::atomic<float>* raw[25] = {};
    Values values;

    dsp::PolyPitchDetector poly[2];
    MonoNoteTracker mono[2];
    NoteOutput output;
    Take take;

    std::array<Held, 128> held {};
    std::array<std::int64_t, kVoiceChannels> freeAt {};
    double fs = 48000.0;
    bool hostSendsLate = false; // Reaper delays the MIDI of a VST3 plugin by its latency
    std::int64_t now = 0, trackerStart = 0;
    int latency = 0, bendCounter = 0;
    bool flushRequested = false, restartRequested = false, wasPlaying = false;
    std::atomic<int> pendingLatency { 0 };

    std::vector<float> delay[2];
    int delayMask = 0, delayPos = 0;
    double muteGain = 1.0;

    // take information (written by the audio thread, read when exporting)
    std::atomic<double> hostBpm { 120.0 }, takeBpm { 120.0 }, takeOffset { 0.0 };
    std::atomic<int> takeNumerator { 4 }, takeDenominator { 4 };
    std::atomic<bool> clearRequested { false };

    std::atomic<std::int64_t> uiTime { 0 };
    std::atomic<double> uiRate { 48000.0 }, uiHeard { 440.0 };
    std::atomic<std::uint64_t> uiNotes[2] = {};
    double heardCents = 0.0;

    core::PresetManager presets;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioToMidiProcessor)
};
} // namespace ofx::a2m
