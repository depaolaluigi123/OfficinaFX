// Tests of Officina Frequency Shifter (see plugins/FrequencyShifter/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <FreqShiftCommon.h>
#include <FreqShiftDsp.h>
#include <FreqShiftIds.h>
#include <FreqShiftProcessor.h>

#include <complex>

using namespace ofx::fshift;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = FrequencyShifterProcessor;
using Stereo = Rig<Plugin>::Stereo;

/** Neutral settings: shift mode, no shift, no feedback, no LFO, no spread, wet only, unity gain. */
void neutral (Rig<Plugin>& rig)
{
    rig.set (ids::mode, (float) kShift);
    rig.set (ids::frequency, 0.0f);
    rig.set (ids::fine, 0.0f);
    rig.set (ids::spread, 0.0f);
    rig.set (ids::feedback, 0.0f);
    rig.set (ids::delayTime, 0.0f);
    rig.set (ids::sync, 0.0f);
    rig.set (ids::lfoDepth, 0.0f);
    rig.set (ids::mix, 100.0f);
    rig.set (ids::outGain, 0.0f);
}

/** Complex amplitude of the component at `f` Hz (an integer number of cycles in the window) in [from, from + len). */
std::complex<double> componentAt (const Signal& s, double f, size_t from, size_t len)
{
    const double fs = ofxtest::sampleRate();
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < len; ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * f * (double) (from + i) / fs;
        re += s[from + i] * std::cos (ph);
        im -= s[from + i] * std::sin (ph);
    }
    return { 2.0 * re / (double) len, 2.0 * im / (double) len };
}

double dbOf (double amp) { return ofxtest::toDb (amp); }

/** Frequency error of a tone near `f` (Hz): phase drift between the two halves of the window. */
double frequencyError (const Signal& s, double f, size_t from, size_t len)
{
    const auto a = componentAt (s, f, from, len / 2);
    const auto b = componentAt (s, f, from + len / 2, len / 2);
    const double dphi = std::arg (b / a);
    return dphi / (2.0 * ofxtest::kTestPi * (double) (len / 2) / ofxtest::sampleRate());
}

double maxStep (const Signal& s, size_t from, size_t to)
{
    double m = 0.0;
    for (size_t i = std::max<size_t> (from, 1); i < std::min (to, s.size()); ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}

Stereo runWithJump (Rig<Plugin>& rig, const Signal& in, size_t jumpAt, const std::function<void()>& jump)
{
    const Signal a (in.begin(), in.begin() + (long) jumpAt), b (in.begin() + (long) jumpAt, in.end());
    const auto o1 = rig.run (a, a);
    jump();
    const auto o2 = rig.run (b, b);
    Stereo out = o1;
    out.l.insert (out.l.end(), o2.l.begin(), o2.l.end());
    out.r.insert (out.r.end(), o2.r.begin(), o2.r.end());
    return out;
}

int latencyOf (Rig<Plugin>& rig) { return rig.proc.getLatencySamples(); }
} // namespace

// ---------------------------------------------------------------------------------------------- generic checks
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_ring) { ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& r) { r.set (ids::mode, (float) kRing); }); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (param_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (latency_matches_impulse_with_mix_0)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { neutral (r); r.set (ids::mix, 0.0f); }, 0);
}

OFX_TEST (latency_is_constant_in_both_modes_and_exact)
{
    Rig<Plugin> rig;
    neutral (rig);
    const int l0 = latencyOf (rig);
    rig.set (ids::mode, (float) kRing);
    rig.set (ids::frequency, 700.0f);
    rig.set (ids::waveform, (float) kSquare);
    rig.run (ofxtest::noise (2000, 0.3f, 3));
    const int l1 = latencyOf (rig);
    std::printf ("    latency %d samples (shift) %d (ring)\n", l0, l1);
    OFX_CHECK (l0 == l1 && l0 > 0 && l0 < 64);
    // ring mode, mix 0: the delayed impulse sits exactly at the latency
    rig.set (ids::mix, 0.0f);
    rig.run (ofxtest::silence (ofxtest::samples (0.3))); // the mix glides for 20 ms
    const auto out = rig.run (ofxtest::impulse (4000, 1000, 0.5f));
    OFX_CHECK ((int) ofxtest::peakPosition (out.l) == 1000 + l1);
}

// ---------------------------------------------------------------------------------------------- Hilbert pair
OFX_TEST (hilbert_pair_is_a_quadrature_pair)
{
    for (double fs2 : { 2.0 * ofxtest::sampleRate(), 88200.0, 192000.0 })
    {
        const auto a = hilbertCoefficients (HilbertPair::kSections, 15.0 / fs2);
        double worst = -300.0, worstF = 0.0, maxPhaseErr = 0.0, maxMagErr = 0.0;
        for (double f = 30.0; f <= 18000.0; f *= 1.01)
        {
            const double w = 2.0 * ofxtest::kTestPi * f / fs2;
            const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
            std::complex<double> h0 = 1.0, h1 = z1;
            for (int c = 0; c < HilbertPair::kSections; ++c)
            {
                const std::complex<double> s = (a[(size_t) c] - z2) / (1.0 - a[(size_t) c] * z2);
                (c % 2 == 0 ? h0 : h1) *= s;
            }
            const std::complex<double> j (0.0, 1.0);
            const double rej = dbOf (std::abs (h0 - j * h1) / std::abs (h0 + j * h1));
            if (rej > worst)
            {
                worst = rej;
                worstF = f;
            }
            maxPhaseErr = std::max (maxPhaseErr, std::abs (std::arg (h1 / h0) + 0.5 * ofxtest::kTestPi));
            maxMagErr = std::max (maxMagErr, std::abs (std::abs (h0) - 1.0));
        }
        std::printf ("    fs2 %.0f: unwanted sideband at most %.1f dB (at %.0f Hz), phase error %.4f rad, |H| error %.1e\n",
                     fs2, worst, worstF, maxPhaseErr, maxMagErr);
        OFX_CHECK (worst < -60.0);
    }
}

// ---------------------------------------------------------------------------------------------- shifting
OFX_TEST (shift_100_hz_moves_the_tone_up_cleanly)
{
    const double fs = ofxtest::sampleRate();
    for (double fin : { 50.0, 200.0, 1000.0, 5000.0, 12000.0 })
    {
        Rig<Plugin> rig;
        neutral (rig);
        rig.set (ids::frequency, 100.0f);
        const int n = ofxtest::samples (2.2);
        const auto out = rig.run (ofxtest::sine (n, fin, -6.0));
        const size_t len = (size_t) fs, from = (size_t) n - len;
        const double amp = ofxtest::fromDb (-6.0);
        const double wanted = std::abs (componentAt (out.l, fin + 100.0, from, len));
        const double image = std::abs (componentAt (out.l, std::abs (fin - 100.0), from, len));
        const double gain = dbOf (wanted / amp);
        const double err = frequencyError (out.l, fin + 100.0, from, len);
        std::printf ("    %6.0f Hz + 100: gain %+.3f dB, opposite sideband %.1f dB, frequency error %+.4f Hz\n", fin, gain,
                     dbOf (image / wanted), err);
        OFX_CHECK (std::abs (err) < 0.1);
        OFX_CHECK (dbOf (image / wanted) < -50.0);
        OFX_CHECK (std::abs (gain) <= 0.2);
    }
}

OFX_TEST (negative_shift_moves_the_tone_down)
{
    Rig<Plugin> rig;
    neutral (rig);
    rig.set (ids::frequency, -300.0f);
    rig.set (ids::fine, 2.0f);
    const int n = ofxtest::samples (2.2);
    const auto out = rig.run (ofxtest::sine (n, 2000.0, -6.0));
    const size_t len = (size_t) ofxtest::sampleRate(), from = (size_t) n - len;
    const double wanted = std::abs (componentAt (out.l, 1702.0, from, len));
    const double image = std::abs (componentAt (out.l, 2298.0, from, len));
    std::printf ("    2000 Hz - 298 (frequency -300 + fine +2): gain %+.3f dB, opposite sideband %.1f dB\n",
                 dbOf (wanted / ofxtest::fromDb (-6.0)), dbOf (image / wanted));
    OFX_CHECK (dbOf (image / wanted) < -50.0);
    OFX_CHECK (std::abs (dbOf (wanted / ofxtest::fromDb (-6.0))) <= 0.2);
}

OFX_TEST (frequency_range_is_skewed_symmetric_and_legal_everywhere)
{
    Rig<Plugin> rig;
    auto* p = rig.proc.getState().getParameter (ids::frequency);
    const auto range = rig.proc.getState().getParameterRange (ids::frequency);
    OFX_CHECK (p != nullptr);
    OFX_CHECK (std::abs (range.convertFrom0to1 (0.5f)) < 1.0e-3f);
    OFX_CHECK (range.convertFrom0to1 (0.0f) == -5000.0f && range.convertFrom0to1 (1.0f) == 5000.0f);
    OFX_CHECK (std::abs (range.convertFrom0to1 (0.75f) - 625.0f) < 0.5f); // 5000 * 0.5^3
    float prev = -1.0e9f;
    bool ok = true;
    for (int i = 0; i <= 1000; ++i)
    {
        const float v = range.convertFrom0to1 ((float) i / 1000.0f);
        ok = ok && v >= prev && std::abs (range.convertFrom0to1 (range.convertTo0to1 (v)) - v) < 0.05f
             && range.snapToLegalValue (v) == v;
        prev = v;
    }
    OFX_CHECK (ok);
    OFX_CHECK (std::abs (rig.get (ids::frequency) - 50.0f) < 1.0e-3f);
    OFX_CHECK (p->getText (p->convertTo0to1 (-1250.0f), 32).contains ("-1.25 kHz"));
    OFX_CHECK (std::abs (p->convertFrom0to1 (p->getValueForText ("-1.25 kHz")) + 1250.0f) < 2.0f);
}

OFX_TEST (spread_100_percent_shifts_the_channels_in_opposite_directions)
{
    Rig<Plugin> rig;
    neutral (rig);
    rig.set (ids::frequency, 200.0f);
    rig.set (ids::spread, 100.0f);
    const int n = ofxtest::samples (2.2);
    const auto out = rig.run (ofxtest::sine (n, 1000.0, -6.0));
    const size_t len = (size_t) ofxtest::sampleRate(), from = (size_t) n - len;
    const double lUp = std::abs (componentAt (out.l, 1200.0, from, len)), lDown = std::abs (componentAt (out.l, 800.0, from, len));
    const double rUp = std::abs (componentAt (out.r, 1200.0, from, len)), rDown = std::abs (componentAt (out.r, 800.0, from, len));
    std::printf ("    L: 1200 Hz %.1f dB, 800 Hz %.1f dB;  R: 800 Hz %.1f dB, 1200 Hz %.1f dB (re input)\n",
                 dbOf (lUp / 0.5), dbOf (lDown / 0.5), dbOf (rDown / 0.5), dbOf (rUp / 0.5));
    OFX_CHECK (dbOf (lUp / 0.5) > -0.5 && dbOf (rDown / 0.5) > -0.5);
    OFX_CHECK (dbOf (lDown / lUp) < -50.0 && dbOf (rUp / rDown) < -50.0);

    // spread 50 % leaves the right channel unshifted
    rig.set (ids::spread, 50.0f);
    const auto half = rig.run (ofxtest::sine (n, 1000.0, -6.0));
    const double rSame = std::abs (componentAt (half.r, 1000.0, from, len));
    OFX_CHECK (dbOf (rSame / 0.5) > -0.5);
}

// ---------------------------------------------------------------------------------------------- ring modulator
OFX_TEST (ring_sine_gives_two_sidebands_at_minus_6_db)
{
    Rig<Plugin> rig;
    neutral (rig);
    rig.set (ids::mode, (float) kRing);
    rig.set (ids::frequency, 300.0f);
    const int n = ofxtest::samples (2.0);
    const auto out = rig.run (ofxtest::sine (n, 1000.0, -6.0));
    const size_t len = (size_t) ofxtest::sampleRate(), from = (size_t) n - len;
    const double a = ofxtest::fromDb (-6.0);
    const double lo = dbOf (std::abs (componentAt (out.l, 700.0, from, len)) / a);
    const double hi = dbOf (std::abs (componentAt (out.l, 1300.0, from, len)) / a);
    const double carrier = dbOf (std::abs (componentAt (out.l, 300.0, from, len)) / a);
    const double input = dbOf (std::abs (componentAt (out.l, 1000.0, from, len)) / a);
    std::printf ("    ring 300 Hz on 1 kHz: 700 Hz %.2f dB, 1300 Hz %.2f dB, carrier %.1f dB, input %.1f dB\n", lo, hi, carrier, input);
    OFX_CHECK (std::abs (lo + 6.02) < 0.2 && std::abs (hi + 6.02) < 0.2);
    OFX_CHECK (carrier < -80.0);
    OFX_CHECK (input < -60.0);
}

OFX_TEST (ring_square_carrier_at_4_khz_has_no_audible_aliases)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    neutral (rig);
    rig.set (ids::mode, (float) kRing);
    rig.set (ids::waveform, (float) kSquare);
    rig.set (ids::frequency, 4000.0f);
    const int n = ofxtest::samples (2.0);
    const double fin = 1234.0;
    const auto out = rig.run (ofxtest::sine (n, fin, -6.0));
    const size_t len = (size_t) fs, from = (size_t) n - len;

    // remove every component that a perfect square carrier would produce, what is left is aliasing and noise
    Signal rest (out.l.begin() + (long) from, out.l.end());
    double strongest = 0.0;
    for (int h = 1; 4000.0 * h - fin < 0.5 * fs; h += 2)
        for (double f : { 4000.0 * h - fin, 4000.0 * h + fin })
        {
            if (f >= 0.5 * fs - 1.0)
                continue;
            const auto c = componentAt (out.l, f, from, len);
            strongest = std::max (strongest, std::abs (c));
            for (size_t i = 0; i < len; ++i)
            {
                const double ph = 2.0 * ofxtest::kTestPi * f * (double) (from + i) / fs;
                rest[i] -= (float) (c.real() * std::cos (ph) - c.imag() * std::sin (ph));
            }
        }
    const double aliasDb = ofxtest::toDb (std::sqrt (2.0) * ofxtest::rmsLinear (rest)) - dbOf (strongest);
    std::printf ("    4 kHz square carrier on %.0f Hz: strongest sideband %.1f dB, everything else %.1f dB below it\n", fin,
                 dbOf (strongest), -aliasDb);
    OFX_CHECK (aliasDb < -55.0);
}

OFX_TEST (triangle_and_square_carriers_are_band_limited_and_bounded)
{
    for (int shape : { 1, 2 })
    {
        double maxAbs = 0.0, mean = 0.0;
        const double dt = 0.0123;
        double p = 0.0;
        const int n = 100000;
        for (int i = 0; i < n; ++i)
        {
            const double v = carrierValue (shape, p, dt);
            maxAbs = std::max (maxAbs, std::abs (v));
            mean += v;
            p += dt;
            p -= std::floor (p);
        }
        std::printf ("    carrier %d: peak %.3f, mean %+.5f\n", shape, maxAbs, mean / n);
        OFX_CHECK (maxAbs < 1.15 && maxAbs > 0.9);
        OFX_CHECK (std::abs (mean / n) < 0.01);
    }
}

// ---------------------------------------------------------------------------------------------- transparency
OFX_TEST (mix_0_is_an_exact_copy_of_the_delayed_input)
{
    Rig<Plugin> rig;
    neutral (rig);
    rig.set (ids::mode, (float) kRing);
    rig.set (ids::frequency, 777.0f);
    rig.set (ids::feedback, 60.0f);
    rig.set (ids::delayTime, 30.0f);
    rig.set (ids::lfoDepth, 300.0f);
    rig.set (ids::spread, 40.0f);
    rig.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (1.0), 0.7f, 8);
    const auto out = rig.run (in);
    const int lat = latencyOf (rig);
    size_t differing = 0;
    for (size_t i = (size_t) ofxtest::samples (0.1); i < in.size(); ++i)
        differing += ! ofxtest::sampleNear (out.l[i], in[i - (size_t) lat]) || ! ofxtest::sampleNear (out.r[i], in[i - (size_t) lat]) ? 1 : 0;
    std::printf ("    mix 0: %zu samples differ from the input delayed by %d\n", differing, lat);
    OFX_CHECK (differing == 0);
}

OFX_TEST (zero_shift_is_flat_from_30_hz_to_18_khz)
{
    double worst = 0.0;
    for (double f : { 30.0, 45.0, 70.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 12000.0, 15000.0, 17000.0, 18000.0 })
    {
        Rig<Plugin> rig;
        neutral (rig);
        const int n = ofxtest::samples (2.5);
        const auto out = rig.run (ofxtest::sine (n, f, -6.0));
        const size_t len = (size_t) ofxtest::sampleRate(), from = (size_t) n - len;
        const double g = dbOf (std::abs (componentAt (out.l, f, from, len)) / ofxtest::fromDb (-6.0));
        worst = std::max (worst, std::abs (g));
        if (std::abs (g) > 0.2)
            std::printf ("    %.0f Hz: %+.3f dB\n", f, g);
    }
    std::printf ("    f = 0, feedback 0: largest deviation %.3f dB\n", worst);
    OFX_CHECK (worst <= 0.2);
}

OFX_TEST (output_gain_and_mix_blend)
{
    Rig<Plugin> rig;
    neutral (rig);
    rig.set (ids::mix, 0.0f);
    rig.set (ids::outGain, 6.0f);
    const int n = ofxtest::samples (1.0);
    const auto in = ofxtest::sine (n, 1000.0, -12.0);
    const auto out = rig.run (in);
    const double g = ofxtest::rmsDb (out.l, (size_t) n / 2) - ofxtest::rmsDb (in, (size_t) n / 2);
    OFX_CHECK (std::abs (g - 6.0) < 0.05);
}

// ---------------------------------------------------------------------------------------------- feedback
OFX_TEST (feedback_95_percent_with_loud_noise_stays_bounded_and_decays)
{
    for (double delayMs : { 0.0, 37.0 })
    {
        Rig<Plugin> rig;
        neutral (rig);
        rig.set (ids::frequency, 50.0f);
        rig.set (ids::feedback, 95.0f);
        rig.set (ids::delayTime, (float) delayMs);
        const auto loud = rig.run (ofxtest::noise (ofxtest::samples (10.0), 1.0f, 17), 480);
        const double peak = std::max (ofxtest::peakDb (loud.l), ofxtest::peakDb (loud.r));
        const double loudRms = ofxtest::rmsDb (loud.l, loud.l.size() - (size_t) ofxtest::samples (1.0));
        const auto quiet = rig.run (ofxtest::silence (ofxtest::samples (10.0)), 480);
        const double early = ofxtest::rmsDb (quiet.l, 0, (size_t) ofxtest::samples (1.0));
        const double late = ofxtest::rmsDb (quiet.l, quiet.l.size() - (size_t) ofxtest::samples (1.0));
        std::printf ("    feedback 95 %%, delay %.0f ms, 10 s full-scale noise: peak %.2f dBFS, RMS %.1f dB; after the input stops: "
                     "first second %.1f dB, last second %.1f dB\n", delayMs, peak, loudRms, early, late);
        OFX_CHECK (peak < 12.0);
        OFX_CHECK (ofxtest::allFinite (loud.l) && ofxtest::allFinite (quiet.l));
        OFX_CHECK (late < loudRms - 40.0);
        OFX_CHECK (late < early - 20.0 || late < -90.0);
    }
}

OFX_TEST (feedback_delay_sets_the_echo_time_and_sync_follows_the_tempo)
{
    struct Case { bool sync; double delayMs; int division; double expectedMs; };
    // division 1/8 straight at the default tempo (120 bpm, no host) is 250 ms; 1/4 dotted is 750 ms
    const Case cases[] = { { false, 100.0, 0, 100.0 }, { false, 300.0, 0, 300.0 }, { true, 0.0, 2 * 3, 250.0 }, { true, 0.0, 3 * 3 + 1, 750.0 } };
    for (const auto& c : cases)
    {
        Rig<Plugin> rig;
        neutral (rig);
        rig.set (ids::feedback, 50.0f);
        rig.set (ids::delayTime, (float) c.delayMs);
        rig.set (ids::sync, c.sync ? 1.0f : 0.0f);
        rig.set (ids::division, (float) c.division);
        const int pos = 2000;
        rig.run (ofxtest::silence (ofxtest::samples (1.2))); // let the delay time glide to its target
        const auto out = rig.run (ofxtest::impulse (ofxtest::samples (2.0), pos, 0.5f));
        const int lat = latencyOf (rig);
        // first echo: largest value after the dispersion of the first pass has died away
        const size_t from = (size_t) (pos + lat + ofxtest::samples (0.02));
        size_t best = from;
        for (size_t i = from; i < out.l.size(); ++i)
            if (std::abs (out.l[i]) > std::abs (out.l[best]))
                best = i;
        const double ms = ((double) best - pos - lat) * 1000.0 / ofxtest::sampleRate();
        std::printf ("    %s: first echo at %.2f ms (expected %.1f)\n", c.sync ? "sync" : "free", ms, c.expectedMs);
        OFX_CHECK (std::abs (ms - c.expectedMs) < 3.0);
    }
}

// ---------------------------------------------------------------------------------------------- modulation
OFX_TEST (lfo_sweeps_the_shift)
{
    Rig<Plugin> rig;
    neutral (rig);
    rig.set (ids::lfoRate, 2.0f);
    rig.set (ids::lfoDepth, 200.0f);
    const int n = ofxtest::samples (2.5);
    const auto out = rig.run (ofxtest::sine (n, 1000.0, -6.0));
    const int win = ofxtest::samples (0.02);
    double lo = 1.0e9, hi = -1.0e9;
    for (size_t from = (size_t) ofxtest::samples (0.5); from + (size_t) win < out.l.size(); from += (size_t) win)
    {
        int crossings = 0;
        for (size_t i = from + 1; i < from + (size_t) win; ++i)
            crossings += (out.l[i - 1] < 0.0f) != (out.l[i] < 0.0f) ? 1 : 0;
        const double f = 0.5 * crossings / ((double) win / ofxtest::sampleRate());
        lo = std::min (lo, f);
        hi = std::max (hi, f);
    }
    std::printf ("    LFO depth 200 Hz on 1 kHz: instantaneous frequency %.0f .. %.0f Hz\n", lo, hi);
    OFX_CHECK (hi > 1120.0 && lo < 880.0 && hi < 1300.0 && lo > 700.0);
}

// ---------------------------------------------------------------------------------------------- clicks
OFX_TEST (parameter_jumps_do_not_click)
{
    const double fs = ofxtest::sampleRate();
    const double w = 2.0 * ofxtest::kTestPi / fs;
    const int n = ofxtest::samples (1.0);
    const size_t jumpAt = (size_t) ofxtest::samples (0.5);

    {   // frequency +100 -> -3000 on 1 kHz: the output glides from 1100 Hz to 2000 Hz
        Rig<Plugin> rig;
        neutral (rig);
        rig.set (ids::frequency, 100.0f);
        const auto out = runWithJump (rig, ofxtest::sine (n, 1000.0, -6.0), jumpAt, [&] { rig.set (ids::frequency, -3000.0f); });
        const double step = maxStep (out.l, jumpAt - 2000, out.l.size()), bound = 0.5 * w * 2000.0 * 1.3;
        std::printf ("    frequency jump: largest step %.4f (natural bound %.4f)\n", step, bound);
        OFX_CHECK (step < bound);
    }
    {   // mode Shift -> Ring
        Rig<Plugin> rig;
        neutral (rig);
        rig.set (ids::frequency, 100.0f);
        const auto out = runWithJump (rig, ofxtest::sine (n, 1000.0, -6.0), jumpAt, [&] { rig.set (ids::mode, (float) kRing); });
        const double step = maxStep (out.l, jumpAt - 2000, out.l.size()), bound = 0.5 * w * 1100.0 * 1.3;
        std::printf ("    mode jump: largest step %.4f (natural bound %.4f)\n", step, bound);
        OFX_CHECK (step < bound);
    }
    {   // waveform Sine -> Square: not above the steady square carrier
        Rig<Plugin> steady;
        neutral (steady);
        steady.set (ids::mode, (float) kRing);
        steady.set (ids::frequency, 300.0f);
        steady.set (ids::waveform, (float) kSquare);
        const auto ref = steady.run (ofxtest::sine (n, 1000.0, -6.0));
        const double refStep = maxStep (ref.l, (size_t) ofxtest::samples (0.2), ref.l.size());

        Rig<Plugin> rig;
        neutral (rig);
        rig.set (ids::mode, (float) kRing);
        rig.set (ids::frequency, 300.0f);
        const auto out = runWithJump (rig, ofxtest::sine (n, 1000.0, -6.0), jumpAt, [&] { rig.set (ids::waveform, (float) kSquare); });
        const double step = maxStep (out.l, jumpAt - 2000, out.l.size());
        std::printf ("    waveform jump: largest step %.4f (steady square %.4f)\n", step, refStep);
        OFX_CHECK (step < refStep * 1.1);
    }
    {   // delay time 0 -> 400 ms, feedback 60 %: the glide must not produce discontinuities
        Rig<Plugin> rig;
        neutral (rig);
        rig.set (ids::frequency, 0.0f);
        rig.set (ids::feedback, 60.0f);
        const auto out = runWithJump (rig, ofxtest::sine (ofxtest::samples (3.0), 700.0, -9.0), (size_t) ofxtest::samples (1.0),
                                      [&] { rig.set (ids::delayTime, 400.0f); });
        const double step = maxStep (out.l, (size_t) ofxtest::samples (1.0) - 2000, out.l.size()), bound = 1.5 * w * 700.0 * 1.3;
        std::printf ("    delay jump: largest step %.4f (natural bound %.4f)\n", step, bound);
        OFX_CHECK (step < bound);
    }
    {   // mix and spread jumps
        Rig<Plugin> rig;
        neutral (rig);
        rig.set (ids::frequency, 100.0f);
        rig.set (ids::mix, 0.0f);
        const auto out = runWithJump (rig, ofxtest::sine (n, 1000.0, -6.0), jumpAt,
                                      [&] { rig.set (ids::mix, 100.0f); rig.set (ids::spread, 100.0f); });
        const double step = maxStep (out.r, jumpAt - 2000, out.r.size()), bound = 0.5 * w * 1000.0 * 1.4;
        std::printf ("    mix and spread jump: largest step %.4f (natural bound %.4f)\n", step, bound);
        OFX_CHECK (step < bound);
    }
}

// ---------------------------------------------------------------------------------------------- block size
OFX_TEST (result_does_not_depend_on_the_block_size)
{
    auto setup = [] (Rig<Plugin>& r)
    {
        neutral (r);
        r.set (ids::frequency, -420.0f);
        r.set (ids::spread, 60.0f);
        r.set (ids::feedback, 55.0f);
        r.set (ids::delayTime, 23.0f);
        r.set (ids::lfoDepth, 150.0f);
        r.set (ids::lfoRate, 3.0f);
        r.set (ids::mix, 70.0f);
    };
    const auto in = ofxtest::noise (ofxtest::samples (1.5), 0.4f, 12);
    Rig<Plugin> a, b;
    setup (a);
    setup (b);
    const auto oa = a.run (in, in, nullptr, nullptr, 480);
    const auto ob = b.run (in, in, nullptr, nullptr, std::vector<int> { 1, 17, 333, 64, 1024, 4000, 5 });
    const double diff = ofxtest::nullDb (oa.l, ob.l);
    std::printf ("    block sizes 480 against a mix of 1..4000: difference %.1f dB\n", diff);
    OFX_CHECK (diff < -120.0);

    a.set (ids::mode, (float) kRing);
    b.set (ids::mode, (float) kRing);
    a.set (ids::waveform, (float) kSquare);
    b.set (ids::waveform, (float) kSquare);
    const auto pa = a.run (in, in, nullptr, nullptr, 480);
    const auto pb = b.run (in, in, nullptr, nullptr, std::vector<int> { 3, 29, 1000, 7 });
    OFX_CHECK (ofxtest::nullDb (pa.l, pb.l) < -120.0);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::fshift::FrequencyShifterProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::fshift::FrequencyShifterProcessor>(); }
