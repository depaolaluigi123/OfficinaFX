#include "TestUtil.h"

#include <ofx/dsp/EqKit.h>
#include <ProportionalEQDsp.h>
#include <ProportionalEQIds.h>
#include <ProportionalEQProcessor.h>

using namespace ofx::proportionaleq;
using ofxtest::Rig;
namespace eqkit = ofx::eqkit;

namespace
{
using Plugin = ProportionalEQProcessor;

double widthOctaves (const std::vector<double>& freqs, const std::vector<double>& db, double peakDb)
{
    const double level = peakDb - 3.0;
    double lo = -1.0, hi = -1.0;
    for (size_t i = 1; i < freqs.size(); ++i)
    {
        if (db[i - 1] < level && db[i] >= level && lo < 0.0)
            lo = freqs[i - 1] + (freqs[i] - freqs[i - 1]) * (level - db[i - 1]) / (db[i] - db[i - 1]);
        if (db[i - 1] >= level && db[i] < level)
            hi = freqs[i - 1] + (freqs[i] - freqs[i - 1]) * (db[i - 1] - level) / (db[i - 1] - db[i]);
    }
    return (lo > 0.0 && hi > 0.0) ? std::log2 (hi / lo) : 0.0;
}
} // namespace

// ------------------------------------------------------------------------------ generic checks
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// ------------------------------------------------------------------------------ DSP
OFX_TEST (flat_settings_null)
{
    for (int layout = 0; layout < 3; ++layout)
    {
        Rig<Plugin> rig;
        rig.set (ids::layout, (float) layout);
        const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 3);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::nullDb (out.l, in) < -120.0);
        OFX_CHECK (ofxtest::nullDb (out.r, in) < -120.0);
    }
}

// The digital design must follow the analog prototype up to 0.9 x Nyquist (no cramping).
OFX_TEST (high_frequency_design_matches_analog)
{
    using eqkit::Kind;
    using eqkit::Spec;
    const double fs = ofxtest::sampleRate();
    const double top = 0.9 * 0.5 * fs;
    const Spec specs[] = {
        { Kind::Bell, 18000.0, 12.0, 2.5 },   { Kind::Bell, 18000.0, -12.0, 1.0 }, { Kind::Bell, 12000.0, 9.0, 0.5 },
        { Kind::HighShelf, 15000.0, 10.0, 0.7 }, { Kind::HighShelf, 10000.0, -10.0, 0.5 }, { Kind::HighShelf, 20000.0, 12.0, 0.6 },
        { Kind::LowShelf, 300.0, 12.0, 0.6 }, { Kind::LowPass2, 15000.0, 0.0, 0.7071 },
    };
    for (const auto& sp : specs)
    {
        double worst = 0.0;
        for (double f : eqtest::logFreqs (100.0, top, 120))
            worst = std::max (worst, std::abs (eqkit::responseDb (sp, fs, f) - eqkit::analogMagnitudeDb (sp, f)));
        OFX_CHECK (worst < 0.5);
        if (worst >= 0.5)
            std::printf ("    kind %d f %.0f gain %.1f q %.2f: worst error %.3f dB\n", (int) sp.kind, sp.freq, sp.gainDb, sp.q, worst);
    }
}

OFX_TEST (plugin_response_matches_design)
{
    Rig<Plugin> rig;
    rig.set (ids::layout, (float) kFourBand);
    rig.set (ids::lf4Gain, 6.0f);
    rig.set (ids::lmf4Gain, -4.0f);
    rig.set (ids::hmf4Gain, 8.0f);
    rig.set (ids::hf4Gain, 6.0f);
    rig.set (ids::hf4Freq, 5.0f); // 20 kHz
    rig.set (ids::hf4Peak, 1.0f);
    Settings s;
    rig.proc.readSettings (s);
    const auto freqs = eqtest::logFreqs (30.0, 0.9 * 0.5 * ofxtest::sampleRate(), 40);
    const auto measured = eqtest::measureDb (rig, freqs);
    double worst = 0.0;
    for (size_t i = 0; i < freqs.size(); ++i)
        worst = std::max (worst, std::abs (measured[i] - totalResponseDb (s, ofxtest::sampleRate(), freqs[i])));
    OFX_CHECK (worst < 0.05);
    if (worst >= 0.05)
        std::printf ("    worst deviation %.3f dB\n", worst);
}

OFX_TEST (high_peak_near_nyquist_follows_prototype)
{
    // 4-band, highest band as a peak at 20 kHz, +12 dB (measured through the plugin)
    Rig<Plugin> rig;
    rig.set (ids::layout, (float) kFourBand);
    rig.set (ids::hf4Freq, 5.0f);
    rig.set (ids::hf4Peak, 1.0f);
    rig.set (ids::hf4Gain, 12.0f);
    rig.set (ids::stepped, 0.0f);
    const double fs = ofxtest::sampleRate();
    const double top = std::min (0.9 * 0.5 * fs, 19800.0);
    const auto freqs = eqtest::logFreqs (500.0, top, 30);
    const auto measured = eqtest::measureDb (rig, freqs);
    const eqkit::Spec sp { eqkit::Kind::Bell, std::min (20000.0, 0.49 * fs), 12.0, proportionalQ (12.0) };
    double worst = 0.0;
    for (size_t i = 0; i < freqs.size(); ++i)
        worst = std::max (worst, std::abs (measured[i] - eqkit::analogMagnitudeDb (sp, freqs[i])));
    OFX_CHECK (worst < 0.5);
    if (worst >= 0.5)
        std::printf ("    worst deviation from analog %.3f dB\n", worst);
}

OFX_TEST (proportional_q_narrows_with_gain)
{
    OFX_CHECK_NEAR (proportionalQ (2.0), 0.5, 1.0e-9);
    OFX_CHECK_NEAR (proportionalQ (-12.0), 2.5, 1.0e-9);
    const auto freqs = eqtest::logFreqs (300.0, 30000.0 > 0.45 * ofxtest::sampleRate() ? 0.45 * ofxtest::sampleRate() : 30000.0, 160);
    double width[2];
    int k = 0;
    for (float gain : { 4.0f, 12.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::mf3Freq, 3.0f); // 3 kHz
        rig.set (ids::mf3Gain, gain);
        const auto db = eqtest::measureDb (rig, freqs);
        double peak = -100.0;
        for (double v : db)
            peak = std::max (peak, v);
        OFX_CHECK_NEAR (peak, (double) gain, 0.4);
        width[k++] = widthOctaves (freqs, db, peak);
    }
    OFX_CHECK (width[0] > 0.0 && width[1] > 0.0);
    OFX_CHECK (width[1] < width[0] * 0.7);
    std::printf ("    -3 dB width: %.2f oct at +4 dB, %.2f oct at +12 dB\n", width[0], width[1]);
}

OFX_TEST (stepped_values_snap)
{
    const double fs = ofxtest::sampleRate();
    {
        // gain snaps to 2 dB steps when "stepped" is on, continuous otherwise
        Rig<Plugin> a, b;
        a.set (ids::mf3Gain, 3.2f);
        b.set (ids::mf3Gain, 4.0f);
        OFX_CHECK_NEAR (eqtest::measureDbAt (a, 3000.0), eqtest::measureDbAt (b, 3000.0), 0.01);
        Rig<Plugin> c;
        c.set (ids::stepped, 0.0f);
        c.set (ids::mf3Gain, 3.2f);
        OFX_CHECK_NEAR (eqtest::measureDbAt (c, 3000.0), 3.2, 0.3);
    }
    {
        // the frequency is a list index: fractional values land on a list entry
        Rig<Plugin> a, b;
        a.set (ids::mf3Freq, 4.4f); // 5 kHz
        a.set (ids::mf3Gain, 6.0f);
        b.set (ids::mf3Freq, 4.0f);
        b.set (ids::mf3Gain, 6.0f);
        OFX_CHECK_NEAR (a.get (ids::mf3Freq), 4.0, 1.0e-6);
        OFX_CHECK_NEAR (eqtest::measureDbAt (a, 5000.0), eqtest::measureDbAt (b, 5000.0), 0.01);
        OFX_CHECK_NEAR (eqtest::measureDbAt (b, 5000.0), 6.0, 0.3);
    }
    OFX_CHECK (fs > 0.0);
}

OFX_TEST (step_lists_match_spec)
{
    OFX_CHECK (stepList (0, 0) == std::vector<float> ({ 50, 100, 200, 300, 400 }));
    OFX_CHECK (stepList (0, 1) == std::vector<float> ({ 400, 800, 1500, 3000, 5000, 8000, 12000 }));
    OFX_CHECK (stepList (0, 2) == std::vector<float> ({ 7000, 10000, 12500, 15000, 20000 }));
    OFX_CHECK (stepList (1, 0).size() == 7 && stepList (1, 1).size() == 7 && stepList (1, 2).size() == 7 && stepList (1, 3).size() == 6);
}

OFX_TEST (band_limit_filters)
{
    Rig<Plugin> rig;
    rig.set (ids::bandLimit, 1.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 50.0), -3.0, 0.5);
    OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 1000.0), 0.0, 0.2);
    OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 15000.0), -3.0, 0.7);
}

OFX_TEST (graphic_layout_bands)
{
    Rig<Plugin> rig;
    rig.set (ids::layout, (float) kGraphic);
    rig.set (ids::gr[5], 8.0f);
    rig.set (ids::gr[1], -6.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 1000.0), 8.0, 0.4);
    OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 63.0), -6.0, 0.5);
    OFX_CHECK (std::abs (eqtest::measureDbAt (rig, 16000.0)) < 0.5);
}

OFX_TEST (eq_in_and_polarity)
{
    Rig<Plugin> rig;
    rig.set (ids::mf3Gain, 8.0f);
    rig.set (ids::inOn, 0.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 3000.0), 0.0, 0.05);
    Rig<Plugin> inv;
    inv.set (ids::polarity, 1.0f);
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
    std::printf ("    THD clean %.1f dB, analog 100%% %.1f dB\n", a, b);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::proportionaleq::ProportionalEQProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::proportionaleq::ProportionalEQProcessor>(); }
