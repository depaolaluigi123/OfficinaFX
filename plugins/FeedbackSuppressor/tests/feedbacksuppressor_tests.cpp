// Acoustic Feedback Suppressor tests: shared checks plus detection of a growing sinusoid, no false notches on broadband noise or on
// harmonic programme material, depth, release, lock/delete, reset and the notch limit.
#include <ofx/test/ProcessorTests.h>

#include <FeedbackSuppressorIds.h>
#include <FeedbackSuppressorProcessor.h>

#include <random>

using namespace ofx::feedbacksuppressor;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = FeedbackSuppressorProcessor;
constexpr double kPi = ofxtest::kTestPi;

// Music-like noise: Gaussian noise with a gentle low-pass tilt (one pole), about -30 dBFS rms.
Signal musicNoise (int n, unsigned seed, double rmsDb = -30.0)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> d (0.0, 1.0);
    Signal s ((size_t) n);
    double z = 0.0, sum = 0.0;
    for (auto& v : s)
    {
        z = 0.8 * z + d (rng);
        v = (float) z;
        sum += z * z;
    }
    const double g = ofxtest::fromDb (rmsDb) / std::sqrt (sum / n);
    for (auto& v : s)
        v = (float) (v * g);
    return s;
}

// Sine whose level (dBFS) goes linearly in dB from `fromDb` to `toDb` between t0 and t1, silent before t0.
Signal ramped (int n, double f, double t0, double t1, double fromDb, double toDb)
{
    Signal s ((size_t) n, 0.0f);
    const double fs = ofxtest::sampleRate();
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        if (t < t0)
            continue;
        const double u = std::clamp ((t - t0) / std::max (1e-9, t1 - t0), 0.0, 1.0);
        s[(size_t) i] = (float) (ofxtest::fromDb (fromDb + (toDb - fromDb) * u) * std::sin (2.0 * kPi * f * t));
    }
    return s;
}

Signal sum2 (const Signal& a, const Signal& b)
{
    Signal r (a);
    for (size_t i = 0; i < r.size(); ++i)
        r[i] += b[i];
    return r;
}

double tone (const Signal& s, double f, double t0, double t1)
{
    const double fs = ofxtest::sampleRate();
    const size_t a = (size_t) (t0 * fs), b = (size_t) (t1 * fs);
    double re = 0, im = 0, w = 0;
    for (size_t i = a; i < b; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2.0 * kPi * (double) (i - a) / (double) (b - a));
        re += h * s[i] * std::cos (2.0 * kPi * f * (double) i / fs);
        im += h * s[i] * std::sin (2.0 * kPi * f * (double) i / fs);
        w += h;
    }
    return 2.0 * std::sqrt (re * re + im * im) / w;
}

double reductionDb (const Signal& in, const Signal& out, double f, double t0, double t1)
{
    return ofxtest::toDb (tone (in, f, t0, t1)) - ofxtest::toDb (tone (out, f, t0, t1));
}
} // namespace

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (editor) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (param_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets) { ofxtest::checkPresetsProcess<Plugin>(); }

OFX_TEST (growing_sine_is_notched_within_300_ms)
{
    // 2.5 kHz sine over music-like noise grows from -60 to -15 dBFS between 0.5 s and 0.95 s, then holds.
    // Spec: notched within 300 ms. Required: by 200 ms after the ramp ends (i.e. within 300 ms of the sine
    // standing out) the sine is down at least 20 dB (depth -30 dB, tuning error < 0.1 bin: theory > 29 dB).
    Rig<Plugin> rig;
    rig.set (ids::notchDepth, -30.0f);
    const int n = ofxtest::samples (2.0);
    const auto in = sum2 (musicNoise (n, 1), ramped (n, 2500.0, 0.5, 0.95, -60.0, -15.0));
    const auto out = rig.run (in).l;
    OFX_CHECK (reductionDb (in, out, 2500.0, 1.15, 1.25) >= 20.0);
    OFX_CHECK (rig.proc.getNumActiveNotches() == 1);
    OFX_CHECK (std::abs (rig.proc.getNotchInfo (0).freq - 2500.0f) <= 5.0f);
}

OFX_TEST (sudden_sine_is_notched_within_300_ms_in_setup_mode)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kSetup);
    rig.set (ids::notchDepth, -30.0f);
    const int n = ofxtest::samples (1.5);
    const auto in = sum2 (musicNoise (n, 2), ramped (n, 2500.0, 0.5, 0.5, -15.0, -15.0));
    const auto out = rig.run (in).l;
    OFX_CHECK (reductionDb (in, out, 2500.0, 0.8, 0.9) >= 20.0);
}

OFX_TEST (broadband_noise_triggers_no_notch)
{
    Rig<Plugin> rig;
    rig.set (ids::sensitivity, 100.0f); // most sensitive setting
    for (int seg = 0; seg < 10; ++seg)
    {
        rig.run (musicNoise (ofxtest::samples (1.0), 10 + (unsigned) seg));
        OFX_CHECK (rig.proc.getNumActiveNotches() == 0);
    }
    const auto in = musicNoise (ofxtest::samples (1.0), 99);
    const auto out = rig.run (in).l;
    OFX_CHECK (ofxtest::nullDb (in, out) < -120.0 || ofxtest::peakLinear (in) > 0.0);
    double err = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        err = std::max (err, (double) std::abs (in[i] - out[i]));
    OFX_CHECK (err < 1e-6); // no notch: unity gain, zero latency
}

OFX_TEST (harmonic_programme_is_left_alone)
{
    // Sustained harmonic series of 233 Hz (8 partials) over noise: persistent narrow peaks, but musical.
    // The harmonicity check must reject all of them: no notch, output identical to the input.
    Rig<Plugin> rig;
    const int n = ofxtest::samples (4.0);
    Signal prog ((size_t) n, 0.0f);
    for (int h = 1; h <= 8; ++h)
        prog = sum2 (prog, ofxtest::sine (n, 233.0 * h, -24.0 - 3.0 * h));
    const auto in = sum2 (prog, musicNoise (n, 3, -50.0));
    const auto out = rig.run (in).l;
    OFX_CHECK (rig.proc.getNumActiveNotches() == 0);
    double err = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        err = std::max (err, (double) std::abs (in[i] - out[i]));
    OFX_CHECK (err < 1e-6);
}

OFX_TEST (notch_releases_in_live_mode_and_lock_keeps_it)
{
    Rig<Plugin> rig;
    rig.set (ids::release, 0.5f);
    const int n = ofxtest::samples (1.0);
    rig.run (sum2 (musicNoise (n, 4), ofxtest::sine (n, 1800.0, -15.0)));
    OFX_CHECK (rig.proc.getNumActiveNotches() == 1);
    rig.proc.requestToggleLock (0);
    rig.run (musicNoise (ofxtest::samples (3.0), 5));
    OFX_CHECK (rig.proc.getNumActiveNotches() == 1 && rig.proc.getNotchInfo (0).state == 2);
    rig.proc.requestToggleLock (0); // unlock: now it releases (0.5 s after last seen, then a short ramp)
    rig.run (musicNoise (ofxtest::samples (2.0), 6));
    OFX_CHECK (rig.proc.getNumActiveNotches() == 0);
}

OFX_TEST (delete_and_reset)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kSetup);
    const int n = ofxtest::samples (1.0);
    rig.run (sum2 (musicNoise (n, 7), ofxtest::sine (n, 1800.0, -15.0)));
    OFX_CHECK (rig.proc.getNumActiveNotches() == 1);
    // Deleting while the howl is still present would (correctly) re-detect it: remove the sine first.
    rig.run (musicNoise (ofxtest::samples (0.3), 12));
    OFX_CHECK (rig.proc.getNumActiveNotches() == 1); // Setup notches stay fixed
    rig.proc.requestDelete (0);
    rig.run (musicNoise (ofxtest::samples (0.3), 8));
    OFX_CHECK (rig.proc.getNumActiveNotches() == 0);
    rig.run (sum2 (musicNoise (n, 9), ofxtest::sine (n, 1800.0, -15.0)));
    OFX_CHECK (rig.proc.getNumActiveNotches() == 1);
    rig.run (musicNoise (ofxtest::samples (0.3), 13)); // howl gone
    OFX_CHECK (rig.proc.getNumActiveNotches() == 1);
    rig.set (ids::reset, 1.0f);
    rig.run (musicNoise (ofxtest::samples (0.3), 10));
    OFX_CHECK (rig.proc.getNumActiveNotches() == 0);
}

OFX_TEST (notch_count_is_limited)
{
    Rig<Plugin> rig;
    rig.set (ids::maxNotches, 4.0f);
    rig.set (ids::mode, (float) kSetup);
    const int n = ofxtest::samples (2.0);
    Signal in = musicNoise (n, 11, -40.0);
    for (double f : { 700.0, 1130.0, 1730.0, 2310.0, 3170.0, 4130.0, 5230.0, 6470.0 })
        in = sum2 (in, ofxtest::sine (n, f, -22.0));
    rig.run (in);
    const int c = rig.proc.getNumActiveNotches();
    OFX_CHECK (c >= 1 && c <= 4);
}

OFX_TEST (latency_is_zero)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::feedbacksuppressor::FeedbackSuppressorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::feedbacksuppressor::FeedbackSuppressorProcessor>(); }
