// Tests of Officina Opto Compressor (see plugins/OptoCompressor/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <OptoCompressorIds.h>
#include <OptoCompressorProcessor.h>

using namespace ofx::optocompressor;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = OptoCompressorProcessor;

/** Seconds after the end of a loud burst until the gain reduction has fallen below `targetDb`
    (measured with a quiet probe tone that does not trigger the detector). */
double recoveryTime (int cell, double burstSeconds, double targetDb = 3.0)
{
    Rig<Plugin> rig;
    rig.set (ids::peakReduction, 50.0f);
    rig.set (ids::gain, 0.0f);
    rig.set (ids::mode, (float) kLimit);
    rig.set (ids::cell, (float) cell);
    const double fs = ofxtest::sampleRate();
    const int nb = ofxtest::samples (burstSeconds), np = ofxtest::samples (9.0);
    const Signal in = ofxtest::concat ({ ofxtest::sine (nb, 220.0, -30.0, fs), ofxtest::sine (np, 220.0, -60.0, fs) });
    const auto out = rig.run (in);
    const int win = ofxtest::samples (0.02);
    for (int k = 0; k * win < np - win; ++k)
    {
        const size_t from = (size_t) (nb + k * win);
        const double deficit = -60.0 - ofxtest::peakDb (out.l, from, from + (size_t) win);
        if (deficit <= targetDb)
            return (double) (k * win) / fs;
    }
    return 9.0;
}

double steadyOut (Rig<Plugin>& rig, double level, double freq = 1000.0)
{
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), freq, level));
    return ofxtest::peakDbTail (out.l, 0.2);
}
} // namespace

OFX_TEST (cell_a_has_a_two_stage_release)
{
    const double shortBurst = recoveryTime (kCellA, 0.2), longBurst = recoveryTime (kCellA, 2.0);
    std::printf ("    recovery to 3 dB: after 0.2 s %.3f s, after 2 s %.3f s\n", shortBurst, longBurst);
    OFX_CHECK (longBurst > shortBurst + 0.5);
}

OFX_TEST (cell_b_release_is_faster_than_cell_a_after_long_compression)
{
    OFX_CHECK (recoveryTime (kCellB, 2.0) < recoveryTime (kCellA, 2.0));
}

OFX_TEST (limit_mode_reduces_more_than_compress)
{
    double out[2];
    for (int mode : { kCompress, kLimit })
    {
        Rig<Plugin> rig;
        rig.set (ids::peakReduction, 50.0f);
        rig.set (ids::gain, 0.0f);
        rig.set (ids::mode, (float) mode);
        out[mode] = steadyOut (rig, -25.0);
    }
    OFX_CHECK (out[kLimit] < out[kCompress] - 3.0);
}

OFX_TEST (peak_reduction_raises_the_amount)
{
    double out[2];
    int k = 0;
    for (float pr : { 30.0f, 70.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::peakReduction, pr);
        rig.set (ids::gain, 0.0f);
        out[k++] = steadyOut (rig, -25.0);
    }
    OFX_CHECK (out[1] < out[0] - 3.0);
}

OFX_TEST (hf_emphasis_makes_highs_trigger_more)
{
    double out[2];
    int k = 0;
    for (float hf : { 0.0f, 100.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::peakReduction, 50.0f);
        rig.set (ids::gain, 0.0f);
        rig.set (ids::mode, (float) kLimit);
        rig.set (ids::hfEmphasis, hf);
        out[k++] = steadyOut (rig, -30.0, 6000.0);
    }
    OFX_CHECK (out[1] < out[0] - 3.0);
}

OFX_TEST (mix_zero_is_dry_and_no_noise_by_default)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.4f, 7);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (in[i] - out.l[i]));
    OFX_CHECK (maxDiff < 1.0e-6);

    Rig<Plugin> quiet;
    const auto silent = quiet.run (ofxtest::silence (ofxtest::samples (0.2)));
    OFX_CHECK (ofxtest::peakLinear (silent.l) <= ofxtest::kSampleTolerance);
}

OFX_TEST (analog_adds_harmonics_but_stays_bounded)
{
    Rig<Plugin> rig;
    rig.set (ids::peakReduction, 0.0f);
    rig.set (ids::gain, 0.0f);
    rig.set (ids::analog, 100.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5), 1000.0, -3.0));
    OFX_CHECK (ofxtest::isBounded (out.l, 2.0f));
    OFX_CHECK (ofxtest::peakDbTail (out.l, 0.2) < -2.0); // soft saturation: not louder than the input
}

OFX_TEST (latency_is_zero) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::optocompressor::OptoCompressorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::optocompressor::OptoCompressorProcessor>(); }
