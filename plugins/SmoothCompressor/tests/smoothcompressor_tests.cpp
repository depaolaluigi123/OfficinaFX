// Tests of Officina Smooth Compressor (see plugins/SmoothCompressor/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <SmoothCompressorEngine.h>
#include <SmoothCompressorIds.h>
#include <SmoothCompressorProcessor.h>

using namespace ofx::smoothcompressor;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = SmoothCompressorProcessor;

struct MockPlayHead : juce::AudioPlayHead
{
    double bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (0.0);
        info.setIsPlaying (true);
        info.setTimeSignature (TimeSignature { 4, 4 });
        return info;
    }
};

double steadyOut (Rig<Plugin>& rig, double levelDb, double freq = 1000.0)
{
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), freq, levelDb));
    return ofxtest::peakDbTail (out.l, 0.2);
}

/** Gain deficit (dB) of a quiet probe tone `after` seconds after the end of a 1 s loud burst. */
double deficitAfter (Rig<Plugin>& rig, double after, double burstSeconds = 1.0)
{
    const double fs = ofxtest::sampleRate();
    const int nb = ofxtest::samples (burstSeconds), np = ofxtest::samples (1.2);
    const Signal in = ofxtest::concat ({ ofxtest::sine (nb, 220.0, -6.0, fs), ofxtest::sine (np, 220.0, -70.0, fs) });
    const auto out = rig.run (in);
    const size_t from = (size_t) (nb + ofxtest::samples (after));
    return -70.0 - ofxtest::peakDb (out.l, from, from + (size_t) ofxtest::samples (0.03));
}

void baseSetup (Rig<Plugin>& rig)
{
    rig.set (ids::threshold, -30.0f);
    rig.set (ids::ratio, 20.0f);
    rig.set (ids::attack, 5.0f);
}
} // namespace

OFX_TEST (static_ratio_electro)
{
    for (auto [ratio, level] : { std::pair { 4.0, -8.0 }, std::pair { 2.0, -4.0 }, std::pair { 10.0, -2.0 } })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -20.0f);
        rig.set (ids::ratio, (float) ratio);
        rig.set (ids::attack, 5.0f);
        const double expected = -20.0 + (level + 20.0) / ratio;
        OFX_CHECK_NEAR (steadyOut (rig, level), expected, 0.5);
    }
}

OFX_TEST (opto_character_has_a_softer_knee)
{
    double out[2];
    int k = 0;
    for (int character : { kElectro, kOptoChar })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -20.0f);
        rig.set (ids::ratio, 4.0f);
        rig.set (ids::character, (float) character);
        out[k++] = steadyOut (rig, -22.0); // just below the threshold, inside the Opto knee
    }
    OFX_CHECK (out[1] < out[0] - 0.2);
}

OFX_TEST (punch_delays_the_onset_of_the_reduction)
{
    const double fs = ofxtest::sampleRate();
    double at5ms[2];
    int k = 0;
    for (float punch : { 0.0f, 100.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -30.0f);
        rig.set (ids::ratio, 8.0f);
        rig.set (ids::attack, 1.0f);
        rig.set (ids::punch, punch);
        const int pre = ofxtest::samples (0.2);
        const Signal in = ofxtest::concat ({ ofxtest::silence (pre), ofxtest::sine (ofxtest::samples (0.3), 1000.0, -6.0, fs) });
        const auto out = rig.run (in);
        const size_t from = (size_t) (pre + ofxtest::samples (0.005));
        at5ms[k++] = ofxtest::peakDb (out.l, from, from + (size_t) ofxtest::samples (0.002));
    }
    std::printf ("    output 5 ms after the step: punch 0 = %.1f dB, punch 100 = %.1f dB\n", at5ms[0], at5ms[1]);
    OFX_CHECK (at5ms[1] > at5ms[0] + 6.0);
}

OFX_TEST (release_sync_follows_the_host_tempo)
{
    double tau[2];
    int k = 0;
    for (double bpm : { 120.0, 60.0 })
    {
        MockPlayHead head;
        head.bpm = bpm;
        Rig<Plugin> rig;
        rig.proc.setPlayHead (&head);
        baseSetup (rig);
        rig.set (ids::releaseSync, 5.0f); // 1/4 note = 60000 / bpm ms
        const double d1 = deficitAfter (rig, 0.10), d2 = deficitAfter (rig, 0.40);
        tau[k++] = 0.30 / std::log (d1 / d2);
        rig.proc.setPlayHead (nullptr);
    }
    std::printf ("    release time constants measured: %.0f ms (120 bpm), %.0f ms (60 bpm)\n", tau[0] * 1000.0, tau[1] * 1000.0);
    OFX_CHECK_NEAR (tau[0], 0.5, 0.05);  // 1/4 note at 120 bpm
    OFX_CHECK_NEAR (tau[1], 1.0, 0.1);   // 1/4 note at 60 bpm
}

OFX_TEST (release_sync_off_uses_the_release_knob)
{
    double deficit[2];
    int k = 0;
    for (double bpm : { 120.0, 60.0 })
    {
        MockPlayHead head;
        head.bpm = bpm;
        Rig<Plugin> rig;
        rig.proc.setPlayHead (&head);
        baseSetup (rig);
        rig.set (ids::release, 200.0f);
        deficit[k++] = deficitAfter (rig, 0.3);
        rig.proc.setPlayHead (nullptr);
    }
    OFX_CHECK_NEAR (deficit[0], deficit[1], 0.3);
}

OFX_TEST (auto_release_is_faster_after_a_short_burst)
{
    double d[2];
    int k = 0;
    for (double burst : { 0.05, 2.0 })
    {
        Rig<Plugin> rig;
        baseSetup (rig);
        rig.set (ids::autoRelease, 1.0f);
        d[k++] = deficitAfter (rig, 0.2, burst);
    }
    OFX_CHECK (d[1] > d[0] + 2.0);
}

OFX_TEST (limiter_keeps_the_output_below_minus_0_1_dbfs)
{
    Rig<Plugin> rig;
    rig.set (ids::threshold, 0.0f);
    rig.set (ids::limiter, 1.0f);
    rig.set (ids::makeup, 12.0f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (0.5), 1.0f, 2));
    OFX_CHECK (ofxtest::peakDb (out.l) <= -0.1 + 0.01);
}

OFX_TEST (warm_tone_adds_harmonics_that_follow_the_reduction)
{
    double out[2];
    int k = 0;
    for (int tone : { kSmooth, kWarm })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -30.0f);
        rig.set (ids::ratio, 4.0f);
        rig.set (ids::tone, (float) tone);
        const auto s = ofxtest::sine (ofxtest::samples (1.2), 1000.0, -6.0);
        const auto o = rig.run (s);
        double re = 0.0, im = 0.0;
        const size_t n = (size_t) ofxtest::samples (0.5), start = o.l.size() - n;
        for (size_t i = 0; i < n; ++i)
        {
            const double ph = 2.0 * ofxtest::kTestPi * 3000.0 * (double) i / ofxtest::sampleRate();
            re += o.l[start + i] * std::cos (ph);
            im -= o.l[start + i] * std::sin (ph);
        }
        out[k++] = 2.0 * std::sqrt (re * re + im * im) / (double) n;
    }
    OFX_CHECK (out[1] > out[0] * 5.0 + 1.0e-4);
}

OFX_TEST (auto_makeup_and_mix_zero)
{
    double out[2];
    int k = 0;
    for (float on : { 0.0f, 1.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -24.0f);
        rig.set (ids::autoMakeup, on);
        out[k++] = steadyOut (rig, -12.0);
    }
    OFX_CHECK (out[1] > out[0] + 3.0);

    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    rig.set (ids::threshold, -50.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.5f, 9);
    const auto o = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (in[i] - o.l[i]));
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (no_noise_unless_analog_is_raised)
{
    Rig<Plugin> rig;
    OFX_CHECK (ofxtest::peakLinear (rig.run (ofxtest::silence (ofxtest::samples (0.2))).l) <= ofxtest::kSampleTolerance);
    Rig<Plugin> noisy;
    noisy.set (ids::analog, 100.0f);
    const double p = ofxtest::peakDb (noisy.run (ofxtest::silence (ofxtest::samples (0.2))).l);
    OFX_CHECK (p > -140.0 && p <= -99.5);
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
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::smoothcompressor::SmoothCompressorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::smoothcompressor::SmoothCompressorProcessor>(); }
