#include "TestUtil.h"

#include <ofx/dsp/EqKit.h>
#include <PassiveEQDsp.h>
#include <PassiveEQIds.h>
#include <PassiveEQProcessor.h>

using namespace ofx::passiveeq;
using ofxtest::Rig;
namespace eqkit = ofx::eqkit;

namespace
{
using Plugin = PassiveEQProcessor;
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

OFX_TEST (step_lists_match_spec)
{
    OFX_CHECK (lowSteps() == std::vector<float> ({ 20, 30, 60, 100 }));
    OFX_CHECK (highSteps() == std::vector<float> ({ 3000, 4000, 5000, 8000, 10000, 12000, 16000 }));
    OFX_CHECK (highAttenSteps() == std::vector<float> ({ 5000, 10000, 20000 }));
    OFX_CHECK (lmSteps() == std::vector<float> ({ 200, 300, 500, 700, 1000 }));
    OFX_CHECK (midSteps().size() == 11 && midSteps().front() == 200.0f && midSteps().back() == 7000.0f);
    OFX_CHECK (hmSteps() == std::vector<float> ({ 1500, 2000, 3000, 4000, 5000 }));
    for (const char* id : { ids::lowFreq, ids::highFreq, ids::highAttenFreq, ids::lmFreq, ids::midFreq, ids::hmFreq })
    {
        Rig<Plugin> r;
        r.set (id, 1.4f);
        OFX_CHECK_NEAR (r.get (id), 1.0, 1.0e-6);
    }
}

// Spec test: boost and cut at the same dial value on the same frequency.
OFX_TEST (low_boost_and_attenuation_leave_a_dip_above_the_boost)
{
    Rig<Plugin> rig;
    rig.set (ids::section, (float) kProgram);
    rig.set (ids::lowFreq, 2.0f); // 60 Hz
    rig.set (ids::lowBoost, 5.0f);
    rig.set (ids::lowAtten, 5.0f);
    const auto fr = eqtest::logFreqs (100.0, 300.0, 24);
    const auto dip = eqtest::measureDb (rig, fr);
    double mn = 100.0;
    for (double v : dip)
        mn = std::min (mn, v);
    const auto low = eqtest::measureDb (rig, { 20.0, 30.0, 40.0 }, 1.5);
    std::printf ("    5/5 at 60 Hz: 20 Hz %.2f, 30 Hz %.2f, 40 Hz %.2f dB; minimum between 100 and 300 Hz %.2f dB\n", low[0], low[1], low[2], mn);
    OFX_CHECK (low[0] > 1.0 && low[1] > 0.8);
    OFX_CHECK (mn < -1.0);
    // either control alone is a plain shelf
    Rig<Plugin> boost, cut;
    boost.set (ids::section, (float) kProgram);
    boost.set (ids::lowFreq, 2.0f);
    boost.set (ids::lowBoost, 6.0f);
    cut.set (ids::section, (float) kProgram);
    cut.set (ids::lowFreq, 2.0f);
    cut.set (ids::lowAtten, 6.0f);
    OFX_CHECK (eqtest::measureDbAt (boost, 20.0) > 8.0);
    OFX_CHECK (eqtest::measureDbAt (cut, 20.0) < -5.0);
    OFX_CHECK_NEAR (eqtest::measureDbAt (boost, 5000.0), 0.0, 0.3);
}

OFX_TEST (high_boost_bandwidth_and_attenuation)
{
    auto width = [] (float bw)
    {
        Rig<Plugin> rig;
        rig.set (ids::section, (float) kProgram);
        rig.set (ids::highFreq, 3.0f); // 8 kHz
        rig.set (ids::highBoost, 5.0f);
        rig.set (ids::bandwidth, bw);
        const auto fr = eqtest::logFreqs (1000.0, std::min (20000.0, 0.45 * ofxtest::sampleRate()), 200);
        const auto db = eqtest::measureDb (rig, fr);
        double peak = -100.0;
        for (double v : db)
            peak = std::max (peak, v);
        const double level = peak - 3.0;
        double lo = 0.0, hi = 0.0;
        for (size_t i = 1; i < fr.size(); ++i)
        {
            if (db[i - 1] < level && db[i] >= level && lo == 0.0) lo = fr[i];
            if (db[i - 1] >= level && db[i] < level) hi = fr[i];
        }
        return std::pair<double, double> { peak, hi > 0.0 && lo > 0.0 ? std::log2 (hi / lo) : 10.0 };
    };
    const auto sharp = width (0.0f), broad = width (10.0f);
    OFX_CHECK (sharp.second < broad.second);
    OFX_CHECK_NEAR (sharp.first, 8.0, 0.5);
    Rig<Plugin> rig;
    rig.set (ids::section, (float) kProgram);
    rig.set (ids::highAttenFreq, 1.0f); // 10 kHz
    rig.set (ids::highAtten, 8.0f);
    const double f = std::min (19000.0, 0.43 * ofxtest::sampleRate());
    OFX_CHECK (eqtest::measureDbAt (rig, f) < -6.0);
    OFX_CHECK_NEAR (eqtest::measureDbAt (rig, 500.0), 0.0, 0.2);
}

OFX_TEST (sections_select_what_is_active)
{
    auto setup = [] (Rig<Plugin>& r, int section)
    {
        r.set (ids::section, (float) section);
        r.set (ids::lowBoost, 5.0f);
        r.set (ids::midDip, 6.0f);
        r.set (ids::midFreq, 6.0f); // 2 kHz
    };
    Rig<Plugin> prog, mid, both;
    setup (prog, kProgram);
    setup (mid, kMid);
    setup (both, kBoth);
    OFX_CHECK (eqtest::measureDbAt (prog, 20.0) > 4.0);
    OFX_CHECK_NEAR (eqtest::measureDbAt (prog, 2000.0), 0.0, 0.2);
    OFX_CHECK_NEAR (eqtest::measureDbAt (mid, 20.0), 0.0, 0.2);
    OFX_CHECK (eqtest::measureDbAt (mid, 2000.0) < -5.0);
    OFX_CHECK (eqtest::measureDbAt (both, 20.0) > 4.0);
    OFX_CHECK (eqtest::measureDbAt (both, 2000.0) < -5.0);
}

OFX_TEST (mid_peaks)
{
    Rig<Plugin> rig;
    rig.set (ids::section, (float) kMid);
    rig.set (ids::lmFreq, 4.0f);   // 1 kHz
    rig.set (ids::lmPeak, 8.0f);
    rig.set (ids::hmFreq, 2.0f);   // 3 kHz
    rig.set (ids::hmPeak, 6.0f);
    Settings s;
    rig.proc.readSettings (s);
    const auto db = eqtest::measureDb (rig, { 1000.0, 3000.0 });
    OFX_CHECK_NEAR (db[0], totalResponseDb (s, ofxtest::sampleRate(), 1000.0), 0.05);
    OFX_CHECK (db[0] > 6.0 && db[1] > 5.0);
}

OFX_TEST (plugin_response_matches_design_and_prototype)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    rig.set (ids::lowBoost, 7.0f);
    rig.set (ids::lowAtten, 3.0f);
    rig.set (ids::highFreq, 6.0f); // 16 kHz
    rig.set (ids::highBoost, 6.0f);
    rig.set (ids::bandwidth, 3.0f);
    rig.set (ids::highAttenFreq, 2.0f); // 20 kHz shelf
    rig.set (ids::highAtten, 4.0f);
    rig.set (ids::hmPeak, 5.0f);
    Settings s;
    rig.proc.readSettings (s);
    eqkit::Spec sp[kStages];
    makeSpecs (s, sp);
    const auto fr = eqtest::logFreqs (30.0, 0.9 * 0.5 * fs, 40);
    const auto db = eqtest::measureDb (rig, fr);
    double worstDesign = 0.0, worstAnalog = 0.0;
    for (size_t i = 0; i < fr.size(); ++i)
    {
        worstDesign = std::max (worstDesign, std::abs (db[i] - totalResponseDb (s, fs, fr[i])));
        double analog = 0.0;
        for (const auto& x : sp)
            if (x.kind != eqkit::Kind::Off && std::abs (x.gainDb) > 1.0e-6)
                analog += eqkit::analogMagnitudeDb (x, fr[i]);
        worstAnalog = std::max (worstAnalog, std::abs (db[i] - analog));
    }
    OFX_CHECK (worstDesign < 0.05);
    OFX_CHECK (worstAnalog < 0.6);
    std::printf ("    deviation from design %.3f dB, from analog prototypes %.3f dB\n", worstDesign, worstAnalog);
}

OFX_TEST (tube_drive_gain_and_eq_in)
{
    Rig<Plugin> clean, tube;
    tube.set (ids::tubeDrive, 100.0f);
    const double a = eqtest::thdDb (clean, 100.0, -6.0);
    const double b = eqtest::thdDb (tube, 100.0, -6.0);
    OFX_CHECK (a < -90.0);
    OFX_CHECK (b > a + 30.0);
    Rig<Plugin> g;
    g.set (ids::gain, 6.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (g, 1000.0), 6.0, 0.1);
    Rig<Plugin> off;
    off.set (ids::lowBoost, 8.0f);
    off.set (ids::inOn, 0.0f);
    OFX_CHECK_NEAR (eqtest::measureDbAt (off, 20.0), 0.0, 0.05);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::passiveeq::PassiveEQProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::passiveeq::PassiveEQProcessor>(); }
