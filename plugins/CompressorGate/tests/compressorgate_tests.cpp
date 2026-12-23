// Mandatory tests of Officina Compressor Gate (see plugins/CompressorGate/SPEC.md); run at 44.1 and 96 kHz by CTest.
// Generic checks (fuzz, state, mono, bypass, translations, editor) come from ofx/test/ProcessorTests.h.
#include <ofx/test/ProcessorTests.h>

#include <CompressorGateIds.h>
#include <CompressorGateProcessor.h>
#include <CompressorGateStrings.h>

#include <algorithm>
#include <random>

using namespace ofx::compressorgate;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;
using ofxtest::peakDb;
using ofxtest::concat;
using ofxtest::FuzzOptions;
using ofxtest::checkFuzz;
using ofxtest::checkStateRoundTrip;
using ofxtest::checkTranslations;
using ofxtest::checkMonoSwitch;
using ofxtest::checkBypass;
using ofxtest::checkEditorRenders;
using ofxtest::checkParameterText;
using ofxtest::checkPresetsProcess;

namespace
{
using Rig = ofxtest::Rig<CompressorGateProcessor>;

// short aliases used by the tests below
Signal makeSine (int n, double freq, double peakDb, double) { return ofxtest::sine (n, freq, peakDb); }
Signal makeNoise (int n, float amp, unsigned seed) { return ofxtest::noise (n, amp, seed); }
Signal makeConst (int n, float v) { return ofxtest::constant (n, v); }
double rms (const Signal& s) { return ofxtest::rmsLinear (s); }
double peakDbTail (const Signal& s, double seconds) { return ofxtest::peakDbTail (s, seconds); }
} // namespace
// 1. Transparency -------------------------------------------------------------------------
OFX_TEST (t01_transparency)
{
    Rig rig;
    rig.set (ids::compOn, 0);
    rig.set (ids::gateOn, 0);
    const auto in = makeNoise (samples (1.0), 0.5f, 1);
    const auto in2 = makeSine (samples (1.0), 440.0, -6.0, sampleRate());
    const auto [l, r] = rig.run (in, in2);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        maxDiff = std::max ({ maxDiff, (double) std::abs (l[i] - in[i]), (double) std::abs (r[i] - in2[i]) });
    OFX_CHECK (maxDiff < 1.0e-6);
}

// 2. Static ratio -------------------------------------------------------------------------
OFX_TEST (t02_static_ratio)
{
    Rig rig;
    rig.set (ids::threshold, -20);
    rig.set (ids::ratio, 4);
    rig.set (ids::knee, 0);
    rig.set (ids::makeup, 0);
    const auto in = makeSine (samples (2.0), 1000.0, -10.0, sampleRate());
    const auto [l, r] = rig.run (in, in);
    OFX_CHECK_NEAR (peakDbTail (l, 0.25), -17.5, 0.3);
    OFX_CHECK_NEAR (peakDbTail (r, 0.25), -17.5, 0.3);
}

// 3. Knee ---------------------------------------------------------------------------------
// Knee formula (1/R - 1) * (x - T + W/2)^2 / (2W) gives (0.25 - 1) * 5^2 / 20 = -0.9375 dB
// at x = T (W = 10, R = 4).
OFX_TEST (t03_knee)
{
    Rig rig;
    rig.set (ids::threshold, -20);
    rig.set (ids::ratio, 4);
    rig.set (ids::knee, 10);
    const float level = (float) std::pow (10.0, -20.0 / 20.0);
    const auto in = makeConst (samples (3.0), level);
    const auto [l, r] = rig.run (in, in);
    const double reduction = -20.0 * std::log10 ((double) l.back() / (double) level);
    OFX_CHECK_NEAR (reduction, 0.9375, 0.1);
}

// 4. Gate ---------------------------------------------------------------------------------
OFX_TEST (t04_gate)
{
    {
        Rig rig;
        rig.set (ids::compOn, 0);
        rig.set (ids::gateOn, 1);
        rig.set (ids::gateOpen, -40);
        rig.set (ids::gateRange, -40);
        const auto in = makeSine (samples (3.0), 1000.0, -60.0, sampleRate());
        const auto [l, r] = rig.run (in, in);
        OFX_CHECK_NEAR (peakDbTail (l, 0.25), -100.0, 1.0);
    }
    {
        Rig rig;
        rig.set (ids::compOn, 0);
        rig.set (ids::gateOn, 1);
        rig.set (ids::gateOpen, -40);
        rig.set (ids::gateRange, -40);
        const auto in = makeSine (samples (2.0), 1000.0, -20.0, sampleRate());
        const auto [l, r] = rig.run (in, in);
        OFX_CHECK_NEAR (peakDbTail (l, 0.25), -20.0, 0.1);
    }
}

// 5. Hysteresis ---------------------------------------------------------------------------
OFX_TEST (t05_hysteresis)
{
    auto configure = [] (Rig& rig)
    {
        rig.set (ids::compOn, 0);
        rig.set (ids::gateOn, 1);
        rig.set (ids::gateOpen, -40);
        rig.set (ids::gateClose, -56);
        rig.set (ids::gateRange, -40);
    };
    {
        Rig rig; // was open: a level between close and open keeps the gate open
        configure (rig);
        const auto in = concat ({ makeSine (samples (0.5), 1000.0, -30.0, sampleRate()),
                                  makeSine (samples (1.5), 1000.0, -48.0, sampleRate()) });
        const auto [l, r] = rig.run (in, in);
        OFX_CHECK_NEAR (peakDbTail (l, 0.25), -48.0, 0.3);
    }
    {
        Rig rig; // never opened: the same level stays closed
        configure (rig);
        const auto in = makeSine (samples (2.0), 1000.0, -48.0, sampleRate());
        const auto [l, r] = rig.run (in, in);
        OFX_CHECK_NEAR (peakDbTail (l, 0.25), -88.0, 1.0);
    }
}

// 6. Split null ---------------------------------------------------------------------------
OFX_TEST (t06_split_null)
{
    Rig rig;
    rig.set (ids::filterMode, kSplit);
    rig.set (ids::filterType, kBandPass);
    rig.set (ids::filterFreq, 5000);
    rig.set (ids::threshold, 0);
    const auto in = makeNoise (samples (1.0), 0.25f, 7);
    const auto [l, r] = rig.run (in, in);
    Signal diff (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        diff[i] = l[i] - in[i];
    const double nullDb = 20.0 * std::log10 (std::max (rms (diff), 1.0e-20) / rms (in));
    OFX_CHECK (nullDb < -90.0);
}

// 7. Mono ---------------------------------------------------------------------------------
OFX_TEST (t07_mono)
{
    Rig rig;
    rig.set (ids::mono, 1);
    const auto in = makeSine (samples (0.5), 1000.0, -10.0, sampleRate());
    const Signal silence (in.size(), 0.0f);
    const auto [l, r] = rig.run (in, silence);
    bool identical = true;
    for (size_t i = 0; i < l.size(); ++i)
        identical = identical && ofxtest::sampleNear (l[i], r[i]);
    OFX_CHECK (identical);
    OFX_CHECK (peakDb (l, 0, l.size()) > -30.0);
}

// 8. Lookahead / latency ------------------------------------------------------------------
OFX_TEST (t08_lookahead_latency)
{
    Rig rig;
    rig.set (ids::lookahead, 1);
    rig.set (ids::compOn, 0);
    rig.set (ids::mix, 50);
    const int expected = (int) std::lround (0.002 * sampleRate());
    OFX_CHECK (rig.proc.getLatencySamples() == expected);

    const auto in = makeNoise (samples (0.5), 0.4f, 3);
    const auto [l, r] = rig.run (in, in, nullptr, nullptr, 333);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
    {
        const float ref = i >= (size_t) expected ? in[i - (size_t) expected] : 0.0f;
        maxDiff = std::max (maxDiff, (double) std::abs (l[i] - ref));
    }
    OFX_CHECK (maxDiff < 1.0e-6);

    Rig off; // lookahead off: no latency
    OFX_CHECK (off.proc.getLatencySamples() == 0);
}

// 9. Robustness (shared fuzz runner) ----------------------------------------------------------
OFX_TEST (t09_robustness)
{
    checkFuzz<CompressorGateProcessor>();
    FuzzOptions sc;
    sc.sidechain = true;
    sc.blocks = 300;
    checkFuzz<CompressorGateProcessor> (sc);
}

// 10. State -------------------------------------------------------------------------------
OFX_TEST (t10_state_roundtrip)
{
    checkStateRoundTrip<CompressorGateProcessor>();

    Rig a;
    a.proc.getPresets().loadPreset (3); // "Bus Glue"
    juce::MemoryBlock block;
    a.proc.getStateInformation (block);
    Rig b;
    b.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (b.proc.getPresets().getCurrentName() == "Bus Glue");
}

// 11. External sidechain ------------------------------------------------------------------
OFX_TEST (t11_external_sidechain)
{
    Rig rig (true);
    rig.set (ids::scSource, 1);
    rig.set (ids::threshold, -20);
    rig.set (ids::ratio, 4);
    rig.set (ids::knee, 0);
    rig.set (ids::attack, 1);
    rig.set (ids::release, 50);

    const int quiet = samples (0.4), burst = samples (0.4), tail = samples (0.8);
    const auto mainSig = makeConst (quiet + burst + tail, 0.1f); // -20 dBFS: below the threshold on its own
    const auto sc = concat ({ Signal ((size_t) quiet, 0.0f), makeSine (burst, 1000.0, -6.0, sampleRate()),
                              Signal ((size_t) tail, 0.0f) });
    const auto [l, r] = rig.run (mainSig, mainSig, &sc, &sc);

    auto level = [&] (double fromSec, double toSec)
    {
        return peakDb (l, (size_t) (fromSec * sampleRate()), (size_t) (toSec * sampleRate()));
    };
    OFX_CHECK_NEAR (level (0.2, 0.4), -20.0, 0.2);   // before the burst: untouched
    OFX_CHECK (level (0.6, 0.8) < -20.0 - 6.0);        // during the burst: pushed down
    OFX_CHECK_NEAR (level (1.4, 1.6), -20.0, 0.5);   // after release: recovered

    // the same signal with the internal sidechain is never compressed
    Rig internal (true);
    internal.set (ids::threshold, -20);
    internal.set (ids::ratio, 4);
    internal.set (ids::knee, 0);
    const auto [l2, r2] = internal.run (mainSig, mainSig, &sc, &sc);
    OFX_CHECK_NEAR (peakDb (l2, (size_t) (0.6 * sampleRate()), (size_t) (0.8 * sampleRate())), -20.0, 0.5);
}

// 12. Factory presets ---------------------------------------------------------------------
OFX_TEST (t12_factory_presets)
{
    Rig rig;
    const juce::StringArray expected { "Default",       "Gentle Leveling", "Punchy Drums", "Bus Glue",
                                       "Brickwall-ish", "Sibilance Tamer", "Noise Gate",   "Soft Expander" };
    const auto names = rig.proc.getPresets().getAllNames();
    for (int i = 0; i < expected.size(); ++i)
        OFX_CHECK (names[i] == expected[i]);
    OFX_CHECK (rig.proc.getPresets().getNumFactory() == expected.size());

    for (int i = 0; i < expected.size(); ++i)
    {
        OFX_CHECK (rig.proc.getPresets().loadPreset (i));
        const auto [l, r] = rig.run (makeNoise (2048, 0.3f, 4), makeNoise (2048, 0.3f, 5));
        bool finite = true;
        for (size_t k = 0; k < l.size(); ++k)
            finite = finite && std::isfinite (l[k]) && std::isfinite (r[k]);
        OFX_CHECK (finite);
    }
}


// 13. Translations ------------------------------------------------------------------------
OFX_TEST (t13_translations_complete)
{
    checkTranslations<CompressorGateProcessor>();

    auto& t = ofx::core::Translations::get();
    t.setLanguage (ofx::Language::Italian, false);
    OFX_CHECK (ofx::tr ("k.threshold") == "Soglia");
    OFX_CHECK (ofx::tr ("choice.Dual") == "Doppio");
    OFX_CHECK (ofx::tr ("choice.Notch") == "Elimina-banda");
    // host-visible parameter names stay English whatever the UI language
    Rig rig;
    OFX_CHECK (rig.proc.getState().getParameter (ids::threshold)->getName (64) == "Threshold");
    t.setLanguage (ofx::Language::English, false);
    OFX_CHECK (ofx::tr ("k.threshold") == "Threshold");
}

// 14. Shared checks: mono switch, bypass (host parameter + latency compensation), editor, parameter text, presets
OFX_TEST (t14_mono_switch) { checkMonoSwitch<CompressorGateProcessor>(); }

OFX_TEST (t15_bypass)
{
    checkBypass<CompressorGateProcessor> ([] (Rig& rig) { rig.set (ids::lookahead, 1.0f); });
    checkBypass<CompressorGateProcessor>();
}

OFX_TEST (t16_editor_renders) { checkEditorRenders<CompressorGateProcessor>(); }
OFX_TEST (t17_parameter_text) { checkParameterText<CompressorGateProcessor>(); }
OFX_TEST (t18_presets_process) { checkPresetsProcess<CompressorGateProcessor>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::compressorgate::CompressorGateProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::compressorgate::CompressorGateProcessor>(); }
