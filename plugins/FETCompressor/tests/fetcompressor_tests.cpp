// Tests of Officina FET Compressor (see plugins/FETCompressor/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <FETCompressorEngine.h>
#include <FETCompressorIds.h>
#include <FETCompressorProcessor.h>

using namespace ofx::fetcompressor;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = FETCompressorProcessor;

/** Neutral colour: no saturation so the gain-reduction measurements are not blurred. */
void clean (Rig<Plugin>& rig)
{
    rig.set (ids::analog, 0.0f);
    rig.set (ids::input, 0.0f);
    rig.set (ids::output, 0.0f);
}

/** Largest gain reduction reported for a steady 1 kHz sine. */
double steadyGr (Rig<Plugin>& rig, double levelDb)
{
    rig.run (ofxtest::sine (ofxtest::samples (1.0), 1000.0, levelDb));
    rig.proc.getMeters().take (kMeterGr);
    rig.run (ofxtest::sine (ofxtest::samples (0.5), 1000.0, levelDb));
    return rig.proc.getMeters().take (kMeterGr);
}
} // namespace

OFX_TEST (attack_7_reaches_90_percent_of_the_reduction_within_half_a_millisecond)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    clean (rig);
    rig.set (ids::attack, 7.0f);
    rig.set (ids::release, 1.0f);
    rig.set (ids::ratio, (float) kR20);
    const int pre = ofxtest::samples (0.05), len = ofxtest::samples (0.4);
    const Signal in = ofxtest::concat ({ ofxtest::silence (pre), ofxtest::sine (len, 5000.0, 0.0, fs) });
    const auto out = rig.run (in);
    const int latency = rig.proc.getLatencySamples();

    const int cycle = (int) std::lround (fs / 5000.0);
    auto reductionAt = [&] (size_t start)
    {
        const size_t a = start + (size_t) latency;
        return ofxtest::peakDb (in, start, start + (size_t) cycle) - ofxtest::peakDb (out.l, a, a + (size_t) cycle);
    };
    const double finalGr = reductionAt ((size_t) (pre + len / 2));
    OFX_CHECK (finalGr > 6.0);
    double reached = -1.0;
    for (int k = 0; k < 40; ++k)
        if (reductionAt ((size_t) (pre + k * cycle)) >= 0.9 * finalGr)
        {
            reached = (double) ((k + 1) * cycle) / fs;
            break;
        }
    std::printf ("    final GR %.2f dB, 90 %% reached after %.3f ms\n", finalGr, reached * 1000.0);
    OFX_CHECK (reached > 0.0 && reached < 0.0005);
}

OFX_TEST (ratio_all_reduces_more_than_20_to_1)
{
    double gr[2];
    int k = 0;
    for (int ratio : { kR20, kAll })
    {
        Rig<Plugin> rig;
        clean (rig);
        rig.set (ids::ratio, (float) ratio);
        gr[k++] = steadyGr (rig, 0.0); // +10 dB over the -10 dBFS threshold
    }
    std::printf ("    GR 20:1 = %.2f dB, All = %.2f dB\n", gr[0], gr[1]);
    OFX_CHECK (gr[1] > gr[0] + 0.3);
}

OFX_TEST (static_ratios_follow_the_selector)
{
    for (auto [ratio, value] : { std::pair { kR4, 4.0 }, std::pair { kR12, 12.0 } })
    {
        Rig<Plugin> rig;
        clean (rig);
        rig.set (ids::ratio, (float) ratio);
        const double expected = 10.0 * (1.0 - 1.0 / value); // +10 dB over threshold
        OFX_CHECK_NEAR (steadyGr (rig, 0.0), expected, 0.6);
    }
}

OFX_TEST (comp_off_applies_no_reduction)
{
    Rig<Plugin> rig;
    clean (rig);
    rig.set (ids::compOff, 1.0f);
    OFX_CHECK (steadyGr (rig, 0.0) < 0.01);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5), 1000.0, -6.0));
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), -6.0, 0.1);
}

OFX_TEST (comp_off_still_colours_the_signal)
{
    Rig<Plugin> rig;
    rig.set (ids::compOff, 1.0f);
    rig.set (ids::input, 12.0f);
    rig.set (ids::analog, 100.0f);
    rig.set (ids::revision, (float) kDirty);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5), 1000.0, -6.0));
    // 18 dB of drive into a saturator: far below the +6 dB a clean gain would give
    OFX_CHECK (ofxtest::peakDbTail (out.l, 0.2) < 3.0);
    OFX_CHECK (ofxtest::isBounded (out.l, 4.0f));
}

OFX_TEST (input_minus_inf_silences_the_wet_path)
{
    Rig<Plugin> rig;
    rig.set (ids::input, -60.0f);
    rig.set (ids::analog, 0.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.3), 1000.0, -6.0));
    OFX_CHECK (ofxtest::peakDbTail (out.l, 0.1) < -120.0);
}

OFX_TEST (mix_zero_is_the_delayed_dry_signal)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    rig.set (ids::input, 20.0f);
    const int latency = rig.proc.getLatencySamples();
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.4f, 11);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = (size_t) latency; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (in[i - (size_t) latency] - out.l[i]));
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (scales_are_monotonic)
{
    OFX_CHECK_NEAR (Engine::attackMicros (1.0), 800.0, 1.0e-6);
    OFX_CHECK_NEAR (Engine::attackMicros (7.0), 20.0, 1.0e-6);
    OFX_CHECK_NEAR (Engine::releaseMillis (1.0), 1100.0, 1.0e-6);
    OFX_CHECK_NEAR (Engine::releaseMillis (7.0), 50.0, 1.0e-6);
    OFX_CHECK (Engine::attackMicros (4.0) < Engine::attackMicros (3.0));
}

OFX_TEST (latency_matches_the_oversampler)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& rig) {
        rig.set (ids::mix, 100.0f);
        rig.set (ids::analog, 0.0f);
        rig.set (ids::compOff, 1.0f);
        rig.set (ids::input, 0.0f);
    });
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
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::fetcompressor::FETCompressorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::fetcompressor::FETCompressorProcessor>(); }
