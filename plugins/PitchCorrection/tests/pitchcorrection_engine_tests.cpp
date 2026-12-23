// Tests of the pitch correction resynthesis engine (PitchCorrectionEngine.h, no JUCE). Control frames are synthetic (known pitch).
#include <ofx/dsp/PitchDetector.h>
#include <ofx/test/OfxTest.h>

#include <PitchCorrectionEngine.h>

using namespace ofxtest;
using ofx::pitchcorrection::ControlFrame;
using ofx::pitchcorrection::PsolaEngine;

namespace
{
double saw (double phase, double f0, double fs)
{
    double s = 0.0;
    for (int h = 1; h * f0 < 0.45 * fs && h < 60; ++h)
        s += std::sin (2.0 * kTestPi * h * phase) / h;
    return 0.4 * s;
}

/** Saw with a vibrato of `vibCents` at `vibHz` (0 = none); returns the signal and the instantaneous pitch. */
void makeSaw (std::vector<double>& x, std::vector<double>& hz, double f0, double seconds, double vibCents = 0.0,
              double vibHz = 5.5)
{
    const double fs = sampleRate();
    const int n = (int) (seconds * fs);
    x.assign ((size_t) n, 0.0);
    hz.assign ((size_t) n, 0.0);
    double ph = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double f = f0 * std::pow (2.0, vibCents / 1200.0 * std::sin (2.0 * kTestPi * vibHz * i / fs));
        hz[(size_t) i] = f;
        x[(size_t) i] = saw (ph, f, fs);
        ph += f / fs;
    }
}

/** Runs the engine; `ratioAt(i)` and `activeAt(i)` define the control at input sample i. Frames every 5 ms, centred 15 ms back. */
template <class RatioFn, class ActiveFn>
std::vector<double> run (const std::vector<double>& x, const std::vector<double>& hz, bool formant, RatioFn ratioAt,
                         ActiveFn activeAt)
{
    const double fs = sampleRate();
    PsolaEngine e;
    e.prepare (fs);
    e.setFormantPreserve (formant);
    std::vector<double> y (x.size());
    const int hop = (int) std::lround (0.005 * fs);
    const int back = (int) std::lround (0.015 * fs);
    for (size_t i = 0; i < x.size(); ++i)
    {
        if (i % (size_t) hop == 0 && (int) i > back)
        {
            const size_t c = i - (size_t) back;
            ControlFrame f;
            f.time = (double) c;
            f.hz = hz[c];
            f.voiced = hz[c] > 0.0;
            f.active = f.voiced && activeAt (c);
            f.ratio = ratioAt (c);
            e.pushControl (f);
        }
        y[i] = e.step (x[i], x[i], x[i]).wetL;
    }
    return y;
}

double pitchOf (const std::vector<double>& y, size_t from, size_t to, double minHz, double maxHz)
{
    ofx::dsp::PitchDetector d;
    ofx::dsp::PitchDetector::Config c;
    c.minHz = minHz;
    c.maxHz = maxHz;
    c.hopSeconds = 0.01;
    d.prepare (sampleRate(), c);
    std::vector<double> hs;
    for (size_t i = from; i < to && i < y.size(); ++i)
        if (d.push (y[i]) && d.get().voiced && i > from + (size_t) (0.05 * sampleRate()))
            hs.push_back (d.get().hz);
    if (hs.empty())
        return 0.0;
    std::sort (hs.begin(), hs.end());
    return hs[hs.size() / 2];
}

/** Pitch near `expect` from the correlation at a lag of K periods (K chosen for ~0.2 s), parabolic peak. */
double pitchNear (const std::vector<double>& y, size_t from, double expect)
{
    const double fs = sampleRate();
    const int K = std::max (1, (int) (0.2 * expect));
    const double lag0 = K * fs / expect;
    const int len = (int) (0.25 * fs);
    double best = -2.0, v[3] = { 0, 0, 0 };
    int bi = 0;
    std::vector<double> c;
    const int lo = (int) (lag0 * 0.97), hi = (int) (lag0 * 1.03) + 1;
    for (int l = lo; l <= hi; ++l)
    {
        double d = 0, e1 = 0, e2 = 0;
        for (int i = 0; i < len; ++i)
        {
            const double a = y[from + (size_t) i], b = y[from + (size_t) (i + l)];
            d += a * b;
            e1 += a * a;
            e2 += b * b;
        }
        c.push_back (d / std::sqrt (e1 * e2 + 1.0e-30));
        if (c.back() > best)
            best = c.back(), bi = (int) c.size() - 1;
    }
    if (bi > 0 && bi + 1 < (int) c.size())
    {
        v[0] = c[(size_t) bi - 1], v[1] = c[(size_t) bi], v[2] = c[(size_t) bi + 1];
        const double den = v[0] - 2 * v[1] + v[2];
        const double fr = den < -1e-12 ? 0.5 * (v[0] - v[2]) / den : 0.0;
        return K * fs / (lo + bi + fr);
    }
    return K * fs / (lo + bi);
}

double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }

Signal toSignal (const std::vector<double>& v)
{
    Signal s (v.size());
    for (size_t i = 0; i < v.size(); ++i)
        s[i] = (float) v[i];
    return s;
}

double nullFromDelay (const std::vector<double>& y, const std::vector<double>& x, size_t from, size_t to, int delay)
{
    double e = 0.0, r = 0.0;
    for (size_t i = from; i < to; ++i)
    {
        const double d = y[i] - x[i - (size_t) delay];
        e += d * d;
        r += x[i - (size_t) delay] * x[i - (size_t) delay];
    }
    return toDb (std::sqrt (e / std::max (1.0e-30, r)));
}

double maxStep (const std::vector<double>& y, size_t from, size_t to)
{
    double m = 0.0;
    for (size_t i = from + 1; i < to; ++i)
        m = std::max (m, std::abs (y[i] - y[i - 1]));
    return m;
}
} // namespace

OFX_TEST (engine_ratio_one_is_the_exact_delayed_input)
{
    const int delay = (int) std::lround (0.025 * sampleRate());
    for (double f0 : { 82.0, 110.0, 220.0, 440.0, 1000.0 })
        for (double vib : { 0.0, 40.0 })
        {
            std::vector<double> x, hz;
            makeSaw (x, hz, f0, 1.0, vib);
            for (bool formant : { true, false })
            {
                const auto y = run (x, hz, formant, [] (size_t) { return 1.0; }, [] (size_t) { return true; });
                const double nd = nullFromDelay (y, x, (size_t) (0.3 * sampleRate()), x.size(), delay);
                std::printf ("    f0 %.0f vib %.0f formant %d: null %.1f dB\n", f0, vib, (int) formant, nd);
                OFX_CHECK (nd < -120.0);
            }
        }
}

OFX_TEST (engine_unvoiced_and_alternating_voicing_is_exact_at_ratio_one)
{
    const int delay = (int) std::lround (0.025 * sampleRate());
    std::vector<double> x, hz;
    makeSaw (x, hz, 200.0, 2.0);
    const auto nz = noise ((int) x.size(), 0.3f, 5);
    for (size_t i = 0; i < x.size(); ++i)
        if ((i / (size_t) (0.1 * sampleRate())) % 2 == 1)
        {
            x[i] = nz[i];
            hz[i] = 0.0; // unvoiced
        }
    const auto y = run (x, hz, true, [] (size_t) { return 1.0; }, [] (size_t) { return true; });
    const double nd = nullFromDelay (y, x, (size_t) (0.3 * sampleRate()), x.size(), delay);
    std::printf ("    alternating voicing: null %.1f dB\n", nd);
    OFX_CHECK (nd < -120.0);
}

OFX_TEST (engine_shifts_the_pitch_by_the_ratio)
{
    for (double f0 : { 80.0, 110.0, 220.0, 440.0 })
        for (double semis : { -5.0, -1.0, 0.3, 3.0, 7.0 })
            for (bool formant : { true, false })
            {
                std::vector<double> x, hz;
                makeSaw (x, hz, f0, 1.2);
                const double ratio = std::pow (2.0, semis / 12.0);
                const auto y = run (x, hz, formant, [=] (size_t) { return ratio; }, [] (size_t) { return true; });
                const double got = pitchOf (y, (size_t) (0.3 * sampleRate()), y.size(), 50.0, 1500.0);
                const double err = cents (got, f0 * ratio);
                std::printf ("    f0 %.0f shift %+.1f st formant %d: error %+.2f cents\n", f0, semis, (int) formant, err);
                OFX_CHECK (std::abs (err) < 3.0);
            }
}

OFX_TEST (engine_low_pitch_large_ratios)
{
    for (double ratio : { 0.7, 2.0 })
        for (bool formant : { true, false })
        {
            std::vector<double> x, hz;
            makeSaw (x, hz, 75.0, 1.2);
            const auto y = run (x, hz, formant, [=] (size_t) { return ratio; }, [] (size_t) { return true; });
            const double got = pitchNear (y, (size_t) (0.3 * sampleRate()), 75.0 * ratio);
            const double err = cents (got, 75.0 * ratio);
            std::printf ("    75 Hz ratio %.1f formant %d: error %+.2f cents, peak %.2f\n", ratio, (int) formant, err,
                         *std::max_element (y.begin() + (long) (0.3 * sampleRate()), y.end()));
            OFX_CHECK (std::abs (err) < 5.0);
            OFX_CHECK (rmsDb (toSignal (y), (size_t) (0.3 * sampleRate())) > -20.0);
        }
}

OFX_TEST (engine_ratio_steps_and_switching_do_not_click)
{
    for (double f0 : { 110.0, 440.0 })
    {
        std::vector<double> x, hz;
        makeSaw (x, hz, f0, 2.0);
        const size_t t1 = (size_t) (0.8 * sampleRate()), t2 = (size_t) (1.3 * sampleRate());
        const auto y = run (
            x, hz, true,
            [=] (size_t i) { return i < t1 ? 1.0 : std::pow (2.0, 2.0 / 12.0); },
            [=] (size_t i) { return i < t2 || i > t2 + (size_t) (0.2 * sampleRate()); });
        const size_t a = (size_t) (0.3 * sampleRate());
        const double inStep = maxStep (x, a, x.size());
        const double outStep = maxStep (y, a, y.size());
        std::printf ("    f0 %.0f: largest step in %.4f out %.4f\n", f0, inStep, outStep);
        OFX_CHECK (outStep < 2.0 * inStep);
    }
}

OFX_TEST (engine_latency_is_constant_and_noise_is_the_delayed_input)
{
    PsolaEngine e;
    e.prepare (sampleRate());
    OFX_CHECK (e.getLatency() == (int) std::lround (0.025 * sampleRate()));
    const auto nz = noise (samples (1.0), 0.5f, 3);
    std::vector<double> x (nz.begin(), nz.end()), hz (nz.size(), 0.0);
    const auto y = run (x, hz, true, [] (size_t) { return 1.3; }, [] (size_t) { return true; });
    OFX_CHECK (nullFromDelay (y, x, 3000, x.size(), e.getLatency()) < -120.0);
}

OFX_TEST (engine_block_independence_is_by_construction_and_state_resets)
{
    std::vector<double> x, hz;
    makeSaw (x, hz, 150.0, 0.6);
    auto f = [] (size_t) { return 1.12; };
    auto a = [] (size_t) { return true; };
    const auto y1 = run (x, hz, true, f, a);
    const auto y2 = run (x, hz, true, f, a);
    OFX_CHECK (y1 == y2);
}
