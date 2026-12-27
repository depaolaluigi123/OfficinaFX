// OfficinaFX Synth - the state of one voice. GPLv3.
#pragma once

#include "Oscillator.h"

namespace ofx::synth
{
struct NoteStart
{
    int channel = 0, note = 60;
    float velocity = 0.8f;
    double from = 60.0, glideSamples = 0.0; ///< the pitch it slides from
    bool released = false;                  ///< let go before it could start (stolen voice)
};

/** A gain that moves in a straight line to its next value. */
struct Ramp
{
    float value = 0.0f, step = 0.0f, target = 0.0f;
    int left = 0;
    void to (float next, int samples) noexcept
    {
        target = next;
        left = samples;
        step = samples > 0 ? (next - value) / (float) samples : 0.0f;
        if (samples <= 0)
            value = next;
    }
    float next() noexcept
    {
        if (left > 0)
        {
            value += step;
            if (--left == 0)
                value = target;
        }
        return value;
    }
    bool silent() const noexcept { return value == 0.0f && target == 0.0f; }
};

/** Sources of the voice: oscillators 1..3, sub, noise, string. */
inline constexpr int kSources = 6;

struct Voice
{
    bool keyDown = false, sustained = false, stereo = false, pendingValid = false;
    int channel = 0, note = 60, fadeLeft = 0;
    float velocity = 0.8f, velocityShaped = 0.8f;
    std::uint64_t age = 0;
    double pitch = 60.0, target = 60.0, glideStep = 0.0;
    double randomValue = 0.0;
    NoteStart pending;

    Envelope env[kEnvCount];
    LfoState lfo[kLfoCount];
    double lfoRate[kLfoCount] = {}; ///< cycles per sample

    OscState osc[kOscCount];
    OscSetup setup[kOscCount];
    bool over = false;                    ///< cross modulation runs oversampled, from then to the end of the note
    Decimator down[kOscCount][2], downRing;
    double soften[2][2] = {};             ///< low pass of the two modulators
    bool sourceOn[kSources] = {};
    int route[kSources] = {};
    Ramp gainL[kSources], gainR[kSources], ringGain, amp, panL, panR;
    OscState subOsc;
    OscSetup subSetup;
    double noiseState[4] = {};
    std::uint32_t noiseSeed = 1;
    PluckedString string;
    VoiceFilter filter[kFilterCount];

    bool active() const noexcept { return env[0].active() || pendingValid; }
    bool releasing() const noexcept { return ! keyDown && ! sustained; }
};
} // namespace ofx::synth
