// Tests of Officina Preamp (see plugins/Preamp/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/Biquad.h>
#include <ofx/test/ProcessorTests.h>

#include <PreampDsp.h>
#include <PreampIds.h>
#include <PreampProcessor.h>

using namespace ofx::preamp;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = PreampProcessor;

const char* const kStyleNames[kNumStyles] = { "British", "Tape", "American", "Clipper", "German" };
const char* const kQualityNames[kNumQualities] = { "1x", "2x", "4x" };

/** Quiet default: drift 0 so that results do not depend on the random instance seed. */
void configure (Rig<Plugin>& rig, int style, double color, double drift = 0.0, int quality = kQuality2x)
{
    rig.set (ids::style, (float) style);
    rig.set (ids::color, (float) color);
    rig.set (ids::drift, (float) drift);
    rig.set (ids::quality, (float) quality);
}

Signal slice (const Signal& s, size_t from, size_t to)
{
    Signal r;
    r.reserve (to - from);
    for (size_t i = from; i < to; ++i)
        r.push_back (s[i]);
    return r;
}

size_t tailStart (const Signal& s, double seconds)
{
    return s.size() - (size_t) ofxtest::samples (seconds);
}

/** Level change of a steady tone in dB (RMS of the last 0.3 s, which holds a whole number of cycles). */
double toneGainDb (const Signal& out, const Signal& in)
{
    const size_t from = tailStart (out, 0.3);
    return ofxtest::rmsDb (out, from) - ofxtest::rmsDb (in, from);
}

/** Pink noise (economy filter of white noise) scaled to the given RMS level in dBFS. */
Signal pinkNoise (int n, double rmsDb, unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> d (-1.0, 1.0);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    Signal s ((size_t) n);
    for (auto& v : s)
    {
        const double w = d (rng);
        b0 = 0.99886 * b0 + w * 0.0555179;
        b1 = 0.99332 * b1 + w * 0.0750759;
        b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856;
        b4 = 0.55000 * b4 + w * 0.5329522;
        b5 = -0.7616 * b5 - w * 0.0168980;
        v = (float) (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362);
        b6 = w * 0.115926;
    }
    const double scale = ofxtest::fromDb (rmsDb) / std::max (1.0e-9, ofxtest::rmsLinear (s));
    for (auto& v : s)
        v = (float) (v * scale);
    return s;
}

/** Amplitude of harmonic `k` of `f0` in the last `cycles` whole cycles (coherent correlation). */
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

struct Thd
{
    double thd = 0.0, a2 = 0.0, a3 = 0.0; ///< percent of the fundamental
};

Thd measureThd (int style, double color, double levelDb)
{
    Rig<Plugin> rig;
    configure (rig, style, color);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, levelDb));
    const double a1 = harmonicAmp (out.l, 1000.0, 1, 400);
    double rest = 0.0, a2 = 0.0, a3 = 0.0;
    for (int k = 2; k <= 8; ++k)
    {
        const double a = harmonicAmp (out.l, 1000.0, k, 400);
        if (k == 2)
            a2 = a;
        else if (k == 3)
            a3 = a;
        rest += a * a;
    }
    Thd t;
    t.thd = std::sqrt (rest) / a1 * 100.0;
    t.a2 = a2 / a1 * 100.0;
    t.a3 = a3 / a1 * 100.0;
    return t;
}

double maxStepFrom (const Signal& s, size_t from)
{
    double m = 0.0;
    for (size_t i = from + 1; i < s.size(); ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}

/** Combined RMS of both channels over the last `seconds`, in dB. */
double stereoRmsDb (const Signal& l, const Signal& r, double seconds)
{
    const size_t from = tailStart (l, seconds);
    const double a = ofxtest::rmsLinear (l, from), b = ofxtest::rmsLinear (r, from);
    return ofxtest::toDb (std::sqrt (0.5 * (a * a + b * b)));
}

juce::MemoryBlock saveState (Rig<Plugin>& rig)
{
    juce::MemoryBlock block;
    rig.proc.getStateInformation (block);
    return block;
}
} // namespace

// ---------------------------------------------------------------------------------------------- curves
OFX_TEST (curves_are_zero_at_zero_monotonic_and_bounded)
{
    const double slopes[kNumStyles] = { 1.875, 1.7 * 1.0690509975012925, 1.875, 1.875, 0.75 * 1.875 + 0.25 };
    for (int style = 0; style < kNumStyles; ++style)
    {
        OFX_CHECK (shapeFor (style, 0.0) == 0.0);
        double prev = shapeFor (style, -3.0);
        bool monotonic = true, bounded = true;
        for (int i = -2999; i <= 3000; ++i)
        {
            const double v = shapeFor (style, (double) i * 0.001);
            monotonic = monotonic && v >= prev - 1.0e-12;
            bounded = bounded && std::abs (v) <= 1.0691;
            prev = v;
        }
        OFX_CHECK (monotonic);
        OFX_CHECK (bounded);
        OFX_CHECK_NEAR (shapeFor (style, 1.0e-6) / 1.0e-6, slopes[style], 1.0e-3);
        OFX_CHECK (shapeFor (style, 2.0) <= 1.0691 && shapeFor (style, -2.0) >= -1.0691);
    }
    // the symmetric curves are odd, the Low Warm one has a second harmonic source
    OFX_CHECK_NEAR (shapeMidForward (0.4), -shapeMidForward (-0.4), 1.0e-12);
    OFX_CHECK (std::abs (shapeLowWarm (0.4) + shapeLowWarm (-0.4)) > 0.01);
    // the clipper is continuous in value and slope at both ends of its knee
    OFX_CHECK_NEAR (shapeClipper (0.9 / 1.875 + 1.0e-9), shapeClipper (0.9 / 1.875 - 1.0e-9), 1.0e-6);
    OFX_CHECK_NEAR (shapeClipper (1.1 / 1.875 + 1.0e-9), 1.0, 1.0e-6);
    OFX_CHECK_NEAR (shapeClipper (1.1 / 1.875 - 1.0e-9), 1.0, 1.0e-6);
}

OFX_TEST (weighting_filters_have_exact_inverses)
{
    std::mt19937 rng (5);
    std::uniform_real_distribution<double> d (-1.0, 1.0);
    for (int style = 0; style < kNumStyles; ++style)
    {
        const auto& def = styleDef (style);
        if (! def.hasPre)
            continue;
        const auto c = ofx::dsp::makeBiquadCoeffs (def.preType, ofxtest::sampleRate(), def.preFreq, def.preQ, def.preGainDb);
        ofx::dsp::Biquad pre, post;
        pre.setCoeffs (c);
        post.setCoeffs (invertCoeffs (c));
        double worst = 0.0;
        for (int i = 0; i < 20000; ++i)
        {
            const double x = d (rng);
            worst = std::max (worst, std::abs (post.process (pre.process (x)) - x));
        }
        std::printf ("    %s: inverse error %.2e\n", kStyleNames[style], worst);
        OFX_CHECK (worst < 1.0e-9);
    }
}

// ---------------------------------------------------------------------------------------------- 1: exact delay at colour 0
OFX_TEST (colour_zero_is_an_exact_delay_for_every_style_and_quality)
{
    const auto in = ofxtest::noise (ofxtest::samples (0.8), 0.5f, 11);
    const size_t from = (size_t) ofxtest::samples (0.3);
    double worst = -300.0;
    for (int q = 0; q < kNumQualities; ++q)
        for (int style = 0; style < kNumStyles; ++style)
        {
            Rig<Plugin> rig;
            configure (rig, style, 0.0, 25.0, q); // drift 25 must not disturb the null
            const size_t lat = (size_t) rig.proc.getLatencySamples();
            const auto out = rig.run (in, in, nullptr, nullptr, 333);
            const double db = ofxtest::nullDb (slice (out.l, from, out.l.size()), slice (in, from - lat, in.size() - lat));
            const double dbR = ofxtest::nullDb (slice (out.r, from, out.r.size()), slice (in, from - lat, in.size() - lat));
            worst = std::max (worst, std::max (db, dbR));
            OFX_CHECK (db < -100.0 && dbR < -100.0);
        }
    std::printf("    worst null vs delayed input: %.1f dB\n", worst);
}

OFX_TEST (colour_zero_with_full_drift_is_still_transparent)
{
    const auto in = ofxtest::noise (ofxtest::samples (0.8), 0.5f, 12);
    Rig<Plugin> rig;
    configure (rig, kLowWarm, 0.0, 100.0);
    const size_t lat = (size_t) rig.proc.getLatencySamples();
    const size_t from = (size_t) ofxtest::samples (0.3);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::nullDb (slice (out.l, from, out.l.size()), slice (in, from - lat, in.size() - lat)) < -100.0);
}

// ---------------------------------------------------------------------------------------------- 2: small-signal gain
OFX_TEST (small_signal_gain_follows_the_curve_slope)
{
    const double expected[kNumStyles] = { 5.46, 5.2, 5.46, 5.46, 4.4 };
    const auto in = ofxtest::sine (ofxtest::samples (1.2), 1000.0, -50.0);
    for (int style = 0; style < kNumStyles; ++style)
    {
        Rig<Plugin> rig;
        configure (rig, style, 100.0);
        const double g = toneGainDb (rig.run (in).l, in);
        std::printf ("    %s at colour 100: %+.2f dB (expected about %+.2f)\n", kStyleNames[style], g, expected[style]);
        OFX_CHECK_NEAR (g, expected[style], 1.0);
    }
    Rig<Plugin> rig;
    configure (rig, kMidForward, 50.0);
    const double half = toneGainDb (rig.run (in).l, in);
    std::printf ("    Mid Forward at colour 50: %+.2f dB\n", half);
    OFX_CHECK_NEAR (half, 3.2, 0.8);
}

OFX_TEST (colour_path_is_aligned_up_to_the_treble)
{
    // Clipper has no filters: its small-signal response must be flat at every quality.
    for (int q = 0; q < 3; ++q)
    {
        Rig<Plugin> rig;
        configure (rig, kClipper, 100.0);
        rig.set (ids::quality, (float) q);
        auto gain = [&] (double hz)
        {
            const auto in = ofxtest::sine (ofxtest::samples (1.2), hz, -50.0);
            return toneGainDb (rig.run (in).l, in);
        };
        const double ref = gain (1000.0), a = gain (8000.0) - ref, b = gain (12000.0) - ref, c = gain (16000.0) - ref;
        std::printf ("    quality %dx: 8 kHz %+.3f, 12 kHz %+.3f, 16 kHz %+.3f dB\n", 1 << q, a, b, c);
        OFX_CHECK (std::abs (a) < 0.1 && std::abs (b) < 0.1 && std::abs (c) < 0.2);
    }
}

// ---------------------------------------------------------------------------------------------- 3: no level jump at full scale
OFX_TEST (full_scale_sine_peaks_stay_close_to_the_input)
{
    const auto in = ofxtest::sine (ofxtest::samples (1.0), 1000.0, 0.0);
    for (int style = 0; style < kNumStyles; ++style)
        for (double color : { 50.0, 100.0 })
        {
            Rig<Plugin> rig;
            configure (rig, style, color);
            const auto out = rig.run (in);
            const double rise = ofxtest::peakDbTail (out.l, 0.3) - ofxtest::peakDbTail (in, 0.3);
            std::printf ("    %s at colour %.0f: output peak %+.2f dB re input\n", kStyleNames[style], color, rise);
            OFX_CHECK (rise <= 1.0);
        }
}

// ---------------------------------------------------------------------------------------------- 4: density
OFX_TEST (colour_raises_the_density_of_peak_limited_pink_noise)
{
    const int n = ofxtest::samples (5.0);
    Signal in = pinkNoise (n, -12.0, 1);
    for (auto& v : in)
        v = std::max (-1.0f, std::min (1.0f, v)); // peaks limited to 0 dBFS
    const double inRms = ofxtest::rmsDb (in, tailStart (in, 3.0));
    for (int style = 0; style < kNumStyles; ++style)
    {
        double previous = -1.0;
        double rise[5] = {};
        int idx = 0;
        for (double color : { 0.0, 25.0, 50.0, 75.0, 100.0 })
        {
            Rig<Plugin> rig;
            configure (rig, style, color);
            const auto out = rig.run (in, in, nullptr, nullptr, 512);
            rise[idx] = ofxtest::rmsDb (out.l, tailStart (out.l, 3.0)) - inRms;
            OFX_CHECK (rise[idx] > previous);
            previous = rise[idx];
            ++idx;
        }
        std::printf ("    %s: RMS change %+.2f %+.2f %+.2f %+.2f %+.2f dB at colour 0/25/50/75/100\n", kStyleNames[style],
                     rise[0], rise[1], rise[2], rise[3], rise[4]);
        OFX_CHECK (std::abs (rise[0]) < 0.05);
        OFX_CHECK (rise[2] >= 1.5 && rise[2] <= 4.0);
        OFX_CHECK (rise[4] >= 3.0 && rise[4] <= 6.5);
    }
}

// ---------------------------------------------------------------------------------------------- 5: harmonics
OFX_TEST (harmonic_distortion_rises_with_colour)
{
    for (int style = 0; style < kNumStyles; ++style)
    {
        if (style == kClipper)
            continue;
        double previous = -1.0;
        for (double color : { 0.0, 25.0, 50.0, 75.0, 100.0 })
        {
            const auto t = measureThd (style, color, -12.0);
            std::printf ("    %s at colour %.0f, -12 dBFS: THD %.3f %% (2nd %.3f %%, 3rd %.3f %%)\n", kStyleNames[style], color,
                         t.thd, t.a2, t.a3);
            OFX_CHECK (t.thd > previous);
            previous = t.thd;
        }
    }
}

OFX_TEST (clipper_is_clean_below_its_knee)
{
    const auto t = measureThd (kClipper, 50.0, -20.0);
    std::printf ("    Clipper at colour 50, -20 dBFS: THD %.4f %%\n", t.thd);
    OFX_CHECK (t.thd < 0.1);
}

OFX_TEST (harmonic_character_of_the_styles)
{
    // 2nd / 3rd: the 2nd harmonic of the Low Warm curve is in proportion to the level squared, the 3rd to the cube,
    // so the ratio is only above 2 at moderate levels (about 1.3 at -12 dBFS, about 3.7 at -20 dBFS)
    const auto lowWarm20 = measureThd (kLowWarm, 100.0, -20.0);
    const auto lowWarm12 = measureThd (kLowWarm, 100.0, -12.0);
    std::printf ("    Low Warm 2nd/3rd: %.2f at -20 dBFS, %.2f at -12 dBFS\n", lowWarm20.a2 / lowWarm20.a3, lowWarm12.a2 / lowWarm12.a3);
    OFX_CHECK (lowWarm20.a2 > 2.0 * lowWarm20.a3);
    OFX_CHECK (lowWarm12.a2 > 1.1 * lowWarm12.a3);

    const auto midForward = measureThd (kMidForward, 100.0, -12.0);
    std::printf ("    Mid Forward 3rd/2nd: %.3f %% / %.5f %%\n", midForward.a3, midForward.a2);
    OFX_CHECK (midForward.a3 > 5.0 * midForward.a2);
}

// ---------------------------------------------------------------------------------------------- 6: styles differ
OFX_TEST (styles_are_distinguishable)
{
    struct Features
    {
        double harm[2] = {};
        double eq[6] = {};
    };
    Features f[kNumStyles];
    for (int style = 0; style < kNumStyles; ++style)
    {
        Rig<Plugin> rig;
        configure (rig, style, 100.0);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -9.0));
        const double a1 = harmonicAmp (out.l, 1000.0, 1, 400);
        for (int k = 2; k <= 3; ++k)
            f[style].harm[k - 2] = std::max (-80.0, ofxtest::toDb (harmonicAmp (out.l, 1000.0, k, 400) / a1));

        int slot = 0;
        for (double level : { -30.0, -3.0 })
        {
            double g[4];
            int j = 0;
            for (double hz : { 60.0, 1000.0, 3000.0, 12000.0 })
            {
                const auto in = ofxtest::sine (ofxtest::samples (0.8), hz, level);
                g[j++] = toneGainDb (rig.run (in).l, in);
            }
            f[style].eq[slot++] = g[0] - g[1];
            f[style].eq[slot++] = g[2] - g[1];
            f[style].eq[slot++] = g[3] - g[1];
        }
        std::printf ("    %s: 2nd %.1f dBc, 3rd %.1f dBc; EQ -30 dBFS %+.2f %+.2f %+.2f, -3 dBFS %+.2f %+.2f %+.2f dB\n",
                     kStyleNames[style], f[style].harm[0], f[style].harm[1], f[style].eq[0], f[style].eq[1], f[style].eq[2],
                     f[style].eq[3], f[style].eq[4], f[style].eq[5]);
    }
    for (int a = 0; a < kNumStyles; ++a)
        for (int b = a + 1; b < kNumStyles; ++b)
        {
            double dh = 0.0, de = 0.0;
            for (int i = 0; i < 2; ++i)
                dh = std::max (dh, std::abs (f[a].harm[i] - f[b].harm[i]));
            for (int i = 0; i < 6; ++i)
                de = std::max (de, std::abs (f[a].eq[i] - f[b].eq[i]));
            std::printf ("    %s vs %s: harmonic difference %.1f dB, EQ difference %.2f dB\n", kStyleNames[a], kStyleNames[b], dh, de);
            OFX_CHECK (dh >= 6.0 || de >= 1.0);
        }
}

// ---------------------------------------------------------------------------------------------- 7: high-pass
OFX_TEST (high_pass_cuts_the_lows_and_off_is_exact)
{
    auto gainAt = [] (double hz, float setting)
    {
        Rig<Plugin> rig;
        configure (rig, kMidForward, 0.0);
        rig.set (ids::highPass, setting);
        const auto in = ofxtest::sine (ofxtest::samples (1.5), hz, -20.0);
        return toneGainDb (rig.run (in).l, in);
    };
    const double low = gainAt (50.0, 100.0f), mid = gainAt (1000.0, 100.0f);
    std::printf ("    high-pass 100 Hz: 50 Hz %+.2f dB, 1 kHz %+.3f dB\n", low, mid);
    OFX_CHECK (low <= -10.0);
    OFX_CHECK_NEAR (mid, 0.0, 0.2);

    for (float setting : { 15.0f, 19.5f })
    {
        Rig<Plugin> rig;
        configure (rig, kLowWarm, 0.0);
        rig.set (ids::highPass, setting);
        const auto in = ofxtest::noise (ofxtest::samples (0.8), 0.5f, 3);
        const auto out = rig.run (in);
        const size_t lat = (size_t) rig.proc.getLatencySamples();
        const size_t from = (size_t) ofxtest::samples (0.3);
        double maxDiff = 0.0;
        for (size_t i = from; i < in.size(); ++i)
            maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - lat]));
        OFX_CHECK (maxDiff <= ofxtest::kSampleTolerance && "high-pass Off must not change the signal");
    }
}

OFX_TEST (high_pass_text_and_range)
{
    Rig<Plugin> rig;
    auto* p = rig.proc.getState().getParameter (ids::highPass);
    OFX_CHECK (p != nullptr);
    if (p == nullptr)
        return;
    OFX_CHECK (p->getText (p->convertTo0to1 (15.0f), 32) == "Off");
    OFX_CHECK (p->getText (p->convertTo0to1 (19.9f), 32) == "Off");
    OFX_CHECK (p->getText (p->convertTo0to1 (100.0f), 32).containsIgnoreCase ("Hz"));
    OFX_CHECK (std::abs (p->getValueForText ("Off")) < 1.0e-6f);
}

OFX_TEST (high_pass_switching_does_not_click)
{
    const int n = ofxtest::samples (0.9), seg = n / 3;
    const auto in = ofxtest::sine (n, 300.0, -12.0);
    const double natural = maxStepFrom (in, 0);
    Rig<Plugin> rig;
    configure (rig, kLowWarm, 0.0);
    auto part = [&] (int a, int b) { return slice (in, (size_t) a, (size_t) b); };
    const auto o1 = rig.run (part (0, seg));
    rig.set (ids::highPass, 200.0f);
    const auto o2 = rig.run (part (seg, 2 * seg));
    rig.set (ids::highPass, 15.0f);
    const auto o3 = rig.run (part (2 * seg, n));
    const auto out = ofxtest::concat ({ o1.l, o2.l, o3.l });
    OFX_CHECK (maxStepFrom (out, (size_t) ofxtest::samples (0.1)) < natural * 1.5 + 0.003);
}

// ---------------------------------------------------------------------------------------------- 8: match level
OFX_TEST (match_level_restores_the_loudness)
{
    const int n = ofxtest::samples (8.0);
    const auto inL = pinkNoise (n, -24.0, 1), inR = pinkNoise (n, -24.0, 2);
    const double inDb = stereoRmsDb (inL, inR, 3.0);
    for (int style = 0; style < kNumStyles; ++style)
    {
        Rig<Plugin> rig;
        configure (rig, style, 100.0);
        rig.set (ids::input, 12.0f);
        rig.set (ids::matchLevel, 1.0f);
        const auto out = rig.run (inL, inR, nullptr, nullptr, 512);
        const double diff = stereoRmsDb (out.l, out.r, 3.0) - inDb;
        std::printf ("    %s: output - input = %+.2f dB with Match on\n", kStyleNames[style], diff);
        OFX_CHECK (std::abs (diff) <= 0.7);
    }
    Rig<Plugin> plain;
    configure (plain, kMidForward, 100.0);
    plain.set (ids::input, 12.0f);
    const auto out = plain.run (inL, inR, nullptr, nullptr, 512);
    const double off = stereoRmsDb (out.l, out.r, 3.0) - inDb;
    std::printf ("    Match off: output - input = %+.2f dB\n", off);
    OFX_CHECK (off > 10.0);
}

OFX_TEST (match_level_goes_back_to_unity_when_switched_off)
{
    const int n = ofxtest::samples (1.5);
    const auto in = ofxtest::sine (n, 1000.0, -30.0);
    Rig<Plugin> rig;
    configure (rig, kMidForward, 0.0);
    rig.set (ids::input, 12.0f);
    rig.set (ids::matchLevel, 1.0f);
    rig.run (in);
    rig.set (ids::matchLevel, 0.0f);
    const auto out = rig.run (in);
    OFX_CHECK_NEAR (toneGainDb (out.l, in), 12.0, 0.05);
}

// ---------------------------------------------------------------------------------------------- 9: drift
OFX_TEST (drift_seeds_differ_and_state_restores_them)
{
    const auto in = ofxtest::noise (ofxtest::samples (0.8), 0.3f, 8);
    const size_t from = (size_t) ofxtest::samples (0.4);

    Rig<Plugin> a, b;
    configure (a, kMidForward, 50.0, 100.0);
    configure (b, kMidForward, 50.0, 100.0);
    a.proc.setDriftSeed (0x1234u);
    b.proc.setDriftSeed (0x9abcu);
    const auto oa = a.run (in), ob = b.run (in);
    const double different = ofxtest::nullDb (slice (oa.l, from, oa.l.size()), slice (ob.l, from, ob.l.size()));
    std::printf ("    two seeds at drift 100: difference %.1f dB\n", different);
    OFX_CHECK (different > -60.0);

    // the same saved state gives the same output
    Rig<Plugin> c, d;
    configure (c, kTape, 80.0, 60.0, kQuality4x);
    c.set (ids::highPass, 90.0f);
    const auto block = saveState (c);
    d.proc.setStateInformation (block.getData(), (int) block.getSize());
    OFX_CHECK (d.proc.getDriftSeed() == c.proc.getDriftSeed());
    const auto oc = c.run (in), od = d.run (in);
    const double same = ofxtest::nullDb (slice (oc.l, from, oc.l.size()), slice (od.l, from, od.l.size()));
    const double sameR = ofxtest::nullDb (slice (oc.r, from, oc.r.size()), slice (od.r, from, od.r.size()));
    std::printf ("    state transfer: difference %.1f dB\n", std::max (same, sameR));
    OFX_CHECK (same < -100.0 && sameR < -100.0);
}

OFX_TEST (drift_seed_survives_presets_and_foreign_states)
{
    Rig<Plugin> rig;
    const auto seed = rig.proc.getDriftSeed();
    auto& presets = rig.proc.getPresets();
    for (int i = 0; i < presets.getNumFactory(); ++i)
    {
        OFX_CHECK (presets.loadPreset (i));
        OFX_CHECK (rig.proc.getDriftSeed() == seed);
        OFX_CHECK ((juce::int64) rig.proc.getState().state.getProperty (kDriftSeedProperty) == (juce::int64) seed);
    }

    // a state without a seed (foreign or damaged) leaves the instance's own seed in place
    const auto saved = saveState (rig);
    auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
    OFX_CHECK (xml != nullptr);
    if (xml == nullptr)
        return;
    xml->removeAttribute (kDriftSeedProperty);
    juce::MemoryBlock stripped;
    juce::AudioProcessor::copyXmlToBinary (*xml, stripped);
    Rig<Plugin> other;
    const auto own = other.proc.getDriftSeed();
    other.proc.setStateInformation (stripped.getData(), (int) stripped.getSize());
    OFX_CHECK (other.proc.getDriftSeed() == own);
    OFX_CHECK ((juce::int64) other.proc.getState().state.getProperty (kDriftSeedProperty) == (juce::int64) own);
}

OFX_TEST (drift_differences_between_channels_are_small)
{
    const auto in = ofxtest::sine (ofxtest::samples (1.2), 1000.0, -30.0);
    double worst = 0.0;
    for (std::uint32_t seed = 1; seed <= 24; ++seed)
    {
        Rig<Plugin> rig;
        configure (rig, kMidForward, 50.0, 100.0);
        rig.proc.setDriftSeed (seed);
        const auto out = rig.run (in);
        worst = std::max (worst, std::abs (toneGainDb (out.l, in) - toneGainDb (out.r, in)));
    }
    std::printf ("    largest L/R gain difference over 24 seeds at drift 100: %.2f dB\n", worst);
    OFX_CHECK (worst > 0.05 && "drift must do something");
    // two channel gains of +-0.4 dB plus the +-8 % colour amount: about 1.25 dB in the worst case
    OFX_CHECK (worst <= 1.3);

    Rig<Plugin> flat;
    configure (flat, kMidForward, 50.0, 0.0);
    const auto out = flat.run (in);
    OFX_CHECK (std::abs (toneGainDb (out.l, in) - toneGainDb (out.r, in)) < 1.0e-3);
}

// ---------------------------------------------------------------------------------------------- 10: clicks
OFX_TEST (style_and_colour_jumps_do_not_click)
{
    const int seg = ofxtest::samples (0.25);
    const auto in = ofxtest::sine (seg * 9, 200.0, -12.0);
    const double natural = maxStepFrom (in, 0);
    const struct
    {
        int style;
        double color;
    } steps[9] = { { kMidForward, 0.0 }, { kMidForward, 100.0 }, { kBrightFirm, 100.0 }, { kTape, 100.0 }, { kLowWarm, 100.0 },
                   { kClipper, 100.0 }, { kMidForward, 100.0 }, { kMidForward, 0.0 }, { kTape, 70.0 } };
    Rig<Plugin> rig;
    configure (rig, kMidForward, 0.0);
    Signal out;
    for (int s = 0; s < 9; ++s)
    {
        rig.set (ids::style, (float) steps[s].style);
        rig.set (ids::color, (float) steps[s].color);
        const auto part = rig.run (slice (in, (size_t) (s * seg), (size_t) ((s + 1) * seg)));
        out.insert (out.end(), part.l.begin(), part.l.end());
    }
    const double worst = maxStepFrom (out, (size_t) ofxtest::samples (0.1));
    std::printf ("    largest step %.5f, input %.5f (x%.2f)\n", worst, natural, worst / natural);
    // colour 100 lifts the level by up to about 2.1 times (small-signal gain plus voicing)
    OFX_CHECK (worst < natural * 2.4 + 0.002);
}

OFX_TEST (colour_ramps_while_the_oversampler_drains)
{
    // colour 100 -> 0 -> 100 in quick succession: the idle state must not leave a click behind
    const int seg = ofxtest::samples (0.2);
    const auto in = ofxtest::sine (seg * 6, 150.0, -12.0);
    const double natural = maxStepFrom (in, 0);
    Rig<Plugin> rig;
    configure (rig, kLowWarm, 100.0);
    Signal out;
    const double colours[6] = { 100.0, 0.0, 100.0, 0.0, 0.0, 100.0 };
    for (int s = 0; s < 6; ++s)
    {
        rig.set (ids::color, (float) colours[s]);
        const auto part = rig.run (slice (in, (size_t) (s * seg), (size_t) ((s + 1) * seg)), 77);
        out.insert (out.end(), part.l.begin(), part.l.end());
    }
    OFX_CHECK (maxStepFrom (out, (size_t) ofxtest::samples (0.1)) < natural * 2.4 + 0.002);
}

// ---------------------------------------------------------------------------------------------- 11: aliasing
OFX_TEST (no_audible_aliasing_at_4x)
{
    Rig<Plugin> rig;
    configure (rig, kMidForward, 100.0, 0.0, kQuality4x);
    const double f0 = 6000.0;
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.0), f0, -6.0));
    const double fs = ofxtest::sampleRate();
    const int cycles = 2000;
    const size_t len = (size_t) std::llround (cycles * fs / f0);
    const size_t start = out.l.size() - len;
    double mean = 0.0, total = 0.0;
    for (size_t i = 0; i < len; ++i)
        mean += out.l[start + i];
    mean /= (double) len;
    for (size_t i = 0; i < len; ++i)
        total += (out.l[start + i] - mean) * (out.l[start + i] - mean);
    total /= (double) len;
    const int maxK = (int) std::floor (0.5 * fs / f0 - 1.0e-6);
    double harmonics = 0.0, fundamental = 0.0;
    for (int k = 1; k <= maxK; ++k)
    {
        const double a = harmonicAmp (out.l, f0, k, cycles);
        harmonics += 0.5 * a * a;
        if (k == 1)
            fundamental = 0.5 * a * a;
    }
    const double residual = std::max (total - harmonics, 1.0e-30);
    const double db = 10.0 * std::log10 (residual / fundamental);
    std::printf ("    non-harmonic products at 4x: %.1f dBc\n", db);
    OFX_CHECK (db < -60.0);
}

// ---------------------------------------------------------------------------------------------- 12: quality and latency
OFX_TEST (quality_changes_the_reported_latency)
{
    Rig<Plugin> rig;
    int lat[kNumQualities] = {};
    for (int q = 0; q < kNumQualities; ++q)
    {
        rig.set (ids::quality, (float) q);
        lat[q] = rig.proc.getLatencySamples();
        OFX_CHECK (lat[q] == rig.proc.getLatencyFor (q));
    }
    std::printf ("    latency: 1x %d, 2x %d, 4x %d samples\n", lat[0], lat[1], lat[2]);
    OFX_CHECK (lat[kQuality1x] == 0);
    OFX_CHECK (lat[kQuality2x] > 0);
    OFX_CHECK (lat[kQuality4x] >= lat[kQuality2x]);

    // switching while audio runs: finite, bounded, and the latency follows
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.3f, 6);
    for (int q : { kQuality4x, kQuality1x, kQuality2x, kQuality4x })
    {
        rig.set (ids::quality, (float) q);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::isBounded (out.l, 17.0f) && ofxtest::isBounded (out.r, 17.0f));
        OFX_CHECK (rig.proc.getLatencySamples() == rig.proc.getLatencyFor (q));
    }
}

OFX_TEST (latency_matches_the_impulse_at_every_quality)
{
    for (int q = 0; q < kNumQualities; ++q)
    {
        std::printf ("    quality %s\n", kQualityNames[q]);
        ofxtest::checkLatencyMatchesImpulse<Plugin> (
            [q] (Rig<Plugin>& r)
            {
                configure (r, kMidForward, 0.0, 25.0, q);
                r.run (ofxtest::silence (ofxtest::samples (0.4))); // let the quality switch finish
            });
    }
}

// ---------------------------------------------------------------------------------------------- misc
OFX_TEST (output_is_limited_for_safety)
{
    Rig<Plugin> rig;
    configure (rig, kMidForward, 100.0);
    rig.set (ids::input, 24.0f);
    rig.set (ids::output, 24.0f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (0.5), 1.0f, 3));
    OFX_CHECK (ofxtest::peakLinear (out.l) <= 16.0 && ofxtest::peakLinear (out.r) <= 16.0);
    OFX_CHECK (ofxtest::isBounded (out.l, 17.0f));
}

OFX_TEST (input_and_output_gain)
{
    const auto in = ofxtest::sine (ofxtest::samples (1.0), 1000.0, -30.0);
    Rig<Plugin> rig;
    configure (rig, kMidForward, 0.0);
    rig.set (ids::input, 6.0f);
    rig.set (ids::output, -10.0f);
    OFX_CHECK_NEAR (toneGainDb (rig.run (in).l, in), -4.0, 0.02);
}

OFX_TEST (output_does_not_depend_on_block_size)
{
    const auto in = ofxtest::noise (ofxtest::samples (1.5), 0.3f, 21);
    Rig<Plugin> a, b;
    for (auto* r : { &a, &b })
    {
        configure (*r, kLowWarm, 70.0, 40.0);
        r->set (ids::highPass, 80.0f);
    }
    a.proc.setDriftSeed (77u);
    b.proc.setDriftSeed (77u);
    const auto outA = a.run (in, in, nullptr, nullptr, 64);
    const auto outB = b.run (in, in, nullptr, nullptr, 512);
    const size_t from = (size_t) ofxtest::samples (1.0);
    const double db = ofxtest::nullDb (slice (outA.l, from, outA.l.size()), slice (outB.l, from, outB.l.size()));
    std::printf ("    block 64 vs 512: %.1f dB\n", db);
    OFX_CHECK (db < -90.0);
}

OFX_TEST (defaults)
{
    Rig<Plugin> rig;
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::style), (float) kMidForward));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::quality), (float) kQuality2x));
    OFX_CHECK_NEAR (rig.get (ids::color), 50.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::drift), 25.0, 1.0e-4);
    OFX_CHECK (rig.get (ids::highPass) < kHighPassOffBelow);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::matchLevel), 0.0f));
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_with_drift_high_pass_and_match)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono",
                                      [] (Rig<Plugin>& rig)
                                      {
                                          configure (rig, kLowWarm, 90.0, 100.0);
                                          rig.set (ids::highPass, 100.0f);
                                          rig.set (ids::matchLevel, 1.0f);
                                      });
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (processing_cost_information)
{
    // Only printed: this plugin is meant for every track.
    const auto in = ofxtest::noise (ofxtest::samples (4.0), 0.3f, 5);
    for (int q = 0; q < 3; ++q)
    {
        Rig<Plugin> rig;
        rig.set (ids::quality, (float) q);
        const double start = juce::Time::getMillisecondCounterHiRes();
        rig.run (in);
        std::printf ("    quality %dx: %.2f %% of one core\n", 1 << q, (juce::Time::getMillisecondCounterHiRes() - start) / 40.0);
    }
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
// same drift seed in every rig: instances differ by design
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::preamp::PreampProcessor> ([] (auto& r) { r.proc.setDriftSeed (0x1234u); }); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::preamp::PreampProcessor> ([] (auto& r) { r.proc.setDriftSeed (0x1234u); }); }
