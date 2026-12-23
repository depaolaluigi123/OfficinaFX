#include "TestUtil.h"

#include <ofx/dsp/EqKit.h>
#include <InductorEQDsp.h>
#include <InductorEQIds.h>
#include <InductorEQProcessor.h>

using namespace ofx::inductoreq;
using ofxtest::Rig;
namespace eqkit = ofx::eqkit;

namespace
{
using Plugin = InductorEQProcessor;

double rmsTail (const ofxtest::Signal& s) { return ofxtest::rmsDb (s, s.size() / 2); }
} // namespace

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (flat_settings_null_in_every_model)
{
    for (int m = 0; m < 4; ++m)
    {
        Rig<Plugin> rig;
        rig.set (ids::model, (float) m);
        const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 3);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::nullDb (out.l, in) < -120.0);
        OFX_CHECK (ofxtest::nullDb (out.r, in) < -120.0);
    }
}

OFX_TEST (step_lists_match_spec)
{
    OFX_CHECK (hpfSteps() == std::vector<float> ({ 0, 50, 80, 160, 300 }));
    OFX_CHECK (lf3Steps() == std::vector<float> ({ 35, 60, 110, 220 }));
    OFX_CHECK (mf3Steps() == std::vector<float> ({ 360, 700, 1600, 3200, 4800, 7200 }));
    OFX_CHECK (lpfSteps() == std::vector<float> ({ 0, 6000, 8000, 10000, 14000 }));
    OFX_CHECK (lmf4Steps().front() == 200.0f && lmf4Steps().back() == 1200.0f);
    OFX_CHECK (hmf4Steps().front() == 1500.0f && hmf4Steps().back() == 15000.0f);
}

OFX_TEST (stepped_values_snap_in_each_model)
{
    // fractional list indices land on a list entry; gains snap to 0.5 dB
    {
        Rig<Plugin> a, b;
        a.set (ids::mf3Freq, 3.4f);
        a.set (ids::mf3Gain, 9.0f);
        b.set (ids::mf3Freq, 3.0f);
        b.set (ids::mf3Gain, 9.0f);
        OFX_CHECK_NEAR (a.get (ids::mf3Freq), 3.0, 1.0e-6);
        OFX_CHECK_NEAR (eqtest::measureDbAt (a, 3200.0), eqtest::measureDbAt (b, 3200.0), 0.01);
        OFX_CHECK_NEAR (eqtest::measureDbAt (b, 3200.0), 9.0, 0.3);
        a.set (ids::lf3Gain, 3.3f);
        OFX_CHECK_NEAR (a.get (ids::lf3Gain), 3.5, 1.0e-6);
    }
    for (const char* id : { ids::hpf3, ids::lf3Freq, ids::hpf4, ids::lf4Freq, ids::lmf4Freq, ids::hmf4Freq, ids::lpf4, ids::mbFreq, ids::mtFreq,
                            ids::mxFreq, ids::tlFreq, ids::tmFreq, ids::thFreq })
    {
        Rig<Plugin> r;
        r.set (id, 1.6f);
        OFX_CHECK_NEAR (r.get (id), 2.0, 1.0e-6);
        r.set (id, 0.4f);
        OFX_CHECK_NEAR (r.get (id), 0.0, 1.0e-6);
    }
}

OFX_TEST (three_band_shapes)
{
    Rig<Plugin> rig;
    rig.set (ids::hpf3, 2.0f); // 80 Hz
    rig.set (ids::lf3Freq, 1.0f); // 60 Hz shelf
    rig.set (ids::lf3Gain, 10.0f);
    rig.set (ids::mf3Freq, 3.0f); // 3.2 kHz
    rig.set (ids::mf3Gain, -12.0f);
    rig.set (ids::hf3Gain, 8.0f);
    Settings st;
    rig.proc.readSettings (st);
    eqkit::Spec sp[kStages];
    makeSpecs (st, 0, sp);
    const auto db = eqtest::measureDb (rig, { 3200.0, 14000.0 });
    OFX_CHECK_NEAR (db[0], -12.0, 0.6);
    OFX_CHECK_NEAR (db[1], eqkit::analogMagnitudeDb (sp[1], 14000.0) + eqkit::analogMagnitudeDb (sp[2], 14000.0) + eqkit::analogMagnitudeDb (sp[3], 14000.0) + 0.0 * eqkit::analogMagnitudeDb (sp[0], 14000.0), 0.7);
    OFX_CHECK (db[1] > 3.0);
    Rig<Plugin> hp;
    hp.set (ids::hpf3, 2.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (hp, 80.0), -3.0, 0.5);
}

OFX_TEST (four_band_q_and_lpf)
{
    auto width = [] (bool hiQ)
    {
        Rig<Plugin> rig;
        rig.set (ids::model, (float) kFourBand);
        rig.set (ids::lmf4Freq, 4.0f); // 800 Hz
        rig.set (ids::lmf4Gain, 10.0f);
        rig.set (ids::lmf4HiQ, hiQ ? 1.0f : 0.0f);
        const auto fr = eqtest::logFreqs (100.0, 8000.0, 200);
        const auto db = eqtest::measureDb (rig, fr);
        double lo = 0.0, hi = 0.0;
        for (size_t i = 1; i < fr.size(); ++i)
        {
            if (db[i - 1] < 5.0 && db[i] >= 5.0 && lo == 0.0) lo = fr[i];
            if (db[i - 1] >= 5.0 && db[i] < 5.0) hi = fr[i];
        }
        return std::log2 (hi / lo);
    };
    OFX_CHECK (width (true) < width (false) * 0.5);
    Rig<Plugin> rig;
    rig.set (ids::model, (float) kFourBand);
    rig.set (ids::lpf4, 3.0f); // 10 kHz
    OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 10000.0), -3.0, 0.6);
}

OFX_TEST (mastering_independent_channels)
{
    const int n = ofxtest::samples (0.8);
    const auto tone = ofxtest::sine (n, 100.0, -20.0);
    ofxtest::Signal neg = tone;
    for (auto& v : neg)
        v = -v;
    {   // M/S: boost the mid only
        Rig<Plugin> rig;
        rig.set (ids::model, (float) kMastering);
        rig.set (ids::stereoMode, (float) kMidSide);
        rig.set (ids::mbFreq, 5.0f); // 300 Hz low shelf
        rig.set (ids::mbGain, 8.0f);
        rig.set (ids::mbGainB, 0.0f);
        const auto mid = rig.run (tone, tone);                       // L = R: pure mid
        OFX_CHECK (rmsTail (mid.l) - rmsTail (tone) > 6.5);
        const auto side = rig.run (tone, neg);                       // L = -R: pure side
        OFX_CHECK_NEAR (rmsTail (side.l) - rmsTail (tone), 0.0, 0.3);
    }
    {   // L/R: boost the right only
        Rig<Plugin> rig;
        rig.set (ids::model, (float) kMastering);
        rig.set (ids::stereoMode, (float) kLeftRight);
        rig.set (ids::mbFreq, 5.0f);
        rig.set (ids::mbGain, 0.0f);
        rig.set (ids::mbGainB, 8.0f);
        const auto out = rig.run (tone, tone);
        OFX_CHECK_NEAR (rmsTail (out.l) - rmsTail (tone), 0.0, 0.3);
        OFX_CHECK (rmsTail (out.r) - rmsTail (tone) > 6.5);
    }
    {   // linked: both channels follow gain A
        Rig<Plugin> rig;
        rig.set (ids::model, (float) kMastering);
        rig.set (ids::mbFreq, 5.0f);
        rig.set (ids::mbGain, 6.0f);
        rig.set (ids::mbGainB, -6.0f);
        const auto out = rig.run (tone, tone);
        OFX_CHECK_NEAR (rmsTail (out.l), rmsTail (out.r), 0.01);
        OFX_CHECK (rmsTail (out.l) - rmsTail (tone) > 4.5);
    }
}

OFX_TEST (mastering_width_changes_the_bell)
{
    auto width = [] (int w)
    {
        Rig<Plugin> rig;
        rig.set (ids::model, (float) kMastering);
        rig.set (ids::mtFreq, 2.0f); // 4 kHz
        rig.set (ids::mtBell, 1.0f);
        rig.set (ids::mtGain, 8.0f);
        rig.set (ids::mtWidth, (float) w);
        const auto fr = eqtest::logFreqs (500.0, std::min (18000.0, 0.45 * ofxtest::sampleRate()), 200);
        const auto db = eqtest::measureDb (rig, fr);
        double lo = 0.0, hi = 0.0;
        for (size_t i = 1; i < fr.size(); ++i)
        {
            if (db[i - 1] < 4.0 && db[i] >= 4.0 && lo == 0.0) lo = fr[i];
            if (db[i - 1] >= 4.0 && db[i] < 4.0) hi = fr[i];
        }
        return std::log2 (hi / lo);
    };
    const double n = width (kNarrow), m = width (kMedium), w = width (kWide);
    OFX_CHECK (n < m && m < w);
}

OFX_TEST (tube_shelf_boost_and_cut_interact)
{
    Rig<Plugin> rig;
    rig.set (ids::model, (float) kTubeShelf);
    rig.set (ids::tlFreq, 2.0f); // 80 Hz
    rig.set (ids::tlBoost, 9.0f);
    rig.set (ids::tlCut, 6.0f);
    const auto db = eqtest::measureDb (rig, { 20.0, 40.0, 150.0, 300.0, 600.0, 3000.0 });
    OFX_CHECK (db[0] > 2.0);     // net boost at the bottom
    OFX_CHECK (std::min (db[2], db[3]) < -0.5);    // dip above the boost
    OFX_CHECK_NEAR (db[5], 0.0, 0.3);
    std::printf ("    boost 9 + cut 6 @80 Hz: 20 Hz %.1f, 150 Hz %.1f, 300 Hz %.1f, 600 Hz %.1f dB\n", db[0], db[2], db[3], db[4]);
}

OFX_TEST (high_shelf_follows_analog_prototype)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    rig.set (ids::hf3Gain, 16.0f);
    Settings s;
    rig.proc.readSettings (s);
    eqkit::Spec sp[kStages];
    makeSpecs (s, 0, sp);
    const auto fr = eqtest::logFreqs (500.0, 0.9 * 0.5 * fs, 40);
    const auto db = eqtest::measureDb (rig, fr);
    double worst = 0.0;
    for (size_t i = 0; i < fr.size(); ++i)
        worst = std::max (worst, std::abs (db[i] - eqkit::analogMagnitudeDb (sp[3], fr[i])));
    OFX_CHECK (worst < 0.5);
    if (worst >= 0.5)
        std::printf ("    worst %.3f dB\n", worst);
}

OFX_TEST (drive_distorts_lows_more_than_highs)
{
    Rig<Plugin> low, high;
    low.set (ids::preampDrive, 80.0f);
    high.set (ids::preampDrive, 80.0f);
    const double lowThd = eqtest::thdDb (low, 60.0, -12.0);
    const double highThd = eqtest::thdDb (high, 3000.0, -12.0);
    std::printf ("    THD at -12 dBFS, drive 80%%: 60 Hz %.1f dB, 3 kHz %.1f dB\n", lowThd, highThd);
    OFX_CHECK (lowThd > highThd + 6.0);
    OFX_CHECK (lowThd > -40.0);
    Rig<Plugin> off;
    off.set (ids::preampDrive, 80.0f);
    off.set (ids::preampOn, 0.0f);
    OFX_CHECK (eqtest::thdDb (off, 60.0, -12.0) < -90.0);
    Rig<Plugin> clean;
    OFX_CHECK (eqtest::thdDb (clean, 60.0, -12.0) < -90.0);
}

OFX_TEST (noise_phase_and_gains)
{
    {
        Rig<Plugin> rig;
        const auto silent = rig.run (ofxtest::silence (ofxtest::samples (0.3)));
        OFX_CHECK (ofxtest::peakLinear (silent.l) <= ofxtest::kSampleTolerance);
        rig.set (ids::noise, 1.0f);
        const auto hiss = rig.run (ofxtest::silence (ofxtest::samples (0.5)));
        const double level = ofxtest::rmsDb (hiss.l);
        OFX_CHECK (level > -110.0 && level < -75.0);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::inGain, 6.0f);
        rig.set (ids::outGain, -2.0f);
        OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 1000.0), 4.0, 0.1);
        Rig<Plugin> inv;
        inv.set (ids::phase, 1.0f);
        const auto in = ofxtest::noise (ofxtest::samples (0.6), 0.3f, 8);
        const auto out = inv.run (in);
        double err = 0.0;
        for (size_t i = ofxtest::samples (0.3); i < in.size(); ++i)
            err = std::max (err, (double) std::abs (out.l[i] + in[i]));
        OFX_CHECK (err < 1.0e-5);
    }
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::inductoreq::InductorEQProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::inductoreq::InductorEQProcessor>(); }
