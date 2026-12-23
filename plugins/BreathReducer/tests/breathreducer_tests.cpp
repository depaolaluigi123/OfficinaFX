// Breath Attenuator tests: shared checks plus voice/breath behaviour, room tone, monitors and latency.
#include <ofx/test/ProcessorTests.h>

#include <BreathReducerIds.h>
#include <BreathReducerProcessor.h>

using namespace ofx::breathreducer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = BreathReducerProcessor;

void scaleToRmsDb (Signal& s, double db)
{
    const double r = ofxtest::rmsLinear (s);
    const float g = (float) (ofxtest::fromDb (db) / std::max (1.0e-12, r));
    for (auto& v : s)
        v *= g;
}

// Synthetic voice: 8 harmonics of 180 Hz (vibrato), at the given rms level.
Signal voice (int n, double db)
{
    Signal s ((size_t) n);
    double ph = 0.0;
    const double fs = ofxtest::sampleRate();
    for (int i = 0; i < n; ++i)
    {
        ph += 2.0 * ofxtest::kTestPi * 180.0 * (1.0 + 0.01 * std::sin (2.0 * ofxtest::kTestPi * 5.0 * i / fs)) / fs;
        double v = 0.0;
        for (int h = 1; h <= 8; ++h)
            v += std::sin (h * ph) / h;
        s[(size_t) i] = (float) v;
    }
    scaleToRmsDb (s, db);
    return s;
}

// Synthetic breath: noise limited to 500 Hz - 4 kHz with one-pole filters, at the given rms level.
Signal breath (int n, double db, unsigned seed)
{
    auto s = ofxtest::noise (n, 1.0f, seed);
    const double fs = ofxtest::sampleRate();
    const double aHp = 1.0 - std::exp (-2.0 * ofxtest::kTestPi * 500.0 / fs);
    const double aLp = 1.0 - std::exp (-2.0 * ofxtest::kTestPi * 4000.0 / fs);
    double lp1 = 0.0, lp2 = 0.0;
    for (auto& v : s)
    {
        lp1 += aHp * (v - lp1);
        const double hp = v - lp1;
        lp2 += aLp * (hp - lp2);
        v = (float) lp2;
    }
    scaleToRmsDb (s, db);
    return s;
}

// voice 0.5 s, breath 0.6 s, voice 0.5 s
Signal scene (double breathDb = -45.0)
{
    return ofxtest::concat ({ voice (ofxtest::samples (0.5), -20.0), breath (ofxtest::samples (0.6), breathDb, 3),
                              voice (ofxtest::samples (0.5), -20.0) });
}

double segRmsDb (const Signal& s, double from, double to, int shift = 0)
{
    return ofxtest::rmsDb (s, (size_t) (ofxtest::samples (from) + shift), (size_t) (ofxtest::samples (to) + shift));
}
} // namespace

OFX_TEST (voice_is_unaffected)
{
    Rig<Plugin> rig;
    const auto in = voice (ofxtest::samples (1.5), -20.0);
    const auto out = rig.run (in).l;
    const int L = rig.proc.getLatencySamples();
    Signal a (out.begin() + L, out.end()), b (in.begin(), in.end() - L);
    OFX_CHECK (ofxtest::nullDb (a, b) <= -100.0);
}

OFX_TEST (breath_is_reduced)
{
    Rig<Plugin> rig;
    rig.set (ids::reduction, -18.0f);
    const auto in = scene();
    const auto out = rig.run (in).l;
    const int L = rig.proc.getLatencySamples();
    const double before = segRmsDb (in, 0.75, 1.0), after = segRmsDb (out, 0.75, 1.0, L);
    OFX_CHECK (before - after >= 18.0 - 3.0);
    // The voice that follows is restored to unity.
    Signal a (out.begin() + ofxtest::samples (1.3) + L, out.begin() + ofxtest::samples (1.5) + L);
    Signal b (in.begin() + ofxtest::samples (1.3), in.begin() + ofxtest::samples (1.5));
    OFX_CHECK (ofxtest::nullDb (a, b) <= -60.0);
}

OFX_TEST (clean_programme_passes_at_defaults)
{
    const int n = ofxtest::samples (1.5);
    Signal in ((size_t) n);
    const auto nz = ofxtest::noise (n, 0.003f, 9);
    const double fs = ofxtest::sampleRate();
    double ph = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        ph += 2.0 * ofxtest::kTestPi * 220.0 * (1.0 + 0.03 * t) / fs;
        double v = 0.0;
        for (int h = 1; h <= 6; ++h)
            v += std::sin (h * ph) / h;
        in[(size_t) i] = (float) (0.1 * v * std::pow (std::sin (ofxtest::kTestPi * std::min (1.0, t / 0.05) * 0.5), 2.0)) + nz[(size_t) i];
    }
    Rig<Plugin> rig;
    const auto out = rig.run (in).l;
    const int L = rig.proc.getLatencySamples();
    const size_t from = (size_t) ofxtest::samples (0.3);
    Signal a (out.begin() + (long) from + L, out.end()), b (in.begin() + (long) from, in.end() - L);
    OFX_CHECK (ofxtest::nullDb (a, b) <= -60.0);
}

OFX_TEST (room_tone_fills_the_reduced_region)
{
    // Learned floor f in [0.85, 1] of the true breath level (minimum of a 20 ms power estimate over 0.6 s).
    // Output power fraction = g^2 + (1-g)^2 f^2 with g = -18 dB: between -2.5 and -1.1 dB; allowed -5 .. +1 dB.
    Rig<Plugin> rig;
    rig.set (ids::reduction, -18.0f);
    rig.set (ids::roomTone, 0.0f);
    const auto in = scene();
    const auto out = rig.run (in).l;
    const int L = rig.proc.getLatencySamples();
    const double d = segRmsDb (out, 0.75, 1.0, L) - segRmsDb (in, 0.75, 1.0);
    OFX_CHECK (d >= -5.0 && d <= 1.0);
}

OFX_TEST (monitors_split_the_signal)
{
    const auto in = scene();
    Rig<Plugin> a, b;
    a.set (ids::monitor, 1.0f);
    b.set (ids::monitor, 2.0f);
    const auto ya = a.run (in).l, yb = b.run (in).l;
    const int L = a.proc.getLatencySamples();
    Signal sum (in.size()), ref (in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        sum[i] = ya[i] + yb[i];
        ref[i] = i >= (size_t) L ? in[i - (size_t) L] : 0.0f;
    }
    OFX_CHECK (ofxtest::nullDb (sum, ref) <= -100.0);
    OFX_CHECK (segRmsDb (ya, 0.1, 0.4) <= -120.0);      // no breath before the breath
    OFX_CHECK (segRmsDb (ya, 0.75, 1.0, L) > segRmsDb (in, 0.75, 1.0) - 1.0); // all of the breath is in the monitor
}

OFX_TEST (latency_is_20_ms)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == (int) std::lround (0.02 * ofxtest::sampleRate()));
}

OFX_TEST (latency_matches_impulse) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::breathreducer::BreathReducerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::breathreducer::BreathReducerProcessor>(); }
