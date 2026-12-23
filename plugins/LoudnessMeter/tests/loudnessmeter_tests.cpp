#include <ofx/test/ProcessorTests.h>

#include <LoudnessMeterIds.h>
#include <LoudnessMeterProcessor.h>
#include <ofx/dsp/TruePeakDetector.h>

using namespace ofx::loudnessmeter;
using ofxtest::Rig;

namespace
{
using Plugin = LoudnessMeterProcessor;
using Sig = ofxtest::Signal;

Sig cat (std::initializer_list<Sig> parts) { return ofxtest::concat (parts); }
} // namespace

OFX_TEST (integrated_loudness_of_a_stereo_sine)
{
    // 1 kHz sine, -23 dBFS peak on both channels: each channel has mean square -26.02 dB, the sum is -23.01 dB and
    // the K-weighting is about +0.69 dB at 1 kHz, which BS.1770 cancels with its -0.691 offset: -23.0 LUFS.
    Rig<Plugin> rig;
    const auto s = ofxtest::sine (ofxtest::samples (12.0), 1000.0, -23.0);
    rig.run (s, s, nullptr, nullptr, 480);
    OFX_CHECK_NEAR (rig.proc.getValues().integrated, -23.0, 0.1);
}

OFX_TEST (one_channel_reads_3_lu_lower)
{
    Rig<Plugin> rig;
    const auto s = ofxtest::sine (ofxtest::samples (12.0), 1000.0, -23.0);
    rig.run (s, ofxtest::silence ((int) s.size()), nullptr, nullptr, 480);
    OFX_CHECK_NEAR (rig.proc.getValues().integrated, -26.0, 0.1);
}

OFX_TEST (mono_measurement_mode)
{
    Rig<Plugin> rig;
    rig.set (ids::channels, 1.0f);
    const auto s = ofxtest::sine (ofxtest::samples (12.0), 1000.0, -23.0);
    rig.run (s, s, nullptr, nullptr, 480);
    OFX_CHECK_NEAR (rig.proc.getValues().integrated, -26.0, 0.1); // (L+R)/2 is one channel at -23 dBFS peak
}

OFX_TEST (gating_ignores_silence_and_quiet_passages)
{
    {
        Rig<Plugin> rig;
        const auto s = cat ({ ofxtest::sine (ofxtest::samples (10.0), 1000.0, -23.0), ofxtest::silence (ofxtest::samples (10.0)) });
        rig.run (s, s, nullptr, nullptr, 480);
        OFX_CHECK_NEAR (rig.proc.getValues().integrated, -23.0, 0.1);
    }
    {
        // a passage 22 LU below the loud one is under the -10 LU relative gate
        Rig<Plugin> rig;
        const auto s = cat ({ ofxtest::sine (ofxtest::samples (10.0), 1000.0, -23.0), ofxtest::sine (ofxtest::samples (10.0), 1000.0, -45.0) });
        rig.run (s, s, nullptr, nullptr, 480);
        OFX_CHECK_NEAR (rig.proc.getValues().integrated, -23.0, 0.1);
    }
}

OFX_TEST (momentary_and_short_term_of_a_steady_tone)
{
    Rig<Plugin> rig;
    const auto s = ofxtest::sine (ofxtest::samples (6.0), 1000.0, -20.0);
    rig.run (s, s, nullptr, nullptr, 480);
    const auto v = rig.proc.getValues();
    OFX_CHECK_NEAR (v.momentary, -20.0, 0.1);
    OFX_CHECK_NEAR (v.shortTerm, -20.0, 0.1);
    OFX_CHECK (v.range < 0.5);
}

OFX_TEST (true_peak_of_a_quarter_fs_sine_is_above_its_sample_peak)
{
    // full-scale sine at fs/4 with 45 degrees phase: every sample is +-0.707 (-3.01 dBFS), the true peak is 0 dBTP.
    Rig<Plugin> rig;
    const double fs = ofxtest::sampleRate();
    const auto s = ofxtest::sine (ofxtest::samples (1.0), fs / 4.0, 0.0, fs, ofxtest::kTestPi / 4.0);
    rig.run (s, s, nullptr, nullptr, 480);
    OFX_CHECK_NEAR (ofxtest::peakDb (s), -3.01, 0.01);
    const double tp = rig.proc.getValues().truePeakDb;
    // the shared detector documents an accuracy of about 0.1 dB, so the reading must be within 0.1 dB of 0 dBTP
    OFX_CHECK (tp >= -0.1);
    OFX_CHECK (tp <= 0.1);
}

OFX_TEST (limiter_off_only_delays_the_audio)
{
    Rig<Plugin> rig;
    const auto s = ofxtest::noise (ofxtest::samples (0.5), 0.9f, 5);
    const auto out = rig.run (s, s, nullptr, nullptr, 333);
    const int d = rig.proc.getLookaheadSamples();
    OFX_CHECK (d == rig.proc.getLatencySamples());
    bool same = true;
    for (size_t i = (size_t) d; i < s.size(); ++i)
        same = same && ofxtest::sampleNear (out.l[i], s[i - (size_t) d]);
    OFX_CHECK (same);
}

OFX_TEST (limiter_keeps_the_true_peak_under_the_ceiling)
{
    const double ceilingDb = -6.0;
    Rig<Plugin> rig;
    rig.set (ids::truePeakLimiter, 1.0f);
    rig.set (ids::truePeakMax, (float) ceilingDb);
    auto s = ofxtest::sine (ofxtest::samples (2.0), 1000.0, -3.0);
    const auto b = ofxtest::sine ((int) s.size(), 3300.0, -6.0);
    const auto c = ofxtest::sine ((int) s.size(), 7100.0, -9.0);
    for (size_t i = 0; i < s.size(); ++i)
        s[i] += b[i] + c[i];
    OFX_CHECK (ofxtest::peakDb (s) > 0.0); // the input is well over full scale
    const auto out = rig.run (s, s, nullptr, nullptr, 480);
    ofx::dsp::TruePeakDetector det;
    double tp = 0.0;
    for (size_t i = (size_t) ofxtest::samples (0.5); i < out.l.size(); ++i)
        tp = std::max (tp, det.process (out.l[i]));
    // the limiter is built on this same detector, so the result is exact up to the detector accuracy (0.1 dB)
    OFX_CHECK (ofxtest::toDb (tp) <= ceilingDb + 0.1);
    OFX_CHECK (ofxtest::toDb (tp) >= ceilingDb - 3.0); // and it does not over-attenuate
}

OFX_TEST (integration_controls)
{
    const auto s = ofxtest::sine (ofxtest::samples (6.0), 1000.0, -23.0);
    {
        Rig<Plugin> rig;
        rig.set (ids::integration, (float) kPause);
        rig.run (s, s, nullptr, nullptr, 480);
        OFX_CHECK (rig.proc.getValues().integrated <= -100.0);
    }
    {
        Rig<Plugin> rig;
        rig.run (s, s, nullptr, nullptr, 480);
        OFX_CHECK (rig.proc.getValues().integrated > -30.0);
        rig.proc.requestReset();
        rig.run (ofxtest::silence (ofxtest::samples (0.3)), 480);
        OFX_CHECK (rig.proc.getValues().integrated <= -100.0);
    }
    {
        Rig<Plugin> rig;
        rig.run (s, s, nullptr, nullptr, 480);
        rig.set (ids::integration, (float) kResetState);
        rig.run (ofxtest::silence (ofxtest::samples (0.3)), 480);
        OFX_CHECK (rig.proc.getValues().integrated <= -100.0);
    }
}

OFX_TEST (input_gain_and_filters_change_the_measurement_not_the_audio)
{
    const auto s = ofxtest::sine (ofxtest::samples (12.0), 1000.0, -23.0);
    Rig<Plugin> rig;
    rig.set (ids::inputGain, 6.0f);
    const auto out = rig.run (s, s, nullptr, nullptr, 480);
    OFX_CHECK_NEAR (rig.proc.getValues().integrated, -17.0, 0.1);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), -23.0, 0.01);

    Rig<Plugin> rig2;
    rig2.set (ids::lpOn, 1.0f);
    rig2.set (ids::lpFreq, 2000.0f);
    const auto hi = ofxtest::sine (ofxtest::samples (12.0), 8000.0, -23.0);
    rig2.run (hi, hi, nullptr, nullptr, 480);
    // second-order low-pass at 2 kHz, two octaves up: about -24 dB (plus the K-weighting boost of about +4 dB)
    OFX_CHECK (rig2.proc.getValues().integrated < -23.0 - 15.0);
}

OFX_TEST (bar_meters_and_overs)
{
    {
        Rig<Plugin> rig;
        const auto s = ofxtest::sine (ofxtest::samples (3.0), 1000.0, -20.0);
        rig.run (s, s, nullptr, nullptr, 480);
        const auto v = rig.proc.getValues();
        // rectified sine through a 3 ms attack and a slow release: between the mean (-3.9 dB) and the peak
        OFX_CHECK (v.barL <= -19.9 && v.barL >= -24.5);
        // identical channels in Sum/Diff mode (fresh rig: the L/R envelope above decays only slowly): no difference signal
        Rig<Plugin> rig2;
        rig2.set (ids::meterMode, (float) kMeterSumDiff);
        rig2.run (s, s, nullptr, nullptr, 480);
        OFX_CHECK (rig2.proc.getValues().barR < -100.0);
        OFX_CHECK (rig2.proc.getValues().barL <= -19.9 && rig2.proc.getValues().barL >= -24.5);
    }
    {
        Rig<Plugin> rig;
        Sig s = ofxtest::silence (ofxtest::samples (1.5));
        for (int burst = 0; burst < 3; ++burst)
            for (int i = 0; i < 100; ++i)
                s[(size_t) (burst * ofxtest::samples (0.4) + 500 + i)] = 1.0f;
        rig.run (s, s, nullptr, nullptr, 480);
        OFX_CHECK (rig.proc.getValues().overs == 3);
    }
}

OFX_TEST (history_is_recorded_once_a_second)
{
    Rig<Plugin> rig;
    const auto s = ofxtest::sine (ofxtest::samples (5.5), 1000.0, -20.0);
    rig.run (s, s, nullptr, nullptr, 480);
    std::vector<float> m, sh;
    OFX_CHECK (rig.proc.copyHistory (m, sh) == 5);
    OFX_CHECK_NEAR (m.back(), -20.0, 0.1);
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
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::loudnessmeter::LoudnessMeterProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::loudnessmeter::LoudnessMeterProcessor>(); }
