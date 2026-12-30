// Tests of Officina Reverb (see plugins/Reverb/SPEC.md); run at 44.1 and 96 kHz by CTest.
#include <ofx/test/ProcessorTests.h>

#include <ofx/dsp/Biquad.h>

#include <ReverbEditor.h>
#include <ReverbIds.h>
#include <ReverbProcessor.h>

#include <cmath>

using namespace ofx::reverb;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;

namespace
{
using Plugin = ReverbProcessor;
using Rig = ofxtest::Rig<Plugin>;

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

/** Wet signal only, 100 % mix. */
void wetOnly (Rig& rig)
{
    rig.set (ids::wetOnly, 1.0f);
    rig.set (ids::wetDry, 100.0f);
}

/** Schroeder backward integration; returns RT60 extrapolated from the decay between `hiDb` and `loDb`. */
double rt60 (const Signal& h, double hiDb = -5.0, double loDb = -35.0)
{
    std::vector<double> e (h.size());
    double acc = 0.0;
    for (size_t i = h.size(); i-- > 0;)
    {
        acc += (double) h[i] * (double) h[i];
        e[i] = acc;
    }
    if (e.empty() || e[0] <= 0.0)
        return -1.0;
    long i1 = -1, i2 = -1;
    for (size_t i = 0; i < e.size(); ++i)
    {
        const double db = 10.0 * std::log10 (std::max (1.0e-30, e[i] / e[0]));
        if (i1 < 0 && db <= hiDb)
            i1 = (long) i;
        if (i2 < 0 && db <= loDb)
        {
            i2 = (long) i;
            break;
        }
    }
    if (i1 < 0 || i2 <= i1)
        return -1.0;
    const double seconds = (double) (i2 - i1) / sampleRate();
    return seconds * 60.0 / (hiDb - loDb);
}

/** Band-pass (one octave wide, Q = 1.41) around a centre frequency, applied forwards and backwards (zero phase). */
Signal bandpass (const Signal& in, double hz)
{
    ofx::dsp::Biquad bq;
    bq.setCoeffs (ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::BandPass, sampleRate(), hz, 1.41));
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
        out[i] = (float) bq.process ((double) in[i]);
    bq.reset();
    for (size_t i = out.size(); i-- > 0;)
        out[i] = (float) bq.process ((double) out[i]);
    return out;
}

double correlation (const Signal& a, const Signal& b, size_t from, size_t to)
{
    double sab = 0.0, saa = 0.0, sbb = 0.0;
    for (size_t i = from; i < std::min ({ to, a.size(), b.size() }); ++i)
    {
        sab += (double) a[i] * b[i];
        saa += (double) a[i] * a[i];
        sbb += (double) b[i] * b[i];
    }
    return sab / std::sqrt (std::max (1.0e-30, saa * sbb));
}
} // namespace

#include <juce_dsp/juce_dsp.h>

namespace
{
/** Std-dev (dB) of the power spectrum of a window, 200 Hz .. 8 kHz. Noise-like tails give about 5.6 dB. */
double spectralRoughnessDb (const Signal& x, size_t from, size_t len, double f0 = 200.0, double f1 = 8000.0)
{
    const int order = 16;
    const int n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> buf ((size_t) n * 2, 0.0f);
    for (size_t i = 0; i < std::min ((size_t) n, len) && from + i < x.size(); ++i)
    {
        double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (double) i / (double) std::min ((size_t) n, len));
        buf[i] = (float) (w * x[from + i]);
    }
    fft.performRealOnlyForwardTransform (buf.data());
    const double bin = sampleRate() / n;
    std::vector<double> db;
    for (int k = (int) (f0 / bin); k < (int) (f1 / bin); ++k)
    {
        const double re = buf[(size_t) 2 * k], im = buf[(size_t) 2 * k + 1];
        db.push_back (10.0 * std::log10 (re * re + im * im + 1.0e-30));
    }
    double m = 0.0;
    for (double v : db)
        m += v;
    m /= (double) db.size();
    double sd = 0.0;
    for (double v : db)
        sd += (v - m) * (v - m);
    return std::sqrt (sd / (double) db.size());
}

/** Normalised echo density (fraction of samples outside one local standard deviation / 0.3173) at time t. */
double echoDensity (const Signal& x, double tSec)
{
    const int half = (int) (0.01 * sampleRate());
    const long c = (long) (tSec * sampleRate());
    double e = 0.0;
    for (long i = c - half; i <= c + half; ++i)
        e += (double) x[(size_t) i] * x[(size_t) i];
    const double sd = std::sqrt (e / (2.0 * half + 1.0));
    int cnt = 0;
    for (long i = c - half; i <= c + half; ++i)
        if (std::abs ((double) x[(size_t) i]) > sd)
            ++cnt;
    return (double) cnt / (2.0 * half + 1.0) / 0.3173;
}
} // namespace


namespace
{
/** Autocorrelation (normalised) maximum over lags in [lo, hi] seconds of a window. */
double autocorrPeak (const Signal& x, size_t from, size_t len, double loSec, double hiSec)
{
    double e = 0.0;
    for (size_t i = from; i < from + len; ++i)
        e += (double) x[i] * x[i];
    double best = 0.0;
    const size_t lo = (size_t) (loSec * sampleRate()), hi = (size_t) (hiSec * sampleRate());
    for (size_t lag = lo; lag <= hi; lag += 1)
    {
        double acc = 0.0;
        for (size_t i = from; i + lag < from + len; ++i)
            acc += (double) x[i] * x[i + lag];
        best = std::max (best, std::abs (acc) / std::max (1.0e-30, e));
    }
    return best;
}

Signal impulseResponse (Rig& rig, double seconds, int pos = 100)
{
    return rig.run (ofxtest::impulse (samples (seconds), pos, 1.0f), 480).l;
}
} // namespace

// -------------------------------------------------------------------------------------------- decay time
OFX_TEST (rt60_hall_2s)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::algorithm, (float) kHall);
    rig.set (ids::decay, 2.0f);
    const auto h = impulseResponse (rig, 8.0);
    const double mid = rt60 (bandpass (h, 1000.0));
    const double full = rt60 (h);
    std::printf ("    Hall 2 s: RT60 at 1 kHz %.3f s, broadband (T30 extrapolated) %.3f s\n", mid, full);
    OFX_CHECK (mid > 2.0 * 0.85 && mid < 2.0 * 1.15);
    OFX_CHECK (full > 1.2 && full < 2.0 * 1.15 && "the broadband decay is shorter because the highs decay faster");
}

OFX_TEST (rt60_other_decay_times)
{
    struct Case
    {
        int algorithm;
        float decay;
    };
    for (const Case c : { Case { kRoom, 0.8f }, Case { kHall, 6.0f }, Case { kChamber, 1.2f }, Case { kPlate, 3.0f },
                          Case { kChurch, 9.0f }, Case { kVintageDigital, 2.5f } })
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::algorithm, (float) c.algorithm);
        rig.set (ids::decay, c.decay);
        if (c.algorithm == kPlate)
            rig.set (ids::plateType, 1.0f);
        const auto h = impulseResponse (rig, std::max (4.0, c.decay * 3.0));
        const double mid = rt60 (bandpass (h, 1000.0));
        std::printf ("    algorithm %d, decay %.1f s: RT60 at 1 kHz %.3f s\n", c.algorithm, c.decay, mid);
        OFX_CHECK (mid > c.decay * 0.85 && mid < c.decay * 1.15);
    }
}

OFX_TEST (band_ratios_change_the_decay)
{
    auto rtAt = [] (double hz, float lowRatio, float highRatio)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::algorithm, (float) kHall);
        rig.set (ids::decay, 2.0f);
        rig.set (ids::lowRatio, lowRatio);
        rig.set (ids::highRatio, highRatio);
        const auto h = impulseResponse (rig, 8.0);
        return rt60 (bandpass (h, hz));
    };
    const double highShort = rtAt (8000.0, 1.0f, 0.5f), highLong = rtAt (8000.0, 1.0f, 2.0f);
    const double lowShort = rtAt (100.0, 0.5f, 1.0f), lowLong = rtAt (100.0, 2.0f, 1.0f);
    std::printf ("    8 kHz RT60: x0.5 -> %.2f s, x2 -> %.2f s;  100 Hz RT60: x0.5 -> %.2f s, x2 -> %.2f s\n", highShort,
                 highLong, lowShort, lowLong);
    OFX_CHECK (highLong > highShort * 1.6);
    OFX_CHECK (lowLong > lowShort * 1.6);
}

// -------------------------------------------------------------------------------------------- stereo
OFX_TEST (stereo_decorrelation)
{
    for (int alg : { kRoom, kHall, kChamber, kPlate, kAmbience, kChurch, kSpring })
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::algorithm, (float) alg);
        rig.set (ids::width, 100.0f);
        rig.set (ids::decay, 1.5f);
        const auto h = rig.run (ofxtest::impulse (samples (4.0), 100, 1.0f), 480);
        const double c = correlation (h.l, h.r, samples (0.2), samples (3.5));
        std::printf ("    algorithm %d: tail L/R correlation %.3f\n", alg, c);
        OFX_CHECK (std::abs (c) < 0.5);
    }
}

OFX_TEST (width_zero_is_mono)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::width, 0.0f);
    rig.set (ids::decorrelation, 0.0f);
    const auto out = rig.run (ofxtest::noise (samples (1.0), 0.3f, 8), ofxtest::noise (samples (1.0), 0.3f, 9));
    double maxDiff = 0.0;
    for (size_t i = 0; i < out.l.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - out.r[i]));
    OFX_CHECK (maxDiff < 1.0e-5);
}

// -------------------------------------------------------------------------------------------- freeze
OFX_TEST (freeze_holds_the_tail)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::algorithm, (float) kHall);
    rig.set (ids::decay, 1.5f);
    rig.run (ofxtest::noise (samples (0.6), 0.5f, 5)); // fill the network
    rig.set (ids::freeze, 1.0f);
    const auto out = rig.run (ofxtest::silence (samples (8.0)));
    const double early = ofxtest::rmsDb (out.l, samples (1.0), samples (2.0));
    const double late = ofxtest::rmsDb (out.l, samples (6.0), samples (7.0));
    std::printf("    frozen tail level: %.2f dB (1-2 s) vs %.2f dB (6-7 s)\n", early, late);
    OFX_CHECK (early > -70.0);
    OFX_CHECK ((early - late) / 5.0 < 1.0 && "decay under 1 dB per second while frozen");
    OFX_CHECK (late - early < 1.5 && "no growth either");

    // without freeze the same tail would have vanished
    Rig rig2;
    wetOnly (rig2);
    rig2.set (ids::algorithm, (float) kHall);
    rig2.set (ids::decay, 1.5f);
    rig2.run (ofxtest::noise (samples (0.6), 0.5f, 5));
    const auto out2 = rig2.run (ofxtest::silence (samples (8.0)));
    OFX_CHECK (ofxtest::rmsDb (out2.l, samples (6.0), samples (7.0)) < early - 40.0);
}

// -------------------------------------------------------------------------------------------- robustness
OFX_TEST (bounded_at_extremes)
{
    std::mt19937 rng (4242);
    for (int pass = 0; pass < 12; ++pass)
    {
        Rig rig;
        // every parameter at one of its two ends, pass-dependent pattern
        int k = 0;
        for (auto* p : rig.proc.getParameters())
        {
            if (p->getName (64).equalsIgnoreCase ("bypass"))
                continue;
            const bool high = ((rng() >> 3) & 1) != 0;
            p->setValueNotifyingHost (high ? 1.0f : 0.0f);
            ++k;
        }
        rig.set (ids::algorithm, (float) (pass % kNumAlgorithms));
        const auto in = ofxtest::concat ({ ofxtest::noise (samples (1.0), 1.0f, (unsigned) pass), ofxtest::constant (samples (0.3), 1.0f),
                                           ofxtest::silence (samples (0.7)) });
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::isBounded (out.l, 16.0f) && ofxtest::isBounded (out.r, 16.0f));
        if (! ofxtest::isBounded (out.l, 16.0f))
            std::printf ("    extremes pass %d unbounded (peak %.1f dB)\n", pass, ofxtest::peakDb (out.l));
    }
}

OFX_TEST (algorithm_switching_while_playing)
{
    Rig rig;
    std::mt19937 rng (77);
    bool ok = true;
    for (int b = 0; b < 60; ++b)
    {
        rig.set (ids::algorithm, (float) (rng() % kNumAlgorithms));
        rig.set (ids::erModel, (float) (rng() % kNumErModels));
        rig.set (ids::size, (float) (rng() % 101));
        const auto out = rig.run (ofxtest::noise (samples (0.1), 0.5f, (unsigned) b), 257);
        ok = ok && ofxtest::isBounded (out.l, 8.0f) && ofxtest::isBounded (out.r, 8.0f);
    }
    OFX_CHECK (ok);
}

OFX_TEST (dry_only_is_bit_exact)
{
    Rig rig;
    rig.set (ids::wetDry, 0.0f);
    const auto in = ofxtest::noise (samples (0.5), 0.4f, 31);
    const auto out = rig.run (in, 333);
    OFX_CHECK (ofxtest::nullDb (out.l, in) < ofxtest::kNullDb);
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
}

OFX_TEST (wet_loudness_is_roughly_constant)
{
    for (float decay : { 0.5f, 2.0f, 8.0f })
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::algorithm, (float) kHall);
        rig.set (ids::decay, decay);
        const auto in = ofxtest::noise (samples (8.0), 0.3f, 3);
        const auto out = rig.run (in);
        const double diff = ofxtest::rmsDb (out.l, samples (5.0)) - ofxtest::rmsDb (in, samples (5.0));
        std::printf ("    decay %.1f s: wet level %.2f dB relative to the input\n", decay, diff);
        OFX_CHECK (diff > -7.0 && diff < 1.0);
    }
}

// -------------------------------------------------------------------------------------------- quality of the tail
OFX_TEST (tail_is_smooth_and_not_periodic)
{
    for (int alg : { kRoom, kHall, kChamber, kPlate, kChurch })
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::algorithm, (float) alg);
        rig.set (ids::decay, alg == kRoom ? 1.0f : 2.5f);
        const auto h = impulseResponse (rig, 4.5);
        const double r1 = spectralRoughnessDb (h, samples (0.4), samples (1.0), 200.0, 1000.0);
        const double r2 = spectralRoughnessDb (h, samples (0.4), samples (1.0), 1000.0, 4000.0);
        const double r3 = spectralRoughnessDb (h, samples (0.4), samples (1.0), 4000.0, 8000.0);
        const double ac = autocorrPeak (h, samples (0.4), samples (1.5), 0.005, 0.3);
        const double ned = echoDensity (h, 0.35);
        std::printf ("    algorithm %d: spectral roughness %.1f / %.1f / %.1f dB (noise = 5.6), autocorrelation peak %.3f, echo density %.2f\n",
                     alg, r1, r2, r3, ac, ned);
        OFX_CHECK (r1 < 10.0 && r2 < 10.0 && r3 < 10.0 && "no strong resonances");
        OFX_CHECK (ac < 0.2 && "no audible periodicity");
        OFX_CHECK (ned > 0.85 && "dense echo structure");
    }
}

// -------------------------------------------------------------------------------------------- pre-delay, ER
OFX_TEST (pre_delay_delays_the_wet_signal)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::erModel, (float) kErOff);
    rig.set (ids::preDelay, 100.0f);
    const auto out = rig.run (ofxtest::impulse (samples (1.0), 0, 1.0f), 480);
    const size_t edge = (size_t) samples (0.100) - 8;
    OFX_CHECK (ofxtest::peakDb (out.l, 0, edge) < -120.0 && "nothing arrives before the pre-delay");
    OFX_CHECK (ofxtest::peakDb (out.l, edge, out.l.size()) > -50.0);
}

OFX_TEST (pre_delay_tempo_sync)
{
    Rig rig;
    MockPlayHead host;
    host.bpm = 120.0;
    rig.proc.setPlayHead (&host);
    wetOnly (rig);
    rig.set (ids::erModel, (float) kErOff);
    rig.set (ids::preDelaySync, 10.0f); // 1/8 note = 250 ms at 120 BPM
    const auto out = rig.run (ofxtest::impulse (samples (1.0), 0, 1.0f), 480);
    OFX_CHECK (ofxtest::peakDb (out.l, 0, (size_t) samples (0.250) - 8) < -120.0);
    OFX_CHECK (ofxtest::peakDb (out.l, (size_t) samples (0.250) - 8, out.l.size()) > -50.0);
    rig.proc.setPlayHead (nullptr);
}

OFX_TEST (early_reflections_follow_the_designed_pattern)
{
    for (int model : { kErSmallRoom, kErLargeRoom, kErHall, kErStudio, kErStage })
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::erModel, (float) model);
        rig.set (ids::tailLevel, -60.0f);
        rig.set (ids::earlyLevel, 0.0f);
        rig.set (ids::preDelay, 0.0f);
        rig.set (ids::roomSize, 50.0f);
        rig.set (ids::distance, 0.0f);
        rig.set (ids::roomVariation, 0.0f);
        rig.set (ids::erAbsorb, 0.0f);
        rig.set (ids::decorrelation, 0.0f);
        const auto h = rig.run (ofxtest::impulse (samples (0.5), 0, 1.0f), 480);
        const auto& pat = ReverbEngine::erPatternTable()[(size_t) model];
        // roomSize 50 % => time scale 1.0; the first tap sets the first arrival (+2 samples of minimum pre-delay)
        double firstMs = 1.0e9;
        for (int k = 0; k < pat.count; ++k)
            firstMs = std::min (firstMs, pat.taps[(size_t) k].timeMs);
        const size_t expected = (size_t) std::lround (firstMs * 0.001 * sampleRate()) + 2;
        size_t first = 0;
        for (size_t i = 0; i < h.l.size(); ++i)
            if (std::max (std::abs (h.l[i]), std::abs (h.r[i])) > 1.0e-4f)
            {
                first = i;
                break;
            }
        OFX_CHECK (first + 4 >= expected && first <= expected + 4);
        if (! (first + 4 >= expected && first <= expected + 4))
            std::printf ("    model %d: first reflection at %zu, expected near %zu\n", model, first, expected);
        // energy of the pattern is normalised: the cluster carries about the energy of the input
        double e = 0.0;
        for (size_t i = 0; i < h.l.size(); ++i)
            e += (double) h.l[i] * h.l[i] + (double) h.r[i] * h.r[i];
        OFX_CHECK (e > 0.1 && e < 2.0);
    }
}

// -------------------------------------------------------------------------------------------- shaped envelopes
OFX_TEST (gated_closes_after_its_window)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::algorithm, (float) kGated);
    rig.set (ids::decay, 0.3f);
    rig.set (ids::erModel, (float) kErOff);
    const auto in = ofxtest::concat ({ ofxtest::silence (samples (0.3)), ofxtest::noise (samples (0.05), 0.8f, 11),
                                       ofxtest::silence (samples (2.0)) });
    const auto out = rig.run (in);
    const size_t start = (size_t) samples (0.3);
    const double inside = ofxtest::rmsDb (out.l, start + (size_t) samples (0.1), start + (size_t) samples (0.25));
    const double after = ofxtest::rmsDb (out.l, start + (size_t) samples (0.5), start + (size_t) samples (1.5));
    std::printf ("    gated: inside the window %.1f dB, after %.1f dB\n", inside, after);
    OFX_CHECK (inside > -60.0);
    OFX_CHECK (after < inside - 50.0 && "gate closed");
}

OFX_TEST (reverse_swells_then_cuts)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::algorithm, (float) kReverse);
    rig.set (ids::decay, 1.0f);
    rig.set (ids::erModel, (float) kErOff);
    rig.set (ids::preDelay, 0.0f);
    const auto in = ofxtest::concat ({ ofxtest::silence (samples (0.3)), ofxtest::noise (samples (0.05), 0.8f, 11),
                                       ofxtest::silence (samples (2.5)) });
    const auto out = rig.run (in);
    const size_t start = (size_t) samples (0.3);
    const double early = ofxtest::rmsDb (out.l, start + (size_t) samples (0.15), start + (size_t) samples (0.3));
    const double late = ofxtest::rmsDb (out.l, start + (size_t) samples (0.8), start + (size_t) samples (0.95));
    const double after = ofxtest::rmsDb (out.l, start + (size_t) samples (1.3), start + (size_t) samples (2.3));
    std::printf ("    reverse: %.1f dB early, %.1f dB late, %.1f dB after the cut\n", early, late, after);
    OFX_CHECK (late > early + 6.0 && "level rises through the window");
    OFX_CHECK (after < late - 50.0);
}

OFX_TEST (non_linear_falls_in_a_straight_line)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::algorithm, (float) kNonLinear);
    rig.set (ids::decay, 1.0f);
    rig.set (ids::erModel, (float) kErOff);
    const auto in = ofxtest::concat ({ ofxtest::silence (samples (0.3)), ofxtest::noise (samples (0.05), 0.8f, 11),
                                       ofxtest::silence (samples (2.5)) });
    const auto out = rig.run (in);
    const size_t start = (size_t) samples (0.3);
    const double a = ofxtest::rmsLinear (out.l, start + (size_t) samples (0.1), start + (size_t) samples (0.2));
    const double b = ofxtest::rmsLinear (out.l, start + (size_t) samples (0.6), start + (size_t) samples (0.7));
    const double after = ofxtest::rmsDb (out.l, start + (size_t) samples (1.3), start + (size_t) samples (2.3));
    OFX_CHECK (b < a * 0.8);
    OFX_CHECK (after < -90.0);
}

OFX_TEST (build_up_slows_the_tail_onset)
{
    auto onsetLevel = [] (float buildup)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::erModel, (float) kErOff);
        rig.set (ids::buildup, buildup);
        rig.set (ids::preDelay, 0.0f);
        const auto in = ofxtest::concat ({ ofxtest::silence (samples (0.4)), ofxtest::noise (samples (1.5), 0.3f, 14) });
        const auto out = rig.run (in);
        return ofxtest::rmsDb (out.l, (size_t) samples (0.45), (size_t) samples (0.65));
    };
    const double none = onsetLevel (0.0f), slow = onsetLevel (800.0f);
    std::printf ("    onset level: %.1f dB without build-up, %.1f dB with 800 ms\n", none, slow);
    OFX_CHECK (slow < none - 4.0);
}

// -------------------------------------------------------------------------------------------- dynamics, EQ, filters
OFX_TEST (ducking_lowers_the_wet_signal)
{
    auto level = [] (int mode)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::dynMode, (float) mode);
        rig.set (ids::dynThr, -30.0f);
        rig.set (ids::dynRange, 30.0f);
        const auto out = rig.run (ofxtest::noise (samples (3.0), 0.3f, 5));
        return ofxtest::rmsDb (out.l, samples (1.0));
    };
    const double off = level (kDynOff), duck = level (kDynDuck);
    std::printf ("    duck: %.1f dB vs %.1f dB\n", duck, off);
    OFX_CHECK (duck < off - 20.0);
}

OFX_TEST (expander_gates_the_wet_signal_when_the_input_stops)
{
    auto level = [] (int mode)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::decay, 6.0f);
        rig.set (ids::dynMode, (float) mode);
        rig.set (ids::dynThr, -30.0f);
        rig.set (ids::dynRange, 40.0f);
        rig.set (ids::dynRecovery, 100.0f);
        const auto in = ofxtest::concat ({ ofxtest::noise (samples (0.5), 0.4f, 6), ofxtest::silence (samples (2.5)) });
        const auto out = rig.run (in);
        return ofxtest::rmsDb (out.l, samples (1.5), samples (2.5));
    };
    const double off = level (kDynOff), expand = level (kDynExpand);
    std::printf ("    expand: %.1f dB vs %.1f dB\n", expand, off);
    OFX_CHECK (expand < off - 25.0);
}

OFX_TEST (output_eq_shapes_the_wet_signal)
{
    auto band = [] (float hsGain, float lsGain)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::eqHsGain, hsGain);
        rig.set (ids::eqLsGain, lsGain);
        const auto out = rig.run (ofxtest::noise (samples (3.0), 0.3f, 5));
        auto filtered = [&] (double hz) { return ofxtest::rmsDb (bandpass (out.l, hz), samples (1.0)); };
        return std::pair<double, double> { filtered (12000.0), filtered (80.0) };
    };
    const auto flat = band (0.0f, 0.0f), shaped = band (12.0f, -12.0f);
    OFX_CHECK (shaped.first > flat.first + 8.0);
    OFX_CHECK (shaped.second < flat.second - 8.0);
}

OFX_TEST (input_filters_cut_the_send)
{
    auto level = [] (double hz, float lowCut, float highCut)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::inLowCut, lowCut);
        rig.set (ids::inHighCut, highCut);
        const auto out = rig.run (ofxtest::sine (samples (3.0), hz, -10.0));
        return ofxtest::rmsDb (out.l, samples (2.0));
    };
    OFX_CHECK (level (100.0, 1000.0f, 20000.0f) < level (100.0, 20.0f, 20000.0f) - 20.0);
    OFX_CHECK (level (8000.0, 20.0f, 1000.0f) < level (8000.0, 20.0f, 20000.0f) - 20.0);
}

OFX_TEST (tail_and_early_levels_off_gives_silence)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::tailLevel, -60.0f);
    rig.set (ids::earlyLevel, -60.0f);
    const auto out = rig.run (ofxtest::noise (samples (1.0), 0.5f, 5));
    OFX_CHECK (ofxtest::peakDb (out.l, (size_t) samples (0.1)) < -120.0);
}

OFX_TEST (every_algorithm_makes_a_decaying_tail)
{
    for (int alg = 0; alg < kNumAlgorithms; ++alg)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::algorithm, (float) alg);
        rig.set (ids::decay, 1.0f);
        const auto h = rig.run (ofxtest::impulse (samples (5.0), 100, 1.0f), 480);
        OFX_CHECK (ofxtest::isBounded (h.l, 8.0f) && ofxtest::isBounded (h.r, 8.0f));
        OFX_CHECK (ofxtest::peakDb (h.l, 0, (size_t) samples (1.5)) > -50.0);
        OFX_CHECK (ofxtest::rmsLinear (h.l, (size_t) samples (3.5), (size_t) samples (4.5))
                   < ofxtest::rmsLinear (h.l, (size_t) samples (0.1), (size_t) samples (1.1)) * 0.2);
    }
}

OFX_TEST (plate_types_and_damper_voice_the_tail)
{
    auto highRt = [] (int type, float damper)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::algorithm, (float) kPlate);
        rig.set (ids::plateType, (float) type);
        rig.set (ids::damper, damper);
        rig.set (ids::erModel, (float) kErOff);
        const auto h = impulseResponse (rig, 8.0);
        return rt60 (bandpass (h, 6000.0));
    };
    const double a = highRt (0, 0.0f), d = highRt (3, 0.0f);
    const double damped = highRt (1, 100.0f), open = highRt (1, 0.0f);
    std::printf ("    plate 6 kHz RT60: A %.2f s, D %.2f s; damper 100 %% %.2f s vs 0 %% %.2f s\n", a, d, damped, open);
    OFX_CHECK (a > d && "the bright short plate is brighter than the dark long one");
    OFX_CHECK (damped < open * 0.8);
}

// -------------------------------------------------------------------------------------------- presets, generic
OFX_TEST (every_preset_decays_and_stays_finite)
{
    Rig rig;
    auto& presets = rig.proc.getPresets();
    OFX_CHECK (presets.getNumFactory() >= 10);
    for (int i = 0; i < presets.getNumFactory(); ++i)
    {
        presets.loadPreset (i);
        const auto out = rig.run (ofxtest::concat ({ ofxtest::noise (samples (0.3), 0.5f, (unsigned) i), ofxtest::silence (samples (1.0)) }));
        OFX_CHECK (ofxtest::isBounded (out.l, 8.0f) && ofxtest::isBounded (out.r, 8.0f));
    }
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency_is_zero)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig& rig) { rig.set (ids::wetDry, 0.0f); });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::reverb::ReverbProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::reverb::ReverbProcessor>(); }

// ---------------------------------------------------------------------------- bloom and vintage digital
OFX_TEST (bloom_swells_then_decays_and_is_linear)
{
    Rig rig;
    wetOnly (rig);
    rig.set (ids::algorithm, (float) kBloom);
    rig.set (ids::decay, 3.0f); // window 1.05 s
    const auto h = impulseResponse (rig, 9.0, 100);
    auto level = [&h] (double from) { return ofxtest::rmsLinear (h, (size_t) samples (from), (size_t) samples (from + 0.15)); };
    std::printf ("    bloom: rms %.5f at 0.1 s, %.5f at 1 s, %.5f at 4 s\n", level (0.1), level (1.0), level (4.0));
    OFX_CHECK (level (1.0) > 2.0 * level (0.1) && level (4.0) < 0.5 * level (1.0));
    const Signal after (h.begin() + samples (1.3), h.end());
    const double measured = rt60 (bandpass (after, 1000.0));
    std::printf ("    bloom 3 s: RT60 after the swell %.2f s\n", measured);
    OFX_CHECK (measured > 3.0 * 0.8 && measured < 3.0 * 1.25);

    // a second note adds up with the first: nothing is retriggered or ducked
    auto run = [] (bool first, bool second)
    {
        Rig r;
        wetOnly (r);
        r.set (ids::algorithm, (float) kBloom);
        r.set (ids::modDepth, 0.0f);
        r.set ("analog", 0.0f);
        Signal in ((size_t) samples (3.0), 0.0f);
        if (first)
            in[100] = 0.5f;
        if (second)
            in[(size_t) samples (0.4)] = 0.5f;
        return r.run (in, 480).l;
    };
    const auto a = run (true, false), b = run (false, true), both = run (true, true);
    double worst = 0.0;
    for (size_t i = 0; i < both.size(); ++i)
        worst = std::max (worst, std::abs ((double) both[i] - a[i] - b[i]));
    OFX_CHECK (worst < 2.0e-3);
}

OFX_TEST (vintage_digital_is_band_limited_and_silent_on_silence)
{
    // energy of the tail above 12 kHz (noise in, fourth-order high-pass on the output)
    auto top = [] (int algorithm)
    {
        Rig rig;
        wetOnly (rig);
        rig.set (ids::algorithm, (float) algorithm);
        auto out = rig.run (ofxtest::noise (samples (2.0), 0.3f, 9), 480).l;
        ofx::dsp::SvfFilter a, b;
        for (auto* f : { &a, &b })
        {
            f->prepare (sampleRate());
            f->set (ofx::dsp::SvfFilter::Mode::HighPass, 12000.0, 0.7071);
        }
        for (auto& v : out)
            v = (float) b.process (a.process (v));
        return ofxtest::rmsLinear (out, (size_t) samples (1.0), out.size());
    };
    const double hall = top (kHall), vintage = top (kVintageDigital);
    std::printf ("    above 12 kHz: hall %.6f, vintage %.6f\n", hall, vintage);
    OFX_CHECK (vintage < 0.15 * hall);

    Rig quiet;
    wetOnly (quiet);
    quiet.set (ids::algorithm, (float) kVintageDigital);
    quiet.set ("analog", 0.0f);
    const auto none = quiet.run (ofxtest::silence (samples (1.0)), 480);
    OFX_CHECK (ofxtest::peakLinear (none.l, 0, none.l.size()) == 0.0);
}
