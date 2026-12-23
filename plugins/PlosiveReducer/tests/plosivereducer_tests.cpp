// Tests of Officina Plosive Reducer (see plugins/PlosiveReducer/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/Biquad.h>
#include <ofx/test/ProcessorTests.h>

#include <PlosiveReducerEditor.h>
#include <PlosiveReducerEngine.h>
#include <PlosiveReducerIds.h>
#include <PlosiveReducerProcessor.h>

using namespace ofx::plosivereducer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = PlosiveReducerProcessor;

int latencyNow() { return latencyFor (ofxtest::sampleRate()); }

/** Voice stand-in: harmonics 1..12 of 140 Hz with a formant-like spectrum (amplitude k exp (-k / 3), so the fundamental is
    about 11 dB below the total power, as in a real voice), scaled to the given PEAK level (like the thump, which is
    also given as a peak level). */
Signal voice (int n, double peakDb, double f0 = 140.0)
{
    const double fs = ofxtest::sampleRate();
    Signal s ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        double v = 0.0;
        for (int k = 1; k <= 12; ++k)
            v += std::sin (2.0 * ofxtest::kTestPi * f0 * k * i / fs + 0.7 * k) * (double) k * std::exp (-(double) k / 3.0);
        s[(size_t) i] = (float) v;
    }
    const double scale = ofxtest::fromDb (peakDb) / ofxtest::peakLinear (s);
    for (auto& v : s)
        v = (float) (v * scale);
    return s;
}

/** Plosive stand-in: 70 Hz burst, 1 ms fade in, exponential decay (time constant 15 ms), cut at 60 ms, peak in dBFS. */
void addThump (Signal& s, double atSeconds, double peakDb, double freq = 70.0)
{
    const double fs = ofxtest::sampleRate();
    const int start = (int) (atSeconds * fs), len = (int) (0.060 * fs);
    const double amp = ofxtest::fromDb (peakDb);
    for (int i = 0; i < len && (size_t) (start + i) < s.size(); ++i)
    {
        const double t = (double) i / fs;
        const double env = std::min (1.0, t / 0.001) * std::exp (-t / 0.015);
        s[(size_t) (start + i)] += (float) (amp * env * std::sin (2.0 * ofxtest::kTestPi * freq * t));
    }
}

/** Full-band click (4 ms of decaying noise) followed by a 60 Hz decay, as a kick drum would have. */
void addKick (Signal& s, double atSeconds, double peakDb)
{
    const double fs = ofxtest::sampleRate();
    const int start = (int) (atSeconds * fs);
    const double amp = ofxtest::fromDb (peakDb);
    std::mt19937 rng (3);
    std::uniform_real_distribution<double> d (-1.0, 1.0);
    const int clickLen = (int) (0.004 * fs), bodyLen = (int) (0.350 * fs);
    for (int i = 0; i < clickLen && (size_t) (start + i) < s.size(); ++i)
        s[(size_t) (start + i)] += (float) (amp * d (rng) * std::exp (-3.0 * (double) i / clickLen));
    for (int i = 0; i < bodyLen && (size_t) (start + i) < s.size(); ++i)
    {
        const double t = (double) i / fs;
        s[(size_t) (start + i)] += (float) (amp * std::min (1.0, t / 0.002) * std::exp (-t / 0.100)
                                            * std::sin (2.0 * ofxtest::kTestPi * 60.0 * t));
    }
}

Signal delayedBy (const Signal& s, int d)
{
    Signal r (s.size(), 0.0f);
    for (size_t i = (size_t) d; i < s.size(); ++i)
        r[i] = s[i - (size_t) d];
    return r;
}

/** 4th-order Butterworth band (high-pass at lo, low-pass at hi; lo <= 0 or hi <= 0 leaves that side open). */
Signal bandFilter (const Signal& in, double lo, double hi)
{
    using namespace ofx::dsp;
    const double fs = ofxtest::sampleRate();
    const double qs[2] = { 0.5411961, 1.3065630 };
    Biquad h[2], l[2];
    for (int k = 0; k < 2; ++k)
    {
        if (lo > 0.0)
            h[k].setCoeffs (makeBiquadCoeffs (BiquadType::HighPass, fs, lo, qs[k]));
        if (hi > 0.0)
            l[k].setCoeffs (makeBiquadCoeffs (BiquadType::LowPass, fs, hi, qs[k]));
    }
    Signal out (in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        double v = in[i];
        for (int k = 0; k < 2; ++k)
        {
            if (lo > 0.0)
                v = h[k].process (v);
            if (hi > 0.0)
                v = l[k].process (v);
        }
        out[i] = (float) v;
    }
    return out;
}

double energy (const Signal& s, size_t from, size_t to)
{
    double e = 0.0;
    for (size_t i = from; i < std::min (to, s.size()); ++i)
        e += (double) s[i] * s[i];
    return e;
}

double energyDb (const Signal& s, size_t from, size_t to)
{
    return 10.0 * std::log10 (std::max (1.0e-30, energy (s, from, to)));
}

void configure (Rig<Plugin>& rig, double sens, double reduction, double freq = 150.0, double recovery = 80.0)
{
    rig.set (ids::sensitivity, (float) sens);
    rig.set (ids::reduction, (float) reduction);
    rig.set (ids::frequency, (float) freq);
    rig.set (ids::recovery, (float) recovery);
}

Signal runMono (Rig<Plugin>& rig, const Signal& in, int block = 480)
{
    return rig.run (in, in, nullptr, nullptr, block).l;
}

/** Gain of the output against the delayed input over `from..to`, in dB (energy). */
double gainDb (const Signal& out, const Signal& in, size_t from, size_t to)
{
    return 10.0 * std::log10 (std::max (1.0e-30, energy (out, from, to)) / std::max (1.0e-30, energy (in, from, to)));
}
} // namespace

// ---------------------------------------------------------------------------------------------- filter
OFX_TEST (low_band_is_linear_phase_with_unit_dc_gain)
{
    for (int m : { 2, 3, 40, 131, 300 })
    {
        SharpLow f;
        f.allocate (400);
        f.configure (m);
        const int n = 8 * m + 16;
        std::vector<double> h ((size_t) n);
        double sum = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double in[2] = { i == 0 ? 1.0 : 0.0, 0.0 }, dummy[2] = { 0.0, 0.0 };
            double out[2];
            (void) dummy;
            f.process (in, out);
            h[(size_t) i] = out[0];
            sum += out[0];
        }
        const int centre = 3 * (m - 1);
        double asym = 0.0;
        size_t peak = 0;
        for (int k = 0; k <= centre; ++k)
            asym = std::max (asym, std::abs (h[(size_t) (centre - k)] - h[(size_t) (centre + k)]));
        for (size_t i = 0; i < h.size(); ++i)
            if (h[i] > h[peak])
                peak = i;
        std::printf ("    M=%d: DC gain %.12f, asymmetry %.2e, peak at %zu (centre %d)\n", m, sum, asym, peak, centre);
        OFX_CHECK_NEAR (sum, 1.0, 1.0e-9);
        OFX_CHECK (asym < 1.0e-12);
        OFX_CHECK ((int) peak == centre);
        OFX_CHECK (f.delay() == centre);
    }
}

OFX_TEST (low_band_cut_is_near_the_chosen_frequency_and_stopband_is_deep)
{
    const double fs = ofxtest::sampleRate();
    const double f0 = 150.0;
    const int m = boxLengthFor (fs, f0);
    SharpLow f;
    f.allocate (m + 2);
    f.configure (m);
    auto gain = [&] (double hz)
    {
        f.clear();
        double acc = 0.0;
        const int n = 12 * m;
        for (int i = 0; i < n; ++i)
        {
            const double x = std::sin (2.0 * ofxtest::kTestPi * hz * i / fs);
            const double in[2] = { x, 0.0 };
            double out[2];
            f.process (in, out);
            if (i > 6 * m)
                acc = std::max (acc, std::abs (out[0]));
        }
        return ofxtest::toDb (acc);
    };
    const double atCut = gain (f0), low = gain (50.0), high = gain (400.0), higher = gain (1000.0);
    std::printf ("    M=%d: gain at 50 Hz %.2f dB, at %.0f Hz %.2f dB, at 400 Hz %.1f dB, at 1 kHz %.1f dB\n", m, low, f0, atCut, high, higher);
    OFX_CHECK (low > -0.5);
    OFX_CHECK (atCut < -1.0 && atCut > -9.0);
    OFX_CHECK (high < -40.0);
    OFX_CHECK (higher < -60.0);
}

// ---------------------------------------------------------------------------------------------- sheet tests
OFX_TEST (thump_is_reduced_voice_is_not)
{
    const int n = ofxtest::samples (2.0);
    Signal in = voice (n, -20.0);
    addThump (in, 1.0, -8.0);
    Rig<Plugin> rig;
    configure (rig, 50.0, 18.0);
    const auto out = runMono (rig, in);
    const auto ref = delayedBy (in, latencyNow());
    const size_t a = (size_t) ofxtest::samples (1.0), b = (size_t) ofxtest::samples (1.2);

    const auto inLow = bandFilter (ref, 40.0, 110.0), outLow = bandFilter (out, 40.0, 110.0);
    const double reduction = energyDb (inLow, a, b) - energyDb (outLow, a, b);
    const auto inHigh = bandFilter (ref, 400.0, 0.0), outHigh = bandFilter (out, 400.0, 0.0);
    const double highError = std::abs (ofxtest::rmsDb (outHigh) - ofxtest::rmsDb (inHigh));
    std::printf ("    thump energy 40..110 Hz reduced by %.2f dB, error above 400 Hz %.4f dB\n", reduction, highError);
    OFX_CHECK (reduction >= 12.0);
    OFX_CHECK (highError < 0.5);
    // before the thump nothing changes (voice only)
    OFX_CHECK (ofxtest::nullDb (Signal (out.begin() + ofxtest::samples (0.5), out.begin() + ofxtest::samples (0.9)),
                                Signal (ref.begin() + ofxtest::samples (0.5), ref.begin() + ofxtest::samples (0.9)))
               < ofxtest::kNullDb);
}

OFX_TEST (thump_is_found_over_voices_at_normal_level)
{
    // Voices at -20 dBFS RMS with the fundamental at 100, 140 and 220 Hz, default settings.
    for (double f0 : { 100.0, 140.0, 220.0 })
    {
        const int n = ofxtest::samples (2.5);
        Signal in = voice (n, -20.0, f0);
        const double up = ofxtest::fromDb (-20.0) / ofxtest::rmsLinear (in);
        for (auto& v : in)
            v = (float) (v * up);
        const Signal clean = in;
        addThump (in, 1.5, -5.0, 65.0);
        Rig<Plugin> rig;
        configure (rig, 50.0, 18.0);
        const auto out = runMono (rig, in);
        const auto ref = delayedBy (in, latencyNow()), voiceOnly = delayedBy (clean, latencyNow());
        const size_t a = (size_t) ofxtest::samples (1.53), b = (size_t) ofxtest::samples (1.60);
        // what is left of the thump = low band around 65 Hz (a 100 Hz fundamental is filtered out with the same filter)
        const double before = energyDb (bandFilter (ref, 40.0, 80.0), a, b), after = energyDb (bandFilter (out, 40.0, 80.0), a, b);
        const double voiceOnlyChange = ofxtest::nullDb (Signal (out.begin() + ofxtest::samples (0.5), out.begin() + ofxtest::samples (1.4)),
                                                        Signal (voiceOnly.begin() + ofxtest::samples (0.5), voiceOnly.begin() + ofxtest::samples (1.4)));
        std::printf ("    voice at %.0f Hz, -20 dBFS RMS: thump down by %.2f dB, voice alone null %.0f dB\n", f0, before - after, voiceOnlyChange);
        OFX_CHECK (before - after >= 6.0);
        OFX_CHECK (voiceOnlyChange < ofxtest::kNullDb);
    }
}

OFX_TEST (soft_low_onset_after_a_pause_is_left_alone)
{
    // a low voice, a pause, then a murmured "m": almost only a 100 Hz fundamental 9 dB under the voice
    const int n = ofxtest::samples (3.0);
    Signal in = voice (n, -20.0, 100.0);
    const double up = ofxtest::fromDb (-20.0) / ofxtest::rmsLinear (in), amp = ofxtest::fromDb (-26.0);
    const double fs = ofxtest::sampleRate();
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        double v = t < 1.5 ? in[(size_t) i] * up : 0.0;
        if (t >= 2.0)
            v = std::min (1.0, (t - 2.0) / 0.02) * amp
                * (std::sin (2.0 * ofxtest::kTestPi * 100.0 * t) + 0.3 * std::sin (2.0 * ofxtest::kTestPi * 200.0 * t)
                   + 0.1 * std::sin (2.0 * ofxtest::kTestPi * 300.0 * t));
        in[(size_t) i] = (float) v;
    }
    Rig<Plugin> rig;
    configure (rig, 50.0, 18.0);
    const auto out = runMono (rig, in);
    const auto ref = delayedBy (in, latencyNow());
    const double g = gainDb (out, ref, (size_t) ofxtest::samples (2.0), (size_t) ofxtest::samples (2.3));
    std::printf ("    onset of the murmur changed by %.3f dB\n", g);
    OFX_CHECK (std::abs (g) < 1.5);
}

OFX_TEST (steady_low_tone_is_left_alone_after_the_start)
{
    const int n = ofxtest::samples (2.0);
    const auto in = ofxtest::sine (n, 80.0, -14.0);
    Rig<Plugin> rig;
    configure (rig, 50.0, 18.0);
    const auto out = runMono (rig, in);
    const auto ref = delayedBy (in, latencyNow());
    double worst = 0.0;
    const size_t step = (size_t) ofxtest::samples (0.05);
    for (size_t s = (size_t) ofxtest::samples (0.4); s + step <= out.size(); s += step)
        worst = std::max (worst, std::abs (gainDb (out, ref, s, s + step)));
    const double whole = std::abs (gainDb (out, ref, (size_t) ofxtest::samples (0.4), out.size()));
    std::printf ("    80 Hz tone after 400 ms: worst 50 ms window %.3f dB, whole %.3f dB\n", worst, whole);
    OFX_CHECK (worst < 1.5);
    OFX_CHECK (whole < 1.5);
}

OFX_TEST (kick_drum_is_not_reduced)
{
    for (int variant = 0; variant < 3; ++variant)
    {
        // 0: click + 60 Hz decay alone, 1: same at sensitivity 60, 2: over a faint voice (information only)
        const int n = ofxtest::samples (2.0);
        Signal in = variant == 2 ? voice (n, -50.0) : ofxtest::silence (n);
        addKick (in, 0.8, -6.0);
        Rig<Plugin> rig;
        configure (rig, variant == 1 ? 60.0 : 50.0, 18.0);
        const auto out = runMono (rig, in);
        const auto ref = delayedBy (in, latencyNow());
        const size_t a = (size_t) ofxtest::samples (0.75), b = (size_t) ofxtest::samples (1.5);
        const double g = gainDb (out, ref, a, b);
        const double gl = gainDb (bandFilter (out, 0.0, 120.0), bandFilter (ref, 0.0, 120.0), a, b);
        std::printf ("    kick (variant %d): energy change %.3f dB (below 120 Hz %.3f dB)\n", variant, g, gl);
        if (variant < 2)
        {
            OFX_CHECK (std::abs (g) < 1.5);
            OFX_CHECK (std::abs (gl) < 1.5);
        }
    }
}

OFX_TEST (no_trigger_is_an_exact_delay)
{
    const int n = ofxtest::samples (1.5);
    {
        // sensitivity 0 never triggers, even on a hard thump
        Signal in = voice (n, -20.0);
        addThump (in, 0.8, -4.0);
        Rig<Plugin> rig;
        configure (rig, 0.0, 30.0);
        const auto out = runMono (rig, in);
        const double nd = ofxtest::nullDb (out, delayedBy (in, latencyNow()));
        std::printf ("    sensitivity 0: null %.1f dB\n", nd);
        OFX_CHECK (nd < ofxtest::kNullDb);
    }
    {
        // reduction 0 changes nothing either
        Signal in = voice (n, -20.0);
        addThump (in, 0.8, -4.0);
        Rig<Plugin> rig;
        configure (rig, 100.0, 0.0);
        const auto out = runMono (rig, in);
        const double nd = ofxtest::nullDb (out, delayedBy (in, latencyNow()));
        std::printf ("    reduction 0: null %.1f dB\n", nd);
        OFX_CHECK (nd < ofxtest::kNullDb);
    }
    {
        // quiet material under the -45 dBFS gate and without any rise
        const auto in = ofxtest::noise (n, 0.02f, 8);
        Rig<Plugin> rig;
        const auto out = rig.run (in, in, nullptr, nullptr, 480);
        const double nd = ofxtest::nullDb (out.l, delayedBy (in, latencyNow()));
        std::printf ("    quiet noise, defaults: null %.1f dB\n", nd);
        OFX_CHECK (nd < ofxtest::kNullDb);
    }
}

OFX_TEST (gain_returns_exactly_to_unity_after_a_thump)
{
    Signal in = voice (ofxtest::samples (4.0), -20.0);
    addThump (in, 0.8, -4.0);
    Rig<Plugin> rig;
    configure (rig, 80.0, 24.0, 150.0, 100.0);
    const auto out = runMono (rig, in);
    const auto ref = delayedBy (in, latencyNow());
    const size_t from = (size_t) ofxtest::samples (3.0);
    const double nd = ofxtest::nullDb (Signal (out.begin() + (long) from, out.end()), Signal (ref.begin() + (long) from, ref.end()));
    std::printf ("    3 s after the thump: null %.1f dB\n", nd);
    OFX_CHECK (nd < ofxtest::kNullDb);
    // and the thump itself was reduced
    const size_t a = (size_t) ofxtest::samples (0.8), b = (size_t) ofxtest::samples (1.0);
    OFX_CHECK (energyDb (bandFilter (ref, 40.0, 110.0), a, b) - energyDb (bandFilter (out, 40.0, 110.0), a, b) > 6.0);
}

OFX_TEST (higher_sensitivity_reacts_to_weaker_thumps)
{
    Signal in = voice (ofxtest::samples (2.0), -20.0);
    addThump (in, 1.0, -14.0);
    double red[2];
    int k = 0;
    for (double sens : { 20.0, 90.0 })
    {
        Rig<Plugin> rig;
        configure (rig, sens, 24.0);
        const auto out = runMono (rig, in);
        const auto ref = delayedBy (in, latencyNow());
        const size_t a = (size_t) ofxtest::samples (1.0), b = (size_t) ofxtest::samples (1.2);
        red[k++] = energyDb (bandFilter (ref, 40.0, 110.0), a, b) - energyDb (bandFilter (out, 40.0, 110.0), a, b);
    }
    std::printf ("    weak thump (-14 dBFS): reduction %.2f dB at sensitivity 20, %.2f dB at 90\n", red[0], red[1]);
    OFX_CHECK (red[1] > red[0] + 3.0);
    OFX_CHECK (red[0] < 1.0);
}

OFX_TEST (latency_is_exact)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == (int) std::lround (0.030 * ofxtest::sampleRate()));
    std::printf ("    latency %d samples\n", rig.proc.getLatencySamples());
    for (double f : { 60.0, 150.0, 300.0 })
    {
        Rig<Plugin> r2;
        configure (r2, 50.0, 18.0, f);
        const int lat = r2.proc.getLatencySamples();
        const auto out = r2.run (ofxtest::impulse (ofxtest::samples (0.5), 1000, 0.5f), 333);
        OFX_CHECK ((int) ofxtest::peakPosition (out.l) - 1000 == lat);
    }
}

OFX_TEST (low_band_frequency_change_is_a_primed_linear_cross_fade)
{
    // The moving engine switches 150 -> 280 -> 70 -> 300 -> 150 Hz while steady engines run at each frequency.
    // After every 30 ms cross-fade it must equal the steady engine of the new frequency (the new filter was primed from
    // the input history), and during the fade every step must stay within the bound of a linear blend of old and new.
    const double fs = ofxtest::sampleRate();
    Signal in = voice (ofxtest::samples (1.2), -20.0);
    addThump (in, 0.5, -4.0);
    addThump (in, 0.62, -6.0, 90.0);
    const double freqs[5] = { 150.0, 280.0, 70.0, 300.0, 150.0 };
    const double at[5] = { 0.0, 0.5, 0.6, 0.7, 0.8 };
    Engine steady[5], moving;
    EngineParams p;
    p.sensitivity = 80.0;
    p.reductionDb = 24.0;
    for (int k = 0; k < 5; ++k)
    {
        p.frequency = freqs[k];
        steady[k].prepare (fs);
        steady[k].setParams (p);
        steady[k].reset();
    }
    p.frequency = freqs[0];
    moving.prepare (fs);
    moving.setParams (p);
    moving.reset();

    const double fadeSamples = 0.030 * fs;
    double settledWorst = 0.0, stepExcess = 0.0, fadeDiff = 0.0;
    int idx = 0;
    double prevMove = 0.0, prevOld = 0.0, prevNew = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double t = (double) i / fs;
        if (idx < 4 && t >= at[idx + 1])
        {
            ++idx;
            p.frequency = freqs[idx];
            moving.setParams (p);
        }
        EngineFrame m, o, n;
        moving.process (in[i], in[i], m);
        for (int k = 0; k < 5; ++k)
        {
            EngineFrame f;
            steady[k].process (in[i], in[i], f);
            if (k == idx)
                n = f;
            if (k == std::max (0, idx - 1))
                o = f;
        }
        const double since = t - at[idx];
        if (idx > 0 && since > 0.032)
            settledWorst = std::max (settledWorst, std::abs (m.low[0] - n.low[0]));
        else if (idx > 0 && i > 0)
        {
            const double bound = std::max (std::abs (o.low[0] - prevOld), std::abs (n.low[0] - prevNew))
                                 + std::abs (o.low[0] - n.low[0]) / fadeSamples + 1.0e-9;
            stepExcess = std::max (stepExcess, std::abs (m.low[0] - prevMove) - bound);
            fadeDiff = std::max (fadeDiff, std::abs (o.low[0] - n.low[0]));
        }
        prevMove = m.low[0];
        prevOld = o.low[0];
        prevNew = n.low[0];
    }
    std::printf ("    after the fade: worst difference to the steady engine %.2e; step excess over the blend bound %.2e (filters differ by up to %.3f)\n",
                 settledWorst, stepExcess, fadeDiff);
    OFX_CHECK (settledWorst <= ofxtest::kSampleTolerance);
    OFX_CHECK (stepExcess <= 0.0);
    OFX_CHECK (fadeDiff > 1.0e-3); // the filters really differ
}

OFX_TEST (frequency_change_while_reducing_does_not_click)
{
    Signal in = voice (ofxtest::samples (2.0), -20.0);
    addThump (in, 1.0, -4.0);
    addThump (in, 1.35, -6.0, 90.0);
    Rig<Plugin> ref;
    configure (ref, 80.0, 24.0, 150.0);
    const auto a = runMono (ref, in);

    // Natural content of the removed signal above 700 Hz (the corner of the 3 ms attack): the reference for "no click".
    Signal removedRef (a.size());
    const auto delayedIn = delayedBy (in, latencyNow());
    for (size_t i = 0; i < a.size(); ++i)
        removedRef[i] = delayedIn[i] - a[i];
    const double baseHigh = ofxtest::peakLinear (bandFilter (removedRef, 700.0, 0.0));

    for (int variant = 0; variant < 2; ++variant)
    {
        Rig<Plugin> rig;
        configure (rig, 80.0, 24.0, 150.0);
        Signal b;
        const size_t cut1 = (size_t) ofxtest::samples (1.01), cut2 = (size_t) ofxtest::samples (1.03), cut3 = (size_t) ofxtest::samples (1.36);
        auto slice = [&] (size_t from, size_t to) { return Signal (in.begin() + (long) from, in.begin() + (long) to); };
        auto append = [&] (const Signal& s) { b.insert (b.end(), s.begin(), s.end()); };
        // a jump of the frequency in the middle of the thump, then back during the second one
        append (runMono (rig, slice (0, cut1)));
        rig.set (ids::frequency, variant == 0 ? 280.0f : 70.0f);
        append (runMono (rig, slice (cut1, cut2)));
        rig.set (ids::frequency, variant == 0 ? 70.0f : 280.0f);
        append (runMono (rig, slice (cut2, cut3)));
        rig.set (ids::frequency, 150.0f);
        append (runMono (rig, slice (cut3, in.size())));

        Signal removed (b.size());
        for (size_t i = 0; i < b.size(); ++i)
            removed[i] = delayedIn[i] - b[i];
        const double peakHigh = ofxtest::peakLinear (bandFilter (removed, 700.0, 0.0));
        std::printf ("    variant %d: removed signal above 700 Hz peaks at %.2e (steady frequency: %.2e)\n", variant, peakHigh, baseHigh);
        OFX_CHECK (peakHigh < 3.0 * baseHigh + 2.0e-5);
        OFX_CHECK (ofxtest::allFinite (b));
    }
}

OFX_TEST (frequency_sweep_while_reducing_stays_smooth)
{
    Signal in = voice (ofxtest::samples (2.5), -20.0);
    addThump (in, 1.0, -4.0);
    Rig<Plugin> rig;
    configure (rig, 80.0, 24.0, 150.0);
    Signal b;
    const int step = ofxtest::samples (0.01);
    for (size_t pos = 0; pos + (size_t) step <= in.size(); pos += (size_t) step)
    {
        rig.set (ids::frequency, (float) (150.0 * std::pow (2.0, 1.2 * std::sin (2.0 * ofxtest::kTestPi * 3.0 * (double) pos / ofxtest::sampleRate()))));
        const auto o = runMono (rig, Signal (in.begin() + (long) pos, in.begin() + (long) pos + step));
        b.insert (b.end(), o.begin(), o.end());
    }
    const auto ref = delayedBy (in, latencyNow());
    Rig<Plugin> steady;
    configure (steady, 80.0, 24.0, 150.0);
    const auto a = runMono (steady, in);
    Signal removed (b.size()), removedA (b.size());
    for (size_t i = 0; i < b.size(); ++i)
    {
        removed[i] = ref[i] - b[i];
        removedA[i] = ref[i] - a[i];
    }
    const double peakHigh = ofxtest::peakLinear (bandFilter (removed, 700.0, 0.0));
    const double baseHigh = ofxtest::peakLinear (bandFilter (removedA, 700.0, 0.0));
    std::printf ("    sweeping frequency: removed signal above 700 Hz peaks at %.2e (steady frequency: %.2e)\n", peakHigh, baseHigh);
    OFX_CHECK (peakHigh < 3.0 * baseHigh + 2.0e-5);
    OFX_CHECK (ofxtest::allFinite (b));
}

OFX_TEST (result_plus_removed_is_the_delayed_input)
{
    Signal in = voice (ofxtest::samples (2.0), -20.0);
    addThump (in, 1.0, -6.0);
    Rig<Plugin> a, b;
    configure (a, 70.0, 24.0);
    configure (b, 70.0, 24.0);
    b.set (ids::monitor, 1.0f);
    const auto result = runMono (a, in);
    const auto removed = runMono (b, in);
    const auto ref = delayedBy (in, latencyNow());
    double worst = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        worst = std::max (worst, (double) std::abs (result[i] + removed[i] - ref[i]));
    const size_t from = (size_t) ofxtest::samples (1.0), to = (size_t) ofxtest::samples (1.2);
    const double remAbove = energyDb (bandFilter (removed, 400.0, 0.0), from, to) - energyDb (removed, from, to);
    std::printf ("    result + removed - input: worst %.2e; removed signal above 400 Hz is %.1f dB below its total\n", worst, remAbove);
    OFX_CHECK (worst <= ofxtest::kSampleTolerance);
    OFX_CHECK (remAbove < -30.0);
    OFX_CHECK (ofxtest::peakDb (removed) > -30.0);
    // without a thump the removed signal is silent
    Rig<Plugin> c;
    c.set (ids::monitor, 1.0f);
    const auto quiet = runMono (c, voice (ofxtest::samples (1.0), -20.0));
    OFX_CHECK (ofxtest::peakLinear (quiet, (size_t) ofxtest::samples (0.2)) <= ofxtest::kSampleTolerance);
}

OFX_TEST (monitor_switch_does_not_click)
{
    Signal in = voice (ofxtest::samples (1.5), -20.0);
    addThump (in, 0.5, -6.0);
    Rig<Plugin> rig;
    configure (rig, 70.0, 24.0);
    Signal b;
    const int step = ofxtest::samples (0.025);
    int k = 0;
    for (size_t pos = 0; pos + (size_t) step <= in.size(); pos += (size_t) step, ++k)
    {
        rig.set (ids::monitor, (float) (k & 1));
        const auto o = runMono (rig, Signal (in.begin() + (long) pos, in.begin() + (long) pos + step));
        b.insert (b.end(), o.begin(), o.end());
    }
    OFX_CHECK (ofxtest::allFinite (b));
    OFX_CHECK (ofxtest::peakLinear (b) < 1.0);
}

OFX_TEST (output_gain)
{
    const auto in = voice (ofxtest::samples (1.0), -20.0);
    Rig<Plugin> rig;
    rig.set (ids::outGain, 6.0f);
    const auto out = runMono (rig, in);
    const double g = ofxtest::rmsDb (out, (size_t) ofxtest::samples (0.5)) - ofxtest::rmsDb (delayedBy (in, latencyNow()), (size_t) ofxtest::samples (0.5));
    std::printf ("    output gain +6 dB measures %.3f dB\n", g);
    OFX_CHECK_NEAR (g, 6.0, 0.02);
}

OFX_TEST (output_does_not_depend_on_block_size)
{
    Signal in = voice (ofxtest::samples (1.5), -20.0);
    addThump (in, 0.7, -5.0);
    Rig<Plugin> a (false, 8192), b (false, 8192), c (false, 8192);
    for (auto* r : { &a, &b, &c })
        configure (*r, 75.0, 24.0);
    const auto x = a.run (in, in, nullptr, nullptr, std::vector<int> { 1 }).l;
    const auto y = b.run (in, in, nullptr, nullptr, std::vector<int> { 64, 1, 127, 480, 333, 17, 1024, 8192 }).l;
    const auto z = c.run (in, in, nullptr, nullptr, std::vector<int> { 8192 }).l;
    const double n1 = ofxtest::nullDb (x, y), n2 = ofxtest::nullDb (x, z);
    std::printf ("    block sizes 1 / mixed / 8192: null %.1f dB, %.1f dB\n", n1, n2);
    OFX_CHECK (n1 < ofxtest::kNullDb);
    OFX_CHECK (n2 < ofxtest::kNullDb);
}

OFX_TEST (stereo_thump_in_one_channel_lowers_both_channels_together)
{
    Signal thumpL = voice (ofxtest::samples (2.0), -20.0), quietR = ofxtest::silence (ofxtest::samples (2.0));
    addThump (thumpL, 1.0, -6.0);
    Rig<Plugin> rig;
    configure (rig, 70.0, 24.0);
    const auto out = rig.run (thumpL, quietR, nullptr, nullptr, 480);
    OFX_CHECK (ofxtest::allFinite (out.l) && ofxtest::allFinite (out.r));
    const auto ref = delayedBy (thumpL, latencyNow());
    const size_t a = (size_t) ofxtest::samples (1.0), b = (size_t) ofxtest::samples (1.2);
    const double red = energyDb (bandFilter (ref, 40.0, 110.0), a, b) - energyDb (bandFilter (out.l, 40.0, 110.0), a, b);
    std::printf ("    thump on the left channel only: reduced by %.2f dB, right channel peak %.2e\n", red, ofxtest::peakLinear (out.r));
    OFX_CHECK (red > 6.0);
    OFX_CHECK (ofxtest::peakLinear (out.r) <= ofxtest::kSampleTolerance);
}

OFX_TEST (defaults)
{
    Rig<Plugin> rig;
    OFX_CHECK_NEAR (rig.get (ids::sensitivity), 50.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::reduction), 18.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::frequency), 150.0, 1.0e-3);
    OFX_CHECK_NEAR (rig.get (ids::recovery), 80.0, 1.0e-4);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::monitor), 0.0f));
    OFX_CHECK_NEAR (rig.get (ids::outGain), 0.0, 1.0e-4);
}

OFX_TEST (non_finite_input_is_cleaned)
{
    Rig<Plugin> rig;
    Signal bad = ofxtest::noise (ofxtest::samples (0.3), 0.1f, 3);
    bad[100] = std::numeric_limits<float>::infinity();
    bad[200] = std::numeric_limits<float>::quiet_NaN();
    bad[300] = 1.0e30f;
    const auto out = runMono (rig, bad);
    OFX_CHECK (ofxtest::allFinite (out));
    OFX_CHECK (ofxtest::isBounded (out, 32.001f));
    const auto again = runMono (rig, ofxtest::noise (ofxtest::samples (0.3), 0.1f, 4));
    OFX_CHECK (ofxtest::allFinite (again) && ofxtest::isBounded (again, 1.0f));
}

// ---------------------------------------------------------------------------------------------- generic checks
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_with_a_thump)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& rig) { configure (rig, 100.0, 30.0, 100.0); });
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin> ({}, 0); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (editor_with_history_renders)
{
    Rig<Plugin> rig;
    configure (rig, 80.0, 24.0);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto* editor = dynamic_cast<PlosiveReducerEditor*> (base.get());
    OFX_CHECK (editor != nullptr);
    if (editor == nullptr)
        return;
    Signal in = voice (ofxtest::samples (4.0), -22.0);
    addThump (in, 1.2, -6.0);
    addThump (in, 2.4, -9.0, 90.0);
    addThump (in, 3.1, -5.0);
    const int step = ofxtest::samples (1.0 / 30.0);
    for (size_t pos = 0; pos + (size_t) step <= in.size(); pos += (size_t) step)
    {
        runMono (rig, Signal (in.begin() + (long) pos, in.begin() + (long) pos + step));
        editor->update();
    }
    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    OFX_CHECK (image.isValid());
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isNotEmpty() && image.isValid())
    {
        const auto file = juce::File (dir).getChildFile ("PlosiveReducer_hist_en.png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    }
}

OFX_TEST (processing_cost_information)
{
    if (ofxtest::skipCpuCheck())
        return;
    Signal in = voice (ofxtest::samples (4.0), -20.0);
    addThump (in, 1.0, -6.0);
    Rig<Plugin> rig;
    const double start = juce::Time::getMillisecondCounterHiRes();
    rig.run (in, in);
    std::printf ("    %.2f %% of one core\n", (juce::Time::getMillisecondCounterHiRes() - start) / 40.0);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::plosivereducer::PlosiveReducerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::plosivereducer::PlosiveReducerProcessor>(); }
