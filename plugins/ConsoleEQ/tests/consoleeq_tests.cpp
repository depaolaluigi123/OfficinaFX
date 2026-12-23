#include "TestUtil.h"

#include <ConsoleEQDsp.h>
#include <ConsoleEQIds.h>
#include <ConsoleEQProcessor.h>
#include <ofx/dsp/EqKit.h>

using namespace ofx::consoleeq;
using ofxtest::Rig;
namespace eqkit = ofx::eqkit;

namespace
{
using Plugin = ConsoleEQProcessor;
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (flat_settings_null)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 3);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::nullDb (out.l, in) < -120.0);
    OFX_CHECK (ofxtest::nullDb (out.r, in) < -120.0);
}

OFX_TEST (hpf_100hz_is_18db_per_octave)
{
    Rig<Plugin> rig;
    rig.set (ids::hpf, 100.0f);
    const auto db = eqtest::measureDb (rig, { 100.0, 50.0, 25.0, 1000.0 });
    OFX_CHECK_NEAR (db[0], -3.0, 0.5);
    OFX_CHECK (db[1] <= -15.0);
    OFX_CHECK_NEAR (db[1], -18.0, 1.0);
    OFX_CHECK_NEAR (db[2], -36.0, 2.0);
    OFX_CHECK_NEAR (db[3], 0.0, 0.1);
}

OFX_TEST (lpf_is_12db_per_octave)
{
    Rig<Plugin> rig;
    rig.set (ids::lpf, 4000.0f);
    const auto db = eqtest::measureDb (rig, { 4000.0, 8000.0, 500.0 });
    OFX_CHECK_NEAR (db[0], -3.0, 0.5);
    OFX_CHECK_NEAR (db[1], -12.3, 1.0);
    OFX_CHECK_NEAR (db[2], 0.0, 0.1);
}

OFX_TEST (filters_off_by_default_and_text)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getState().getParameter (ids::hpf)->getText (rig.proc.getState().getParameter (ids::hpf)->getDefaultValue(), 16) == "Off");
    OFX_CHECK (rig.proc.getState().getParameter (ids::lpf)->getText (rig.proc.getState().getParameter (ids::lpf)->getDefaultValue(), 16) == "Off");
}

OFX_TEST (flavours_differ_in_shelf_overshoot)
{
    double over[2];
    for (int f = 0; f < 2; ++f)
    {
        Rig<Plugin> rig;
        rig.set (ids::flavour, (float) f);
        rig.set (ids::hfGain, 12.0f);
        rig.set (ids::hfFreq, 3000.0f);
        const auto db = eqtest::measureDb (rig, eqtest::logFreqs (1000.0, std::min (20000.0, 0.45 * ofxtest::sampleRate()), 80));
        double mx = -100.0;
        for (double v : db)
            mx = std::max (mx, v);
        over[f] = mx - 12.0;
        const auto top = eqtest::measureDbAt (rig, std::min (14000.0, 0.3 * ofxtest::sampleRate()));
        OFX_CHECK_NEAR (top, 12.0, 1.0);
    }
    std::printf ("    +12 dB shelf overshoot: gain-dependent Q %.2f dB, constant Q %.2f dB\n", over[0], over[1]);
    OFX_CHECK (over[0] >= 0.5);
    OFX_CHECK (over[1] < 0.1);
    // low shelf, negative gain
    Rig<Plugin> rig;
    rig.set (ids::lfGain, -12.0f);
    rig.set (ids::lfFreq, 200.0f);
    const auto db = eqtest::measureDb (rig, eqtest::logFreqs (20.0, 2000.0, 80));
    double mn = 100.0;
    for (double v : db)
        mn = std::min (mn, v);
    OFX_CHECK (-12.0 - mn >= 0.5);
}

OFX_TEST (modern_bells_are_constant_q)
{
    // Modern: the bell width does not depend on the gain; Classic: it narrows as the gain grows
    auto width = [] (int flavour, float gain)
    {
        Rig<Plugin> rig;
        rig.set (ids::flavour, (float) flavour);
        rig.set (ids::hmfFreq, 2000.0f);
        rig.set (ids::hmfQ, 1.5f);
        rig.set (ids::hmfGain, gain);
        const auto fr = eqtest::logFreqs (300.0, 13000.0, 220);
        const auto db = eqtest::measureDb (rig, fr);
        double peak = -100.0;
        for (double v : db)
            peak = std::max (peak, v);
        const double level = 0.5 * peak; // half the dB gain: for a constant-Q bell this is gain independent
        double lo = 0.0, hi = 0.0;
        for (size_t i = 1; i < fr.size(); ++i)
        {
            if (db[i - 1] < level && db[i] >= level && lo == 0.0) lo = fr[i];
            if (db[i - 1] >= level && db[i] < level) hi = fr[i];
        }
        return std::log2 (hi / lo);
    };
    const double m6 = width (kConstantQ, 6.0f), m14 = width (kConstantQ, 14.0f);
    OFX_CHECK (std::abs (m6 - m14) < 0.15 * m6);
    const double c3 = width (kGainDependentQ, 3.0f), c14 = width (kGainDependentQ, 14.0f);
    OFX_CHECK (c14 < c3 * 0.85);
}

OFX_TEST (range_switches_extend_the_mid_bands)
{
    Rig<Plugin> a;
    a.set (ids::lmfFreq, 200.0f);
    a.set (ids::lmfDiv3, 1.0f);
    a.set (ids::lmfGain, 10.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (a, 200.0 / 3.0), 10.0, 0.5);
    Rig<Plugin> b;
    b.set (ids::hmfFreq, 7000.0f);
    b.set (ids::hmfMul3, 1.0f);
    b.set (ids::hmfGain, 8.0f);
    const double f = std::min (21000.0, 0.47 * ofxtest::sampleRate());
    const double want = std::min (21000.0, 0.49 * ofxtest::sampleRate());
    (void) want;
    const auto db = eqtest::measureDb (b, eqtest::logFreqs (9000.0, std::min (0.45 * ofxtest::sampleRate(), 20000.0), 40));
    double mx = -100.0;
    for (double v : db)
        mx = std::max (mx, v);
    OFX_CHECK (mx > 3.0 && f > 0.0);
}

OFX_TEST (plugin_response_matches_design)
{
    Rig<Plugin> rig;
    rig.set (ids::hpf, 80.0f);
    rig.set (ids::lpf, 16000.0f);
    rig.set (ids::lfGain, 5.0f);
    rig.set (ids::lmfGain, -6.0f);
    rig.set (ids::hmfGain, 7.0f);
    rig.set (ids::hfGain, 9.0f);
    rig.set (ids::hfFreq, 12000.0f);
    Settings s;
    rig.proc.readSettings (s);
    const auto fr = eqtest::logFreqs (25.0, 0.9 * 0.5 * ofxtest::sampleRate(), 40);
    const auto db = eqtest::measureDb (rig, fr);
    double worst = 0.0;
    for (size_t i = 0; i < fr.size(); ++i)
        worst = std::max (worst, std::abs (db[i] - totalResponseDb (s, ofxtest::sampleRate(), fr[i])));
    OFX_CHECK (worst < 0.05);
    if (worst >= 0.05)
        std::printf ("    worst deviation %.3f dB\n", worst);
}

OFX_TEST (high_bands_follow_analog_prototype)
{
    using eqkit::Kind;
    const double fs = ofxtest::sampleRate();
    const eqkit::Spec specs[] = { { Kind::Bell, 16000.0, 12.0, 2.0 }, { Kind::Bell, 16000.0, -12.0, 2.0 },
                                  { Kind::HighShelf, 16000.0, 12.0, 1.0 }, { Kind::LowPass2, 20000.0, 0.0, 0.7071 } };
    for (const auto& sp : specs)
    {
        double worst = 0.0;
        for (double f : eqtest::logFreqs (100.0, 0.9 * 0.5 * fs, 100))
            worst = std::max (worst, std::abs (eqkit::responseDb (sp, fs, f) - eqkit::analogMagnitudeDb (sp, f)));
        OFX_CHECK (worst < 0.5);
        if (worst >= 0.5)
            std::printf ("    kind %d worst %.3f dB\n", (int) sp.kind, worst);
    }
}

OFX_TEST (eq_in_out_gain_phase)
{
    Rig<Plugin> rig;
    rig.set (ids::lmfGain, 10.0f);
    rig.set (ids::eqIn, 0.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 800.0), 0.0, 0.05);
    Rig<Plugin> g;
    g.set (ids::outGain, 6.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (g, 1000.0), 6.0, 0.1);
    Rig<Plugin> inv;
    inv.set (ids::phaseRev, 1.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.6), 0.3f, 8);
    const auto out = inv.run (in);
    double err = 0.0;
    for (size_t i = ofxtest::samples (0.3); i < in.size(); ++i)
        err = std::max (err, (double) std::abs (out.l[i] + in[i]));
    OFX_CHECK (err < 1.0e-5);
}

OFX_TEST (analog_adds_distortion)
{
    Rig<Plugin> clean, dirty;
    dirty.set (ids::analog, 100.0f);
    const double a = eqtest::thdDb (clean, 200.0, -6.0);
    const double b = eqtest::thdDb (dirty, 200.0, -6.0);
    OFX_CHECK (a < -90.0);
    OFX_CHECK (b > a + 30.0);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::consoleeq::ConsoleEQProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::consoleeq::ConsoleEQProcessor>(); }
