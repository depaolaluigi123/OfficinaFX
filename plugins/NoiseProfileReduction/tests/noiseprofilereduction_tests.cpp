// Profile Noise Reducer tests: shared checks, then learning, reduction, difference monitor, shelf, latency, onsets and state,
// the treble width, the shapes of the curve points, the Curve mode and its editor.
#include <ofx/test/ProcessorTests.h>

#include <NoiseProfileReductionEditor.h>
#include <NoiseProfileReductionIds.h>
#include <NoiseProfileReductionProcessor.h>

#include <algorithm>
#include <chrono>
#include <complex>
#include <cstdio>
#include <random>

using namespace ofx::noiseprofilereduction;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = NoiseProfileReductionProcessor;

Signal gauss (int n, double rmsDb, unsigned seed)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> d (0.0, ofxtest::fromDb (rmsDb));
    Signal s ((size_t) n);
    for (auto& v : s)
        v = (float) d (rng);
    return s;
}

Signal add (Signal a, const Signal& b)
{
    for (size_t i = 0; i < a.size(); ++i)
        a[i] += b[i];
    return a;
}

double tone (const Signal& s, double f, size_t from, size_t to) // amplitude by correlation (Hann weighted)
{
    double re = 0, im = 0, w = 0;
    const double fs = ofxtest::sampleRate();
    for (size_t i = from; i < to; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (double) (i - from) / (double) (to - from));
        re += h * s[i] * std::cos (2.0 * ofxtest::kTestPi * f * (double) i / fs);
        im += h * s[i] * std::sin (2.0 * ofxtest::kTestPi * f * (double) i / fs);
        w += h;
    }
    return 2.0 * std::sqrt (re * re + im * im) / w;
}

double lastRmsDb (const Signal& s, double seconds)
{
    return ofxtest::rmsDb (s, s.size() - (size_t) ofxtest::samples (seconds), s.size());
}

/** Learns white noise at -40 dBFS into profile A and selects threshold 30 dB and reduction 100 %: the noise is then
    30 dB under the line and is lowered by reductionFor (30, 40, 1.5) = 33.5 dB. */
void learnNoise (Rig<Plugin>& rig, double seconds = 1.5)
{
    rig.set (ids::source, (float) kProfileA);
    rig.set (ids::learn, 1.0f);
    rig.run (gauss (ofxtest::samples (seconds), -40.0, 1));
    rig.set (ids::learn, 0.0f);
    rig.set (ids::threshold, 30.0f);
    rig.set (ids::reduction, 100.0f);
}

Signal sub (Signal a, const Signal& b)
{
    for (size_t i = 0; i < a.size(); ++i)
        a[i] -= b[i];
    return a;
}

/** Standard deviation of the RMS levels (dB) of consecutive 50 ms blocks of the last `seconds` of `s`. */
double blockLevelSpread (const Signal& s, double seconds)
{
    const size_t len = (size_t) ofxtest::samples (0.05), n = (size_t) ofxtest::samples (seconds) / len;
    std::vector<double> v;
    for (size_t i = 0; i < n; ++i)
    {
        const size_t from = s.size() - (i + 1) * len;
        v.push_back (ofxtest::rmsDb (s, from, from + len));
    }
    double mean = 0.0, var = 0.0;
    for (double x : v)
        mean += x / (double) v.size();
    for (double x : v)
        var += (x - mean) * (x - mean) / (double) v.size();
    return std::sqrt (var);
}

/** Energy (dB, arbitrary reference) of the last seconds of `s` between two frequencies. */
double bandRmsDb (const Signal& s, double lo, double hi, double seconds)
{
    const size_t from = s.size() - (size_t) ofxtest::samples (seconds);
    ofx::dsp::Stft st;
    st.prepare (11, 4);
    double sum = 0.0;
    for (size_t i = from; i < s.size(); ++i)
        st.process (s[i], [&] (ofx::dsp::Cpx* b, int nb) {
            for (int k = 0; k < nb; ++k)
            {
                const double f = k * ofxtest::sampleRate() / 2048.0;
                if (f >= lo && f < hi)
                    sum += b[k].re * b[k].re + b[k].im * b[k].im;
            }
        });
    return 10.0 * std::log10 (sum + 1e-30);
}
} // namespace

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (param_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (latency_is_the_same_at_every_resolution)
{
    for (int r = 0; r < kNumRes; ++r)
        ofxtest::checkLatencyMatchesImpulse<Plugin> ([r] (Rig<Plugin>& rig) { rig.set (ids::resolution, (float) r); });
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == (ofxtest::sampleRate() > 50000.0 ? 10240 : 5120));
}

OFX_TEST (learned_noise_reduced_and_tone_kept)
{
    for (int r = 0; r < kNumRes; ++r)
    {
        Rig<Plugin> rig;
        rig.set (ids::resolution, (float) r);
        rig.run (gauss (64, -40.0, 1)); // the resolution is in use from the first block
        learnNoise (rig);
        OFX_CHECK (rig.proc.hasProfile (kProfileA));
        const auto nz = gauss (ofxtest::samples (3.0), -40.0, 2);
        const double removed = lastRmsDb (nz, 1.0) - lastRmsDb (rig.run (nz).l, 1.0);
        OFX_CHECK_NEAR (removed, 33.5, 3.5); // 33.5 dB expected; the louder bins of real noise are reduced less than the mean level

        const auto sig = add (gauss (ofxtest::samples (3.0), -40.0, 3), ofxtest::sine (ofxtest::samples (3.0), 1000.0, -10.0));
        const auto out = rig.run (sig).l;
        const size_t a = (size_t) ofxtest::samples (1.5), b = sig.size();
        OFX_CHECK (std::abs (ofxtest::toDb (tone (out, 1000.0, a, b)) - ofxtest::toDb (tone (sig, 1000.0, a, b))) <= 0.1);
    }
}

OFX_TEST (short_capture_is_enough)
{
    // the documented minimum, 100 ms, followed by a pause of the transport with Learn still on
    for (int r = 0; r < kNumRes; ++r)
    {
        Rig<Plugin> rig;
        rig.set (ids::resolution, (float) r);
        rig.set (ids::source, (float) kProfileA);
        rig.set (ids::learn, 1.0f);
        rig.run (add (gauss (ofxtest::samples (0.1), -40.0, 1), Signal ((size_t) ofxtest::samples (0.1), 0.0f)));
        rig.run (ofxtest::silence (ofxtest::samples (1.0)));
        rig.set (ids::learn, 0.0f);
        rig.set (ids::threshold, 30.0f);
        rig.set (ids::reduction, 100.0f);
        const auto nz = gauss (ofxtest::samples (2.0), -40.0, 2);
        OFX_CHECK (lastRmsDb (nz, 1.0) - lastRmsDb (rig.run (nz).l, 1.0) >= 15.0);
    }
}

OFX_TEST (no_reduction_while_learning)
{
    Rig<Plugin> rig;
    rig.set (ids::threshold, 50.0f);
    rig.set (ids::reduction, 100.0f);
    rig.set (ids::learn, 1.0f);
    const auto in = gauss (ofxtest::samples (1.0), -40.0, 4);
    const auto out = rig.run (in).l;
    const int lat = rig.proc.getLatencySamples();
    double worst = 0.0;
    for (size_t i = (size_t) lat; i < in.size(); ++i)
        worst = std::max (worst, (double) std::abs (out[i] - in[i - (size_t) lat]));
    OFX_CHECK (worst < 1.0e-5);
}

OFX_TEST (difference_plus_audio_is_the_input)
{
    Rig<Plugin> a, b;
    learnNoise (a);
    learnNoise (b);
    b.set (ids::monitor, 1.0f);
    const auto in = add (gauss (ofxtest::samples (1.5), -40.0, 5), ofxtest::sine (ofxtest::samples (1.5), 700.0, -20.0));
    const auto audio = a.run (in).l, removed = b.run (in).l;
    const int lat = a.proc.getLatencySamples();
    double worst = 0.0;
    for (size_t i = (size_t) lat; i < in.size(); ++i)
        worst = std::max (worst, (double) std::abs (audio[i] + removed[i] - in[i - (size_t) lat]));
    OFX_CHECK (worst < 1.0e-6);
    OFX_CHECK_NEAR (lastRmsDb (removed, 0.5), -40.0, 1.5); // the noise, without the tone
}

OFX_TEST (threshold_and_reduction_act_as_documented)
{
    const auto nz = gauss (ofxtest::samples (2.5), -40.0, 6);
    auto removed = [&nz] (float threshold, float reduction)
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::threshold, threshold);
        rig.set (ids::reduction, reduction);
        return lastRmsDb (nz, 1.0) - lastRmsDb (rig.run (nz).l, 1.0);
    };
    // 0 %: full 40 dB, slope 0.57: reductionFor (30, 40, 0.57) = 16.7 dB; the tolerance is for the louder bins of the
    // noise, which are reduced less than the mean level
    OFX_CHECK_NEAR (removed (30.0f, 0.0f), 16.7, 1.5);
    const double most = removed (50.0f, 100.0f);
 // line 50 dB over the noise (the top of the range): reductionFor (50, 40, 1.5) is about 38 dB
    OFX_CHECK (most > 34.0 && most <= 40.5);
    OFX_CHECK (removed (30.0f, 60.0f) > removed (30.0f, 30.0f) + 2.0);
    OFX_CHECK (removed (30.0f, 30.0f) > removed (30.0f, 0.0f) + 1.0);
    OFX_CHECK (removed (-50.0f, 100.0f) < 0.1); // noise well above the profile: untouched
}

OFX_TEST (reduction_curve_is_gentle)
{
    for (double pct : { 0.0, 20.0, 50.0, 100.0 })
        OFX_CHECK_NEAR (fullReductionDb (pct), 40.0, 1e-9); // the largest reduction is the same at every setting
    OFX_CHECK_NEAR (slopeFor (0.0), 0.57, 1e-9);
    OFX_CHECK_NEAR (slopeFor (50.0), 0.57 + 0.93 * std::pow (0.5, 1.4), 1e-9);
    OFX_CHECK_NEAR (slopeFor (100.0), 1.5, 1e-9);
    // knee of 8 dB centred on the line: nothing 4 dB or more over it, then a parabola, then the straight line
    OFX_CHECK (reductionFor (-4.0, 20.0, 1.5) == 0.0 && reductionFor (-80.0, 20.0, 1.5) == 0.0);
    OFX_CHECK (reductionFor (-3.9, 20.0, 1.5) > 0.0);
    OFX_CHECK_NEAR (reductionFor (0.0, 1.0e6, 1.0), 1.0, 1e-3);   // (0 + 4)^2 / 16
    OFX_CHECK_NEAR (reductionFor (10.0, 1.0e6, 1.0), 10.0, 1e-3); // the line
    for (double full : { 16.0, 30.0, 40.0 })
        for (double slope = 0.57; slope <= 1.5001; slope += 0.1)
        {
            double previous = 0.0;
            for (int i = -50; i <= 1500; ++i) // 0.1 dB steps from 5 dB over the line to 150 dB under it
            {
                const double r = reductionFor (0.1 * i, full, slope);
                OFX_CHECK (r >= previous && r - previous <= slope * 0.1 + 1e-9 && r <= full + 1e-9);
                previous = r;
            }
        }
}

OFX_TEST (slope_follows_the_setting)
{
    double lastSlope = 0.0;
    for (double pct = 0.0; pct <= 100.0; pct += 5.0)
    {
        const double slope = slopeFor (pct), full = fullReductionDb (pct);
        OFX_CHECK (slope >= lastSlope && slope >= 0.57 - 1e-9 && slope <= 1.5 + 1e-9);
        lastSlope = slope;
        double previous = 0.0;
        for (int i = -80; i <= 2000; ++i)
        {
            const double r = reductionFor (0.05 * i, full, slope);
            OFX_CHECK ((r - previous) / 0.05 <= slope + 1e-9); // never steeper than slopeFor
            previous = r;
        }
    }
    double worst = 0.0, previous = 0.0;
    for (int i = -80; i <= 2000; ++i) // 0 %
    {
        const double r = reductionFor (0.05 * i, fullReductionDb (0.0), slopeFor (0.0));
        worst = std::max (worst, (r - previous) / 0.05);
        previous = r;
    }
    OFX_CHECK (worst <= 0.57 + 1e-9);
}

OFX_TEST (low_reduction_is_soft)
{
    // The "Learned Gentle" setting (Threshold 12 dB, Reduction 0 %): reductionFor (12, 40, 0.57) = 6.8 dB at most. The noise is lowered a little; a quiet tone under the line is not dug out.
    const auto nz = gauss (ofxtest::samples (3.0), -40.0, 21);
    const auto pure = ofxtest::sine (ofxtest::samples (3.0), 1000.0, -58.0);
    const auto mixed = add (nz, pure);
    auto run = [] (const Signal& in)
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::threshold, 12.0f);
        rig.set (ids::reduction, 0.0f);
        return rig.run (in).l;
    };
    const auto outNoise = run (nz), outMixed = run (mixed);
    const double removed = lastRmsDb (nz, 1.0) - lastRmsDb (outNoise, 1.0);
    OFX_CHECK_NEAR (removed, 6.8, 2.3); // 6.8 dB expected; the tolerance is for the louder bins of the noise
    const size_t a = (size_t) ofxtest::samples (1.0), b = nz.size();
    const double lowered = ofxtest::toDb (tone (pure, 1000.0, a, b)) - ofxtest::toDb (tone (sub (outMixed, outNoise), 1000.0, a, b));
    OFX_CHECK (lowered >= -0.5 && lowered <= 5.5);
}

OFX_TEST (residual_level_is_steady)
{
    // No pumping or breathing: the level of the residual wavers no more than that of the noise itself.
    const auto nz = gauss (ofxtest::samples (6.0), -40.0, 22);
    Rig<Plugin> rig;
    learnNoise (rig);
    rig.set (ids::threshold, 18.0f);
    rig.set (ids::reduction, 50.0f);
    const auto out = rig.run (nz).l;
    OFX_CHECK (blockLevelSpread (out, 4.0) <= blockLevelSpread (nz, 4.0) + 0.6);
}

OFX_TEST (raised_line_above_everything_stays_finite_and_bounded)
{
    Rig<Plugin> rig;
    learnNoise (rig);
    rig.set (ids::threshold, 50.0f);
    rig.set (ids::reduction, 100.0f);
    const auto in = ofxtest::sine (ofxtest::samples (3.0), 1000.0, -20.0);
    const auto out = rig.run (in).l;
    OFX_CHECK (ofxtest::isBounded (out));
    const size_t a = (size_t) ofxtest::samples (1.5), b = in.size();
    const double lowered = ofxtest::toDb (tone (in, 1000.0, a, b)) - ofxtest::toDb (tone (out, 1000.0, a, b));
    // Threshold +50 dB is the top of the range: the tone is 30 dB under the line, and the protection of what is over the noise keeps part of it
    OFX_CHECK (lowered >= 1.5 && lowered <= 40.5);
}

OFX_TEST (high_shelf_changes_the_profile_not_the_tone)
{
    // threshold 20: flat, the noise is 20 dB under the line (about 27 dB removed with Reduction 100 %); +18 dB puts
    // it 37.5 dB under (about 36 dB) over 9 kHz; -18 dB puts the line only 2 dB under the noise there (3 dB removed).
    const auto nz = gauss (ofxtest::samples (2.5), -40.0, 7);
    auto run = [&nz] (float gain)
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::threshold, 20.0f);
        rig.set (ids::shelfFreq, 4000.0f);
        rig.set (ids::shelfGain, gain);
        return rig.run (nz).l;
    };
    const auto down = run (-18.0f), flat = run (0.0f), up = run (18.0f);
    const double hi = 18000.0;
    OFX_CHECK (bandRmsDb (flat, 9000.0, hi, 1.0) - bandRmsDb (up, 9000.0, hi, 1.0) > 6.0);
    OFX_CHECK (bandRmsDb (down, 9000.0, hi, 1.0) - bandRmsDb (flat, 9000.0, hi, 1.0) > 8.0);
    // a first-order shelf still raises the line by 0.6 dB at 200 Hz (first-order slope): about 0.4 dB more removed
    OFX_CHECK_NEAR (bandRmsDb (flat, 100.0, 200.0, 1.0), bandRmsDb (up, 100.0, 200.0, 1.0), 0.8);
}

OFX_TEST (release_is_gradual_and_attack_opens_quickly)
{
    // 1 s of noise (reduced by about 22 dB), 0.3 s of loud broadband sound, then noise again.
    const int one = ofxtest::samples (1.0), burst = ofxtest::samples (0.3), after = ofxtest::samples (2.5);
    auto in = gauss (one + burst + after, -40.0, 31);
    const auto loud = gauss (burst, -5.0, 32);
    for (int i = 0; i < burst; ++i)
        in[(size_t) (one + i)] = loud[(size_t) i];
    auto run = [&] (float attack, float release)
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::attack, attack);
        rig.set (ids::release, release);
        return rig.run (in).l;
    };
    const size_t lat = (size_t) Rig<Plugin>().proc.getLatencySamples();
    const size_t end = (size_t) (one + burst) + lat, start = (size_t) one + lat;
    auto removedAt = [&] (const Signal& out, size_t from, double seconds)
    {
        const size_t to = from + (size_t) ofxtest::samples (seconds);
        return ofxtest::rmsDb (in, from - lat, to - lat) - ofxtest::rmsDb (out, from, to);
    };
    const auto slow = run (30.0f, 400.0f);
    const double steady = removedAt (slow, end + (size_t) ofxtest::samples (2.0), 0.4);
    OFX_CHECK (steady >= 19.0);
    const double early = removedAt (slow, end + (size_t) ofxtest::samples (0.06), 0.04); // 60..100 ms after the burst
    OFX_CHECK (early < 0.5 * steady);
    const double later = removedAt (slow, end + (size_t) ofxtest::samples (0.5), 0.1);
    OFX_CHECK (later > early + 3.0 && later < steady); // it returns gradually
    const auto fast = run (30.0f, 50.0f);
    OFX_CHECK (removedAt (fast, end + (size_t) ofxtest::samples (0.2), 0.1) > early + 3.0); // the release time counts

    // the onset: with attack 30 ms the burst is at full level almost at once
    const double onset = removedAt (slow, start + (size_t) ofxtest::samples (0.06), 0.06);
    OFX_CHECK (onset < 1.0 && onset > -1.0);
}

namespace
{
/** Everything the three tests of the noise-floor tracker share: a table and an engine without the plugin around them. */
struct EngineRig
{
    Table table;
    Engine engine;
    Settings settings;
    double fs = ofxtest::sampleRate();

    explicit EngineRig (int res, double thresholdDb = 27.0) // built-in White (-62 dB) + 27: the line 30 dB over white noise of -40 dBFS (-65 dB on its scale)
    {
        table.prepare (res, fs);
        Profile none;
        table.setProfile (none, kWhite, fs);
        settings.threshold = thresholdDb;
        CurveGrid curve;
        table.setThreshold (settings, curve, fs);
        engine.prepare (frameOrder (res, rateShift (fs)));
    }
    float process (float x) { return engine.process (x, table, settings, fs, false, [] (const double*, const double*) {}); }
};
} // namespace

OFX_TEST (tracker_reads_stationary_noise_as_zero_snr)
{
    // The median over the bins and over time of the snr of stationary white noise must be 0 dB (+-0.7) at every resolution
    // (and at 96 kHz, which has its own run of this file). The line is 30 dB above the noise, so every bin is computed.
    for (int res = 0; res < kNumRes; ++res)
    {
        EngineRig rig (res);
        const auto nz = gauss (ofxtest::samples (8.0), -40.0, 51 + (unsigned) res);
        std::vector<double> all;
        const size_t from = (size_t) ofxtest::samples (4.0);
        for (size_t i = 0; i < nz.size(); ++i)
        {
            rig.process (nz[i]);
            if (i >= from && i % 64 == 0)
                for (int k = 12; k < rig.table.bins - 12; k += 3)
                    all.push_back (rig.engine.lastSnrDb()[(size_t) k]);
        }
        std::nth_element (all.begin(), all.begin() + (long) all.size() / 2, all.end());
        const double median = all[all.size() / 2];
        std::printf ("    resolution %d: median snr of stationary noise %.3f dB (10th/90th percentile %.2f / %.2f)\n", res, median,
                     *std::min_element (all.begin(), all.end()), *std::max_element (all.begin(), all.end()));
        OFX_CHECK_NEAR (median, 0.0, 0.7);
    }
}

OFX_TEST (white_noise_removal_at_fixed_settings_is_the_expected_one)
{
    // Built-in White (-62 dB), Threshold -7, shelf 4 kHz +9.2 dB, Reduction 0 %: white noise steps. The removal in the
    // band 0.85 f .. 1.18 f, once steady, is at least the expected value (shortfall up to 0.3 dB allowed, 0.9 dB at 1 kHz) and at most 3.5 dB more (the highs are cleaned more on purpose).
    struct Ref { double level, hz, removed; };
    const Ref refs[] = { { -60.0, 1000.0, 8.2 }, { -60.0, 2000.0, 9.2 }, { -60.0, 4000.0, 10.7 }, { -60.0, 9000.0, 11.7 },
                         { -50.0, 2000.0, 4.2 }, { -50.0, 4000.0, 5.7 }, { -50.0, 9000.0, 6.7 } };
    for (double level : { -60.0, -50.0 })
    {
        // the expected values are for 44.1 kHz: the same noise per hertz has 10 log10 (fs / 44100) dB more rms at another rate
        const auto nz = gauss (ofxtest::samples (6.0), level + 10.0 * std::log10 (ofxtest::sampleRate() / 44100.0), 61);
        Rig<Plugin> rig;
        rig.set (ids::source, (float) kWhite);
        rig.set (ids::threshold, -7.0f);
        rig.set (ids::reduction, 0.0f);
        rig.set (ids::shelfFreq, 4000.0f);
        rig.set (ids::shelfGain, 9.2f);
        rig.set (ids::shelfWidth, 2.0f);
        const auto out = rig.run (nz).l;
        for (const auto& ref : refs)
            if (ref.level == level)
            {
                const double removed = bandRmsDb (nz, 0.85 * ref.hz, 1.18 * ref.hz, 1.0) - bandRmsDb (out, 0.85 * ref.hz, 1.18 * ref.hz, 1.0);
                std::printf ("    %.0f dBFS, %.0f Hz: removed %.2f dB (expected %.1f)\n", level, ref.hz, removed, ref.removed);
                OFX_CHECK (removed >= ref.removed - (ref.hz >= 2000.0 ? 0.3 : 0.9) && removed <= ref.removed + 3.5);
            }
    }
}

OFX_TEST (sound_under_the_line_but_over_the_noise_is_kept)
{
    // The noise is 30 dB under the line; pulses of a sound 15 dB over the noise (so also 15 dB under the line), 300 ms
    // every second. Reduction 0 %: the noise between the pulses gets reductionFor (30, 40, 0.57) = 16.7 dB; without protection
    // the pulses would lose reductionFor (15, 40, 0.57) = 8.5 dB, with it at most 30 % of that (2.6 dB) once settled; the bound is 4 dB (about half of 8.5, 3.6 measured while it rises and is
    // averaged over the neighbouring bins) and less than half of what the noise loses.
    const int seconds = 9;
    auto in = gauss (seconds * ofxtest::samples (1.0), -40.0, 71);
    const auto pulse = gauss (ofxtest::samples (0.3), -25.0, 72);
    for (int s = 0; s < seconds; ++s)
        for (int i = 0; i < (int) pulse.size(); ++i)
            in[(size_t) (s * ofxtest::samples (1.0) + i)] += pulse[(size_t) i];
    Rig<Plugin> rig;
    learnNoise (rig);
    rig.set (ids::reduction, 0.0f);
    const auto out = rig.run (in).l;
    const size_t lat = (size_t) rig.proc.getLatencySamples();
    double soundLoss = 0.0, noiseRemoved = 0.0;
    int n = 0;
    for (int s = 5; s < 8; ++s)
    {
        const size_t t0 = (size_t) (s * ofxtest::samples (1.0));
        const size_t p0 = t0 + (size_t) ofxtest::samples (0.05), p1 = t0 + (size_t) ofxtest::samples (0.28);
        soundLoss += ofxtest::rmsDb (in, p0, p1) - ofxtest::rmsDb (out, p0 + lat, p1 + lat);
        const size_t g0 = t0 + (size_t) ofxtest::samples (0.8), g1 = t0 + (size_t) ofxtest::samples (0.98); // 0.5 s after a pulse: its protection (200 ms fall) and the release (200 ms) have gone
        noiseRemoved += ofxtest::rmsDb (in, g0, g1) - ofxtest::rmsDb (out, g0 + lat, g1 + lat);
        ++n;
    }
    soundLoss /= n;
    noiseRemoved /= n;
    std::printf ("    pulses lose %.2f dB, the noise between them %.2f dB\n", soundLoss, noiseRemoved);
    OFX_CHECK (soundLoss < 4.0 && soundLoss < 0.5 * noiseRemoved);
    OFX_CHECK_NEAR (noiseRemoved, 16.7, 3.0);
}

OFX_TEST (gain_of_the_highs_moves_smoothly_with_programme_pulses)
{
    // Stationary noise (30 dB under the line) plus a harmonic programme in pulses of 300 ms every second. The gain of the
    // 6-12 kHz band, in steps of 35 ms, must change by no more than 6 dB per step in at least 99 % of the steps: the
    // protection of a bin must not act like a gate.
    const int n = ofxtest::samples (8.0);
    auto in = gauss (n, -40.0, 101);
    Signal programme ((size_t) n, 0.0f);
    for (int k = 0; k < 47; ++k)
        programme = add (programme, ofxtest::sine (n, 200.0 + 100.0 * k, -18.0, ofxtest::sampleRate(), 2.399963 * k * k));
    const int len = ofxtest::samples (0.3), period = ofxtest::samples (1.0);
    for (int i = 0; i < n; ++i)
        if (i % period < len)
            in[(size_t) i] += programme[(size_t) i];
    Rig<Plugin> rig;
    learnNoise (rig);
    rig.set (ids::reduction, 0.0f);
    const auto out = rig.run (in).l;
    const size_t lat = (size_t) rig.proc.getLatencySamples();

    // energy of 6-12 kHz per frame of 512 samples (Hann 2048), then groups of three frames: 1536 samples = 35 ms at 44.1 kHz
    auto bandFrames = [] (const Signal& x, size_t from)
    {
        std::vector<double> e;
        ofx::dsp::Stft st;
        st.prepare (11, 4);
        for (size_t i = from; i < x.size(); ++i)
            st.process (x[i], [&] (ofx::dsp::Cpx* b, int nb) {
                double sum = 0.0;
                for (int k = 0; k < nb; ++k)
                {
                    const double f = k * ofxtest::sampleRate() / 2048.0;
                    if (f >= 6000.0 && f < 12000.0)
                        sum += b[k].re * b[k].re + b[k].im * b[k].im;
                }
                e.push_back (sum);
            });
        return e;
    };
    const auto ei = bandFrames (in, 0), eo = bandFrames (out, lat);
    const size_t first = (size_t) (2.0 * ofxtest::sampleRate() / 512.0); // after the first 2 s
    std::vector<double> gains;
    for (size_t j = first; j + 3 <= std::min (ei.size(), eo.size()); j += 3)
        gains.push_back (10.0 * std::log10 ((eo[j] + eo[j + 1] + eo[j + 2]) / (ei[j] + ei[j + 1] + ei[j + 2])));
    int big = 0;
    double largest = 0.0;
    for (size_t j = 1; j < gains.size(); ++j)
    {
        const double d = std::abs (gains[j] - gains[j - 1]);
        largest = std::max (largest, d);
        big += d > 6.0 ? 1 : 0;
    }
    std::printf ("    gain of 6-12 kHz: %d of %d steps of 35 ms over 6 dB, largest %.2f dB\n", big, (int) gains.size() - 1, largest);
    OFX_CHECK (big <= (int) (0.01 * (double) (gains.size() - 1)));
}

OFX_TEST (noise_after_digital_silence_gets_the_full_reduction)
{
    // 3 s of digital silence, then noise 25, 35 and 45 dB under the line. Frames that contain digital silence do not touch the
    // noise-floor tracker, and without a floor there is no protection: the full reduction must be there within the release
    // time (400 ms) plus 0.3 s of the first frames that are free of zeros. The time to it is printed.
    const double expected[3] = { 14.0, 19.2, 23.7 }; // reductionFor (under, 40, 0.57) for 25, 35, 45 dB
    const float thresholds[3] = { 25.0f, 35.0f, 45.0f };
    for (int c = 0; c < 3; ++c)
    {
        Signal in = ofxtest::silence (ofxtest::samples (3.0));
        const auto nz = gauss (ofxtest::samples (6.0), -40.0, 81 + (unsigned) c);
        in.insert (in.end(), nz.begin(), nz.end());
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::reduction, 0.0f);
        rig.set (ids::threshold, thresholds[c]);
        const auto out = rig.run (in).l;
        const size_t lat = (size_t) rig.proc.getLatencySamples(), start = (size_t) ofxtest::samples (3.0);
        const size_t step = (size_t) ofxtest::samples (0.1);
        auto removedAt = [&] (size_t from) { return ofxtest::rmsDb (in, from, from + step) - ofxtest::rmsDb (out, from + lat, from + step + lat); };
        const double steady = removedAt (start + (size_t) ofxtest::samples (5.0));
        double reached = -1.0;
        for (size_t t = start; t + step + lat < in.size(); t += step)
            if (removedAt (t) >= steady - 1.5)
            {
                reached = (double) (t - start) / ofxtest::sampleRate();
                break;
            }
        std::printf ("    after silence, noise %.0f dB under the line: steady %.2f dB, within 1.5 dB of it after %.2f s\n",
                     (double) thresholds[c], steady, reached);
        OFX_CHECK_NEAR (steady, expected[c], 2.5);
        OFX_CHECK (reached >= 0.0 && reached <= 0.7);
        OFX_CHECK (ofxtest::isBounded (out));
    }
}

OFX_TEST (protection_does_not_linger_after_a_short_burst)
{
    // 30 ms of a loud sound over the noise (release 400 ms): 400 ms later the reduction is back to at least 60 % of the steady one.
    // The fast follower of the tracker gives the snr back within about 120 ms.
    const int one = ofxtest::samples (3.0), burst = ofxtest::samples (0.03), after = ofxtest::samples (1.5);
    auto in = gauss (one + burst + after, -40.0, 91);
    const auto loud = gauss (burst, -5.0, 92);
    for (int i = 0; i < burst; ++i)
        in[(size_t) (one + i)] = loud[(size_t) i];
    Rig<Plugin> rig;
    learnNoise (rig);
    rig.set (ids::reduction, 0.0f);
    rig.set (ids::release, 400.0f);
    const auto out = rig.run (in).l;
    const size_t lat = (size_t) rig.proc.getLatencySamples();
    auto removedAt = [&] (size_t from, double seconds)
    {
        const size_t to = from + (size_t) ofxtest::samples (seconds);
        return ofxtest::rmsDb (in, from, to) - ofxtest::rmsDb (out, from + lat, to + lat);
    };
    const double steady = removedAt ((size_t) ofxtest::samples (2.0), 0.5);
    const double later = removedAt ((size_t) (one + burst) + (size_t) ofxtest::samples (0.4), 0.1);
    std::printf("    steady %.2f dB, 400-500 ms after the burst %.2f dB\n", steady, later);
    OFX_CHECK (steady >= 14.0);
    OFX_CHECK (later >= 0.6 * steady);
}

OFX_TEST (state_without_the_scale_marker_is_migrated)
{
    // Sessions written when the built-in profiles were 33 dB lower: the threshold follows, but only where the profile is
    // built in (or a learned slot is empty).
    struct Packer : Plugin
    {
        static void pack (const juce::XmlElement& x, juce::MemoryBlock& b) { copyXmlToBinary (x, b); }
    };
    Rig<Plugin> learned;
    learnNoise (learned); // a learned profile A
    juce::MemoryBlock withProfile;
    learned.proc.getStateInformation (withProfile);
    Rig<Plugin> empty;
    juce::MemoryBlock noProfile;
    empty.proc.getStateInformation (noProfile);
    OFX_CHECK (juce::AudioProcessor::getXmlFromBinary (noProfile.getData(), (int) noProfile.getSize())->getIntAttribute ("scale") == 2);

    auto make = [&] (const juce::MemoryBlock& from, int source, double threshold, bool marker)
    {
        auto xml = juce::AudioProcessor::getXmlFromBinary (from.getData(), (int) from.getSize());
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        {
            if (e->getStringAttribute ("id") == ids::source)
                e->setAttribute ("value", (double) source);
            if (e->getStringAttribute ("id") == ids::threshold)
                e->setAttribute ("value", threshold);
        }
        if (! marker)
            xml->removeAttribute ("scale");
        juce::MemoryBlock b;
        Packer::pack (*xml, b);
        return b;
    };
    auto loadedThreshold = [&] (const juce::MemoryBlock& b)
    {
        Rig<Plugin> rig;
        rig.proc.setStateInformation (b.getData(), (int) b.getSize());
        return (double) rig.get (ids::threshold);
    };
    OFX_CHECK_NEAR (loadedThreshold (make (noProfile, kWhite, 40.0, false)), 6.0, 0.01);      // built-in
    OFX_CHECK_NEAR (loadedThreshold (make (noProfile, kPink, 10.0, false)), -24.0, 0.01);     // -30, inside the range
    OFX_CHECK_NEAR (loadedThreshold (make (noProfile, kProfileA, 50.0, false)), 16.0, 0.01);  // empty learned slot
    OFX_CHECK_NEAR (loadedThreshold (make (withProfile, kProfileA, 30.0, false)), 30.0, 0.01); // learned: untouched
    OFX_CHECK_NEAR (loadedThreshold (make (noProfile, kWhite, 40.0, true)), 40.0, 0.01);      // with the marker: untouched
    OFX_CHECK_NEAR (loadedThreshold (make (withProfile, kFan, 40.0, true)), 40.0, 0.01);
    // the range is -50..+50: stored values outside are clamped on load, also with the marker
    OFX_CHECK_NEAR (loadedThreshold (make (withProfile, kFan, 90.0, true)), 50.0, 0.01);
    OFX_CHECK_NEAR (loadedThreshold (make (withProfile, kFan, -70.0, true)), -50.0, 0.01);
    OFX_CHECK_NEAR (loadedThreshold (make (noProfile, kPink, -30.0, false)), -50.0, 0.01); // migration clamps to the new range
}

OFX_TEST (onsets_are_kept)
{
    // noise, then noise plus a tone: with the default release (400 ms) the tone must be there at once
    Rig<Plugin> rig;
    learnNoise (rig);
    auto sig = gauss (ofxtest::samples (2.0), -40.0, 8);
    const auto t = ofxtest::sine (ofxtest::samples (1.0), 1000.0, -12.0);
    const size_t start = (size_t) ofxtest::samples (1.0);
    for (size_t i = 0; i < t.size(); ++i)
        sig[start + i] += t[i];
    const auto out = rig.run (sig).l;
    const size_t at = start + (size_t) rig.proc.getLatencySamples();
    const double level = tone (out, 1000.0, at, at + (size_t) ofxtest::samples (0.04));
    OFX_CHECK (ofxtest::toDb (level) > -13.5);
}

OFX_TEST (resolution_change_is_seamless)
{
    Rig<Plugin> rig;
    const int n = ofxtest::samples (0.5);
    const auto in = ofxtest::sine (6 * n, 440.0, -12.0);
    Signal out;
    for (int b = 0; b < 6; ++b)
    {
        rig.set (ids::resolution, (float) (b * 2 % 3));
        const auto o = rig.run (Signal (in.begin() + b * n, in.begin() + (b + 1) * n)).l;
        out.insert (out.end(), o.begin(), o.end());
    }
    const size_t lat = (size_t) rig.proc.getLatencySamples();
    double worst = 0.0;
    for (size_t i = lat + (size_t) ofxtest::samples (0.1); i < in.size(); ++i)
        worst = std::max (worst, (double) std::abs (out[i] - in[i - lat]));
    OFX_CHECK (worst < 0.01);
}

OFX_TEST (learning_from_a_built_in_profile_selects_profile_a)
{
    Rig<Plugin> rig;
    rig.set (ids::learn, 1.0f); // `source` is White
    rig.run (gauss (ofxtest::samples (1.0), -40.0, 1));
    rig.set (ids::learn, 0.0f);
    rig.set (ids::threshold, 30.0f);
    rig.set (ids::reduction, 100.0f);
    const auto nz = gauss (ofxtest::samples (2.0), -40.0, 2);
    OFX_CHECK (lastRmsDb (nz, 1.0) - lastRmsDb (rig.run (nz).l, 1.0) >= 17.0); // in use before the message thread reacts
    rig.proc.finishPendingSelection();
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::source), (float) kProfileA));
}

OFX_TEST (profiles_survive_state_and_files)
{
    Rig<Plugin> a;
    learnNoise (a);
    const auto nz = gauss (ofxtest::samples (2.0), -40.0, 9);
    auto removed = [&nz] (Rig<Plugin>& rig) { return lastRmsDb (nz, 1.0) - lastRmsDb (rig.run (nz).l, 1.0); };

    juce::MemoryBlock block;
    a.set (ids::learn, 1.0f); // saved by mistake with Learn on: opening it must not learn again
    a.proc.getStateInformation (block);
    Rig<Plugin> b;
    b.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (b.proc.hasProfile (kProfileA) && ! b.proc.hasProfile (kProfileB));
    OFX_CHECK (! b.proc.isLearnOn());
    OFX_CHECK (removed (b) >= 18.0);
    b.proc.toggleLearn();
    OFX_CHECK (b.proc.isLearnOn());

    const juce::TemporaryFile temp (".ofxprofile");
    OFX_CHECK (a.proc.saveProfile (kProfileA, temp.getFile()));
    OFX_CHECK (! a.proc.saveProfile (kProfileB, temp.getFile()));
    Rig<Plugin> c;
    OFX_CHECK (c.proc.loadProfile (kProfileB, temp.getFile()));
    c.set (ids::source, (float) kProfileB);
    c.set (ids::threshold, 30.0f);
    c.set (ids::reduction, 100.0f);
    OFX_CHECK (removed (c) >= 18.0);
    temp.getFile().replaceWithText ("<OfficinaProfile hzPerPoint=\"nan\" levels=\"zzz\"/>");
    OFX_CHECK (! c.proc.loadProfile (kProfileB, temp.getFile()));
    OFX_CHECK (c.proc.hasProfile (kProfileB));

    // a learned profile also works at another sample rate (same noise density per hertz)
    const double other = ofxtest::sampleRate() > 50000.0 ? 48000.0 : 88200.0;
    Rig<Plugin> d (false, 4096, other);
    d.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (ofxtest::isBounded (d.run (nz).l));
}

OFX_TEST (residual_has_no_musical_noise)
{
    // As in the Broadband Noise Reducer tests: the strongest bin of the residual of stationary noise must stay near what
    // Gaussian noise gives (10.6 dB over the mean); isolated surviving blips would stand far above it.
    std::vector<double> peaks;
    for (unsigned seed = 11; seed < 16; ++seed)
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        const auto out = rig.run (gauss (ofxtest::samples (5.0), -40.0, seed)).l;
        ofx::dsp::Stft st;
        st.prepare (10, 4);
        // Every bin against the mean power of the bins around it (+-24, over all frames): the residual may be tilted
        // (the lows are reduced less than the highs), a surviving blip is not.
        std::vector<std::vector<double>> frames;
        for (size_t i = out.size() - (size_t) ofxtest::samples (3.5); i < out.size(); ++i)
            st.process (out[i], [&] (ofx::dsp::Cpx* b, int nb) {
                std::vector<double> f ((size_t) nb);
                for (int k = 0; k < nb; ++k)
                    f[(size_t) k] = b[k].re * b[k].re + b[k].im * b[k].im;
                frames.push_back (std::move (f));
            });
        const int nb = (int) frames[0].size();
        std::vector<double> avg ((size_t) nb, 0.0);
        for (const auto& f : frames)
            for (int k = 0; k < nb; ++k)
                avg[(size_t) k] += f[(size_t) k] / (double) frames.size();
        double mx = 0.0;
        for (int k = 8; k < nb - 8; ++k)
        {
            double loc = 0.0;
            int n = 0;
            for (int j = std::max (0, k - 24); j <= std::min (nb - 1, k + 24); ++j, ++n)
                loc += avg[(size_t) j];
            loc /= n;
            for (const auto& f : frames)
                mx = std::max (mx, f[(size_t) k] / loc);
        }
        peaks.push_back (10.0 * std::log10 (mx));
    }
    std::sort (peaks.begin(), peaks.end());
    std::printf ("    strongest bin of the residual: median %.2f dB over the mean (Gaussian noise 10.6)\n", peaks[peaks.size() / 2]);
    OFX_CHECK (peaks[peaks.size() / 2] <= 17.0);
}

OFX_TEST (editor_shows_the_curves)
{
    Rig<Plugin> rig;
    learnNoise (rig);
    const int n = ofxtest::samples (2.0);
    auto sig = gauss (n, -40.0, 3);
    for (double f : { 220.0, 660.0, 1800.0, 4100.0 })
        sig = add (sig, ofxtest::sine (n, f, -20.0 - f / 250.0));
    rig.run (sig);
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    for (int i = 0; i < 8; ++i)
        dynamic_cast<NoiseProfileReductionEditor&> (*editor).refresh();
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    OFX_CHECK (image.isValid());
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isNotEmpty())
    {
        const auto file = juce::File (dir).getChildFile ("NoiseProfileReduction_audio.png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    }
}


// =============================================================================================== treble width
OFX_TEST (shelf_is_a_first_order_analogue_shelf)
{
    // dB = sign * 10 log10 ((1 + G x) / (1 + x)), G = 10^(|gain| / 10), x = (f / freq)^(4 / width)
    double worst = 0.0;
    for (double gain : { -50.0, -30.0, 7.5, 9.0, 30.0, 50.0 })
        for (double freq : { 400.0, 1000.0, 4000.0, 12000.0 })
            for (double width : { 0.5, 2.0, 8.0 })
                for (double hz : { 20.0, 100.0, 700.0, 2500.0, 4000.0, 9000.0, 16000.0, 24000.0 })
                {
                    Settings st;
                    st.shelfFreq = freq;
                    st.shelfGain = gain;
                    st.shelfWidth = width;
                    const double g = std::pow (10.0, std::abs (gain) / 10.0), x = std::pow (hz / freq, 4.0 / width);
                    const double expected = (gain < 0.0 ? -1.0 : 1.0) * 10.0 * std::log10 ((1.0 + g * x) / (1.0 + x));
                    worst = std::max (worst, std::abs (shelfDb (st, hz) - expected));
                }
    std::printf ("    shelf against the written-out formula: worst difference %.3g dB\n", worst);
    OFX_CHECK (worst < 1.0e-9);

    // width 2: a plain first-order shelf: about 70 % of +9 dB at the frequency itself, nothing far below, the gain far above
    Settings st;
    st.shelfFreq = 4000.0;
    st.shelfGain = 9.0;
    st.shelfWidth = 2.0;
    OFX_CHECK_NEAR (shelfDb (st, 4000.0), 10.0 * std::log10 ((1.0 + std::pow (10.0, 0.9)) / 2.0), 1.0e-9); // 6.5 dB
    OFX_CHECK (shelfDb (st, 4000.0) / 9.0 > 0.69 && shelfDb (st, 4000.0) / 9.0 < 0.75);
    OFX_CHECK (shelfDb (st, 20.0) < 0.001 && shelfDb (st, 0.0) == 0.0 && shelfDb (st, 1.0e6) > 8.99);
    st.shelfGain = -9.0;
    OFX_CHECK_NEAR (shelfDb (st, 4000.0), -6.5, 0.01);
    st.shelfGain = 0.0;
    OFX_CHECK (shelfDb (st, 4000.0) == 0.0);

    // a wider width is a slower transition, which starts further below the frequency
    Settings narrow = st, wide = st;
    narrow.shelfGain = wide.shelfGain = 30.0;
    narrow.shelfWidth = 0.5;
    wide.shelfWidth = 8.0;
    OFX_CHECK (shelfDb (narrow, 500.0) < shelfDb (wide, 500.0) - 5.0);
    OFX_CHECK (shelfDb (narrow, 2000.0) < shelfDb (wide, 2000.0) - 5.0);
    OFX_CHECK (shelfDb (narrow, 16000.0) >= shelfDb (wide, 16000.0));

    // the parameters: +50 dB works, the default width is 2 octaves
    Rig<Plugin> rig;
    rig.set (ids::shelfGain, 50.0f);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::shelfGain), 50.0f));
    rig.set (ids::shelfGain, 80.0f);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::shelfGain), 50.0f));
    auto* width = rig.proc.getState().getParameter (ids::shelfWidth);
    OFX_CHECK (width->getText (width->getDefaultValue(), 16) == "2.0 oct");
    OFX_CHECK_NEAR (rig.get (ids::shelfWidth), 2.0, 1.0e-4);
    rig.set (ids::shelfWidth, 0.5f);
    OFX_CHECK_NEAR (rig.get (ids::shelfWidth), 0.5, 1.0e-4);
    rig.set (ids::shelfWidth, 8.0f);
    OFX_CHECK_NEAR (rig.get (ids::shelfWidth), 8.0, 1.0e-3);
    OFX_CHECK (width->getText (width->convertTo0to1 (8.0f), 16) == "8.0 oct");
}

OFX_TEST (shelf_width_moves_the_transition)
{
    // threshold 0: the noise is at the flat line, so only the shelf puts it under. A +20 dB shelf from 2 kHz: a
    // narrow width is 0 dB at 1 kHz and about 20 dB at 3 kHz, a wide one is already 16 dB at 1 kHz and 17 dB at 3 kHz
    // (the transition of a first-order shelf starts further below the frequency the wider it is).
    const auto nz = gauss (ofxtest::samples (2.5), -40.0, 17);
    auto run = [&nz] (float width)
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::threshold, 0.0f);
        rig.set (ids::shelfFreq, 2000.0f);
        rig.set (ids::shelfGain, 20.0f);
        rig.set (ids::shelfWidth, width);
        return rig.run (nz).l;
    };
    const auto narrow = run (0.5f), wide = run (8.0f);
    const double mid = bandRmsDb (wide, 2500.0, 3500.0, 1.0) - bandRmsDb (narrow, 2500.0, 3500.0, 1.0);
    std::printf ("    shelf 2 kHz +20 dB, band 2.5-3.5 kHz: wide - narrow = %.2f dB\n", mid);
    const double low = bandRmsDb (narrow, 200.0, 1500.0, 1.0) - bandRmsDb (wide, 200.0, 1500.0, 1.0);
    std::printf ("    band 0.2-1.5 kHz: narrow - wide = %.2f dB\n", low);
    OFX_CHECK (mid > 1.0); // the narrow shelf is higher at 3 kHz: it removes more there, more noise stays with the wide one
    OFX_CHECK (low > 2.0); // the wide one has already started far below the frequency: more is removed there
}

// =============================================================================================== shapes of the points
namespace
{
using Cpx = std::complex<double>;

/** The analogue prototypes written out with complex numbers (s = j f / f0). */
double refBellDb (double gainDb, double q, double w)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const Cpx s (0.0, w);
    return 20.0 * std::log10 (std::abs ((s * s + s * (A / q) + 1.0) / (s * s + s / (A * q) + 1.0)));
}

double refLowShelfDb (double gainDb, double q, double w)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const Cpx s (0.0, w);
    return 20.0 * std::log10 (std::abs ((A * s * s + std::sqrt (A) * A / q * s + A * A) / (A * s * s + std::sqrt (A) / q * s + 1.0)));
}

double refHighShelfDb (double gainDb, double q, double w)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const Cpx s (0.0, w);
    return 20.0 * std::log10 (std::abs ((A * A * s * s + std::sqrt (A) * A / q * s + A) / (s * s + std::sqrt (A) / q * s + A)));
}

CurveBand band (int type, double freq, double gain = 0.0, double q = 1.0, int slope = 1)
{
    CurveBand b;
    b.on = true;
    b.type = type;
    b.freq = freq;
    b.gainDb = gain;
    b.q = q;
    b.slope = slope;
    return b;
}
} // namespace

OFX_TEST (curve_shapes_bell_and_shelves)
{
    double worst = 0.0;
    for (double gain : { -40.0, -12.0, 6.0, 24.0, 50.0 })
        for (double q : { 0.1, 0.7071, 1.0, 4.0, 20.0 })
            for (double w : { 0.01, 0.1, 0.5, 0.9, 1.0, 1.1, 2.0, 10.0, 100.0 })
            {
                const double hz = 1000.0 * w;
                worst = std::max (worst, std::abs (curveBandDb (band (kBell, 1000.0, gain, q), hz) - refBellDb (gain, q, w)));
                worst = std::max (worst, std::abs (curveBandDb (band (kLowShelf, 1000.0, gain, q), hz) - refLowShelfDb (gain, q, w)));
                worst = std::max (worst, std::abs (curveBandDb (band (kHighShelf, 1000.0, gain, q), hz) - refHighShelfDb (gain, q, w)));
            }
    std::printf ("    bell and shelves against the analogue formulas: worst difference %.3g dB\n", worst);
    OFX_CHECK (worst < 1.0e-9);

    // gain at the centre, far away, plateaus
    for (double gain : { -30.0, 15.0, 50.0 })
    {
        OFX_CHECK_NEAR (curveBandDb (band (kBell, 2000.0, gain), 2000.0), gain, 1.0e-9);
        OFX_CHECK_NEAR (curveBandDb (band (kBell, 2000.0, gain, 4.0), 20.0), 0.0, 0.3);
        OFX_CHECK_NEAR (curveBandDb (band (kBell, 2000.0, gain, 4.0), 40000.0), 0.0, 0.3);
        OFX_CHECK_NEAR (curveBandDb (band (kLowShelf, 2000.0, gain, 0.7071), 10.0), gain, 0.03);
        OFX_CHECK_NEAR (curveBandDb (band (kLowShelf, 2000.0, gain, 0.7071), 30000.0), 0.0, 0.05);
        OFX_CHECK_NEAR (curveBandDb (band (kHighShelf, 2000.0, gain, 0.7071), 30000.0), gain, 0.05);
        OFX_CHECK_NEAR (curveBandDb (band (kHighShelf, 2000.0, gain, 0.7071), 10.0), 0.0, 0.03);
        // 6 dB/oct shelves (slope index 0): half of the gain at the frequency itself, then the plateaus
        OFX_CHECK_NEAR (curveBandDb (band (kLowShelf, 100.0, gain, 1.0, 0), 100.0), 0.5 * gain, 1.0e-9);
        OFX_CHECK_NEAR (curveBandDb (band (kHighShelf, 100.0, gain, 1.0, 0), 100.0), 0.5 * gain, 1.0e-9);
        OFX_CHECK_NEAR (curveBandDb (band (kLowShelf, 3000.0, gain, 1.0, 0), 10.0), gain, 0.05);
        OFX_CHECK_NEAR (curveBandDb (band (kHighShelf, 100.0, gain, 1.0, 0), 30000.0), gain, 0.05);
    }

    // a shelf is a plateau at both ends and monotonic in between (Q 0.7071)
    for (int type : { (int) kLowShelf, (int) kHighShelf })
    {
        double previous = curveBandDb (band (type, 1000.0, 20.0, 0.7071), 10.0);
        bool monotonic = true;
        for (double hz = 10.0; hz < 30000.0; hz *= 1.02)
        {
            const double v = curveBandDb (band (type, 1000.0, 20.0, 0.7071), hz);
            monotonic = monotonic && (type == kLowShelf ? v <= previous + 1e-9 : v >= previous - 1e-9);
            previous = v;
        }
        OFX_CHECK (monotonic);
    }
}

OFX_TEST (curve_shapes_cuts_notch_bandpass_tilt)
{
    // cut slopes: dB per octave in the stop band, and the -3 dB corner of the Butterworth-like cascade
    static const int orders[kNumCurveSlopes] = { 1, 2, 3, 4, 5, 6, 8, 12, 16 };
    for (int slope = 0; slope < kNumCurveSlopes; ++slope)
    {
        const double expected = 6.0206 * orders[slope];
        const auto hp = band (kLowCut, 4000.0, 0.0, 0.70710678, slope), lp = band (kHighCut, 500.0, 0.0, 0.70710678, slope);
        const double hpSlope = curveBandDb (hp, 4000.0 / 16.0) - curveBandDb (hp, 4000.0 / 32.0);
        const double lpSlope = curveBandDb (lp, 500.0 * 16.0) - curveBandDb (lp, 500.0 * 32.0);
        std::printf ("    cut slope index %d: low cut %.2f, high cut %.2f dB/oct (expected %.2f)\n", slope, hpSlope, lpSlope, expected);
        OFX_CHECK_NEAR (hpSlope, expected, 0.25);
        OFX_CHECK_NEAR (lpSlope, expected, 0.25);
        OFX_CHECK_NEAR (curveBandDb (hp, 4000.0), -3.0103, 0.01);
        OFX_CHECK_NEAR (curveBandDb (lp, 500.0), -3.0103, 0.01);
        OFX_CHECK_NEAR (curveBandDb (hp, 40000.0), 0.0, 0.06);
        OFX_CHECK_NEAR (curveBandDb (lp, 10.0), 0.0, 0.01);
        OFX_CHECK_NEAR (curveBandDb (band (kLowCut, 4000.0, 30.0, 0.70710678, slope), 100.0), curveBandDb (hp, 100.0), 1e-9); // no gain
    }
    // the Q makes the corner resonate (second-order cut)
    OFX_CHECK (curveBandDb (band (kLowCut, 1000.0, 0.0, 4.0, 1), 1000.0) > 10.0);
    OFX_CHECK (curveBandDb (band (kHighCut, 1000.0, 0.0, 4.0, 3), 900.0) > 6.0);
    OFX_CHECK_NEAR (curveBandDb (band (kLowCut, 1000.0, 0.0, 0.70710678, 0), 1000.0), -3.0103, 0.01); // order 1: Q ignored
    OFX_CHECK_NEAR (curveBandDb (band (kLowCut, 1000.0, 0.0, 9.0, 0), 1000.0), -3.0103, 0.01);

    // notch and band-pass
    for (double q : { 0.5, 2.0, 10.0 })
    {
        OFX_CHECK (curveBandDb (band (kNotch, 1000.0, 0.0, q), 1000.0) < -100.0);
        OFX_CHECK_NEAR (curveBandDb (band (kNotch, 1000.0, 0.0, q), 10.0), 0.0, 0.05);
        OFX_CHECK_NEAR (curveBandDb (band (kNotch, 1000.0, 0.0, q), 30000.0), 0.0, 0.05);
        OFX_CHECK_NEAR (curveBandDb (band (kBandPass, 1000.0, 0.0, q), 1000.0), 0.0, 1.0e-9);
        OFX_CHECK (curveBandDb (band (kBandPass, 1000.0, 0.0, q), 10.0) < -30.0);
        OFX_CHECK (curveBandDb (band (kBandPass, 1000.0, 0.0, q), 30000.0) < -20.0);
        // -3 dB where the bandwidth edges are: w - 1/w = 1/q
        const double w = 0.5 * (1.0 / q + std::sqrt (1.0 / (q * q) + 4.0));
        OFX_CHECK_NEAR (curveBandDb (band (kBandPass, 1000.0, 0.0, q), 1000.0 * w), -3.0103, 0.01);
    }
    OFX_CHECK_NEAR (curveBandDb (band (kNotch, 1000.0, 30.0, 1.0), 300.0), curveBandDb (band (kNotch, 1000.0, 0.0, 1.0), 300.0), 1e-9);

    // tilt: the gain goes the way of the sign, high up and low down for a positive one, and is zero in the middle
    for (double gain : { 12.0, -12.0, 30.0 })
    {
        const auto t = band (kTiltShelf, 1000.0, gain, 1.0);
        OFX_CHECK_NEAR (curveBandDb (t, 1000.0), 0.0, 1.0e-9);
        OFX_CHECK (gain > 0.0 ? curveBandDb (t, 20000.0) > 0.4 * gain && curveBandDb (t, 20.0) < -0.4 * gain
                              : curveBandDb (t, 20000.0) < 0.4 * gain && curveBandDb (t, 20.0) > -0.4 * gain);
        OFX_CHECK_NEAR (curveBandDb (t, 100000.0) + curveBandDb (t, 10.0), 0.0, 0.2);
        bool monotonic = true;
        double previous = curveBandDb (t, 10.0);
        for (double hz = 10.0; hz < 30000.0; hz *= 1.05)
        {
            const double v = curveBandDb (t, hz);
            monotonic = monotonic && (gain > 0.0 ? v >= previous - 1e-9 : v <= previous + 1e-9);
            previous = v;
        }
        OFX_CHECK (monotonic);
    }
}

OFX_TEST (curve_grid_sums_and_limits)
{
    CurveGrid grid;
    CurveBand bands[kCurvePoints];
    OFX_CHECK (! grid.differs (bands));
    OFX_CHECK (grid.at (1000.0) == 0.0 && grid.at (5.0) == 0.0 && grid.at (50000.0) == 0.0); // nothing on: exactly zero

    bands[0] = band (kBell, 1000.0, 12.0, 1.0);
    bands[1] = band (kHighShelf, 4000.0, -9.0, 0.7071);
    bands[2] = band (kLowCut, 40.0, 0.0, 0.7071, 3);
    bands[3] = band (kTiltShelf, 700.0, 6.0, 1.0);
    bands[4] = band (kNotch, 3000.0, 0.0, 2.0);
    bands[5] = band (kBandPass, 9000.0, 0.0, 1.0);
    bands[6] = band (kBell, 250.0, -20.0, 8.0);
    OFX_CHECK (grid.differs (bands));
    OFX_CHECK (grid.update (bands));
    OFX_CHECK (! grid.differs (bands));
    double worst = 0.0;
    for (double hz = 12.0; hz < 38000.0; hz *= 1.013)
    {
        const double direct = curveSumDb (bands, hz);
        if (hz < 2700.0 || hz > 3300.0) // the notch itself falls to minus infinity: a line between points cannot follow it
            worst = std::max (worst, std::abs (grid.at (hz) - direct));
    }
    OFX_CHECK (grid.at (3000.0) < -25.0 && grid.at (3000.0) > -100.0 - 1e-9);
    std::printf ("    1024-point grid against the direct sum: worst difference %.3f dB\n", worst);
    OFX_CHECK (worst < 0.1);
    OFX_CHECK_NEAR (grid.at (1000.0), curveSumDb (bands, 1000.0), 0.02);

    // an inactive point is ignored whatever its parameters; one change recomputes one point
    bands[8] = band (kBell, 100.0, 40.0, 1.0);
    bands[8].on = false;
    const double before = grid.at (100.0);
    OFX_CHECK (! grid.differs (bands));
    OFX_CHECK (! grid.update (bands));
    OFX_CHECK (grid.at (100.0) == before);

    // the sum is limited to -100..+80 dB
    CurveBand loud[kCurvePoints], quiet[kCurvePoints];
    for (int k = 0; k < kCurvePoints; ++k)
    {
        loud[k] = band (kBell, 1000.0, 50.0, 1.0);
        quiet[k] = band (kBell, 1000.0, -50.0, 1.0);
    }
    CurveGrid a, b;
    a.update (loud);
    b.update (quiet);
    OFX_CHECK (curveSumDb (loud, 1000.0) == kCurveMaxDb && curveSumDb (quiet, 1000.0) == kCurveMinDb);
    OFX_CHECK_NEAR (a.at (1000.0), 80.0, 1.0e-9);
    OFX_CHECK_NEAR (b.at (1000.0), -100.0, 1.0e-9);
    OFX_CHECK (a.at (10.0) >= -1e-9 && a.at (40000.0) >= -1e-9);
}

// =============================================================================================== Curve mode
namespace
{
/** Level of white noise on the scale of the profiles, at the Med resolution. */
double profileLevelDb (const Signal& s)
{
    const int order = frameOrder (1, rateShift (ofxtest::sampleRate()));
    ofx::dsp::Stft st;
    st.prepare (order, 4);
    double sum = 0.0;
    long count = 0;
    for (size_t i = 0; i < s.size(); ++i)
        st.process (s[i], [&] (ofx::dsp::Cpx* b, int nb) {
            if (i < (size_t) (6 << order))
                return;
            for (int k = 8; k < nb - 8; ++k)
            {
                sum += b[k].re * b[k].re + b[k].im * b[k].im;
                ++count;
            }
        });
    return 10.0 * std::log10 (sum / (double) count / powerAtZeroDb (1 << order, ofxtest::sampleRate()));
}

void setPoint (Rig<Plugin>& rig, int k, int type, double freq, double gain, double q = 1.0, int slope = 1)
{
    rig.set (ids::curve (k, ids::cpType), (float) type);
    rig.set (ids::curve (k, ids::cpFreq), (float) freq);
    rig.set (ids::curve (k, ids::cpGain), (float) gain);
    rig.set (ids::curve (k, ids::cpQ), (float) q);
    rig.set (ids::curve (k, ids::cpSlope), (float) slope);
    rig.set (ids::curve (k, ids::cpOn), 1.0f);
}

/** White noise at -50 dBFS against the built-in White profile, the line `over` dB above the noise. */
struct CurveSetup
{
    Signal noise;
    double level = 0.0;

    explicit CurveSetup (unsigned seed) : noise (gauss (ofxtest::samples (3.5), -50.0, seed)), level (profileLevelDb (noise)) {}

    void apply (Rig<Plugin>& rig, double over) const
    {
        rig.set (ids::source, (float) kWhite);
        rig.set (ids::threshold, (float) (level - builtInLevel (kWhite, 1000.0) + over));
        rig.set (ids::reduction, 100.0f);
        rig.set (ids::shapeMode, (float) kShapeCurve);
    }

    /** Removed in a band (dB) by a rig that was set up. */
    double removed (Rig<Plugin>& rig, double lo, double hi) const
    {
        const auto out = rig.run (noise).l;
        return bandRmsDb (noise, lo, hi, 1.0) - bandRmsDb (out, lo, hi, 1.0);
    }
};
} // namespace

OFX_TEST (curve_raises_the_line_where_the_points_are)
{
    const CurveSetup setup (31);
    std::printf ("    white noise -50 dBFS: %.2f dB on the scale of the profiles (line = noise - 3 dB + threshold offset)\n", setup.level);
    double flat, bell2k, bell200;
    {
        Rig<Plugin> rig;
        setup.apply (rig, -3.0); // the line just under the noise
        flat = setup.removed (rig, 178.0, 224.0);
        const double flat2k = setup.removed (rig, 1782.0, 2245.0);
        std::printf ("    line 3 dB under the noise, no points: removed %.2f dB at 200 Hz, %.2f dB at 2 kHz\n", flat, flat2k);
        // (-50 dBFS, not -60: the built-in White line at Threshold -20 is already at -82 dB on the scale of the profiles, and the
        // threshold of the parameter cannot go lower)
        // the line is 3 dB under the mean level of the noise, but the 5-bin level of the single bins wavers by 1-2 dB, and the
        // knee starts 4 dB over the line (about 0.1 dB at the mean level)
        OFX_CHECK (flat < 3.0 && flat2k < 3.0);
    }
    {
        Rig<Plugin> rig;
        setup.apply (rig, -3.0);
        setPoint (rig, 0, kBell, 2000.0, 20.0);
        bell2k = setup.removed (rig, 1782.0, 2245.0);
        Rig<Plugin> rig2;
        setup.apply (rig2, -3.0);
        setPoint (rig2, 0, kBell, 2000.0, 20.0);
        bell200 = setup.removed (rig2, 178.0, 224.0);
        std::printf ("    +20 dB bell at 2 kHz: removed %.2f dB in the 2 kHz third-octave, %.2f dB at 200 Hz\n", bell2k, bell200);
        OFX_CHECK (bell2k >= 8.0);
        OFX_CHECK (std::abs (bell200 - flat) <= 1.5);
    }

    // a -30 dB bell on a line placed above the noise protects that zone
    double plain200, plain2k, guard200, guard2k;
    {
        Rig<Plugin> rig;
        setup.apply (rig, 25.0);
        plain200 = setup.removed (rig, 178.0, 224.0);
        Rig<Plugin> rig2;
        setup.apply (rig2, 25.0);
        plain2k = setup.removed (rig2, 1782.0, 2245.0);
    }
    {
        Rig<Plugin> rig;
        setup.apply (rig, 25.0);
        setPoint (rig, 0, kBell, 2000.0, -30.0);
        guard2k = setup.removed (rig, 1782.0, 2245.0);
        Rig<Plugin> rig2;
        setup.apply (rig2, 25.0);
        setPoint (rig2, 0, kBell, 2000.0, -30.0);
        guard200 = setup.removed (rig2, 178.0, 224.0);
    }
    std::printf ("    line 25 dB over the noise: removed at 200 Hz / 2 kHz = %.2f / %.2f dB; with a -30 dB bell at 2 kHz: %.2f / %.2f dB\n",
                plain200, plain2k, guard200, guard2k);
    OFX_CHECK (plain2k > 10.0 && plain200 > 10.0);
    OFX_CHECK (guard2k <= 1.5);
    OFX_CHECK (guard200 > 8.0);
}

OFX_TEST (curve_mode_and_treble_mode_ignore_each_other)
{
    const auto in = add (gauss (ofxtest::samples (2.5), -45.0, 41), ofxtest::sine (ofxtest::samples (2.5), 900.0, -25.0));
    auto run = [&in] (int mode, bool points, float shelfGain)
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::threshold, 22.0f);
        rig.set (ids::reduction, 70.0f);
        rig.set (ids::shapeMode, (float) mode);
        rig.set (ids::shelfGain, shelfGain);
        if (points)
        {
            setPoint (rig, 2, kBell, 3000.0, 25.0, 2.0);
            setPoint (rig, 5, kHighShelf, 6000.0, 18.0);
            setPoint (rig, 9, kLowCut, 80.0, 0.0, 0.7071, 3);
        }
        return rig.run (in).l;
    };
    auto null = [] (const Signal& a, const Signal& b)
    {
        double diff = 0.0, ref = 1.0e-30;
        for (size_t i = 0; i < a.size(); ++i)
        {
            diff += (double) (a[i] - b[i]) * (a[i] - b[i]);
            ref += (double) a[i] * a[i];
        }
        return 10.0 * std::log10 (diff / ref + 1.0e-300);
    };
    const auto treble0 = run (kShapeTreble, false, 0.0f);
    const double curveEmpty = null (treble0, run (kShapeCurve, false, 0.0f));
    const double trebleIgnoresPoints = null (treble0, run (kShapeTreble, true, 0.0f));
    const double curveIgnoresShelf = null (run (kShapeCurve, true, 0.0f), run (kShapeCurve, true, 40.0f));
    const double different = null (treble0, run (kShapeCurve, true, 0.0f));
    const double shelfActs = null (treble0, run (kShapeTreble, false, 30.0f));
    std::printf ("    Curve without points vs Treble gain 0: null %.1f dB; Treble with points: %.1f dB; Curve with a shelf: %.1f dB\n",
                 curveEmpty, trebleIgnoresPoints, curveIgnoresShelf);
    std::printf ("    (Curve with points vs Treble: %.1f dB; Treble with a shelf: %.1f dB, so they do act)\n", different, shelfActs);
    OFX_CHECK (curveEmpty < -120.0);
    OFX_CHECK (trebleIgnoresPoints < -120.0);
    OFX_CHECK (curveIgnoresShelf < -120.0);
    OFX_CHECK (different > -80.0 && shelfActs > -80.0);
}

OFX_TEST (analyzer_profile_includes_the_curve_in_both_modes)
{
    auto profileAfter = [] (Rig<Plugin>& rig)
    {
        rig.run (gauss (2048, -60.0, 1));
        std::array<double, kPoints> p {};
        for (int i = 0; i < kPoints; ++i)
            p[(size_t) i] = rig.proc.getAnalyzer().profile[(size_t) i].load();
        return p;
    };
    Rig<Plugin> base;
    const auto flat = profileAfter (base);

    const int node = 90, far = 20;
    const double nodeHz = AnalyzerData::frequency (node);
    Rig<Plugin> curve;
    curve.set (ids::shapeMode, (float) kShapeCurve);
    setPoint (curve, 0, kBell, nodeHz, 12.0, 1.0);
    setPoint (curve, 1, kLowShelf, 100.0, -6.0, 0.7071);
    const auto shaped = profileAfter (curve);
    const double hzFar = AnalyzerData::frequency (far);
    const double expectedNode = curveSumDb (std::array<CurveBand, kCurvePoints> { band (kBell, nodeHz, 12.0), band (kLowShelf, 100.0, -6.0, 0.7071) }.data(), nodeHz);
    std::printf ("    profile at the node: %+.3f dB (curve %+.3f dB); at %.0f Hz: %+.3f dB\n", shaped[(size_t) node] - flat[(size_t) node],
                 expectedNode, hzFar, shaped[(size_t) far] - flat[(size_t) far]);
    OFX_CHECK_NEAR (shaped[(size_t) node] - flat[(size_t) node], expectedNode, 0.05);
    OFX_CHECK (shaped[(size_t) node] - flat[(size_t) node] > 11.0);
    for (int i = 0; i < kPoints; ++i)
    {
        CurveBand b[kCurvePoints];
        b[0] = band (kBell, nodeHz, 12.0);
        b[1] = band (kLowShelf, 100.0, -6.0, 0.7071);
        OFX_CHECK_NEAR (shaped[(size_t) i] - flat[(size_t) i], curveSumDb (b, AnalyzerData::frequency (i)), 0.15);
    }

    // Treble mode: the line moves by the shelf, the points are not in it
    Rig<Plugin> treble;
    setPoint (treble, 0, kBell, nodeHz, 12.0, 1.0);
    treble.set (ids::shelfFreq, 4000.0f);
    treble.set (ids::shelfGain, 20.0f);
    const auto shelved = profileAfter (treble);
    Settings st;
    st.shelfFreq = 4000.0;
    st.shelfGain = 20.0;
    double worst = 0.0;
    for (int i = 0; i < kPoints; ++i)
        worst = std::max (worst, std::abs (shelved[(size_t) i] - flat[(size_t) i] - shelfDb (st, AnalyzerData::frequency (i))));
    OFX_CHECK (worst < 0.01);
    OFX_CHECK (shelved[(size_t) kPoints - 1] - flat[(size_t) kPoints - 1] > 19.0);
}

OFX_TEST (state_of_the_previous_version_loads)
{
    // a session written by the version that had only the old parameters
    Rig<Plugin> reference;
    juce::XmlElement xml (reference.proc.getState().state.getType());
    const std::pair<const char*, double> old[] = { { ids::threshold, 17.5 }, { ids::reduction, 62.0 }, { ids::attack, 40.0 },
                                                   { ids::release, 300.0 }, { ids::shelfFreq, 3000.0 }, { ids::shelfGain, -18.0 },
                                                   { ids::resolution, 2.0 }, { ids::source, (double) kPink },
                                                   { ids::monitor, 0.0 }, { "mono", 0.0 }, { "bypass", 0.0 } };
    for (const auto& [id, value] : old)
    {
        auto* e = xml.createNewChildElement ("PARAM");
        e->setAttribute ("id", id);
        e->setAttribute ("value", value);
    }
    xml.setAttribute ("ofxVersion", 1);
    struct Packer : Plugin
    {
        static void pack (const juce::XmlElement& x, juce::MemoryBlock& b) { copyXmlToBinary (x, b); }
    };
    juce::MemoryBlock block;
    Packer::pack (xml, block);

    // the target was in Curve mode with a point and another width: the missing parameters must go back to the defaults
    Rig<Plugin> loaded;
    loaded.set (ids::shapeMode, (float) kShapeCurve);
    loaded.set (ids::shelfWidth, 5.0f);
    setPoint (loaded, 3, kBell, 2000.0, 30.0);
    loaded.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (ofxtest::paramNear (loaded.get (ids::shapeMode), (float) kShapeTreble));
    OFX_CHECK_NEAR (loaded.get (ids::shelfWidth), 2.0, 1.0e-4);
    for (int k = 0; k < kCurvePoints; ++k)
        OFX_CHECK (ofxtest::paramNear (loaded.get (ids::curve (k, ids::cpOn)), 0.0f));
    OFX_CHECK_NEAR (loaded.get (ids::shelfGain), -18.0, 1.0e-4);
    OFX_CHECK_NEAR (loaded.get (ids::threshold), 17.5 - 34.0, 1.0e-4); // no scale marker, built-in profile: 34 dB lower
    OFX_CHECK (ofxtest::paramNear (loaded.get (ids::source), (float) kPink));

    // and it sounds as the same settings given one by one (what the old version did with them)
    for (const auto& [id, value] : old)
        reference.set (id, (float) (std::string (id) == ids::threshold ? value - 34.0 : value));
    const auto in = add (gauss (ofxtest::samples (2.0), -45.0, 51), ofxtest::sine (ofxtest::samples (2.0), 600.0, -20.0));
    const auto a = loaded.run (in).l, b = reference.run (in).l;
    double worst = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        worst = std::max (worst, (double) std::abs (a[i] - b[i]));
    std::printf ("    old state against the same settings: worst difference %.3g\n", worst);
    OFX_CHECK (worst <= ofxtest::kSampleTolerance);
    OFX_CHECK (ofxtest::isBounded (a));
}

OFX_TEST (curve_presets_reset_the_points)
{
    Rig<Plugin> rig;
    auto& presets = rig.proc.getPresets();
    const auto names = presets.getAllNames();
    auto find = [&names] (const char* n) { return names.indexOf (n); };
    const int first = find ("Curve Hiss Only");
    OFX_CHECK (first >= 12 && find ("Curve Hum And Hiss") == first + 1 && find ("Curve Protect Voice") == first + 2);
    OFX_CHECK (names[0] == "Default" && names[1] == "Learned Gentle" && names[11] == "Computer Fan"); // the old ones, unchanged
    for (int i = first; i < first + 3; ++i)
    {
        OFX_CHECK (presets.loadPreset (i));
        int on = 0;
        for (int k = 0; k < kCurvePoints; ++k)
            on += rig.get (ids::curve (k, ids::cpOn)) > 0.5f ? 1 : 0;
        std::printf ("    %s: %d points, profile %d\n", names[i].toRawUTF8(), on, (int) rig.get (ids::source));
        OFX_CHECK (ofxtest::paramNear (rig.get (ids::shapeMode), (float) kShapeCurve) && on >= 2);
        OFX_CHECK (ofxtest::paramNear (rig.get (ids::source), (float) kProfileA));
        OFX_CHECK (presets.loadPreset (first + (i - first + 1) % 3)); // another one: the points it does not list are off again
        presets.loadPreset (i);
    }
    OFX_CHECK (presets.loadPreset (first));
    OFX_CHECK (presets.loadPreset (find ("Learned Medium")));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::shapeMode), (float) kShapeTreble));
    for (int k = 0; k < kCurvePoints; ++k)
        OFX_CHECK (ofxtest::paramNear (rig.get (ids::curve (k, ids::cpOn)), 0.0f));
    OFX_CHECK_NEAR (rig.get (ids::shelfWidth), 2.0, 1.0e-4);

    // the last one: a soft setting for voice
    const int soft = find ("Soft Voice");
    OFX_CHECK (soft == (int) names.size() - 1 && soft > first + 2);
    OFX_CHECK (presets.loadPreset (soft));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::source), (float) kWhite) && ofxtest::paramNear (rig.get (ids::shapeMode), (float) kShapeTreble));
    OFX_CHECK_NEAR (rig.get (ids::threshold), -7.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::reduction), 0.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::shelfFreq), 4000.0, 0.5);
    OFX_CHECK_NEAR (rig.get (ids::shelfGain), 9.2, 1.0e-3);
    OFX_CHECK_NEAR (rig.get (ids::shelfWidth), 2.0, 1.0e-4);
}

OFX_TEST (curve_changes_are_smooth_and_block_size_independent)
{
    // A loud tone above the line is untouched while points move and the mode switches. What changes is the noise
    // around it; a click would show as a jump of out - in larger than what the static setting gives.
    const int n = ofxtest::samples (3.0);
    const auto in = add (gauss (n, -50.0, 61), ofxtest::sine (n, 440.0, -12.0));
    const int step = 128;
    auto renderMoving = [&] (bool moving)
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::threshold, 25.0f);
        setPoint (rig, 0, kBell, 6000.0, 0.0, 1.0);
        setPoint (rig, 1, kHighShelf, 3000.0, 0.0, 1.0);
        rig.set (ids::shapeMode, (float) kShapeCurve);
        Signal out;
        for (int pos = 0; pos < n; pos += step)
        {
            const double t = (double) pos / n;
            if (moving)
            {
                rig.set (ids::curve (0, ids::cpGain), (float) (30.0 * std::sin (40.0 * t * 6.2831853)));
                rig.set (ids::curve (0, ids::cpFreq), (float) (500.0 * std::pow (30.0, t)));
                rig.set (ids::curve (1, ids::cpGain), (float) (-40.0 + 80.0 * std::fmod (7.0 * t, 1.0)));
                rig.set (ids::shapeMode, (pos / step) % 300 < 150 ? 1.0f : 0.0f);
            }
            const auto o = rig.run (Signal (in.begin() + pos, in.begin() + std::min (n, pos + step)), step).l;
            out.insert (out.end(), o.begin(), o.end());
        }
        return std::pair<Signal, size_t> { out, (size_t) rig.proc.getLatencySamples() };
    };
    auto measure = [&] (const std::pair<Signal, size_t>& r)
    {
        const auto& out = r.first;
        double worst = 0.0, jump = 0.0;
        for (size_t i = r.second + (size_t) ofxtest::samples (0.2) + 1; i < out.size(); ++i)
        {
            const double d = out[i] - in[i - r.second], d1 = out[i - 1] - in[i - 1 - r.second];
            worst = std::max (worst, std::abs (d));
            jump = std::max (jump, std::abs (d - d1));
        }
        return std::pair<double, double> { worst, jump };
    };
    const auto steady = renderMoving (false), moving = renderMoving (true);
    const auto [steadyWorst, steadyJump] = measure (steady);
    const auto [movingWorst, movingJump] = measure (moving);
    std::printf ("    steady points: worst |out - in| %.5f, worst step %.5f; moving points and mode switches: %.5f, %.5f\n",
                 steadyWorst, steadyJump, movingWorst, movingJump);
    OFX_CHECK (ofxtest::isBounded (moving.first));
    OFX_CHECK (movingWorst <= 1.5 * steadyWorst + 0.002 && movingJump <= 1.5 * steadyJump + 0.002);

    // block size independence with points on
    const auto sig = gauss (ofxtest::samples (1.5), -45.0, 62);
    auto render = [&sig] (const std::vector<int>& blocks)
    {
        Rig<Plugin> r (false, 8192);
        learnNoise (r);
        r.set (ids::threshold, 22.0f);
        r.set (ids::reduction, 80.0f);
        r.set (ids::shapeMode, (float) kShapeCurve);
        setPoint (r, 0, kBell, 3000.0, 20.0, 2.0);
        setPoint (r, 1, kLowShelf, 200.0, -15.0, 0.7);
        return r.run (sig, sig, nullptr, nullptr, blocks).l;
    };
    const auto ref = render ({ 480 });
    double worstBlocks = 0.0;
    for (const auto& blocks : { std::vector<int> { 1 }, std::vector<int> { 37, 1000, 3, 8192 }, std::vector<int> { 255, 256, 257 } })
    {
        const auto o = render (blocks);
        for (size_t i = 0; i < o.size(); ++i)
            worstBlocks = std::max (worstBlocks, (double) std::abs (o[i] - ref[i]));
    }
    std::printf ("    Curve mode, block sizes 1..8192 against 480: worst difference %.3g\n", worstBlocks);
    OFX_CHECK (worstBlocks < 1.0e-4);
}

OFX_TEST (curve_final_change_is_never_lost)
{
    // many changes in a row, the last one with fewer than 256 samples left: the final curve must be the one used
    Rig<Plugin> rig;
    rig.set (ids::shapeMode, (float) kShapeCurve);
    setPoint (rig, 0, kBell, 1000.0, 0.0);
    rig.run (gauss (4096, -60.0, 1), 64);
    for (int i = 0; i < 40; ++i)
    {
        rig.set (ids::curve (0, ids::cpGain), (float) (i % 2 ? 30.0 : -30.0));
        rig.run (gauss (64, -60.0, 2), 64);
    }
    rig.set (ids::curve (0, ids::cpGain), 17.0f);
    rig.set (ids::curve (0, ids::cpFreq), 1000.0f);
    rig.run (gauss (64, -60.0, 3), 64);
    rig.run (gauss (2048, -60.0, 3), 64);
    const int p = 79; // a point of the analyzer (619 Hz), well inside the bell
    const double hz = AnalyzerData::frequency (p);
    Rig<Plugin> flat;
    flat.run (gauss (6144, -60.0, 1), 64);
    const double shown = (double) rig.proc.getAnalyzer().profile[(size_t) p].load() - (double) flat.proc.getAnalyzer().profile[(size_t) p].load();
    CurveBand b[kCurvePoints];
    b[0] = band (kBell, 1000.0, 17.0);
    std::printf ("    after 40 changes and a last one: line moved %.3f dB at %.0f Hz (expected %.3f)\n", shown, hz, curveSumDb (b, hz));
    OFX_CHECK_NEAR (shown, curveSumDb (b, hz), 0.1);
}

OFX_TEST (curve_cpu_with_24_points_and_one_automated)
{
    const double fs = ofxtest::sampleRate();
    double best = 1.0e9;
    for (int res : { 1, 2 })
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::resolution, (float) res);
        rig.set (ids::shapeMode, (float) kShapeCurve);
        rig.set (ids::threshold, 20.0f);
        rig.set (ids::reduction, 60.0f);
        for (int k = 0; k < kCurvePoints; ++k)
            setPoint (rig, k, k % 8, 60.0 * std::pow (2.0, k / 3.0), (k % 2 ? 6.0 : -6.0), 1.0 + 0.2 * k, k % kNumCurveSlopes);
        const int blocks = (int) (fs * 4.0 / 128.0);
        juce::AudioBuffer<float> buf (2, 128);
        const auto noise = gauss (128 * 64, -40.0, 71);
        rig.run (gauss (ofxtest::samples (1.0), -40.0, 70)); // settle (the resolution change is cross-faded)
        double fastest = 1.0e9;
        for (int attempt = 0; attempt < 3; ++attempt)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocks; ++b)
            {
                rig.set (ids::curve (11, ids::cpGain), (float) (-20.0 + 0.01 * (double) ((b * 7) % 3000)));
                for (int i = 0; i < 128; ++i)
                    buf.setSample (0, i, noise[(size_t) ((b % 64) * 128 + i)]), buf.setSample (1, i, noise[(size_t) ((b % 64) * 128 + i)]);
                rig.proc.processBlock (buf, rig.midi);
            }
            const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            fastest = std::min (fastest, 100.0 * seconds / ((double) blocks * 128.0 / fs));
        }
        std::printf ("    24 points, one automated every 128 samples, resolution %d: %.1f %% of one core\n", res, fastest);
        best = std::min (best, fastest);
        OFX_CHECK (! ofxtest::cpuChecksEnabled() || fastest < 75.0); // generous: only catches a runaway cost
    }
    (void) best;
}

// =============================================================================================== editor
namespace
{
juce::MouseEvent mouseEvent (juce::Component& c, juce::Point<float> pos, int clicks = 1, bool dragged = false)
{
    const auto now = juce::Time::getCurrentTime();
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                             &c, &c, now, pos, now, clicks, dragged);
}

struct GestureCounter : juce::AudioProcessorParameter::Listener
{
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override { (starting ? begins : ends)++; }
    int begins = 0, ends = 0;
};

void writeSnapshot (juce::AudioProcessorEditor& editor, const char* name)
{
    const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
    OFX_CHECK (image.isValid());
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isNotEmpty())
    {
        const auto file = juce::File (dir).getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    }
}
} // namespace

OFX_TEST (editor_curve_gestures)
{
    Rig<Plugin> rig;
    GestureCounter gestures;
    for (auto* prm : rig.proc.getParameters())
        prm->addListener (&gestures);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& editor = dynamic_cast<NoiseProfileReductionEditor&> (*base);
    auto& view = editor.getAnalyzerView();

    // Treble mode: the graph does not take the mouse
    editor.refresh();
    OFX_CHECK (! view.isCurveMode() && view.getHeight() == 300 && ! editor.getStrip().isVisible());
    view.mouseDoubleClick (mouseEvent (view, { 300.0f, 100.0f }, 2));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::curve (0, ids::cpOn)), 0.0f));
    OFX_CHECK (view.addPointAt ({ 300.0f, 100.0f }) == -1);

    // Curve mode: graph 258 high, the strip under it
    rig.set (ids::shapeMode, (float) kShapeCurve);
    editor.refresh();
    OFX_CHECK (view.isCurveMode() && view.getHeight() == 258 && editor.getStrip().isVisible());
    OFX_CHECK (view.getRangeDb() == 30);
    OFX_CHECK (editor.getHint().getHint() == "np.hint.curve");

    // double click on empty space: a bell there, selected
    const auto pos1 = juce::Point<float> (view.freqToX (1000.0), view.dbToY (10.0));
    view.mouseDoubleClick (mouseEvent (view, pos1, 2));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::curve (0, ids::cpOn)), 1.0f) && ofxtest::paramNear (rig.get (ids::curve (0, ids::cpType)), (float) kBell));
    OFX_CHECK_NEAR (rig.get (ids::curve (0, ids::cpFreq)), 1000.0, 10.0);
    OFX_CHECK_NEAR (rig.get (ids::curve (0, ids::cpGain)), 10.0, 0.2);
    OFX_CHECK (view.getSelected() == 0);
    editor.refresh();
    OFX_CHECK (editor.getHint().getHint() == "np.hint.builtIn"); // a point is on: the usual hint again

    // second point goes to the next free one
    view.mouseDoubleClick (mouseEvent (view, { view.freqToX (200.0), view.dbToY (-12.0) }, 2));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::curve (1, ids::cpOn)), 1.0f) && view.getSelected() == 1);
    OFX_CHECK_NEAR (rig.get (ids::curve (1, ids::cpGain)), -12.0, 0.2);

    // drag the first one: frequency and gain
    editor.refresh();
    const auto node = view.nodePosition (0);
    const auto target = juce::Point<float> (view.freqToX (2500.0), view.dbToY (-6.0));
    view.mouseDown (mouseEvent (view, node));
    OFX_CHECK (view.getSelected() == 0);
    view.mouseDrag (mouseEvent (view, target, 1, true));
    view.mouseUp (mouseEvent (view, target, 1, true));
    OFX_CHECK_NEAR (rig.get (ids::curve (0, ids::cpFreq)), 2500.0, 25.0);
    OFX_CHECK_NEAR (rig.get (ids::curve (0, ids::cpGain)), -6.0, 0.2);
    // dragging far outside the graph stays within the range of the graph and of the parameters
    view.mouseDown (mouseEvent (view, view.nodePosition (0)));
    view.mouseDrag (mouseEvent (view, { 5000.0f, -5000.0f }, 1, true));
    view.mouseUp (mouseEvent (view, { 5000.0f, -5000.0f }, 1, true));
    OFX_CHECK (rig.get (ids::curve (0, ids::cpFreq)) <= 30000.0f && rig.get (ids::curve (0, ids::cpGain)) <= 30.01f);

    // wheel: Q
    const float q0 = rig.get (ids::curve (1, ids::cpQ));
    juce::MouseWheelDetails wheel;
    wheel.deltaX = 0.0f;
    wheel.deltaY = 0.5f;
    wheel.isReversed = wheel.isSmooth = wheel.isInertial = false;
    editor.refresh();
    view.mouseWheelMove (mouseEvent (view, view.nodePosition (1)), wheel);
    OFX_CHECK (rig.get (ids::curve (1, ids::cpQ)) > q0 * 1.3f);
    wheel.deltaY = -2.0f;
    for (int i = 0; i < 10; ++i)
        view.mouseWheelMove (mouseEvent (view, view.nodePosition (1)), wheel);
    OFX_CHECK_NEAR (rig.get (ids::curve (1, ids::cpQ)), 0.025, 1.0e-3);

    // range box
    view.setRangeDb (12);
    OFX_CHECK (view.getRangeDb() == 12);
    view.setRangeDb (30);

    // the strip: a click selects, the dot toggles, a double click toggles
    auto& strip = editor.getStrip();
    const float cellW = (float) strip.getWidth() / kCurvePoints;
    strip.mouseDown (mouseEvent (strip, { 7.0f * cellW + 25.0f, 30.0f }));
    OFX_CHECK (view.getSelected() == 7 && ofxtest::paramNear (rig.get (ids::curve (7, ids::cpOn)), 0.0f));
    strip.mouseDown (mouseEvent (strip, { 7.0f * cellW + 6.0f, 6.0f }));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::curve (7, ids::cpOn)), 1.0f));
    strip.mouseDoubleClick (mouseEvent (strip, { 7.0f * cellW + 25.0f, 30.0f }, 2));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::curve (7, ids::cpOn)), 0.0f));

    // remove: double click on a node, then clear the lot
    editor.refresh();
    view.mouseDoubleClick (mouseEvent (view, view.nodePosition (1), 2));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::curve (1, ids::cpOn)), 0.0f) && ofxtest::paramNear (rig.get (ids::curve (0, ids::cpOn)), 1.0f));
    for (int k = 2; k < 6; ++k)
        setPoint (rig, k, kBell, 100.0 * k, 3.0);
    editor.clearCurve();
    for (int k = 0; k < kCurvePoints; ++k)
        OFX_CHECK (ofxtest::paramNear (rig.get (ids::curve (k, ids::cpOn)), 0.0f));

    // all 24 on: no free point, nothing is created
    for (int k = 0; k < kCurvePoints; ++k)
        setPoint (rig, k, kBell, 100.0 + 10.0 * k, 1.0);
    editor.refresh();
    OFX_CHECK (view.addPointAt ({ view.freqToX (5000.0), view.dbToY (3.0) }) == -1);

    // every gesture that began also ended
    std::printf ("    automation gestures: %d begun, %d ended\n", gestures.begins, gestures.ends);
    OFX_CHECK (gestures.begins > 20 && gestures.begins == gestures.ends);
    for (auto* prm : rig.proc.getParameters())
        prm->removeListener (&gestures);
}

OFX_TEST (editor_snapshots_of_both_modes)
{
    auto& t = ofx::core::Translations::get();
    Rig<Plugin> rig;
    learnNoise (rig);
    rig.set (ids::threshold, 22.0f);
    rig.set (ids::reduction, 55.0f);
    rig.set (ids::shapeMode, (float) kShapeCurve);
    setPoint (rig, 0, kHighShelf, 5000.0, 14.0, 0.7071);
    setPoint (rig, 1, kBell, 100.0, 12.0, 8.0);
    setPoint (rig, 2, kBell, 2200.0, -16.0, 0.8);
    setPoint (rig, 3, kLowCut, 60.0, 0.0, 0.7071, 3);
    const int n = ofxtest::samples (2.0);
    auto sig = gauss (n, -40.0, 3);
    for (double f : { 220.0, 660.0, 1800.0, 4100.0 })
        sig = add (sig, ofxtest::sine (n, f, -20.0 - f / 250.0));
    rig.run (sig);
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        t.setLanguage (language, false);
        std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
        auto& ed = dynamic_cast<NoiseProfileReductionEditor&> (*editor);
        for (int i = 0; i < 8; ++i)
            ed.refresh();
        ed.selectPoint (2);
        ed.getAnalyzerView().mouseMove (mouseEvent (ed.getAnalyzerView(), { ed.getAnalyzerView().freqToX (3000.0), 100.0f }));
        ed.refresh();
        writeSnapshot (*editor, language == ofx::Language::Italian ? "NoiseProfileReduction_curve_it.png" : "NoiseProfileReduction_curve_en.png");
    }
    t.setLanguage (ofx::Language::English, false);

    // Treble mode with a learned profile and a shelf, in both languages
    rig.set (ids::shapeMode, (float) kShapeTreble);
    rig.set (ids::shelfGain, 24.0f);
    rig.run (sig);
    for (auto language : { ofx::Language::English, ofx::Language::Italian })
    {
        t.setLanguage (language, false);
        std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
        for (int i = 0; i < 8; ++i)
            dynamic_cast<NoiseProfileReductionEditor&> (*editor).refresh();
        writeSnapshot (*editor, language == ofx::Language::Italian ? "NoiseProfileReduction_treble_it.png" : "NoiseProfileReduction_treble_en.png");
    }
    t.setLanguage (ofx::Language::English, false);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::noiseprofilereduction::NoiseProfileReductionProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::noiseprofilereduction::NoiseProfileReductionProcessor>(); }
