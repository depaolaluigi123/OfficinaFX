// OfficinaFX Synth - voices, MIDI, modulation and the block loop. GPLv3.
#pragma once

#include "Arpeggiator.h"
#include "Effects.h"
#include "Voice.h"

#include <ofx/dsp/TempoSync.h>

#include <array>
#include <atomic>
#include <memory>

namespace ofx::synth
{
/** One channel voice message, at a sample of the block. */
struct MidiEvent
{
    int offset = 0;
    std::uint8_t status = 0, data1 = 0, data2 = 0;
};

/** The instrument. No allocation after prepare(). Parameters are plain values (choices as their index),
    written by the owner into params() before render(). */
class Engine : private Arpeggiator::Sink
{
public:
    static constexpr int kControl = 16; ///< samples between two updates of the modulation

    void prepare (double sampleRate);
    void reset() noexcept;

    float* params() noexcept { return p; }
    /** Applies a message now (also used while the plugin is bypassed). */
    void handle (const MidiEvent&) noexcept;
    /** l and r hold the input on entry and the sound on return. Events are sorted by offset. */
    void render (float* l, float* r, int n, const MidiEvent* events, int numEvents, const dsp::HostTempo&) noexcept;

    int activeVoices() const noexcept;
    bool asleep() const noexcept { return sleeping; }
    const Voice& voice (int i) const noexcept { return voices[(size_t) i]; }
    /** Notes heard now, for the keyboard of the editor (any thread). */
    bool isSounding (int note) const noexcept { return shown[(size_t) note].load (std::memory_order_relaxed) != 0; }

private:
    void arpOn (int channel, int note, float velocity) noexcept override { play (channel, note, velocity); }
    void arpOff (int channel, int note) noexcept override
    {
        // the pedal does not hold the steps of the arpeggiator
        const bool down = pedal[(size_t) channel];
        pedal[(size_t) channel] = false;
        release (channel, note);
        pedal[(size_t) channel] = down;
    }

    int choice (int index) const noexcept { return (int) (p[index] + 0.5f); }
    bool flag (int index) const noexcept { return p[index] > 0.5f; }

    void apply() noexcept;
    void play (int channel, int note, float velocity) noexcept;
    void release (int channel, int note) noexcept;
    void playMono (bool newKey) noexcept;
    void releaseAll() noexcept;
    void soundOff() noexcept;
    void pedalUp (int channel) noexcept;
    void startVoice (Voice&, const NoteStart&) noexcept;
    void stealVoice (Voice&, const NoteStart&) noexcept;
    void endKey (Voice&) noexcept;
    void gateOff (Voice&) noexcept;
    void gateOn (Voice&) noexcept;

    void control (Voice&, bool snap) noexcept;
    void renderVoice (Voice&, double* l, double* r, int n) noexcept;
    void renderCore (Voice&, double* l, double* r, int n, int fadeFrom) noexcept;
    void globalControl() noexcept;
    void modulate (const double* source, double* dest) const noexcept;
    double lfoRate (int index, double mod) const noexcept;
    bool keysHeld() const noexcept;

    double fs = 44100.0;
    float p[kNumParams] = {};
    std::array<Voice, kMaxVoices> voices;
    Arpeggiator arp;
    Effects fx;
    EnvShape envShape[kEnvCount];
    dsp::HostTempo tempo;
    double blockPpq = 0.0;
    int blockPos = 0;

    // MIDI state
    std::array<double, 16> bend {}, pressure {}, wheel {};
    std::array<bool, 16> pedal {};
    std::array<std::array<float, 128>, 16> polyPressure {};
    struct Key
    {
        int channel = 0, note = 0;
        float velocity = 0.0f;
        bool down = false;
    };
    static constexpr int kMaxKeys = 32;
    Key keys[kMaxKeys];
    int numKeys = 0;
    std::uint64_t ages = 0, counter = 0;
    double lastPitch = -1.0;
    std::uint32_t seed = 0x1234567u;
    bool arpRunning = false;
    int lastMode = -1;

    // modulation shared by all voices
    LfoState globalLfo[kLfoCount];
    double globalRate[kLfoCount] = {}, lastSource[kNumSources] = {};
    FxModulation fxMod;

    // output
    VoiceFilter inputFilter;
    double volume = 0.0, volumeTarget = 0.0;
    bool sleeping = true, killing = false, firstBlock = true, needsControl = false;
    double killGain = 1.0;
    int quiet = 0;
    std::array<std::atomic<std::uint8_t>, 128> shown {};
};
} // namespace ofx::synth
