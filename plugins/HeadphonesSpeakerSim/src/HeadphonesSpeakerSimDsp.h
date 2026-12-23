// Officina Headphones Speaker Sim - DSP: mid/side crossfeed with a spherical head model, plus a small synthetic room.
#pragma once

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/FractionalDelay.h>

#include <juce_audio_basics/juce_audio_basics.h>

namespace ofx::headphonesspeakersim
{
inline constexpr double kSpeedOfSound = 343.0; ///< m/s
inline constexpr double kFarGain = 0.85;       ///< level of the far-ear ratio Rr at low frequency
inline constexpr int kNumTaps = 6;             ///< early reflections per speaker
inline constexpr int kTick = 16;               ///< control period in samples (counted from the start of the stream)

/** Room we define (metres, listener at the origin looking along +y, ears and speakers at the same height). */
inline constexpr double kRoomHalfWidth = 3.5;
inline constexpr double kRoomFront = 5.0;
inline constexpr double kRoomBack = 2.4;
inline constexpr double kRoomBelow = 1.2;
inline constexpr double kRoomAbove = 1.6;

/** Energy of the reflections relative to the direct sound at Room = 100 % and a very large distance. */
inline constexpr double kRoomEnergy = 0.15;
/** The reflections are high-passed: below this they all arrive in phase and would only boost the bass. */
inline constexpr double kRoomLowCutHz = 200.0;

struct Params
{
    double angleDeg = 60.0;   ///< 20..90, angle between the two speakers
    double distance = 1.5;    ///< 0.5..4 m
    double room = 0.2;        ///< 0..1
    double headCm = 8.75;     ///< 7..11, head radius
    double bassDb = 0.0;      ///< -6..6
    double amount = 1.0;      ///< 0..1
    double outDb = 0.0;
    int check = 0;            ///< 0 Stereo, 1 Mono (mid only), 2 Sides (side only)
};

// ------------------------------------------------------------------------------------ model (pure functions)
/** Interaural delay (seconds) of a speaker at angle/2 from the front: a/c (theta + sin theta). */
double interauralDelaySeconds (double angleDeg, double headCm) noexcept;

/** alpha(b) = 1.05 + 0.95 cos (1.2 b), b in degrees: pole/zero ratio of the head shadow at incidence b. */
double shadowAlpha (double incidenceDeg) noexcept;

/** First-order filter Hfar / Hnear (the common pole cancels), bilinear transform, no pre-warping:
    (b0 + b1 z^-1) / (1 + a1 z^-1). */
struct ShadowRatio
{
    double b0 = 1.0, b1 = 0.0, a1 = 0.0;
};
ShadowRatio shadowRatio (double sampleRate, double angleDeg, double headCm) noexcept;

/** One early reflection of the left speaker (the right speaker is its mirror image). */
struct Reflection
{
    double delaySeconds = 0.0; ///< relative to the direct sound, 3..25 ms
    double gain = 0.0;         ///< amplitude relative to the direct sound (surface reflection times distance ratio)
    double lateral = 0.0;      ///< sin (azimuth of arrival), positive to the right
    double cutoffHz = 0.0;     ///< low-pass of the surface
};
void roomReflections (double distance, double angleDeg, Reflection (&out)[kNumTaps]) noexcept;

/** Relative energy added by the reflections (before rendering) for Room 0..1 and a distance in metres. */
double roomEnergyTarget (double room01, double distance) noexcept;

// ------------------------------------------------------------------------------------ engine
class HeadphonesSpeakerSimEngine
{
public:
    void prepare (double sampleRate);
    /** Clears every state and jumps the smoothed values to their targets. */
    void reset() noexcept;
    void setParams (const Params& p) noexcept;
    /** In place, stereo. Non-finite input is replaced by 0, the output is clamped to +-32. */
    void process (float* left, float* right, int numSamples) noexcept;

private:
    struct Frame
    {
        double itd = 3.0;
        ShadowRatio shadow;
        double tapDelay[2][kNumTaps] = {};
        double tapGain[2][kNumTaps] = {};
        double tapLp[2][kNumTaps] = {};
        double bassDb = 0.0;
        double level = 1.0; ///< keeps the loudness steady when the reflections are added
        bool roomOn = false;
    };

    Frame evaluate (double angle, double distance, double head, double room, double bass) const noexcept;
    void applyFrame (const Frame& f, bool snap) noexcept;
    void tick() noexcept;
    void clearStates() noexcept;

    double fs = 44100.0;
    Params target;

    juce::SmoothedValue<double> sAngle, sDist, sHead, sRoom, sBass, sAmount, sOut, sMid, sSide;

    // direct path
    dsp::FractionalDelay shadowDelay;
    double dCur = 3.0, dStep = 0.0;
    ShadowRatio shCur, shStep;
    double shZ = 0.0;

    // room
    dsp::FractionalDelay srcLine[2];
    Frame prev, next;
    double tapDelayCur[2][kNumTaps] = {}, tapDelayStep[2][kNumTaps] = {};
    double lpState[2][2][kNumTaps] = {};
    dsp::Biquad lowCut[2];
    double levelCur = 1.0, levelStep = 0.0;
    bool roomOn = false;

    // bass tone (wet only)
    dsp::Biquad bass[2];
    bool bassOn = false;
    double bassAppliedDb = 1.0e9;

    int tickLeft = 0;
};
} // namespace ofx::headphonesspeakersim
