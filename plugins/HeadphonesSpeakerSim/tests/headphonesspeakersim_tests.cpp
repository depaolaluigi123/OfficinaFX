// Tests of Officina Headphones Speaker Sim (see plugins/HeadphonesSpeakerSim/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <HeadphonesSpeakerSimDsp.h>
#include <HeadphonesSpeakerSimIds.h>
#include <HeadphonesSpeakerSimProcessor.h>

using namespace ofx::headphonesspeakersim;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = HeadphonesSpeakerSimProcessor;

constexpr double kPi = 3.14159265358979323846;

void setup (Rig<Plugin>& rig, double angle, double room = 0.0, double distance = 1.5, double head = 8.75)
{
    rig.set (ids::angle, (float) angle);
    rig.set (ids::room, (float) room);
    rig.set (ids::distance, (float) distance);
    rig.set (ids::headSize, (float) head);
}

Signal slice (const Signal& s, size_t from, size_t to)
{
    return Signal (s.begin() + (std::ptrdiff_t) from, s.begin() + (std::ptrdiff_t) std::min (to, s.size()));
}

double tailRms (const Signal& s, double seconds)
{
    return ofxtest::rmsLinear (s, s.size() - (size_t) ofxtest::samples (seconds));
}

double maxStep (const Signal& s, size_t from)
{
    double m = 0.0;
    for (size_t i = from + 1; i < s.size(); ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}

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

/** Combined RMS of both channels over the last `seconds`, in dB. */
double stereoRmsDb (const Signal& l, const Signal& r, double seconds)
{
    const double a = tailRms (l, seconds), b = tailRms (r, seconds);
    return ofxtest::toDb (std::sqrt (0.5 * (a * a + b * b)));
}

/** Gaussian-windowed cosine ("band-limited click") centred on sample `centre`. */
Signal bandLimitedClick (int n, int centre, double f0, double sigmaSeconds)
{
    Signal s ((size_t) n, 0.0f);
    const double fs = ofxtest::sampleRate();
    const double sigma = sigmaSeconds * fs;
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) (i - centre);
        if (std::abs (t) < 8.0 * sigma)
            s[(size_t) i] = (float) (0.5 * std::cos (2.0 * kPi * f0 * t / fs) * std::exp (-0.5 * t * t / (sigma * sigma)));
    }
    return s;
}

/** Position (samples, fractional) of the best match of `ref` inside `sig`, searched between lo and hi (lags). */
double matchPosition (const Signal& sig, const Signal& ref, int lo, int hi)
{
    std::vector<double> c ((size_t) (hi - lo + 1), 0.0);
    for (int k = lo; k <= hi; ++k)
    {
        double acc = 0.0;
        for (size_t i = 0; i < ref.size(); ++i)
        {
            const long j = (long) i + k;
            if (j >= 0 && j < (long) sig.size())
                acc += (double) sig[(size_t) j] * (double) ref[i];
        }
        c[(size_t) (k - lo)] = acc;
    }
    size_t m = 1;
    for (size_t i = 1; i + 1 < c.size(); ++i)
        if (c[i] > c[m])
            m = i;
    const double a = c[m - 1], b = c[m], d = c[m + 1];
    const double off = 0.5 * (a - d) / (a - 2.0 * b + d);
    return (double) lo + (double) m + off;
}

struct Itd
{
    double measured = 0.0, expected = 0.0;
};

/** Interaural delay of a band-limited click played only by the left speaker: far ear against near ear. */
Itd measureItd (double angle, double head, double f0, double sigmaSeconds)
{
    Rig<Plugin> rig;
    setup (rig, angle, 0.0, 1.5, head);
    const int n = ofxtest::samples (0.12);
    const int centre = ofxtest::samples (0.02);
    const auto click = bandLimitedClick (n, centre, f0, sigmaSeconds);
    const auto out = rig.run (click, ofxtest::silence (n));
    const auto ref = slice (click, (size_t) (centre - 200), (size_t) (centre + 200));
    const int win = ofxtest::samples (0.002);
    const double nearPos = matchPosition (out.l, ref, centre - 200 - 10, centre - 200 + 10);
    const double farPos = matchPosition (out.r, ref, centre - 200 - 10, centre - 200 + win);
    Itd r;
    r.measured = (farPos - nearPos) / ofxtest::sampleRate();
    r.expected = interauralDelaySeconds (angle, head);
    return r;
}

/** Left-only sine: level (dB) of the near (left) and far (right) ear. */
void earLevels (double freq, double angle, double& nearDb, double& farDb)
{
    Rig<Plugin> rig;
    setup (rig, angle, 0.0);
    const int n = ofxtest::samples (0.8);
    const auto in = ofxtest::sine (n, freq, -12.0);
    const auto out = rig.run (in, ofxtest::silence (n));
    nearDb = ofxtest::toDb (tailRms (out.l, 0.3));
    farDb = ofxtest::toDb (tailRms (out.r, 0.3));
}
} // namespace

// ---------------------------------------------------------------------------------------------- model
OFX_TEST (model_formulas)
{
    // alpha (b) = 1.05 + 0.95 cos (1.2 b)
    OFX_CHECK_NEAR (shadowAlpha (0.0), 2.0, 1.0e-12);
    OFX_CHECK_NEAR (shadowAlpha (75.0), 1.05 + 0.95 * std::cos (90.0 * kPi / 180.0), 1.0e-12);
    OFX_CHECK_NEAR (shadowAlpha (150.0), 1.05 + 0.95 * std::cos (kPi), 1.0e-12);
    // a/c (theta + sin theta) with theta = 30 deg, a = 8.75 cm
    const double itd = 0.0875 / 343.0 * (kPi / 6.0 + 0.5);
    OFX_CHECK_NEAR (interauralDelaySeconds (60.0, 8.75), itd, 1.0e-12);
    std::printf ("    itd at 60 deg, 8.75 cm: %.1f us\n", itd * 1.0e6);

    // the far / near ratio is first order with unit gain at DC and never above one
    const auto r = shadowRatio (ofxtest::sampleRate(), 60.0, 8.75);
    OFX_CHECK_NEAR ((r.b0 + r.b1) / (1.0 + r.a1), 1.0, 1.0e-12);
    OFX_CHECK (std::abs (r.a1) < 1.0);
    const double nyquist = std::abs ((r.b0 - r.b1) / (1.0 - r.a1));
    OFX_CHECK (nyquist < 1.0);
    std::printf ("    far/near ratio at Nyquist: %.3f\n", nyquist);

    // the reflections stay between 3 and 25 ms for every geometry
    double lo = 1.0, hi = 0.0;
    for (double a : { 20.0, 60.0, 90.0 })
        for (double d : { 0.5, 1.5, 4.0 })
        {
            Reflection refl[kNumTaps];
            roomReflections (d, a, refl);
            for (const auto& x : refl)
            {
                lo = std::min (lo, x.delaySeconds);
                hi = std::max (hi, x.delaySeconds);
                OFX_CHECK (x.gain > 0.0 && x.gain < 1.0);
                OFX_CHECK (std::abs (x.lateral) <= 1.0);
            }
        }
    std::printf ("    reflection delays %.2f .. %.2f ms\n", lo * 1000.0, hi * 1000.0);
    OFX_CHECK (lo >= 0.003 - 1.0e-9 && hi <= 0.025 + 1.0e-9);
}

// ---------------------------------------------------------------------------------------------- centre
OFX_TEST (centre_is_flat_without_room)
{
    for (double angle : { 30.0, 60.0, 90.0 })
    {
        double worst = 0.0;
        Rig<Plugin> rig;
        setup (rig, angle, 0.0);
        for (double f : { 50.0, 100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 6400.0, 10000.0, 12000.0 })
        {
            const int n = ofxtest::samples (0.6);
            const auto in = ofxtest::sine (n, f, -12.0);
            const auto out = rig.run (in);
            const double g = ofxtest::toDb (tailRms (out.l, 0.3)) - ofxtest::toDb (tailRms (in, 0.3));
            worst = std::max (worst, std::abs (g));
            OFX_CHECK (std::abs (ofxtest::toDb (tailRms (out.l, 0.3)) - ofxtest::toDb (tailRms (out.r, 0.3))) < 1.0e-3);
        }
        std::printf ("    angle %.0f: centre response within +-%.4f dB\n", angle, worst);
        OFX_CHECK (worst < 1.0);
    }
}

// ---------------------------------------------------------------------------------------------- interaural delay
OFX_TEST (interaural_delay_follows_the_formula)
{
    // a click of about 5 kHz: there the head shadow adds almost no group delay of its own
    for (double angle : { 40.0, 60.0, 90.0 })
        for (double head : { 7.0, 8.75, 11.0 })
        {
            const auto r = measureItd (angle, head, 5000.0, 0.00006);
            const double err = std::abs (r.measured - r.expected) / r.expected;
            std::printf ("    angle %2.0f head %5.2f: measured %.1f us, formula %.1f us (%.1f %%)\n", angle, head,
                         r.measured * 1.0e6, r.expected * 1.0e6, err * 100.0);
            OFX_CHECK (err < 0.10);
        }
}

// ---------------------------------------------------------------------------------------------- level difference
OFX_TEST (level_difference_grows_with_frequency_and_far_ear_is_never_louder)
{
    for (double angle : { 30.0, 60.0, 90.0 })
    {
        double n200, f200, n5k, f5k;
        earLevels (200.0, angle, n200, f200);
        earLevels (5000.0, angle, n5k, f5k);
        std::printf ("    angle %2.0f: level difference %.1f dB at 200 Hz, %.1f dB at 5 kHz\n", angle, n200 - f200,
                     n5k - f5k);
        OFX_CHECK ((n5k - f5k) > (n200 - f200));
        OFX_CHECK (n200 - f200 > 0.0 && n5k - f5k > 0.0);
    }
    bool never = true;
    for (double angle : { 20.0, 60.0, 90.0 })
        for (double f : { 80.0, 300.0, 700.0, 1000.0, 1500.0, 2000.0, 3000.0, 6000.0, 10000.0 })
        {
            double nd, fd;
            earLevels (f, angle, nd, fd);
            if (fd > nd + 1.0e-3)
            {
                never = false;
                std::printf ("    far ear louder at %.0f Hz, angle %.0f: %.2f vs %.2f dB\n", f, angle, fd, nd);
            }
        }
    OFX_CHECK (never);
}

// ---------------------------------------------------------------------------------------------- amount
OFX_TEST (amount_zero_is_an_exact_null)
{
    Rig<Plugin> rig;
    rig.set (ids::amount, 0.0f);
    setup (rig, 70.0, 80.0, 3.0, 10.0);
    rig.set (ids::bassTone, 5.0f);
    const int n = ofxtest::samples (1.0);
    const auto l = ofxtest::noise (n, 0.5f, 3), r = ofxtest::noise (n, 0.5f, 4);
    const auto out = rig.run (l, r);
    double worst = 0.0;
    for (size_t i = (size_t) ofxtest::samples (0.1); i < l.size(); ++i) // after the 20 ms parameter smoothing
        worst = std::max ({ worst, (double) std::abs (out.l[i] - l[i]), (double) std::abs (out.r[i] - r[i]) });
    std::printf("    largest difference at amount 0: %g\n", worst);
    OFX_CHECK (worst <= ofxtest::kSampleTolerance);

    // 100 % differs, 50 % lies in between
    Rig<Plugin> full, half;
    setup (full, 70.0, 0.0);
    setup (half, 70.0, 0.0);
    half.set (ids::amount, 50.0f);
    const auto of = full.run (l, r), oh = half.run (l, r);
    const double d100 = ofxtest::nullDb (of.l, l), d50 = ofxtest::nullDb (oh.l, l);
    std::printf ("    difference from the input: %.1f dB (100 %%), %.1f dB (50 %%)\n", d100, d50);
    OFX_CHECK (d50 < d100 - 3.0);
}

// ---------------------------------------------------------------------------------------------- level
OFX_TEST (pink_noise_level_change_with_defaults)
{
    Rig<Plugin> rig;
    const int n = ofxtest::samples (4.0);
    const auto l = pinkNoise (n, -20.0, 11), r = pinkNoise (n, -20.0, 12);
    const auto out = rig.run (l, r);
    const double inDb = stereoRmsDb (l, r, 3.0), outDb = stereoRmsDb (out.l, out.r, 3.0);
    std::printf ("    uncorrelated pink noise: %.2f dB -> %.2f dB (change %.2f dB)\n", inDb, outDb, outDb - inDb);
    OFX_CHECK (std::abs (outDb - inDb) < 1.5);

    Rig<Plugin> rig2;
    const auto o2 = rig2.run (l);
    const double inC = stereoRmsDb (l, l, 3.0), outC = stereoRmsDb (o2.l, o2.r, 3.0);
    std::printf ("    identical pink noise (centre): change %.2f dB\n", outC - inC);
    OFX_CHECK (std::abs (outC - inC) < 1.5);
}

OFX_TEST (room_adds_less_than_one_decibel)
{
    const int n = ofxtest::samples (3.0);
    const auto l = pinkNoise (n, -20.0, 21), r = pinkNoise (n, -20.0, 22);
    double worstA = 0.0, worstB = 0.0;
    for (double dist : { 0.5, 1.5, 4.0 })
        for (double angle : { 20.0, 60.0, 90.0 })
        {
            Rig<Plugin> dry, wet, dryC, wetC;
            setup (dry, angle, 0.0, dist);
            setup (wet, angle, 100.0, dist);
            setup (dryC, angle, 0.0, dist);
            setup (wetC, angle, 100.0, dist);
            const auto od = dry.run (l, r), ow = wet.run (l, r);
            const auto cd = dryC.run (l), cw = wetC.run (l);
            const double a = stereoRmsDb (ow.l, ow.r, 2.0) - stereoRmsDb (od.l, od.r, 2.0);
            const double b = stereoRmsDb (cw.l, cw.r, 2.0) - stereoRmsDb (cd.l, cd.r, 2.0);
            worstA = std::max (worstA, std::abs (a));
            worstB = std::max (worstB, std::abs (b));
        }
    std::printf ("    room 100 %% against 0 %%: worst level change %.2f dB (uncorrelated), %.2f dB (centre)\n", worstA, worstB);
    OFX_CHECK (worstA < 1.0);
    OFX_CHECK (worstB < 1.0);
}

OFX_TEST (reflections_arrive_between_3_and_25_ms)
{
    Rig<Plugin> rig;
    setup (rig, 60.0, 100.0, 1.5);
    const int n = ofxtest::samples (0.12);
    const int pos = ofxtest::samples (0.01);
    const auto out = rig.run (ofxtest::impulse (n, pos, 0.5f));
    const auto ms = [] (double t) { return (size_t) ofxtest::samples (t); };
    const double direct = ofxtest::peakLinear (out.l, (size_t) pos, (size_t) pos + 2);
    const double gap = ofxtest::peakLinear (out.l, (size_t) pos + 3, (size_t) pos + ms (0.0027));
    const double refl = ofxtest::peakLinear (out.l, (size_t) pos + ms (0.0028), (size_t) pos + ms (0.0275));
    const double late = ofxtest::peakLinear (out.l, (size_t) pos + ms (0.0275), out.l.size());
    std::printf ("    direct %.4f, gap before 3 ms %.5f, reflections %.4f, after 27.5 ms %.5f\n", direct, gap, refl, late);
    OFX_CHECK (refl > 0.01 * direct);
    OFX_CHECK (gap < 1.0e-4);
    OFX_CHECK (late < 1.0e-4);
}

// ---------------------------------------------------------------------------------------------- symmetry and block size
OFX_TEST (left_right_symmetry_is_exact)
{
    Rig<Plugin> a, b;
    for (auto* rig : { &a, &b })
    {
        setup (*rig, 77.0, 55.0, 2.3, 9.4);
        rig->set (ids::bassTone, 3.0f);
        rig->set (ids::amount, 80.0f);
        rig->set (ids::outGain, 2.0f);
    }
    const int n = ofxtest::samples (1.0);
    const auto l = ofxtest::noise (n, 0.4f, 31), r = ofxtest::noise (n, 0.3f, 32);
    const auto oa = a.run (l, r), ob = b.run (r, l);
    bool same = true;
    for (size_t i = 0; i < l.size(); ++i)
        same = same && ofxtest::sampleNear (oa.l[i], ob.r[i]) && ofxtest::sampleNear (oa.r[i], ob.l[i]);
    OFX_CHECK (same);
}

OFX_TEST (output_does_not_depend_on_block_size)
{
    const int n = ofxtest::samples (1.5);
    const auto l = ofxtest::noise (n, 0.4f, 41), r = ofxtest::noise (n, 0.3f, 42);
    Rig<Plugin> a, b;
    for (auto* rig : { &a, &b })
    {
        setup (*rig, 50.0, 70.0, 2.0, 9.0);
        rig->set (ids::bassTone, -4.0f);
    }
    const auto oa = a.run (l, r, nullptr, nullptr, std::vector<int> { 1, 7, 64, 333, 1024 });
    const auto ob = b.run (l, r, nullptr, nullptr, std::vector<int> { 480 });
    const double db = std::max (ofxtest::nullDb (oa.l, ob.l), ofxtest::nullDb (oa.r, ob.r));
    std::printf ("    different block sizes: %.1f dB\n", db);
    OFX_CHECK (db < -120.0);
}

// ---------------------------------------------------------------------------------------------- stability
OFX_TEST (stable_for_all_extremes)
{
    double worstPeak = 0.0;
    int combos = 0;
    for (double angle : { 20.0, 90.0 })
        for (double dist : { 0.5, 4.0 })
            for (double room : { 0.0, 100.0 })
                for (double head : { 7.0, 11.0 })
                    for (double bass : { -6.0, 6.0 })
                        for (int check = 0; check < kNumChecks; ++check)
                        {
                            Rig<Plugin> rig;
                            setup (rig, angle, room, dist, head);
                            rig.set (ids::bassTone, (float) bass);
                            rig.set (ids::check, (float) check);
                            rig.set (ids::outGain, 6.0f);
                            const int n = ofxtest::samples (0.5);
                            Signal l = ofxtest::noise (n, 1.0f, 51), r = ofxtest::noise (n, 1.0f, 52);
                            for (int i = 0; i < n; i += 997)
                                l[(size_t) i] = 1.0f, r[(size_t) i] = -1.0f;
                            const auto out = rig.run (l, r);
                            worstPeak = std::max ({ worstPeak, ofxtest::peakLinear (out.l), ofxtest::peakLinear (out.r) });
                            OFX_CHECK (ofxtest::isBounded (out.l, 32.5f) && ofxtest::isBounded (out.r, 32.5f));
                            ++combos;
                        }
    std::printf ("    %d extreme settings, largest peak %.2f\n", combos, worstPeak);

    // the side recursion decays: impulse response of an extreme setting
    Rig<Plugin> rig;
    setup (rig, 20.0, 0.0, 1.5, 7.0);
    const int n = ofxtest::samples (1.0);
    const auto out = rig.run (ofxtest::impulse (n, 100, 1.0f), ofxtest::impulse (n, 100, -1.0f));
    const double tail = ofxtest::peakDbTail (out.l, 0.2);
    std::printf ("    side impulse response after 0.8 s: %.1f dB\n", tail);
    OFX_CHECK (tail < -80.0);
    OFX_CHECK (ofxtest::peakLinear (out.l) < 4.0);
}

// ---------------------------------------------------------------------------------------------- clicks
OFX_TEST (sweeping_the_angle_does_not_click)
{
    const int block = 480;
    const int blocks = 400;
    const int n = block * blocks;
    // different tones left and right, so that there is a side signal
    const auto l = ofxtest::sine (n, 1000.0, -12.0);
    const auto r = ofxtest::sine (n, 1300.0, -12.0, ofxtest::sampleRate(), 1.0);

    double reference = 0.0;
    for (double angle : { 20.0, 55.0, 90.0 })
    {
        Rig<Plugin> rig;
        setup (rig, angle, 20.0);
        const auto out = rig.run (l, r);
        reference = std::max ({ reference, maxStep (out.l, (size_t) n / 2), maxStep (out.r, (size_t) n / 2) });
    }
    for (int kind = 0; kind < 3; ++kind)
    {
        Rig<Plugin> rig;
        setup (rig, 20.0, 20.0);
        Signal ol, orr;
        for (int b = 0; b < blocks; ++b)
        {
            const double ph = (double) b / 100.0; // four sweeps
            const double tri = std::abs (2.0 * (ph - std::floor (ph + 0.5)));
            if (kind == 0)
                rig.set (ids::angle, (float) (20.0 + 70.0 * tri));
            else if (kind == 1)
                rig.set (ids::headSize, (float) (7.0 + 4.0 * tri));
            else
            {
                rig.set (ids::distance, (float) (0.5 + 3.5 * tri));
                rig.set (ids::room, (float) (100.0 * tri));
            }
            const auto part = rig.run (slice (l, (size_t) (b * block), (size_t) ((b + 1) * block)),
                                       slice (r, (size_t) (b * block), (size_t) ((b + 1) * block)));
            ol.insert (ol.end(), part.l.begin(), part.l.end());
            orr.insert (orr.end(), part.r.begin(), part.r.end());
        }
        const double worst = std::max (maxStep (ol, (size_t) block), maxStep (orr, (size_t) block));
        std::printf ("    sweep of %s: largest step %.4f, static reference %.4f (x%.2f)\n",
                     kind == 0 ? "angle" : kind == 1 ? "head size" : "distance and room", worst, reference, worst / reference);
        OFX_CHECK (worst < reference * 1.5);
    }
}

OFX_TEST (check_and_amount_changes_do_not_click)
{
    const int seg = ofxtest::samples (0.2);
    const auto l = ofxtest::sine (seg * 6, 300.0, -12.0);
    const auto r = ofxtest::sine (seg * 6, 450.0, -12.0, ofxtest::sampleRate(), 0.5);
    Rig<Plugin> ref;
    const double natural = std::max (maxStep (ref.run (l, r).l, (size_t) 2000), 1.0e-6);
    Rig<Plugin> rig;
    Signal out;
    const int checks[6] = { kCheckStereo, kCheckMono, kCheckSides, kCheckStereo, kCheckMono, kCheckStereo };
    for (int s = 0; s < 6; ++s)
    {
        rig.set (ids::check, (float) checks[s]);
        rig.set (ids::amount, s == 3 ? 0.0f : 100.0f);
        const auto part = rig.run (slice (l, (size_t) (s * seg), (size_t) ((s + 1) * seg)),
                                   slice (r, (size_t) (s * seg), (size_t) ((s + 1) * seg)));
        out.insert (out.end(), part.l.begin(), part.l.end());
    }
    const double worst = maxStep (out, (size_t) 2000);
    std::printf ("    largest step %.4f, normal output %.4f (x%.2f)\n", worst, natural, worst / natural);
    OFX_CHECK (worst < natural * 1.6);
}

// ---------------------------------------------------------------------------------------------- check modes
OFX_TEST (check_modes)
{
    const int n = ofxtest::samples (0.6);
    const auto l = ofxtest::noise (n, 0.4f, 61), r = ofxtest::noise (n, 0.4f, 62);
    for (int mode = 0; mode < kNumChecks; ++mode)
    {
        Rig<Plugin> rig;
        rig.set (ids::amount, 0.0f);
        rig.set (ids::check, (float) mode);
        const auto out = rig.run (l, r);
        double worst = 0.0;
        for (size_t i = (size_t) ofxtest::samples (0.1); i < l.size(); ++i)
        {
            const double mid = 0.5 * ((double) l[i] + (double) r[i]), side = 0.5 * ((double) l[i] - (double) r[i]);
            const double el = mode == kCheckStereo ? l[i] : mode == kCheckMono ? mid : side;
            const double er = mode == kCheckStereo ? r[i] : mode == kCheckMono ? mid : -side;
            worst = std::max ({ worst, std::abs (out.l[i] - el), std::abs (out.r[i] - er) });
        }
        std::printf ("    check %d: largest difference from the expected signal %g\n", mode, worst);
        OFX_CHECK (worst < 1.0e-6);
    }

    // Sides leaves nothing for a centred signal
    Rig<Plugin> rig;
    rig.set (ids::check, (float) kCheckSides);
    const auto out = rig.run (l);
    const size_t from = (size_t) ofxtest::samples (0.1); // after the 20 ms smoothing of the switch
    OFX_CHECK (ofxtest::peakDb (out.l, from) < -120.0 && ofxtest::peakDb (out.r, from) < -120.0);
}

OFX_TEST (bass_tone_shapes_the_low_end)
{
    double low[2], high[2];
    for (int k = 0; k < 2; ++k)
    {
        const float gain = k == 0 ? 6.0f : -6.0f;
        Rig<Plugin> rig;
        setup (rig, 60.0, 0.0);
        rig.set (ids::bassTone, gain);
        const int n = ofxtest::samples (0.8);
        const auto lo = ofxtest::sine (n, 40.0, -12.0), hi = ofxtest::sine (n, 5000.0, -12.0);
        low[k] = ofxtest::toDb (tailRms (rig.run (lo).l, 0.3)) - ofxtest::toDb (tailRms (lo, 0.3));
        high[k] = ofxtest::toDb (tailRms (rig.run (hi).l, 0.3)) - ofxtest::toDb (tailRms (hi, 0.3));
    }
    std::printf ("    bass +6 dB: %.2f dB at 40 Hz, %.2f dB at 5 kHz; -6 dB: %.2f dB, %.2f dB\n", low[0], high[0], low[1], high[1]);
    OFX_CHECK (low[0] > 5.0 && low[0] < 6.5 && low[1] < -5.0 && low[1] > -6.5);
    OFX_CHECK (std::abs (high[0]) < 0.3 && std::abs (high[1]) < 0.3);
}

OFX_TEST (output_gain)
{
    Rig<Plugin> rig;
    setup (rig, 60.0, 0.0);
    rig.set (ids::outGain, 6.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.6), 1000.0, -12.0);
    const double g = ofxtest::toDb (tailRms (rig.run (in).l, 0.3)) - ofxtest::toDb (tailRms (in, 0.3));
    OFX_CHECK_NEAR (g, 6.0, 0.05);
}

OFX_TEST (defaults_and_ranges)
{
    Rig<Plugin> rig;
    OFX_CHECK_NEAR (rig.get (ids::angle), 60.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::distance), 1.5, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::room), 20.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::headSize), 8.75, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::bassTone), 0.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::amount), 100.0, 1.0e-4);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::check), (float) kCheckStereo));
    OFX_CHECK_NEAR (rig.get (ids::outGain), 0.0, 1.0e-4);
    rig.set (ids::angle, 5.0f);
    OFX_CHECK_NEAR (rig.get (ids::angle), 20.0, 1.0e-4);
    rig.set (ids::angle, 200.0f);
    OFX_CHECK_NEAR (rig.get (ids::angle), 90.0, 1.0e-4);
    rig.set (ids::distance, 0.0f);
    OFX_CHECK_NEAR (rig.get (ids::distance), 0.5, 1.0e-4);
    rig.set (ids::headSize, 20.0f);
    OFX_CHECK_NEAR (rig.get (ids::headSize), 11.0, 1.0e-4);
}

OFX_TEST (presets_have_the_expected_names)
{
    Rig<Plugin> rig;
    const auto names = rig.proc.getPresets().getAllNames();
    for (const char* n : { "Default", "Near Field", "Wide Speakers", "Living Room", "Dry", "Mono Check" })
        OFX_CHECK (names.contains (n));
}

// ---------------------------------------------------------------------------------------------- generic checks
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_with_room_and_bass)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono",
                                      [] (Rig<Plugin>& rig)
                                      {
                                          setup (rig, 80.0, 90.0, 3.0, 10.0);
                                          rig.set (ids::bassTone, 4.0f);
                                      });
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency)
{
    Rig<Plugin> probe;
    OFX_CHECK (probe.proc.getLatencySamples() == 0);
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& rig) { setup (rig, 60.0, 0.0); });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (processing_cost_information)
{
    if (ofxtest::skipCpuCheck())
        return;
    const auto in = ofxtest::noise (ofxtest::samples (4.0), 0.3f, 5);
    Rig<Plugin> rig;
    setup (rig, 60.0, 100.0);
    const double start = juce::Time::getMillisecondCounterHiRes();
    rig.run (in);
    std::printf ("    %.2f %% of one core (room 100 %%)\n", (juce::Time::getMillisecondCounterHiRes() - start) / 40.0);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::headphonesspeakersim::HeadphonesSpeakerSimProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::headphonesspeakersim::HeadphonesSpeakerSimProcessor>(); }
