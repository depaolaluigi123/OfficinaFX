// Tests of Officina Limiter. Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <LimiterIds.h>
#include <LimiterProcessor.h>

using namespace ofx::limiter;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = LimiterProcessor;

int expectedLatency (double ms = 1.5) { return (int) std::lround (ms * 0.001 * ofxtest::sampleRate()); }

/** True peak (dB) of s[from, to) measured with an independent 16x windowed-sinc interpolator. */
double referenceTruePeakDb (const Signal& s, size_t from, size_t to)
{
    constexpr int kFactor = 16, kHalf = 32;
    std::vector<double> kernel ((size_t) (2 * kHalf * kFactor + 1));
    for (int j = 0; j < (int) kernel.size(); ++j)
    {
        const double x = (double) (j - kHalf * kFactor) / kFactor;
        const double sinc = x == 0.0 ? 1.0 : std::sin (ofxtest::kTestPi * x) / (ofxtest::kTestPi * x);
        const double w = 0.5 + 0.5 * std::cos (ofxtest::kTestPi * x / kHalf);
        kernel[(size_t) j] = sinc * w;
    }
    double peak = 0.0;
    for (size_t i = std::max (from, (size_t) kHalf + 1); i < std::min (to, s.size() - (size_t) kHalf - 1); ++i)
    {
        peak = std::max (peak, (double) std::abs (s[i]));
        for (int ph = 1; ph < kFactor; ++ph)
        {
            // y(i + ph/K) = sum_m s[i + m] * h(ph/K - m)
            double acc = 0.0;
            for (int m = -kHalf + 1; m <= kHalf; ++m)
            {
                const int idx = (kHalf * kFactor) + ph - m * kFactor;
                acc += (double) s[(size_t) ((int) i + m)] * kernel[(size_t) idx];
            }
            peak = std::max (peak, std::abs (acc));
        }
    }
    return ofxtest::toDb (peak);
}
} // namespace

OFX_TEST (ceiling_is_never_exceeded)
{
    struct Setup
    {
        const char* name;
        std::function<void (Rig<Plugin>&)> apply;
    };
    const std::vector<Setup> setups = {
        { "single", [] (Rig<Plugin>&) {} },
        { "punchy", [] (Rig<Plugin>& r) { r.set (ids::character, (float) kPunchy); } },
        { "warm+enhance", [] (Rig<Plugin>& r) { r.set (ids::character, (float) kWarm); r.set (ids::enhance, 60.0f); } },
        { "knee+auto", [] (Rig<Plugin>& r) { r.set (ids::softKnee, 6.0f); r.set (ids::autoRelease, (float) kAutoFast); } },
        { "fast release", [] (Rig<Plugin>& r) { r.set (ids::release, 0.1f); } },
        { "multiband", [] (Rig<Plugin>& r) { r.set (ids::mode, (float) kMultiband); } },
        { "multiband priority 0",
          [] (Rig<Plugin>& r)
          {
              r.set (ids::mode, (float) kMultiband);
              for (auto* id : ids::bandPriority)
                  r.set (id, 0.0f);
          } },
    };
    for (const auto& s : setups)
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -12.0f); // +12 dB of input gain
        rig.set (ids::ceiling, -1.0f);
        s.apply (rig);
        const auto in = ofxtest::noise (ofxtest::samples (1.0), 1.0f, 3);
        const auto out = rig.run (in);
        const double peak = ofxtest::peakDb (out.l, (size_t) ofxtest::samples (0.02));
        if (peak > -1.0 + 0.01 || peak < -3.0)
            std::printf ("    setup '%s': peak %.4f dB\n", s.name, peak);
        OFX_CHECK (peak <= -1.0 + 0.01);
        OFX_CHECK (ofxtest::peakDb (out.r) <= -1.0 + 0.01);
        OFX_CHECK (peak > -3.0 && "the limiter actually maximises the level");
    }
}

OFX_TEST (true_peak_ceiling_is_respected)
{
    const int n = ofxtest::samples (0.6);
    const double fs = ofxtest::sampleRate();
    std::vector<Signal> inputs;
    // quarter-sample-rate sine at 45 degrees: sample peaks are 3 dB below the true peak
    inputs.push_back (ofxtest::sine (n, fs / 4.0, 0.0, fs, ofxtest::kTestPi / 4.0));
    inputs.push_back (ofxtest::sine (n, fs * 0.2, 0.0, fs, 0.4));
    // band-limited noise (4-point moving average)
    {
        auto w = ofxtest::noise (n + 4, 1.0f, 17);
        Signal f ((size_t) n);
        for (int i = 0; i < n; ++i)
            f[(size_t) i] = 0.5f * (w[(size_t) i] + w[(size_t) i + 1] + w[(size_t) i + 2] + w[(size_t) i + 3]);
        inputs.push_back (f);
    }
    int which = 0;
    for (const auto& in : inputs)
    {
        ++which;
        Rig<Plugin> rig;
        rig.set (ids::truePeak, 1.0f);
        rig.set (ids::threshold, -6.0f);
        rig.set (ids::ceiling, -1.0f);
        const auto out = rig.run (in);
        const double tp = referenceTruePeakDb (out.l, (size_t) ofxtest::samples (0.05), out.l.size());
        if (tp > -1.0 + 0.1)
            std::printf ("    input %d: true peak %.3f dB\n", which, tp);
        OFX_CHECK (tp <= -1.0 + 0.1);
        OFX_CHECK (tp > -2.5);
    }
}

OFX_TEST (below_threshold_passes_unchanged_and_delayed)
{
    for (int mode : { (int) kSingle, (int) kMultiband })
    {
        Rig<Plugin> rig;
        if (mode == kMultiband)
            rig.set (ids::mode, (float) kMultiband);
        const auto in = ofxtest::sine (ofxtest::samples (0.8), 1000.0, -12.0);
        const auto out = rig.run (in);
        const int latency = rig.proc.getLatencySamples();
        OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), ofxtest::peakDbTail (in, 0.2), 0.05);
        if (mode == kSingle)
        {
            OFX_CHECK (latency == expectedLatency());
            double maxDiff = 0.0;
            for (size_t i = (size_t) latency; i < in.size(); ++i)
                maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - (size_t) latency]));
            OFX_CHECK (maxDiff < 1.0e-6);
        }
        else
            OFX_CHECK (latency == 2 * expectedLatency());
    }
}

OFX_TEST (latency_is_reported_correctly)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin>();
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::truePeak, 1.0f); });
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::character, (float) kPunchy); });
    ofxtest::checkLatencyMatchesImpulse<Plugin> (
        [] (Rig<Plugin>& r)
        {
            r.set (ids::mode, (float) kMultiband);
            r.set (ids::truePeak, 1.0f);
        });
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == expectedLatency());
    rig.set (ids::truePeak, 1.0f);
    OFX_CHECK (rig.proc.getLatencySamples() == expectedLatency() + 6);
    rig.set (ids::mode, (float) kMultiband);
    OFX_CHECK (rig.proc.getLatencySamples() == 2 * expectedLatency() + 6);
}

OFX_TEST (dither_quantises_to_the_word_length)
{
    const struct { DitherBits bits; int word; } cases[] = { { kDither16, 16 }, { kDither20, 20 }, { kDither24, 24 } };
    for (const auto& c : cases)
        for (int shape : { (int) kTpdfFlat, (int) kShaped1, (int) kShaped2 })
        {
            Rig<Plugin> rig;
            rig.set (ids::ditherBits, (float) c.bits);
            rig.set (ids::ditherShape, (float) shape);
            const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.3), 441.0, -20.0));
            const double scale = std::ldexp (1.0, c.word - 1);
            bool onGrid = true;
            for (float v : out.l)
                onGrid = onGrid && std::abs ((double) v * scale - std::round ((double) v * scale)) < 1.0e-6;
            OFX_CHECK (onGrid);
        }

    // dither on silence leaves a noise floor of about one LSB; without it silence stays silent
    Rig<Plugin> on, off;
    on.set (ids::ditherBits, (float) kDither16);
    const auto quiet = ofxtest::silence (ofxtest::samples (0.3));
    OFX_CHECK (ofxtest::peakLinear (on.run (quiet).l) > 0.5 / 32768.0);
    OFX_CHECK (ofxtest::peakLinear (off.run (quiet).l) <= ofxtest::kSampleTolerance);
}

OFX_TEST (multiband_sum_is_flat_without_limiting)
{
    for (int bands : { 3, 4, 5 })
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kMultiband);
        rig.set (ids::bandsN, (float) bands);
        for (double f : { 60.0, 250.0, 1000.0, 3500.0, 9000.0 })
        {
            const auto in = ofxtest::sine (ofxtest::samples (0.5), f, -18.0);
            const auto out = rig.run (in);
            OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.1), ofxtest::peakDbTail (in, 0.1), 0.1);
        }
    }
}

OFX_TEST (solo_isolates_a_band)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kMultiband);
    rig.set (ids::bandSolo[0], 1.0f);
    const auto low = rig.run (ofxtest::sine (ofxtest::samples (0.5), 40.0, -12.0));
    OFX_CHECK_NEAR (ofxtest::peakDbTail (low.l, 0.1), -12.0, 0.2);
    const auto high = rig.run (ofxtest::sine (ofxtest::samples (0.5), 5000.0, -12.0));
    OFX_CHECK (ofxtest::peakDbTail (high.l, 0.1) < -52.0);
}

OFX_TEST (band_gain_changes_only_its_band)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kMultiband);
    rig.set (ids::bandGain[0], -6.0f);
    const auto low = rig.run (ofxtest::sine (ofxtest::samples (0.5), 40.0, -18.0));
    OFX_CHECK_NEAR (ofxtest::peakDbTail (low.l, 0.1), -24.0, 0.2);
    const auto high = rig.run (ofxtest::sine (ofxtest::samples (0.5), 5000.0, -18.0));
    OFX_CHECK_NEAR (ofxtest::peakDbTail (high.l, 0.1), -18.0, 0.2);
}

OFX_TEST (auto_gain_compensates_the_input_gain)
{
    const auto in = ofxtest::sine (ofxtest::samples (0.6), 1000.0, -24.0);
    Rig<Plugin> plain, compensated;
    plain.set (ids::threshold, -10.0f);
    compensated.set (ids::threshold, -10.0f);
    compensated.set (ids::autoGain, 1.0f);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (plain.run (in).l, 0.1), -14.0, 0.1);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (compensated.run (in).l, 0.1), -24.0, 0.1);
}

OFX_TEST (link_faders_makes_the_threshold_relative_to_the_ceiling)
{
    const auto in = ofxtest::sine (ofxtest::samples (0.6), 1000.0, -30.0);
    Rig<Plugin> unlinked, linked;
    for (auto* r : { &unlinked, &linked })
    {
        r->set (ids::threshold, -10.0f);
        r->set (ids::ceiling, -4.0f);
    }
    linked.set (ids::linkFaders, 1.0f);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (unlinked.run (in).l, 0.1), -20.0, 0.1); // +10 dB
    OFX_CHECK_NEAR (ofxtest::peakDbTail (linked.run (in).l, 0.1), -24.0, 0.1);   // +6 dB (ceiling - threshold)
}

OFX_TEST (extended_ranges_hold_the_ceiling_at_extreme_gain)
{
    // threshold -50 dB (+50 dB of gain) and ceiling -30 dB: the ceiling still holds and nothing blows up
    for (int mode : { kSingle, kMultiband })
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) mode);
        rig.set (ids::threshold, -50.0f);
        rig.set (ids::ceiling, -30.0f);
        const auto out = rig.run (ofxtest::noise (ofxtest::samples (1.0), 0.1f, 5));
        const double pl = ofxtest::peakDb (out.l, (size_t) ofxtest::samples (0.02));
        const double pr = ofxtest::peakDb (out.r, (size_t) ofxtest::samples (0.02));
        OFX_CHECK (std::isfinite (pl) && std::isfinite (pr));
        OFX_CHECK (pl <= -30.0 + 0.01);
        OFX_CHECK (pr <= -30.0 + 0.01);
    }
}

OFX_TEST (quiet_sine_is_lifted_by_the_full_threshold_range)
{
    Rig<Plugin> rig;
    rig.set (ids::threshold, -50.0f);
    rig.set (ids::ceiling, -0.3f);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (rig.run (ofxtest::sine (ofxtest::samples (0.6), 1000.0, -60.0)).l, 0.1), -10.0, 0.1);
}

OFX_TEST (release_time_is_respected)
{
    // loud burst, then a quiet tone: the gain recovers faster with a short release
    const int burst = ofxtest::samples (0.15), quiet = ofxtest::samples (0.6);
    Signal in = ofxtest::sine (burst, 100.0, -1.0);
    const auto tone = ofxtest::sine (quiet, 1000.0, -40.0);
    in.insert (in.end(), tone.begin(), tone.end());
    double level[2];
    int k = 0;
    for (float release : { 20.0f, 400.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -12.0f);
        rig.set (ids::release, release);
        const auto out = rig.run (in);
        level[k++] = ofxtest::peakDb (out.l, (size_t) (burst + ofxtest::samples (0.15)), (size_t) (burst + ofxtest::samples (0.20)));
    }
    OFX_CHECK (level[0] > level[1] + 3.0);
    OFX_CHECK (level[0] < -28.0 + 0.5); // never above the fully recovered level (-40 dB + 12 dB gain)
}

OFX_TEST (enhance_adds_colour_but_keeps_the_ceiling)
{
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -6.0);
    Rig<Plugin> plain, enhanced;
    plain.set (ids::threshold, -6.0f);
    enhanced.set (ids::threshold, -6.0f);
    enhanced.set (ids::enhance, 100.0f);
    const auto a = plain.run (in);
    const auto b = enhanced.run (in);
    OFX_CHECK (ofxtest::nullDb (a.l, b.l) > -30.0);
    OFX_CHECK (ofxtest::peakDb (b.l) <= -0.3 + 0.01);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_with_dither)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& r) { r.set (ids::ditherBits, (float) kDither16); });
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (bypass_multiband_true_peak)
{
    ofxtest::checkBypass<Plugin> (
        [] (Rig<Plugin>& r)
        {
            r.set (ids::mode, (float) kMultiband);
            r.set (ids::truePeak, 1.0f);
        });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::limiter::LimiterProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::limiter::LimiterProcessor>(); }
