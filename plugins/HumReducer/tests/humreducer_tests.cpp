// Mains Hum Reducer tests: shared checks plus hum removal, tone preservation, high-pass, listen, auto tracking, transparency.
#include <ofx/test/ProcessorTests.h>

#include <HumReducerIds.h>
#include <HumReducerProcessor.h>

using namespace ofx::humreducer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = HumReducerProcessor;

Signal hum (int n, double f0, int nh, double amp)
{
    Signal s ((size_t) n, 0.0f);
    const double fs = ofxtest::sampleRate();
    for (int k = 1; k <= nh; ++k)
        for (int i = 0; i < n; ++i)
            s[(size_t) i] += (float) (amp * std::sin (2.0 * ofxtest::kTestPi * k * f0 * i / fs + 0.7 * k));
    return s;
}

double tailRmsDb (const Signal& s, double seconds)
{
    const size_t len = (size_t) ofxtest::samples (seconds);
    return ofxtest::rmsDb (s, s.size() - len, s.size());
}

double removalDb (Rig<Plugin>& rig, const Signal& in, double tailSeconds = 0.3)
{
    const auto out = rig.run (in).l;
    return tailRmsDb (in, tailSeconds) - tailRmsDb (out, tailSeconds);
}
} // namespace

OFX_TEST (hum_50_removed_by_comb)
{
    // 16 harmonics of 50 Hz (up to 800 Hz, the parameter limit). Each notch is 50 dB deep at its centre and the
    // centres are exact, so every component is down by about 50 dB; 40 dB is required.
    Rig<Plugin> rig;
    rig.set (ids::harmonics, 16.0f);
    OFX_CHECK (removalDb (rig, hum (ofxtest::samples (2.0), 50.0, 16, 0.02)) >= 40.0);
}

OFX_TEST (hum_60_removed_by_comb)
{
    Rig<Plugin> rig;
    rig.set (ids::frequency, 60.0f);
    rig.set (ids::harmonics, 16.0f); // up to 960 Hz
    OFX_CHECK (removalDb (rig, hum (ofxtest::samples (2.0), 60.0, 16, 0.02)) >= 40.0);
}

OFX_TEST (hum_removed_by_adaptive)
{
    Rig<Plugin> rig;
    rig.set (ids::filterType, 1.0f);
    rig.set (ids::harmonics, 16.0f);
    OFX_CHECK (removalDb (rig, hum (ofxtest::samples (3.0), 50.0, 16, 0.02)) >= 40.0);
}

OFX_TEST (tone_440_preserved)
{
    // Notch half-width is 2.5 Hz; the nearest centre is 450 Hz (10 Hz away): |H|^2 = (16 + d^2) / 17 -> -0.26 dB,
    // the others add under 0.02 dB; the limit is 0.5 dB.
    for (int type = 0; type < 2; ++type)
    {
        Rig<Plugin> rig;
        rig.set (ids::harmonics, 16.0f);
        rig.set (ids::filterType, (float) type);
        const auto in = ofxtest::sine (ofxtest::samples (2.0), 440.0, -10.0);
        const auto out = rig.run (in).l;
        OFX_CHECK (std::abs (ofxtest::peakDbTail (out, 0.2) - ofxtest::peakDbTail (in, 0.2)) <= 0.5);
    }
}

OFX_TEST (clean_programme_passes_at_defaults)
{
    // Partials of 233 Hz: the nearest default notch (250 Hz) is 17 Hz away -> about 0.09 dB. Limit 0.3 dB.
    const int n = ofxtest::samples (2.0);
    auto in = hum (n, 233.0, 8, 0.03);
    const auto nz = ofxtest::noise (n, 0.003f, 5);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] += nz[i];
    Rig<Plugin> rig;
    const auto out = rig.run (in).l;
    OFX_CHECK (std::abs (tailRmsDb (out, 1.0) - tailRmsDb (in, 1.0)) <= 0.3);
}

OFX_TEST (hpf_attenuates_rumble)
{
    // 4th order Butterworth at 100 Hz: |H|^2 = 1 / (1 + (100/30)^8) -> -41.8 dB at 30 Hz.
    Rig<Plugin> rig;
    rig.set (ids::hpfOn, 1.0f);
    rig.set (ids::hpfFreq, 100.0f);
    rig.set (ids::hpfSlope, 1.0f);
    rig.set (ids::harmonics, 1.0f);
    rig.set (ids::gain[0], 0.0f); // comb off
    const auto lo = ofxtest::sine (ofxtest::samples (1.5), 30.0, -10.0);
    const auto hi = ofxtest::sine (ofxtest::samples (1.5), 1000.0, -10.0);
    const auto olo = rig.run (lo).l;
    Rig<Plugin> rig2;
    rig2.set (ids::hpfOn, 1.0f);
    rig2.set (ids::hpfFreq, 100.0f);
    rig2.set (ids::harmonics, 1.0f);
    rig2.set (ids::gain[0], 0.0f);
    const auto ohi = rig2.run (hi).l;
    OFX_CHECK (ofxtest::peakDbTail (lo, 0.3) - ofxtest::peakDbTail (olo, 0.3) >= 40.0);
    OFX_CHECK (std::abs (ofxtest::peakDbTail (ohi, 0.2) - ofxtest::peakDbTail (hi, 0.2)) <= 0.1);
}

OFX_TEST (listen_is_input_minus_output)
{
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 11);
    Rig<Plugin> a, b;
    b.set (ids::listen, 1.0f);
    const auto ya = a.run (in).l, yb = b.run (in).l;
    Signal sum (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        sum[i] = ya[i] + yb[i];
    OFX_CHECK (ofxtest::nullDb (sum, in) <= -90.0);
}

OFX_TEST (auto_frequency_tracks_52_hz)
{
    // 52.0 Hz is on the tracker grid (0.1 Hz) so the estimate error is below 0.05 Hz; at the 4th harmonic that is
    // 0.2 Hz of an 5 Hz wide notch: delta = 0.08 -> at least 22 dB. Required: 20 dB.
    Rig<Plugin> rig;
    rig.set (ids::autoFreq, 1.0f);
    rig.set (ids::harmonics, 4.0f);
    rig.set (ids::sensitivity, 80.0f);
    OFX_CHECK (removalDb (rig, hum (ofxtest::samples (8.0), 52.0, 4, 0.05), 0.5) >= 20.0);
}

OFX_TEST (no_latency) { Rig<Plugin> rig; OFX_CHECK (rig.proc.getLatencySamples() == 0); }
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::humreducer::HumReducerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::humreducer::HumReducerProcessor>(); }
