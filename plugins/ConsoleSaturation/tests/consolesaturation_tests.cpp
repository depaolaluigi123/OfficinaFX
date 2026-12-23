// Tests of Officina Console Saturation (see plugins/ConsoleSaturation/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <ConsoleSaturationIds.h>
#include <ConsoleSaturationProcessor.h>

using namespace ofx::consolesaturation;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = ConsoleSaturationProcessor;

double tailRmsDb (const Signal& s, double seconds)
{
    const size_t len = std::min (s.size(), (size_t) (seconds * ofxtest::sampleRate()));
    return ofxtest::rmsDb (s, s.size() - len, s.size());
}

double gainAt (Rig<Plugin>& rig, double hz, double levelDb = -20.0)
{
    const double seconds = hz < 60.0 ? 2.5 : 1.0;
    const auto in = ofxtest::sine (ofxtest::samples (seconds), hz, levelDb);
    const auto out = rig.run (in);
    return tailRmsDb (out.l, 0.2) - tailRmsDb (in, 0.2);
}

double harmonicAmp (const Signal& s, double f0, int k, int cycles)
{
    const double fs = ofxtest::sampleRate();
    const size_t len = (size_t) std::llround (cycles * fs / f0);
    const size_t start = s.size() - len;
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < len; ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * f0 * k * (double) i / fs;
        re += s[start + i] * std::cos (ph);
        im += s[start + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) len;
}

double thdPercent (int model, double drive, double levelDb = -6.0)
{
    Rig<Plugin> rig;
    rig.set (ids::model, (float) model);
    rig.set (ids::drive, (float) drive);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, levelDb));
    const double a1 = harmonicAmp (out.l, 1000.0, 1, 400);
    double rest = 0.0;
    for (int k = 2; k <= 9; ++k)
        rest += std::pow (harmonicAmp (out.l, 1000.0, k, 400), 2.0);
    return 100.0 * std::sqrt (rest) / a1;
}
} // namespace

OFX_TEST (drive_zero_is_transparent)
{
    for (int model = kClean; model <= kTubeAmp; ++model)
    {
        Rig<Plugin> rig;
        rig.set (ids::model, (float) model);
        rig.set (ids::drive, 0.0f);
        for (double hz : { 40.0, 200.0, 1000.0, 5000.0, 12000.0 })
        {
            const double g = gainAt (rig, hz, -6.0);
            OFX_CHECK_NEAR (g, 0.0, 0.1);
            if (std::abs (g) > 0.1)
                std::printf ("    model %d, %.0f Hz: %.3f dB\n", model, hz, g);
        }
    }
}

OFX_TEST (thd_is_monotonic_with_drive)
{
    for (int model = kClean; model <= kTubeAmp; ++model)
    {
        double previous = -1.0;
        bool monotonic = true;
        for (double d : { 0.0, 20.0, 40.0, 60.0, 80.0, 100.0 })
        {
            const double thd = thdPercent (model, d);
            monotonic = monotonic && thd > previous;
            previous = thd;
        }
        OFX_CHECK (monotonic);
        OFX_CHECK (thdPercent (model, 100.0) > 1.0);
    }
}

OFX_TEST (tube_amp_makes_even_harmonics_clean_console_does_not)
{
    auto second = [] (int model)
    {
        Rig<Plugin> rig;
        rig.set (ids::model, (float) model);
        rig.set (ids::drive, 60.0f);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -10.0));
        return harmonicAmp (out.l, 1000.0, 2, 400) / harmonicAmp (out.l, 1000.0, 1, 400);
    };
    OFX_CHECK (second (kTubeAmp) > 10.0 * second (kClean));
}

OFX_TEST (mojo_distorts_more_than_subtle)
{
    auto thd = [] (int style)
    {
        Rig<Plugin> rig;
        rig.set (ids::drive, 50.0f);
        rig.set (ids::style, (float) style);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -10.0));
        return harmonicAmp (out.l, 1000.0, 2, 400) + harmonicAmp (out.l, 1000.0, 3, 400);
    };
    OFX_CHECK (thd (kStrong) > 1.5 * thd (kSubtle));
}

OFX_TEST (tone_controls_act_in_tube_amp_only)
{
    Rig<Plugin> tube, clean;
    for (auto* r : { &tube, &clean })
    {
        r->set (ids::drive, 0.0f);
        r->set (ids::toneLow, 8.0f);
        r->set (ids::toneHigh, -8.0f);
    }
    tube.set (ids::model, (float) kTubeAmp);
    OFX_CHECK (gainAt (tube, 60.0) - gainAt (tube, 1000.0) > 5.0);
    OFX_CHECK (gainAt (tube, 12000.0) - gainAt (tube, 1000.0) < -5.0);
    OFX_CHECK_NEAR (gainAt (clean, 60.0) - gainAt (clean, 1000.0), 0.0, 0.2);
}

OFX_TEST (high_pass_and_bass_lift)
{
    Rig<Plugin> hp, lift;
    hp.set (ids::drive, 0.0f);
    lift.set (ids::drive, 0.0f);
    hp.set (ids::highPass, 100.0f);
    lift.set (ids::bassLift, 100.0f);
    OFX_CHECK (gainAt (hp, 30.0) < -20.0);
    OFX_CHECK_NEAR (gainAt (hp, 2000.0), 0.0, 0.2);
    OFX_CHECK (gainAt (lift, 50.0) - gainAt (lift, 1000.0) > 2.5);
}

OFX_TEST (mix_zero_is_the_delayed_dry_signal)
{
    Rig<Plugin> rig;
    rig.set (ids::drive, 100.0f);
    rig.set (ids::mix, 0.0f);
    const int latency = rig.proc.getLatencySamples();
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.4f, 6);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = (size_t) ofxtest::samples (0.05); i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - (size_t) latency]));
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (noise_and_crosstalk_defaults_are_silent)
{
    Rig<Plugin> rig;
    const auto quiet = rig.run (ofxtest::silence (ofxtest::samples (0.3)));
    OFX_CHECK (ofxtest::peakDb (quiet.l) < -140.0);
    Rig<Plugin> noisy;
    noisy.set (ids::noise, 100.0f);
    const auto n = noisy.run (ofxtest::silence (ofxtest::samples (0.5)));
    const double level = tailRmsDb (n.l, 0.2);
    OFX_CHECK (level > -75.0 && level < -50.0);
    // crosstalk: left only -> right receives about the set amount
    Rig<Plugin> xt;
    xt.set (ids::drive, 0.0f);
    xt.set (ids::crosstalk, -20.0f);
    const auto tone = ofxtest::sine (ofxtest::samples (0.6), 500.0, -10.0);
    const auto out = xt.run (tone, ofxtest::silence ((int) tone.size()), nullptr, nullptr, 480);
    const double bleed = ofxtest::peakDbTail (out.r, 0.2) - ofxtest::peakDbTail (out.l, 0.2);
    OFX_CHECK_NEAR (bleed, -20.0, 1.0);
}

OFX_TEST (variation_makes_channels_differ_and_spread_widens)
{
    Rig<Plugin> rig;
    rig.set (ids::drive, 60.0f);
    rig.set (ids::variation, 100.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -8.0);
    const auto out = rig.run (in, in, nullptr, nullptr, 480);
    OFX_CHECK (std::abs (ofxtest::peakDbTail (out.l, 0.2) - ofxtest::peakDbTail (out.r, 0.2)) > 0.1);

    Rig<Plugin> wide;
    wide.set (ids::drive, 0.0f);
    wide.set (ids::spread, 100.0f);
    const auto l = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -20.0);
    const auto r = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -26.0);
    const auto w = wide.run (l, r, nullptr, nullptr, 480);
    OFX_CHECK (ofxtest::peakDbTail (w.l, 0.2) - ofxtest::peakDbTail (w.r, 0.2) > 6.0);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_with_variation_and_noise)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& rig)
    {
        rig.set (ids::variation, 100.0f);
        rig.set (ids::noise, 60.0f);
        rig.set (ids::crosstalk, -10.0f);
        rig.set (ids::spread, 80.0f);
    });
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& rig) { rig.set (ids::drive, 0.0f); });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::consolesaturation::ConsoleSaturationProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::consolesaturation::ConsoleSaturationProcessor>(); }
