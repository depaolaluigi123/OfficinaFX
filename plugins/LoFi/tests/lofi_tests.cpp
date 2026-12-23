#include <ofx/test/ProcessorTests.h>

#include <LoFiIds.h>
#include <LoFiProcessor.h>

#include <set>

using namespace ofx::lofi;
using ofxtest::Rig;

namespace
{
using Plugin = LoFiProcessor;
}

// Spec: bitDepth 24 + sampleRate = fs + saturation 0 = null.
OFX_TEST (neutral_settings_are_a_null)
{
    Rig<Plugin> rig;
    rig.set (ids::sampleRate, (float) ofxtest::sampleRate());
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.5f, 9);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::nullDb (out.l, in) < -120.0);
    OFX_CHECK (ofxtest::nullDb (out.r, in) < -120.0);
}

// Spec: 4-bit output has <= 16 distinct levels per channel (this design: 2*7+1 = 15).
OFX_TEST (four_bit_has_at_most_16_levels)
{
    Rig<Plugin> rig;
    rig.set (ids::bitDepth, 4.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5), 313.0, -1.0));
    std::set<float> l (out.l.begin(), out.l.end()), r (out.r.begin(), out.r.end());
    OFX_CHECK (l.size() <= 16 && l.size() >= 10);
    OFX_CHECK (r.size() <= 16 && r.size() >= 10);
}

// Theory: rate = fs/10 holds each value for 10 samples, so 90 % of consecutive samples are equal (+/- 2 %).
OFX_TEST (sample_rate_reduction_holds_samples)
{
    Rig<Plugin> rig;
    rig.set (ids::sampleRate, (float) (ofxtest::sampleRate() / 10.0));
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (0.5), 0.5f, 5));
    size_t equal = 0;
    for (size_t i = 1; i < out.l.size(); ++i)
        equal += out.l[i] == out.l[i - 1] ? 1 : 0;
    const double frac = (double) equal / (double) (out.l.size() - 1);
    OFX_CHECK_NEAR (frac, 0.9, 0.02);
}

// Theory: a 4th-order low-pass at 0.45 x 8 kHz = 3.6 kHz attenuates 9 kHz by about 32 dB; require > 20 dB.
OFX_TEST (filtered_aliasing_removes_aliases)
{
    auto level = [] (int mode) {
        Rig<Plugin> rig;
        rig.set (ids::sampleRate, 8000.0f);
        rig.set (ids::aliasing, (float) mode);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5), 9000.0, -6.0));
        return ofxtest::rmsDb (out.l, (size_t) ofxtest::samples (0.2));
    };
    OFX_CHECK (level (1) < level (0) - 20.0);
}

OFX_TEST (jitter_changes_the_hold_pattern)
{
    auto run = [] (float j) {
        Rig<Plugin> rig;
        rig.set (ids::sampleRate, (float) (ofxtest::sampleRate() / 8.0));
        rig.set (ids::jitter, j);
        return rig.run (ofxtest::noise (ofxtest::samples (0.3), 0.5f, 5));
    };
    OFX_CHECK (run (0.0f).l != run (100.0f).l);
}

OFX_TEST (saturation_and_gain_behave)
{
    Rig<Plugin> rig;
    rig.set (ids::inGain, 6.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.4), 1000.0, -20.0);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2) - ofxtest::peakDbTail (in, 0.2), 6.0, 0.05);
    Rig<Plugin> sat;
    sat.set (ids::saturation, 100.0f);
    const auto s = sat.run (ofxtest::sine (ofxtest::samples (0.4), 1000.0, -3.0));
    OFX_CHECK (ofxtest::peakLinear (s.l) <= 1.0001);
}

OFX_TEST (mix_zero_and_power_zero_are_dry)
{
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.5f, 2);
    for (const char* id : { ids::mix, ids::power })
    {
        Rig<Plugin> rig;
        rig.set (ids::bitDepth, 3.0f);
        rig.set (id, 0.0f);
        OFX_CHECK (ofxtest::nullDb (rig.run (in).l, in) < -120.0);
    }
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::lofi::LoFiProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::lofi::LoFiProcessor>(); }
