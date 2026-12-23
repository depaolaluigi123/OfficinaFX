// Tests of Officina Moving Sound Source (see plugins/MovingSoundSource/SPEC.md); run at 44.1 and 96 kHz by CTest.
#include <ofx/test/ProcessorTests.h>

#include <MovingSoundSourceIds.h>
#include <MovingSoundSourceProcessor.h>

#include <cmath>

using namespace ofx::movingsoundsource;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;

namespace
{
using Rig = ofxtest::Rig<MovingSoundSourceProcessor>;

constexpr double kC = 343.0;

/** Straight pass in front of the listener: (-1, 0.2) to (1, 0.2), 2 s, 30 m per world unit, every cue off but pitch. */
void straightPass (Rig& rig, float y = 0.2f)
{
    rig.set (ids::startX, -1.0f);
    rig.set (ids::startY, y);
    rig.set (ids::endX, 1.0f);
    rig.set (ids::endY, y);
    rig.set (ids::bend, 0.0f);
    rig.set (ids::trackTime, 2.0f);
    rig.set (ids::scale, 30.0f);
    rig.set (ids::gainAmt, 0.0f);
    rig.set (ids::panAmt, 0.0f);
    rig.set (ids::pitchAmt, 100.0f);
    rig.set (ids::airDampAmt, 0.0f);
    rig.set (ids::reverbAmt, 0.0f);
}

/** Frequency of a sine from its upward zero crossings between t0 and t1 seconds (linear interpolation). */
double frequencyIn (const Signal& s, double t0, double t1)
{
    const size_t a = (size_t) (t0 * sampleRate()), b = std::min (s.size() - 1, (size_t) (t1 * sampleRate()));
    double first = -1.0, last = -1.0;
    int count = 0;
    for (size_t i = a; i < b; ++i)
        if (s[i] <= 0.0f && s[i + 1] > 0.0f)
        {
            const double t = (double) i + (double) (-s[i]) / (double) (s[i + 1] - s[i]);
            if (first < 0.0)
                first = t;
            last = t;
            ++count;
        }
    return count < 2 ? 0.0 : (count - 1) * sampleRate() / (last - first);
}

/** Expected pitch ratio 1 - d(delay)/dt at time t for the straight pass of straightPass() (1 world unit per second). */
double expectedRatio (double t)
{
    const double x = -1.0 + t, y = 0.2, r = std::sqrt (x * x + y * y);
    const double radialSpeed = 30.0 * x / r; // metres per second, positive = receding
    return 1.0 - radialSpeed / kC;
}

double rmsAt (const Signal& s, double t0, double t1)
{
    return ofxtest::rmsDb (s, (size_t) (t0 * sampleRate()), (size_t) (t1 * sampleRate()));
}

struct MockPlayHead : juce::AudioPlayHead
{
    bool playing = false;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (120.0);
        info.setIsPlaying (playing);
        info.setTimeSignature (TimeSignature { 4, 4 });
        return info;
    }
};
} // namespace

OFX_TEST (parked_source_keeps_pitch)
{
    Rig rig;
    straightPass (rig);
    const auto out = rig.run (ofxtest::sine (samples (1.0), 1000.0, -12.0));
    OFX_CHECK_NEAR (frequencyIn (out.l, 0.3, 0.9), 1000.0, 5.0); // no trigger: the delay is constant
}

OFX_TEST (approaching_source_shifts_up_receding_down)
{
    Rig rig;
    straightPass (rig);
    rig.set (ids::manualPad, 1.0f);
    const auto out = rig.run (ofxtest::sine (samples (2.3), 1000.0, -12.0));
    const double up = frequencyIn (out.l, 0.2, 0.4), down = frequencyIn (out.l, 1.6, 1.8);
    OFX_CHECK (up > 1000.0 * 1.03);
    OFX_CHECK (down < 1000.0 / 1.03);
    // Closed-form expectation from the geometry (x = -1 + t, y = 0.2, 30 m per unit, c = 343 m/s), +-1.5 %.
    OFX_CHECK_NEAR (up, 1000.0 * expectedRatio (0.3), 15.0);
    OFX_CHECK_NEAR (down, 1000.0 * expectedRatio (1.7), 15.0);
}

OFX_TEST (pitch_amount_zero_has_no_shift)
{
    Rig rig;
    straightPass (rig);
    rig.set (ids::pitchAmt, 0.0f);
    rig.set (ids::manualPad, 1.0f);
    const auto out = rig.run (ofxtest::sine (samples (1.0), 1000.0, -12.0));
    OFX_CHECK_NEAR (frequencyIn (out.l, 0.2, 0.4), 1000.0, 5.0);
}

OFX_TEST (gain_peaks_at_closest_point)
{
    for (float centre : { 50.0f, 25.0f })
    {
        Rig rig;
        straightPass (rig, 0.5f);
        rig.set (ids::pitchAmt, 0.0f);
        rig.set (ids::gainAmt, 100.0f);
        rig.set (ids::centerTime, centre);
        rig.set (ids::manualPad, 1.0f);
        const auto out = rig.run (ofxtest::sine (samples (2.0), 1000.0, -12.0));
        double best = -1000.0, bestT = 0.0;
        for (double t = 0.05; t < 1.95; t += 0.04)
        {
            const double v = rmsAt (out.l, t - 0.02, t + 0.02);
            if (v > best)
            {
                best = v;
                bestT = t;
            }
        }
        OFX_CHECK_NEAR (bestT, 2.0 * centre / 100.0, 0.12);
        // closest distance 0.5 -> 0.5 gain; start distance 1.118 -> 0.2236: 7 dB apart (checked > 6 dB)
        OFX_CHECK (best - rmsAt (out.l, 0.0, 0.1) > 6.0);
    }
}

OFX_TEST (pan_follows_side_and_direction)
{
    {
        Rig rig; // parked at the start point on the right: no trigger
        straightPass (rig);
        rig.set (ids::startX, 1.0f);
        rig.set (ids::panAmt, 100.0f);
        const auto out = rig.run (ofxtest::sine (samples (0.5), 1000.0, -12.0));
        OFX_CHECK (rmsAt (out.r, 0.3, 0.5) - rmsAt (out.l, 0.3, 0.5) > 10.0);
    }
    for (int dir : { (int) kForward, (int) kReverse })
    {
        Rig rig;
        straightPass (rig);
        rig.set (ids::panAmt, 100.0f);
        rig.set (ids::pitchAmt, 0.0f);
        rig.set (ids::direction, (float) dir);
        rig.set (ids::manualPad, 1.0f);
        const auto out = rig.run (ofxtest::sine (samples (0.5), 1000.0, -12.0));
        const double diff = rmsAt (out.l, 0.2, 0.4) - rmsAt (out.r, 0.2, 0.4);
        OFX_CHECK (dir == kForward ? diff > 10.0 : diff < -10.0); // forward starts on the left, reverse on the right
    }
    Rig rig; // ping-pong: second leg starts on the right
    straightPass (rig);
    rig.set (ids::panAmt, 100.0f);
    rig.set (ids::pitchAmt, 0.0f);
    rig.set (ids::trackTime, 1.0f);
    rig.set (ids::direction, (float) kPingPong);
    rig.set (ids::manualPad, 1.0f);
    const auto out = rig.run (ofxtest::sine (samples (1.5), 1000.0, -12.0));
    OFX_CHECK (rmsAt (out.l, 0.1, 0.3) - rmsAt (out.r, 0.1, 0.3) > 10.0);
    OFX_CHECK (rmsAt (out.r, 1.2, 1.4) - rmsAt (out.l, 1.2, 1.4) > 10.0);
}

OFX_TEST (air_damping_darkens_distant_source)
{
    Rig rig; // parked far away: start (-1, 1) is 1.41 units = 42 m
    straightPass (rig, 1.0f);
    rig.set (ids::airDampAmt, 100.0f);
    const auto out = rig.run (ofxtest::sine (samples (0.5), 8000.0, -12.0));
    // corner 18 kHz * exp(-42/60) = 9 kHz, two poles: about -6 dB at 8 kHz; require at least 3 dB loss.
    OFX_CHECK (rmsAt (out.l, 0.3, 0.5) < ofxtest::rmsDb (ofxtest::sine (samples (0.2), 8000.0, -12.0)) - 3.0);
}

OFX_TEST (room_tail_only_when_requested)
{
    for (float amt : { 0.0f, 100.0f })
    {
        Rig rig;
        straightPass (rig);
        rig.set (ids::reverbAmt, amt);
        rig.set (ids::reverbTime, 0.8f);
        const auto out = rig.run (ofxtest::concat ({ ofxtest::noise (samples (0.2), 0.25f), ofxtest::silence (samples (0.8)) }));
        const double tail = rmsAt (out.l, 0.5, 0.9);
        if (amt == 0.0f)
            OFX_CHECK (tail < -120.0);
        else
            OFX_CHECK (tail > -70.0);
    }
}

OFX_TEST (input_level_trigger)
{
    Rig rig;
    straightPass (rig);
    rig.set (ids::trigger, (float) kInputLevel);
    rig.set (ids::trigThreshold, -30.0f);
    rig.run (ofxtest::silence (samples (0.3)));
    OFX_CHECK (! rig.proc.isRunning());
    OFX_CHECK (rig.proc.getRunCount() == 0);
    rig.run (ofxtest::sine (samples (0.2), 1000.0, -12.0));
    OFX_CHECK (rig.proc.isRunning());
    OFX_CHECK (rig.proc.getRunCount() == 1);
}

OFX_TEST (host_play_trigger)
{
    Rig rig;
    MockPlayHead head;
    rig.proc.setPlayHead (&head);
    straightPass (rig);
    rig.set (ids::trigger, (float) kHostPlay);
    rig.run (ofxtest::silence (samples (0.2)));
    OFX_CHECK (rig.proc.getRunCount() == 0);
    head.playing = true;
    rig.run (ofxtest::silence (samples (0.2)));
    OFX_CHECK (rig.proc.getRunCount() == 1);
    rig.run (ofxtest::silence (samples (0.2)));
    OFX_CHECK (rig.proc.getRunCount() == 1);
    rig.proc.setPlayHead (nullptr);
}

OFX_TEST (tempo_synced_track_length)
{
    Rig rig; // 1/1 = 4 beats = 2 s at the 120 BPM fallback
    straightPass (rig);
    rig.set (ids::trackTime, 0.2f); // must be ignored while sync is on
    rig.set (ids::sync, 19.0f);
    rig.set (ids::manualPad, 1.0f);
    rig.run (ofxtest::silence (samples (1.5)));
    OFX_CHECK (rig.proc.isRunning());
    rig.run (ofxtest::silence (samples (1.0)));
    OFX_CHECK (! rig.proc.isRunning());
}

OFX_TEST (extreme_settings_stay_bounded)
{
    Rig rig;
    rig.set (ids::startX, -1.0f);
    rig.set (ids::startY, -1.0f);
    rig.set (ids::endX, 1.0f);
    rig.set (ids::endY, 1.0f);
    rig.set (ids::bend, 1.0f);
    rig.set (ids::trackTime, 0.1f);
    rig.set (ids::scale, 300.0f);
    rig.set (ids::reverbAmt, 100.0f);
    rig.set (ids::reverbTime, 5.0f);
    rig.set (ids::direction, (float) kPingPong);
    rig.set (ids::manualPad, 1.0f);
    const auto out = rig.run (ofxtest::noise (samples (2.0), 0.9f));
    OFX_CHECK (ofxtest::allFinite (out.l) && ofxtest::allFinite (out.r));
    OFX_CHECK (ofxtest::isBounded (out.l, 16.0f) && ofxtest::isBounded (out.r, 16.0f));
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<MovingSoundSourceProcessor>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<MovingSoundSourceProcessor>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<MovingSoundSourceProcessor>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<MovingSoundSourceProcessor>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<MovingSoundSourceProcessor>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<MovingSoundSourceProcessor>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<MovingSoundSourceProcessor>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<MovingSoundSourceProcessor>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::movingsoundsource::MovingSoundSourceProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::movingsoundsource::MovingSoundSourceProcessor>(); }
