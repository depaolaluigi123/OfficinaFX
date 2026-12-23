// Tests of Officina Chorus (see plugins/Chorus/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Fft.h>
#include <ofx/test/ProcessorTests.h>

#include <ChorusEngine.h>
#include <ChorusIds.h>
#include <ChorusProcessor.h>

#include <random>

using namespace ofx::chorus;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = ChorusProcessor;

/** Neutral filters: low cut at its minimum, tone at its maximum. */
void openFilters (Rig<Plugin>& rig)
{
    rig.set (ids::lowCut, 20.0f);
    rig.set (ids::tone, 20000.0f);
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

/** Pink noise without the content below about 40 Hz (so that the wet path with its low cut at the minimum 20 Hz
    does not remove energy that the input has and a level comparison is fair). */
Signal bandPink (int n, double rmsDb, unsigned seed)
{
    auto s = pinkNoise (n, rmsDb, seed);
    ofx::dsp::Biquad hp;
    hp.setCoeffs (ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::HighPass, ofxtest::sampleRate(), 40.0, 0.7071067811865476));
    for (auto& v : s)
        v = (float) hp.process ((double) v);
    return s;
}

double stereoRmsDb (const Signal& l, const Signal& r, size_t from)
{
    const double a = ofxtest::rmsLinear (l, from), b = ofxtest::rmsLinear (r, from);
    return ofxtest::toDb (std::sqrt (0.5 * (a * a + b * b)));
}

double correlation (const Signal& a, const Signal& b, size_t from)
{
    double ab = 0.0, aa = 0.0, bb = 0.0;
    for (size_t i = from; i < a.size(); ++i)
    {
        ab += (double) a[i] * b[i];
        aa += (double) a[i] * a[i];
        bb += (double) b[i] * b[i];
    }
    return ab / std::max (1.0e-30, std::sqrt (aa * bb));
}

/** Peak relative frequency deviation of a tone at f0 (phase derivative of the I/Q demodulated signal). */
double measureDeviation (const Signal& s, double f0, size_t from)
{
    const double fs = ofxtest::sampleRate();
    const int win = (int) std::lround (2.0 * fs / f0);
    const int lag = (int) std::lround (0.004 * fs);
    std::vector<double> ci (s.size() + 1, 0.0), cq (s.size() + 1, 0.0);
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * f0 * (double) i / fs;
        ci[i + 1] = ci[i] + (double) s[i] * std::cos (ph);
        cq[i + 1] = cq[i] + (double) s[i] * std::sin (ph);
    }
    std::vector<double> phase;
    double prev = 0.0, offset = 0.0;
    for (size_t i = from; i + (size_t) win < s.size(); ++i)
    {
        const double a = ci[i + (size_t) win] - ci[i], b = cq[i + (size_t) win] - cq[i];
        double ph = std::atan2 (b, a) + offset;
        if (! phase.empty())
        {
            while (ph - prev > ofxtest::kTestPi)
                ph -= 2.0 * ofxtest::kTestPi, offset -= 2.0 * ofxtest::kTestPi;
            while (ph - prev < -ofxtest::kTestPi)
                ph += 2.0 * ofxtest::kTestPi, offset += 2.0 * ofxtest::kTestPi;
        }
        phase.push_back (ph);
        prev = ph;
    }
    double peak = 0.0;
    for (size_t i = 0; i + (size_t) lag < phase.size(); ++i)
    {
        const double f = (phase[i + (size_t) lag] - phase[i]) / (2.0 * ofxtest::kTestPi * f0 * lag / fs);
        peak = std::max (peak, std::abs (f));
    }
    return peak;
}

double maxStep (const Signal& s, size_t from, size_t to)
{
    double m = 0.0;
    for (size_t i = from + 1; i < std::min (to, s.size()); ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}

/** Power spectrum (Welch, Hann, 16384 points) summed in third-octave bands from 63 Hz to 12.5 kHz. */
std::vector<double> bandPowers (const Signal& s, size_t from)
{
    const int order = 14, size = 1 << order;
    ofx::dsp::Fft fft (order);
    const double fs = ofxtest::sampleRate();
    std::vector<double> bin ((size_t) size / 2, 0.0);
    std::vector<ofx::dsp::Cpx> buf ((size_t) size);
    for (size_t pos = from; pos + (size_t) size <= s.size(); pos += (size_t) size / 2)
    {
        for (int i = 0; i < size; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / size);
            buf[(size_t) i] = { w * (double) s[pos + (size_t) i], 0.0 };
        }
        fft.forward (buf.data());
        for (int k = 0; k < size / 2; ++k)
            bin[(size_t) k] += buf[(size_t) k].re * buf[(size_t) k].re + buf[(size_t) k].im * buf[(size_t) k].im;
    }
    std::vector<double> bands;
    for (int b = -12; b <= 11; ++b)
    {
        const double fc = 1000.0 * std::pow (2.0, b / 3.0);
        const double lo = fc / std::pow (2.0, 1.0 / 6.0), hi = fc * std::pow (2.0, 1.0 / 6.0);
        double sum = 0.0;
        for (int k = 0; k < size / 2; ++k)
        {
            const double f = k * fs / size;
            if (f >= lo && f < hi)
                sum += bin[(size_t) k];
        }
        bands.push_back (sum);
    }
    return bands;
}

/** Clean steady-state reference: pitch-free sine with the given parameters (mix 50), maximum sample step. */
double steadyStep (const std::function<void (Rig<Plugin>&)>& setup, const Signal& in)
{
    Rig<Plugin> rig;
    setup (rig);
    const auto out = rig.run (in);
    return std::max (maxStep (out.l, (size_t) ofxtest::samples (0.5), out.l.size()),
                     maxStep (out.r, (size_t) ofxtest::samples (0.5), out.r.size()));
}
} // namespace

// ------------------------------------------------------------------------------------------------ mix
OFX_TEST (mix_zero_is_an_exact_null)
{
    for (int mode = 0; mode < 2; ++mode)
        for (int voices : { 1, 3, 4 })
        {
            Rig<Plugin> rig;
            rig.set (ids::mode, (float) mode);
            rig.set (ids::voices, (float) voices);
            rig.set (ids::mix, 0.0f);
            const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 3);
            const auto in2 = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 4);
            const auto out = rig.run (in, in2);
            bool exact = true;
            for (size_t i = 0; i < in.size(); ++i)
                exact = exact && ofxtest::sampleNear (out.l[i], in[i]) && ofxtest::sampleNear (out.r[i], in2[i]);
            OFX_CHECK (exact && "mix 0 must give the input");
        }

    // reaching mix 0 by a ramp (and with a mode change pending) also ends in an exact null
    Rig<Plugin> rig;
    const auto in = ofxtest::noise (ofxtest::samples (0.6), 0.5f, 8);
    rig.run (in);
    rig.set (ids::mix, 0.0f);
    rig.set (ids::mode, 1.0f);
    rig.run (in);
    const auto out = rig.run (in);
    bool exact = true;
    for (size_t i = 0; i < in.size(); ++i)
        exact = exact && ofxtest::sampleNear (out.l[i], in[i]) && ofxtest::sampleNear (out.r[i], in[i]);
    OFX_CHECK (exact && "after the ramp mix 0 must give the input");
}

OFX_TEST (mix_hundred_is_wet_only_and_delay_is_right)
{
    Rig<Plugin> rig;
    openFilters (rig);
    rig.set (ids::voices, 1.0f);
    rig.set (ids::depth, 0.0f);
    rig.set (ids::width, 0.0f);
    rig.set (ids::delay, 10.0f);
    rig.set (ids::mix, 100.0f);
    const int pos = 500;
    const auto out = rig.run (ofxtest::impulse (ofxtest::samples (0.3), pos, 0.5f), 333);
    const int expected = (int) std::lround (0.010 * ofxtest::sampleRate());
    const int measured = (int) ofxtest::peakPosition (out.l) - pos;
    std::printf ("    delay of the wet impulse: %d samples (expected %d), peak %.3f of 0.5\n", measured, expected,
                 ofxtest::peakLinear (out.l));
    OFX_CHECK (std::abs (measured - expected) <= 1);
    OFX_CHECK (ofxtest::peakLinear (out.l, 0, (size_t) pos + 5) < 1.0e-6 && "nothing of the dry signal at mix 100");
}

// ------------------------------------------------------------------------------------------------ pitch
OFX_TEST (pitch_deviation_follows_the_formula)
{
    struct Case
    {
        double rate, delay, depth;
    };
    const Case cases[] = { { 0.5, 10.0, 100.0 }, { 1.0, 10.0, 100.0 }, { 3.0, 10.0, 100.0 }, { 1.0, 4.0, 100.0 },
                           { 2.0, 20.0, 50.0 },  { 0.2, 6.0, 80.0 } };
    for (const auto& c : cases)
    {
        Rig<Plugin> rig;
        openFilters (rig);
        rig.set (ids::voices, 1.0f);
        rig.set (ids::mix, 100.0f);
        rig.set (ids::rate, (float) c.rate);
        rig.set (ids::delay, (float) c.delay);
        rig.set (ids::depth, (float) c.depth);
        const double seconds = std::max (3.0, 2.2 / c.rate + 0.5);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (seconds), 1000.0, -12.0));
        const double measured = measureDeviation (out.l, 1000.0, (size_t) ofxtest::samples (0.3));
        // the knob values are rounded by the parameter, so the formula uses the values the plugin holds
        const double rate = rig.get (ids::rate), delay = rig.get (ids::delay), depth = rig.get (ids::depth) * 0.01;
        const double expected = peakPitchDeviation (rate, modulationMs (depth, delay, rate));
        std::printf ("    rate %.2f Hz delay %.1f ms depth %.0f %%: deviation %.3f %% (formula %.3f %%, ratio %.3f)\n", rate,
                     delay, depth * 100.0, measured * 100.0, expected * 100.0, measured / expected);
        OFX_CHECK (std::abs (measured / expected - 1.0) <= 0.10);
    }
}

OFX_TEST (modulation_amplitude_stays_inside_the_delay)
{
    for (double delay : { 2.0, 3.0, 10.0, 30.0 })
        for (double rate : { 0.05, 1.0, 8.0 })
        {
            const double a = modulationMs (1.0, delay, rate);
            OFX_CHECK (a <= 5.0 + 1.0e-9);
            OFX_CHECK (delay - a * 1.0 >= 0.5 + 0.1 * (delay - 0.5) - 1.0e-9);
        }
}

// ------------------------------------------------------------------------------------------------ stereo
OFX_TEST (width_decorrelates_and_zero_width_is_mono)
{
    const auto in = pinkNoise (ofxtest::samples (3.0), -20.0, 11);
    double corr[4] = {};
    int k = 0;
    for (float width : { 0.0f, 25.0f, 60.0f, 100.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::voices, 2.0f);
        rig.set (ids::depth, 40.0f);
        rig.set (ids::mix, 100.0f);
        rig.set (ids::width, width);
        const auto out = rig.run (in);
        corr[k] = correlation (out.l, out.r, (size_t) ofxtest::samples (0.3));
        std::printf ("    width %3.0f %%: L/R correlation %.3f\n", (double) width, corr[k]);
        if (width == 0.0f)
        {
            bool same = true;
            for (size_t i = 0; i < out.l.size(); ++i)
                same = same && ofxtest::sampleNear (out.l[i], out.r[i]);
            OFX_CHECK (same && "width 0 with a mono input must give L == R");
        }
        ++k;
    }
    OFX_CHECK (corr[0] > 0.999);
    OFX_CHECK (corr[1] < corr[0] && corr[2] < corr[1] && corr[3] < corr[2]);
    
}

OFX_TEST (width_zero_is_mono_in_ensemble_too)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, 1.0f);
    rig.set (ids::width, 0.0f);
    const auto out = rig.run (ofxtest::noise (ofxtest::samples (0.6), 0.4f, 12));
    bool same = true;
    for (size_t i = 0; i < out.l.size(); ++i)
        same = same && ofxtest::sampleNear (out.l[i], out.r[i]);
    OFX_CHECK (same);
}

// ------------------------------------------------------------------------------------------------ mono sum
OFX_TEST (mono_sum_has_no_deep_holes)
{
    const auto in = pinkNoise (ofxtest::samples (8.0), -20.0, 5);
    const auto inBands = bandPowers (in, (size_t) ofxtest::samples (0.5));
    // every factory preset (the first one is the default setting)
    for (int preset = 0; preset < 7; ++preset)
    {
        Rig<Plugin> rig;
        OFX_CHECK (rig.proc.getPresets().loadPreset (preset));
        const auto out = rig.run (in);
        Signal sum (out.l.size());
        for (size_t i = 0; i < sum.size(); ++i)
            sum[i] = 0.5f * (out.l[i] + out.r[i]);
        const auto outBands = bandPowers (sum, (size_t) ofxtest::samples (0.5));
        std::vector<double> gain;
        for (size_t b = 0; b < outBands.size(); ++b)
            gain.push_back (10.0 * std::log10 (std::max (1.0e-30, outBands[b]) / std::max (1.0e-30, inBands[b])));
        auto sorted = gain;
        std::sort (sorted.begin(), sorted.end());
        const double median = 0.5 * (sorted[sorted.size() / 2 - 1] + sorted[sorted.size() / 2]);
        double worst = 0.0;
        size_t worstBand = 0;
        for (size_t b = 0; b < gain.size(); ++b)
            if (std::abs (gain[b] - median) > worst)
                worst = std::abs (gain[b] - median), worstBand = b;
        std::printf ("    preset %d: median band gain %.2f dB, worst band deviation %.2f dB (band %.0f Hz)\n", preset, median,
                     worst, 1000.0 * std::pow (2.0, ((double) worstBand - 12.0) / 3.0));
        OFX_CHECK (worst <= 6.0);
    }
}

// ------------------------------------------------------------------------------------------------ levels
OFX_TEST (wet_level_is_the_same_for_one_to_four_voices)
{
    const auto in = bandPink (ofxtest::samples (4.0), -20.0, 6);
    const size_t from = (size_t) ofxtest::samples (0.5);
    const double inDb = ofxtest::rmsDb (in, from);
    double lo = 1.0e9, hi = -1.0e9;
    for (int n = 1; n <= 4; ++n)
    {
        Rig<Plugin> rig;
        openFilters (rig);
        rig.set (ids::voices, (float) n);
        rig.set (ids::mix, 100.0f);
        const auto out = rig.run (in);
        const double rel = stereoRmsDb (out.l, out.r, from) - inDb;
        std::printf ("    %d voices: wet level %+.2f dB re input\n", n, rel);
        OFX_CHECK (std::abs (rel) <= 1.5);
        lo = std::min (lo, rel);
        hi = std::max (hi, rel);
    }
    OFX_CHECK (hi - lo <= 1.5);

    // also with the default filters and with a different width
    for (float width : { 0.0f, 50.0f })
        for (int n = 1; n <= 4; ++n)
        {
            Rig<Plugin> rig;
            rig.set (ids::voices, (float) n);
            rig.set (ids::width, width);
            rig.set (ids::mix, 100.0f);
            const auto out = rig.run (in);
            std::printf ("    width %.0f %%, %d voices, default filters: %+.2f dB re input\n", (double) width, n,
                         stereoRmsDb (out.l, out.r, from) - inDb);
        }
}

OFX_TEST (ensemble_wet_level)
{
    const auto in = bandPink (ofxtest::samples (4.0), -20.0, 7);
    const size_t from = (size_t) ofxtest::samples (0.5);
    Rig<Plugin> rig;
    openFilters (rig);
    rig.set (ids::mode, 1.0f);
    rig.set (ids::mix, 100.0f);
    const auto out = rig.run (in);
    const double rel = stereoRmsDb (out.l, out.r, from) - ofxtest::rmsDb (in, from);
    std::printf ("    ensemble wet level %+.2f dB re input\n", rel);
    OFX_CHECK (std::abs (rel) <= 1.5);
}

OFX_TEST (output_gain_and_safety_limit)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    rig.set (ids::outGain, 6.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.5), 1000.0, -12.0));
    const double gain = ofxtest::peakDbTail (out.l, 0.2) + 12.0;
    std::printf ("    output gain 6 dB: measured %.2f dB\n", gain);
    OFX_CHECK_NEAR (gain, 6.0, 0.1);

    Rig<Plugin> loud;
    loud.set (ids::outGain, 12.0f);
    const auto big = loud.run (ofxtest::sine (ofxtest::samples (0.3), 500.0, 30.0));
    OFX_CHECK (ofxtest::isBounded (big.l, 32.001f) && ofxtest::isBounded (big.r, 32.001f));
}

// ------------------------------------------------------------------------------------------------ filters
OFX_TEST (low_cut_and_tone_act_on_the_wet_signal_only)
{
    auto level = [] (double hz, float lowCut, float tone, float mix)
    {
        Rig<Plugin> rig;
        rig.set (ids::lowCut, lowCut);
        rig.set (ids::tone, tone);
        rig.set (ids::mix, mix);
        rig.set (ids::depth, 0.0f);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.8), hz, -12.0));
        return ofxtest::peakDbTail (out.l, 0.3) + 12.0;
    };
    // mix 100 (wet only): the filters act
    const double lowAtCut = level (100.0, 100.0f, 20000.0f, 100.0f);
    const double lowBelow = level (25.0, 100.0f, 20000.0f, 100.0f);
    const double highAt = level (4000.0, 20.0f, 4000.0f, 100.0f);
    std::printf ("    wet only: low cut 100 Hz at 100 Hz %.2f dB, at 25 Hz %.2f dB; tone 4 kHz at 4 kHz %.2f dB\n", lowAtCut,
                 lowBelow, highAt);
    OFX_CHECK_NEAR (lowAtCut, -3.0, 0.8);
    OFX_CHECK (lowBelow < -20.0);
    OFX_CHECK_NEAR (highAt, -3.0, 0.8);
    // mix 0: the filters do nothing
    OFX_CHECK_NEAR (level (25.0, 500.0f, 1000.0f, 0.0f), 0.0, 0.001);
}

// ------------------------------------------------------------------------------------------------ clicks
OFX_TEST (changes_do_not_click)
{
    const double fs = ofxtest::sampleRate();
    // 0.5 s settling + 16 changes x (0.3 s measured + 0.3 s settling) = 10.1 s of input are read below
    const int total = ofxtest::samples (10.5);
    const auto in = ofxtest::sine (total, 1000.0, -12.0);

    // reference: largest step of the steady tone for the configurations used below
    double ref = 0.0;
    for (int mode = 0; mode < 2; ++mode)
        for (int voices : { 1, 2, 4 })
            for (float delay : { 3.0f, 10.0f, 25.0f })
                ref = std::max (ref, steadyStep ([&] (Rig<Plugin>& r)
                                                 {
                                                     r.set (ids::mode, (float) mode);
                                                     r.set (ids::voices, (float) voices);
                                                     r.set (ids::delay, delay);
                                                     r.set (ids::depth, 70.0f);
                                                 },
                                                 ofxtest::sine (ofxtest::samples (1.5), 1000.0, -12.0)));
    std::printf ("    reference sample step %.4f\n", ref);

    struct Change
    {
        const char* name;
        const char* id;
        float value;
    };
    const Change changes[] = { { "mode", ids::mode, 1.0f },    { "voices", ids::voices, 4.0f }, { "voices", ids::voices, 1.0f },
                               { "delay", ids::delay, 25.0f }, { "delay", ids::delay, 2.5f },   { "rate", ids::rate, 7.0f },
                               { "rate", ids::rate, 0.1f },    { "width", ids::width, 0.0f },   { "width", ids::width, 100.0f },
                               { "depth", ids::depth, 100.0f },{ "depth", ids::depth, 0.0f },   { "mix", ids::mix, 100.0f },
                               { "mix", ids::mix, 10.0f },     { "mode", ids::mode, 0.0f },     { "lowCut", ids::lowCut, 400.0f },
                               { "tone", ids::tone, 2000.0f } };
    Rig<Plugin> rig;
    rig.set (ids::depth, 70.0f);
    rig.set (ids::delay, 10.0f);
    Signal outL, outR;
    size_t pos = 0;
    double worst = 0.0;
    const char* worstName = "";
    const size_t step = (size_t) ofxtest::samples (0.3);
    // settle, then apply one change every 0.3 s and measure the largest step in the 0.3 s after it
    {
        const auto o = rig.run (Signal (in.begin(), in.begin() + (long) ofxtest::samples (0.5)));
        outL = o.l;
        outR = o.r;
        pos = outL.size();
    }
    for (const auto& c : changes)
    {
        rig.set (c.id, c.value);
        const auto o = rig.run (Signal (in.begin() + (long) pos, in.begin() + (long) (pos + step)));
        outL.insert (outL.end(), o.l.begin(), o.l.end());
        outR.insert (outR.end(), o.r.begin(), o.r.end());
        const double s = std::max (maxStep (outL, pos, pos + step), maxStep (outR, pos, pos + step));
        if (s > worst)
            worst = s, worstName = c.name;
        pos += step;
        // let it settle before the next change (delay glides take 100 ms)
        const auto settle = rig.run (Signal (in.begin() + (long) pos, in.begin() + (long) (pos + step)));
        pos += step;
        (void) settle;
    }
    std::printf ("    largest step after a change %.4f (%s), ratio to reference %.2f\n", worst, worstName, worst / ref);
    OFX_CHECK (worst <= 1.5 * ref);
    (void) fs;
}

// ------------------------------------------------------------------------------------------------ misc
OFX_TEST (ensemble_ignores_the_voices_parameter)
{
    const auto in = ofxtest::noise (ofxtest::samples (0.7), 0.4f, 13);
    Rig<Plugin> a, b;
    for (auto* r : { &a, &b })
        r->set (ids::mode, 1.0f);
    a.set (ids::voices, 1.0f);
    b.set (ids::voices, 4.0f);
    const auto oa = a.run (in), ob = b.run (in);
    bool same = true;
    for (size_t i = 0; i < in.size(); ++i)
        same = same && ofxtest::sampleNear (oa.l[i], ob.l[i]) && ofxtest::sampleNear (oa.r[i], ob.r[i]);
    OFX_CHECK (same);
}

OFX_TEST (output_does_not_depend_on_block_size)
{
    const auto in = pinkNoise (ofxtest::samples (1.5), -18.0, 14);
    auto render = [&] (const std::vector<int>& sizes)
    {
        Rig<Plugin> rig;
        rig.set (ids::voices, 3.0f);
        rig.set (ids::lowCut, 220.0f);
        rig.set (ids::tone, 5000.0f);
        auto first = rig.run (in, in, nullptr, nullptr, sizes);
        rig.set (ids::mode, 1.0f);
        rig.set (ids::delay, 17.0f);
        rig.set (ids::rate, 2.5f);
        auto second = rig.run (in, in, nullptr, nullptr, sizes);
        first.l.insert (first.l.end(), second.l.begin(), second.l.end());
        first.r.insert (first.r.end(), second.r.begin(), second.r.end());
        return first;
    };
    const auto ref = render ({ 480 });
    double worst = 0.0;
    for (const auto& sizes : { std::vector<int> { 1 }, std::vector<int> { 7, 64, 1, 333 }, std::vector<int> { 4096 } })
    {
        const auto o = render (sizes);
        for (size_t i = 0; i < ref.l.size(); ++i)
            worst = std::max ({ worst, (double) std::abs (o.l[i] - ref.l[i]), (double) std::abs (o.r[i] - ref.r[i]) });
    }
    std::printf ("    largest difference between block sizes: %.3g\n", worst);
    OFX_CHECK (worst <= ofxtest::kSampleTolerance);
}

OFX_TEST (reported_latency_is_zero)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
}

OFX_TEST (defaults_and_text)
{
    Rig<Plugin> rig;
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::mode), 0.0f) && ofxtest::paramNear (rig.get (ids::voices), 2.0f));
    OFX_CHECK_NEAR (rig.get (ids::rate), 0.6, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::depth), 40.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::delay), 10.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::width), 100.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::lowCut), 100.0, 0.01);
    OFX_CHECK_NEAR (rig.get (ids::tone), 12000.0, 0.1);
    OFX_CHECK_NEAR (rig.get (ids::mix), 50.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::outGain), 0.0, 1.0e-4);
    auto text = [&] (const char* id) { return rig.proc.getState().getParameter (id)->getText (rig.proc.getState().getParameter (id)->getValue(), 32); };
    std::printf ("    default texts: %s | %s | %s | %s | %s | %s | %s\n", text (ids::voices).toRawUTF8(), text (ids::rate).toRawUTF8(),
                 text (ids::delay).toRawUTF8(), text (ids::lowCut).toRawUTF8(), text (ids::tone).toRawUTF8(),
                 text (ids::mix).toRawUTF8(), text (ids::outGain).toRawUTF8());
}

// ------------------------------------------------------------------------------------------------ generic
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_ensemble) { ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& r) { r.set (ids::mode, 1.0f); }); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency) { ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::mix, 0.0f); }); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (processing_cost_information)
{
    if (ofxtest::skipCpuCheck())
        return;
    const auto in = ofxtest::noise (ofxtest::samples (4.0), 0.3f, 5);
    for (int mode = 0; mode < 2; ++mode)
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) mode);
        rig.set (ids::voices, 4.0f);
        const double start = juce::Time::getMillisecondCounterHiRes();
        rig.run (in);
        std::printf ("    %s: %.2f %% of one core\n", mode == 0 ? "chorus, 4 voices" : "ensemble",
                     (juce::Time::getMillisecondCounterHiRes() - start) / 40.0);
    }
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::chorus::ChorusProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::chorus::ChorusProcessor>(); }
