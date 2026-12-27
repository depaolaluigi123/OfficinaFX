// OfficinaFX Synth - the stereo effect chain. GPLv3.
#pragma once

#include "SynthIds.h"

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Fdn.h>
#include <ofx/dsp/FractionalDelay.h>
#include <ofx/dsp/Oversampler.h>

#include <array>

namespace ofx::synth
{
/** What the modulation matrix adds to the effects. */
struct FxModulation
{
    double drive = 0.0, chorusDepth = 0.0, phaserDepth = 0.0, delayMix = 0.0, delayFeedback = 0.0, reverbMix = 0.0, rotaryMix = 0.0;
};

/** Every effect fades in and out when switched; the order changes through a short dip. The limiter is last. */
class Effects
{
public:
    static constexpr int kChunk = 64;

    void prepare (double sampleRate);
    void reset() noexcept;
    /** params: the whole parameter table. Call before process(); cheap when nothing moved. */
    void set (const float* params, const FxModulation& mod, double bpm) noexcept;
    /** n <= kChunk. */
    void process (double* l, double* r, int n) noexcept;
    /** How long the chain may stay quiet and still have something to say, in seconds. */
    double memorySeconds() const noexcept;

private:
    void run (int fx, double* l, double* r, int n) noexcept;
    void drive (double* l, double* r, int n) noexcept;
    void eq (double* l, double* r, int n) noexcept;
    void chorus (double* l, double* r, int n) noexcept;
    void phaser (double* l, double* r, int n) noexcept;
    void flanger (double* l, double* r, int n) noexcept;
    void tremolo (double* l, double* r, int n) noexcept;
    void rotary (double* l, double* r, int n) noexcept;
    void delay (double* l, double* r, int n) noexcept;
    void reverb (double* l, double* r, int n) noexcept;
    void compressor (double* l, double* r, int n) noexcept;
    void width (double* l, double* r, int n) noexcept;
    void limiter (double* l, double* r, int n) noexcept;
    void clear (int fx) noexcept;

    double fs = 44100.0, tempo = 120.0;
    float p[kNumParams] = {};
    FxModulation m;

    std::array<bool, kNumFx> on {};
    std::array<double, kNumFx> fade {};
    std::array<int, kNumFx> order {}, wanted {};
    double orderGain = 1.0;
    bool first = true;

    // drive
    dsp::Oversampler oversampler;
    juce::AudioBuffer<float> driveBuffer;
    double driveLow[2] = {}, driveDcIn[2] = {}, driveDcOut[2] = {};
    // eq
    dsp::Biquad eqBand[2][3];
    float eqValues[4] = { 1.0e9f, 0.0f, 0.0f, 0.0f };
    // modulation effects
    dsp::FractionalDelay chorusLine[2], flangerLine[2], rotaryLine[2], delayLine[2], preLine[2];
    double chorusPhase[2] = {}, phaserPhase = 0.0, flangerPhase = 0.0, tremPhase = 0.0, hornPhase = 0.0, drumPhase = 0.0;
    double phaserState[2][6] = {}, phaserLast[2] = {}, flangerLast[2] = {};
    double hornRate = 0.8, drumRate = 0.7, rotaryLow[2] = {}, tremGain[2] = { 1.0, 1.0 };
    // delay
    double delayTime = 0.0, delayTarget = 0.0, delayLow[2] = {};
    // reverb
    dsp::Fdn fdn;
    float reverbValues[3] = { 1.0e9f, 0.0f, 0.0f };
    // dynamics
    double compEnvelope = 0.0, limiterGain = 1.0;
};
} // namespace ofx::synth
