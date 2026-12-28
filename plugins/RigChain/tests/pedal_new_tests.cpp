// OfficinaFX Rig Chain - one physical check per added pedal, loudness at default settings and CPU load. GPLv3.
#include <ofx/test/OfxTest.h>

#include <Pedal.h>
#include <StepClock.h>

#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Crossover.h>
#include <ofx/dsp/FractionalDelay.h>

#include <array>
#include <chrono>
#include <complex>
#include <initializer_list>
#include <numeric>
#include <random>

using namespace ofx::rigchain;
using ofx::dsp::HostTempo;
using ofxtest::Signal;

namespace
{
using Knobs = std::array<float, kMaxKnobs>;

// a crash must not lose the lines that name the running test
[[maybe_unused]] const int unbuffered = std::setvbuf (stdout, nullptr, _IONBF, 0);

Knobs defaults (int type)
{
    Knobs k {};
    for (int i = 0; i < kMaxKnobs; ++i)
        k[(size_t) i] = pedalInfo (type).knobs[i].def;
    return k;
}

/** Default knobs with the given {knob, real value} changes (step index for step knobs). */
Knobs with (int type, std::initializer_list<std::pair<int, float>> changes)
{
    auto k = defaults (type);
    for (const auto& c : changes)
        k[(size_t) c.first] = knobPosition (pedalInfo (type).knobs[c.first], c.second);
    return k;
}

double fs() { return ofxtest::sampleRate(); }
int samples (double s) { return ofxtest::samples (s); }

struct Stereo
{
    Signal l, r;
};

Stereo run (int type, const Knobs& k, const Signal& inL, const Signal& inR, HostTempo tempo = {}, double rate = 0.0)
{
    auto pedal = createPedal (type);
    pedal->prepare (rate > 0.0 ? rate : fs(), 128);
    Stereo s { inL, inR };
    for (size_t i = 0; i < inL.size(); i += 128)
    {
        pedal->setKnobs (k.data(), tempo);
        pedal->process (s.l.data() + i, s.r.data() + i, (int) std::min<size_t> (128, inL.size() - i));
    }
    return s;
}

Signal run (int type, const Knobs& k, const Signal& in, HostTempo tempo = {}) { return run (type, k, in, in, tempo).l; }

/** Sine with the given peak level in dB. */
Signal tone (double seconds, double hz, double peakDb = -20.0) { return ofxtest::sine (samples (seconds), hz, peakDb); }

Signal noise (double seconds, double rmsDb, unsigned seed = 3)
{
    std::mt19937 rng (seed);
    ofxtest::PortableGauss g (0.0, ofxtest::fromDb (rmsDb));
    Signal s ((size_t) samples (seconds));
    for (auto& x : s)
        x = (float) g (rng);
    return s;
}

double rms (const Signal& s, double from, double to)
{
    double e = 0.0;
    const int a = samples (from), b = std::min ((int) s.size(), samples (to));
    for (int i = a; i < b; ++i)
        e += (double) s[(size_t) i] * s[(size_t) i];
    return std::sqrt (e / std::max (1, b - a));
}
double rmsDb (const Signal& s, double from, double to) { return ofxtest::toDb (rms (s, from, to)); }

double peak (const Signal& s, double from, double to)
{
    double p = 0.0;
    for (int i = samples (from); i < std::min ((int) s.size(), samples (to)); ++i)
        p = std::max (p, (double) std::abs (s[(size_t) i]));
    return p;
}

/** Amplitude of the component at `hz`, Hann windowed. */
double amp (const Signal& s, double hz, double from, double to)
{
    std::complex<double> sum {};
    const int a = samples (from), b = std::min ((int) s.size(), samples (to));
    double norm = 0.0;
    for (int i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (i - a) / (b - a));
        sum += w * s[(size_t) i] * std::polar (1.0, -2.0 * ofxtest::kTestPi * hz * i / fs());
        norm += w;
    }
    return 2.0 * std::abs (sum) / norm;
}
double ampDb (const Signal& s, double hz, double from, double to) { return ofxtest::toDb (amp (s, hz, from, to)); }

/** Strongest component within 4 % of `hz`: a shifter without splice alignment puts its lines next to
    the exact frequency, spaced by the rate of its grains. */
double nearDb (const Signal& s, double hz, double from, double to)
{
    double best = -300.0;
    for (double f = 0.96 * hz; f <= 1.04 * hz; f += 0.005 * hz)
        best = std::max (best, ampDb (s, f, from, to));
    return best;
}

/** Gain in dB of a steady sine. */
double gainDb (int type, const Knobs& k, double hz, double peakDb = -20.0)
{
    const auto in = tone (1.0, hz, peakDb);
    return rmsDb (run (type, k, in), 0.7, 1.0) - rmsDb (in, 0.7, 1.0);
}

bool sameAsInput (int type, const Knobs& k)
{
    const auto l = noise (0.3, -12.0, 1), r = noise (0.3, -12.0, 2);
    const auto out = run (type, k, l, r);
    return out.l == l && out.r == r;
}
} // namespace

// ---------------------------------------------------------------- all added types
OFX_TEST (default_loudness)
{
    // audio band noise: white noise at 96 kHz would put half of its power above what a pedal passes
    const auto a = tone (4.0, 220.0, -20.0);
    auto n = noise (4.0, -23.0);
    for (double q : { 0.51, 0.6, 0.9, 2.56 })
    {
        ofx::dsp::Biquad lp;
        lp.setCoeffs (ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::LowPass, fs(), 18000.0, q));
        for (auto& x : n)
            x = (float) lp.process (x);
    }
    const auto gain = (float) (ofxtest::fromDb (-23.0) / rms (n, 0.0, 4.0));
    for (auto& x : n)
        x *= gain;
    Signal in (a.size());
    for (size_t i = 0; i < in.size(); ++i)
        in[i] = a[i] + n[i];
    for (int type = Limiter; type < kNumPedalTypes; ++type)
    {
        const auto out = run (type, defaults (type), in, in);
        const double d = ofxtest::toDb (std::sqrt (0.5 * (std::pow (rms (out.l, 1.5, 4.0), 2) + std::pow (rms (out.r, 1.5, 4.0), 2))))
                         - rmsDb (in, 1.5, 4.0);
        const double top = pedalInfo (type).category == Category::Drive ? 6.0 : 3.0;
        std::printf ("    loudness %-16s %+.1f dB\n", pedalInfo (type).name, d);
        OFX_CHECK (d >= -3.0 && d <= top);
    }
}

OFX_TEST (mix_zero_is_bit_exact)
{
    for (int type = Limiter; type < kNumPedalTypes; ++type)
        for (int i = 0; i < pedalInfo (type).numKnobs; ++i)
            if (juce::String (pedalInfo (type).knobs[i].label) == "Mix")
            {
                const bool same = sameAsInput (type, with (type, { { i, 0.0f } }));
                if (! same)
                    std::printf ("    %s: mix 0 changes the signal\n", pedalInfo (type).name);
                OFX_CHECK (same);
            }
}

// ---------------------------------------------------------------- dynamics
OFX_TEST (limiter_holds_the_threshold)
{
    const auto k = with (Limiter, { { 0, -12.0f } });
    const double loud = ofxtest::toDb (peak (run (Limiter, k, tone (0.5, 997.0, 0.0)), 0.0, 0.5));
    const double quiet = gainDb (Limiter, k, 997.0, -20.0);
    std::printf ("    limiter: 0 dB in peaks at %.2f dB (threshold -12), -20 dB in gain %.3f dB\n", loud, quiet);
    OFX_CHECK (loud <= -11.95 && loud > -13.5);
    OFX_CHECK_NEAR (quiet, 0.0, 0.01);
}

OFX_TEST (multiband_compressor_is_flat_at_zero_and_works_per_band)
{
    const auto flat = with (MultiComp, { { 0, 0.0f }, { 1, 0.0f }, { 2, 0.0f } });
    double worst = 0.0;
    for (double hz : { 50.0, 150.0, 400.0, 1600.0, 5000.0 })
        worst = std::max (worst, std::abs (gainDb (MultiComp, flat, hz, -6.0)));
    const auto low = with (MultiComp, { { 0, 100.0f }, { 1, 0.0f }, { 2, 0.0f } });
    const double bass = gainDb (MultiComp, low, 60.0, -6.0) - gainDb (MultiComp, low, 60.0, -18.0);
    const double mids = gainDb (MultiComp, low, 800.0, -6.0);
    std::printf ("    multiband: amount 0 within %.3f dB; low band 12 dB more in changes the gain by %.2f dB; mids %.2f dB\n", worst, bass, mids);
    OFX_CHECK (worst < 0.05);
    OFX_CHECK_NEAR (bass, -9.0, 1.0); // 4:1
    OFX_CHECK (std::abs (mids) < 0.3);
}

OFX_TEST (swell_ramps_each_note)
{
    const auto k = with (Swell, { { 0, 400.0f }, { 2, 100.0f } });
    Signal in = tone (1.0, 440.0);
    in.insert (in.end(), (size_t) samples (0.3), 0.0f);
    const auto again = tone (1.0, 440.0);
    in.insert (in.end(), again.begin(), again.end());
    const auto out = run (Swell, k, in);
    for (double start : { 0.0, 1.3 })
    {
        const double early = rms (out, start + 0.02, start + 0.06), half = rms (out, start + 0.19, start + 0.21),
                     full = rms (out, start + 0.7, start + 0.9), dry = rms (in, start + 0.7, start + 0.9);
        std::printf ("    swell note at %.1f s: %.2f at 40 ms, %.2f at 200 ms, %.2f later\n", start, early / dry, half / dry, full / dry);
        OFX_CHECK (early < 0.2 * dry);
        OFX_CHECK_NEAR (half / dry, 0.5, 0.1);
        OFX_CHECK_NEAR (full / dry, 1.0, 0.01);
    }
}

OFX_TEST (volume_law)
{
    OFX_CHECK (sameAsInput (Volume, defaults (Volume)));
    const double zero = rms (run (Volume, with (Volume, { { 0, 0.0f } }), tone (0.3, 440.0)), 0.0, 0.3);
    const double floor = gainDb (Volume, with (Volume, { { 0, 0.0f }, { 1, -20.0f } }), 440.0);
    const double half = gainDb (Volume, with (Volume, { { 0, 50.0f }, { 2, 1.0f } }), 440.0);
    std::printf ("    volume: heel %.1g (min -80), %.2f dB (min -20); linear half %.2f dB\n", zero, floor, half);
    OFX_CHECK (zero == 0.0);
    OFX_CHECK_NEAR (floor, -20.0, 0.01);
    OFX_CHECK_NEAR (half, -6.02, 0.01);
}

OFX_TEST (transient_shaper_attack_and_sustain)
{
    OFX_CHECK (sameAsInput (Transient, defaults (Transient)));
    // a note with a hard start and a fast decay
    Signal in = tone (1.0, 440.0, -12.0);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] *= (float) std::exp (-(double) i / fs() / 0.15);
    in.insert (in.begin(), (size_t) samples (0.1), 0.0f);
    const auto attack = run (Transient, with (Transient, { { 0, 12.0f } }), in);
    const auto sustain = run (Transient, with (Transient, { { 1, 12.0f } }), in);
    const double a = ofxtest::toDb (rms (attack, 0.1, 0.115) / rms (in, 0.1, 0.115));
    const double aLate = ofxtest::toDb (rms (attack, 0.5, 0.6) / rms (in, 0.5, 0.6));
    const double s = ofxtest::toDb (rms (sustain, 0.5, 0.6) / rms (in, 0.5, 0.6));
    const double sEarly = ofxtest::toDb (rms (sustain, 0.1, 0.115) / rms (in, 0.1, 0.115));
    std::printf ("    transient: attack +12 gives %+.1f dB at the start, %+.1f later; sustain +12 %+.1f start, %+.1f later\n", a, aLate, sEarly, s);
    OFX_CHECK (a > 6.0 && std::abs (aLate) < 1.0);
    OFX_CHECK (s > 8.0 && sEarly < 2.0);
}

OFX_TEST (noise_reducer_expands_and_darkens)
{
    const auto k = with (NoiseReducer, { { 0, -50.0f }, { 1, 100.0f } });
    const double loud = gainDb (NoiseReducer, k, 6000.0, -20.0);
    const double low = gainDb (NoiseReducer, k, 200.0, -58.0), high = gainDb (NoiseReducer, k, 6000.0, -58.0);
    std::printf ("    noise reducer: -20 dB %+.2f dB; -58 dB gives %.1f dB at 200 Hz, %.1f dB at 6 kHz\n", loud, low, high);
    OFX_CHECK_NEAR (loud, 0.0, 0.01);
    OFX_CHECK (low < -10.0 && high < low - 6.0);
}

// ---------------------------------------------------------------- drive
OFX_TEST (treble_booster_range)
{
    const auto narrow = with (TrebleBooster, { { 1, 0.0f } }), wide = with (TrebleBooster, { { 1, 10.0f } });
    const double a = gainDb (TrebleBooster, narrow, 3000.0, -50.0) - gainDb (TrebleBooster, narrow, 200.0, -50.0);
    const double b = gainDb (TrebleBooster, wide, 3000.0, -50.0) - gainDb (TrebleBooster, wide, 200.0, -50.0);
    std::printf ("    treble booster: 3 kHz over 200 Hz %.1f dB (range 0), %.1f dB (range 10)\n", a, b);
    OFX_CHECK (a > 14.0 && b < 4.0 && b > 0.0);
}

OFX_TEST (high_gain_saturates_and_reports_harmonics)
{
    const auto k = defaults (HighGain);
    double lo = 100.0, hi = -200.0;
    for (double in : { -40.0, -30.0, -20.0, -10.0 })
    {
        const auto out = run (HighGain, k, tone (1.0, 220.0, in));
        const double level = rmsDb (out, 0.5, 1.0), f = ampDb (out, 220.0, 0.5, 1.0);
        std::printf ("    high gain %.0f dB in: %.1f dBFS out, H3 %.1f, H5 %.1f\n", in, level,
                     ampDb (out, 660.0, 0.5, 1.0) - f, ampDb (out, 1100.0, 0.5, 1.0) - f);
        lo = std::min (lo, level);
        hi = std::max (hi, level);
    }
    OFX_CHECK (hi - lo < 3.0 && lo > -27.0 && hi < -18.0);
    std::printf ("    high gain response at -80 dB:");
    for (double hz : { 60.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 12000.0 })
        std::printf (" %g:%.0f", hz, gainDb (HighGain, k, hz, -80.0));
    std::printf ("\n");
    OFX_CHECK (gainDb (HighGain, k, 1000.0, -80.0) - gainDb (HighGain, k, 12000.0, -80.0) > 12.0);
}

OFX_TEST (bass_drive_blend_zero_is_the_delayed_input)
{
    auto pedal = createPedal (BassDrive);
    pedal->prepare (fs(), 128);
    const int lat = pedal->latency();
    const auto in = noise (0.3, -14.0);
    const auto out = run (BassDrive, with (BassDrive, { { 1, 0.0f } }), in);
    float worst = 0.0f;
    for (size_t i = (size_t) lat; i < in.size(); ++i)
        worst = std::max (worst, std::abs (out[i] - in[i - (size_t) lat]));
    const auto driven = run (BassDrive, with (BassDrive, { { 0, 10.0f }, { 1, 100.0f } }), tone (1.0, 60.0));
    const auto kept = run (BassDrive, with (BassDrive, { { 0, 10.0f }, { 1, 50.0f } }), tone (1.0, 60.0));
    std::printf ("    bass drive: latency %d, blend 0 error %g; 60 Hz wet only %.1f dB, blend 50 %.1f dB\n", lat, worst,
                 ampDb (driven, 60.0, 0.5, 1.0), ampDb (kept, 60.0, 0.5, 1.0));
    OFX_CHECK (worst == 0.0f && lat > 0);
    OFX_CHECK (amp (kept, 60.0, 0.5, 1.0) > 0.4 * ofxtest::fromDb (-20.0));
}

OFX_TEST (octave_fuzz_doubles_the_frequency)
{
    const auto out = run (OctaveFuzz, with (OctaveFuzz, { { 1, 100.0f } }), tone (1.0, 220.0));
    const double a = amp (out, 440.0, 0.5, 1.0), b = amp (out, 220.0, 0.5, 1.0), c = amp (out, 880.0, 0.5, 1.0);
    std::printf ("    octave fuzz: 440 Hz over 220 Hz %.1f dB, over 880 Hz %.1f dB\n", ofxtest::toDb (a / b), ofxtest::toDb (a / c));
    OFX_CHECK (a > 5.0 * b && a > 1.5 * c);
}

OFX_TEST (preamp_eq_and_speaker)
{
    const auto off = defaults (Preamp), on = with (Preamp, { { 4, 1.0f } });
    const double cut = gainDb (Preamp, on, 10000.0, -40.0) - gainDb (Preamp, off, 10000.0, -40.0);
    const double bass = gainDb (Preamp, with (Preamp, { { 1, 12.0f } }), 60.0, -50.0) - gainDb (Preamp, off, 60.0, -50.0);
    const double mid = gainDb (Preamp, with (Preamp, { { 2, -12.0f } }), 600.0, -50.0) - gainDb (Preamp, off, 600.0, -50.0);
    std::printf ("    preamp: speaker %.1f dB at 10 kHz; bass +12 %+.1f, mid -12 %+.1f\n", cut, bass, mid);
    OFX_CHECK (cut < -18.0);
    OFX_CHECK_NEAR (bass, 12.0, 2.0);
    OFX_CHECK_NEAR (mid, -12.0, 1.0);
}

OFX_TEST (bit_crusher_quantises_and_holds)
{
    const auto k = with (BitCrusher, { { 0, 3.0f }, { 1, 1000.0f }, { 2, 10.0f } });
    const auto in = tone (0.5, 100.0, 0.0);
    const auto out = run (BitCrusher, k, in);
    // hold: one new value per 1/1000 s, seen as images of 100 Hz around 1 kHz
    const double image = ampDb (out, 900.0, 0.1, 0.5) - ampDb (out, 100.0, 0.1, 0.5);
    const auto dry = run (BitCrusher, with (BitCrusher, { { 0, 16.0f }, { 1, 48000.0f }, { 2, 10.0f } }), in);
    const double clean = ampDb (dry, 900.0, 0.1, 0.5) - ampDb (dry, 100.0, 0.1, 0.5);
    std::printf ("    bit crusher: image at 900 Hz %.1f dB (16 bits, full rate %.1f dB)\n", image, clean);
    OFX_CHECK (image > -30.0 && clean < -60.0);
}

OFX_TEST (tape_wow_and_age)
{
    const auto still = with (TapeSat, { { 1, 0.0f }, { 3, 0.0f } }), worn = with (TapeSat, { { 1, 0.0f }, { 3, 100.0f } });
    const double dull = gainDb (TapeSat, worn, 8000.0, -40.0) - gainDb (TapeSat, still, 8000.0, -40.0);
    // wow: the pitch of a steady tone moves, so less of it stays at the exact frequency
    const auto in = tone (3.0, 3000.0, -30.0);
    const double steady = amp (run (TapeSat, still, in), 3000.0, 0.5, 3.0);
    const double wobbling = amp (run (TapeSat, with (TapeSat, { { 1, 100.0f }, { 3, 0.0f } }), in), 3000.0, 0.5, 3.0);
    std::printf ("    tape: age %.1f dB at 8 kHz; full wow leaves %.2f of the tone at its frequency\n", dull, wobbling / steady);
    OFX_CHECK (dull < -6.0 && wobbling < 0.6 * steady);
}

OFX_TEST (feedback_swells_on_a_held_note)
{
    const auto k = with (Feedbacker, { { 1, 100.0f }, { 2, 1.0f } }); // octave
    const auto out = run (Feedbacker, k, tone (3.0, 196.0));
    const double early = ampDb (out, 392.0, 0.05, 0.3), late = ampDb (out, 392.0, 2.0, 3.0);
    std::printf ("    feedback: octave %.1f dB at the start, %.1f dB after 2 s\n", early, late);
    OFX_CHECK (late > -30.0 && late > early + 20.0);
}

// ---------------------------------------------------------------- filters
OFX_TEST (envelope_filter_follows_the_level)
{
    // band-pass at 3 kHz passes a loud tone when going up and a soft one when not
    const auto up = with (EnvFilter, { { 0, 1.0f }, { 2, 5.0f }, { 3, 200.0f } }), down = with (EnvFilter, { { 0, 1.0f }, { 1, 1.0f }, { 2, 5.0f }, { 3, 200.0f } });
    const double loudUp = gainDb (EnvFilter, up, 3200.0, -6.0), softUp = gainDb (EnvFilter, up, 3200.0, -50.0);
    const double loudDown = gainDb (EnvFilter, down, 3200.0, -6.0), softDown = gainDb (EnvFilter, down, 3200.0, -50.0);
    std::printf ("    envelope filter at 3.2 kHz: up %.1f dB loud, %.1f soft; down %.1f loud, %.1f soft\n", loudUp, softUp, loudDown, softDown);
    OFX_CHECK (loudUp > softUp + 15.0);
    OFX_CHECK (softDown > loudDown + 15.0);
}

OFX_TEST (vowel_filter_has_formants)
{
    const auto o = with (Formant, { { 0, 0.0f }, { 3, 100.0f } }), e = with (Formant, { { 0, 100.0f }, { 3, 100.0f } });
    const double oLow = gainDb (Formant, o, 500.0), oHigh = gainDb (Formant, o, 1900.0);
    const double eHigh = gainDb (Formant, e, 1900.0), eMid = gainDb (Formant, e, 1000.0);
    std::printf ("    vowel: o %.1f dB at 500, %.1f at 1.9 kHz; e %.1f at 1.9 kHz, %.1f at 1 kHz\n", oLow, oHigh, eHigh, eMid);
    OFX_CHECK (oLow > oHigh + 10.0 && eHigh > eMid + 6.0 && eHigh > oHigh + 10.0);
}

OFX_TEST (step_filter_steps_with_the_tempo)
{
    // 120 BPM, 1/8: a new step every 0.25 s; rising pattern opens the filter step by step
    const auto out = run (StepFilter, with (StepFilter, { { 2, 100.0f }, { 3, 100.0f }, { 4, 0.0f } }), tone (2.0, 2000.0));
    double last = -200.0;
    for (int s = 0; s < 8; ++s)
    {
        const double v = rmsDb (out, 0.25 * s + 0.1, 0.25 * s + 0.24);
        std::printf ("    step %d: %.1f dB\n", s, v);
        OFX_CHECK (v >= last - 0.2);
        last = v;
    }
    OFX_CHECK (last - rmsDb (out, 0.1, 0.24) > 30.0);
}

OFX_TEST (equalizers_are_exact_when_flat_and_boost_their_bands)
{
    OFX_CHECK (sameAsInput (GraphicEq, defaults (GraphicEq)));
    OFX_CHECK (sameAsInput (ParametricEq, defaults (ParametricEq)));
    for (int b = 0; b < 6; ++b)
        OFX_CHECK_NEAR (gainDb (GraphicEq, with (GraphicEq, { { b, 12.0f } }), 100.0 * (1 << b)), 12.0, 0.2);
    const auto k = with (ParametricEq, { { 0, 200.0f }, { 1, -12.0f }, { 2, 3000.0f }, { 3, 9.0f } });
    const double a = gainDb (ParametricEq, k, 200.0), b = gainDb (ParametricEq, k, 3000.0);
    std::printf ("    parametric EQ: %.2f dB at 200 Hz, %.2f dB at 3 kHz\n", a, b);
    OFX_CHECK_NEAR (a, -12.0, 0.4);
    OFX_CHECK_NEAR (b, 9.0, 0.4);
}

OFX_TEST (acoustic_sim_body_and_twelve_strings)
{
    const auto dry = with (AcousticSim, { { 1, 0.0f } }), body = with (AcousticSim, { { 1, 10.0f } });
    const double res = gainDb (AcousticSim, body, 98.0, -30.0) - gainDb (AcousticSim, dry, 98.0, -30.0);
    const auto twelve = run (AcousticSim, with (AcousticSim, { { 0, 2.0f } }), tone (1.0, 330.0));
    const auto six = run (AcousticSim, defaults (AcousticSim), tone (1.0, 330.0));
    const double octave = nearDb (twelve, 660.0, 0.3, 1.0), none = nearDb (six, 660.0, 0.3, 1.0);
    std::printf ("    acoustic: body +%.1f dB at 98 Hz; 660 Hz %.1f dB with 12 strings, %.1f without\n", res, octave, none);
    OFX_CHECK (res > 3.0 && octave > -40.0 && octave > none + 20.0);
}

// ---------------------------------------------------------------- pitch
OFX_TEST (pitch_shifter_frequency_and_mix)
{
    const auto in = tone (1.5, 220.0);
    for (double st : { 12.0, 7.0, -12.0, -24.0 })
    {
        const auto out = run (PitchShift, with (PitchShift, { { 0, (float) st }, { 2, 100.0f }, { 3, 10.0f } }), in);
        const double hz = 220.0 * std::pow (2.0, st / 12.0);
        const double want = ampDb (out, hz, 0.5, 1.5), left = ampDb (out, 220.0, 0.5, 1.5);
        std::printf ("    pitch %+.0f st: %.1f dB at %.0f Hz, %.1f dB left at 220 Hz\n", st, want, hz, left);
        OFX_CHECK (want > -24.0 && left < want - 20.0);
    }
    const double mixed = rmsDb (run (PitchShift, defaults (PitchShift), in), 0.5, 1.5) - rmsDb (in, 0.5, 1.5);
    OFX_CHECK (mixed < 2.0 && createPedal (PitchShift)->latency() == 0);
}

OFX_TEST (harmonizer_follows_the_scale)
{
    // in C major a third above E is G (3 semitones) and above C is E (4)
    const auto k = with (Harmonizer, { { 3, 100.0f }, { 4, 10.0f } });
    for (auto [in, out] : { std::pair<double, double> { 329.63, 392.0 }, { 261.63, 329.63 } })
    {
        const auto s = run (Harmonizer, k, tone (1.5, in));
        const double want = ampDb (s, out, 0.5, 1.5), other = ampDb (s, out * std::pow (2.0, out > 350.0 ? 1.0 / 12.0 : -1.0 / 12.0), 0.5, 1.5);
        std::printf ("    harmonizer: %.0f Hz gives %.1f dB at %.0f Hz (%.1f dB a semitone off)\n", in, want, out, other);
        OFX_CHECK (want > -24.0 && want > other + 10.0);
    }
}

OFX_TEST (tracking_reaches_the_low_e_of_a_bass)
{
    // a third above E1 in C major is G1; the synth follows an octave up
    const auto third = run (Harmonizer, with (Harmonizer, { { 3, 100.0f }, { 4, 10.0f } }), tone (2.0, 41.2));
    const auto synth = run (GuitarSynth, with (GuitarSynth, { { 0, 0.0f }, { 1, 100.0f }, { 2, 0.0f }, { 3, 5000.0f }, { 5, 100.0f }, { 20, 1.0f } }), tone (2.0, 41.2)); // Input: Bass
    const double g = ampDb (third, 49.0, 0.7, 2.0), gs = ampDb (third, 51.9, 0.7, 2.0), octave = ampDb (synth, 82.4, 0.7, 2.0);
    std::printf ("    bass E1: harmony %.1f dB at G1, %.1f at G sharp; synth %.1f dB at 82.4 Hz\n", g, gs, octave);
    OFX_CHECK (g > -24.0 && g > gs + 10.0 && octave > -30.0);
}

OFX_TEST (resonator_rings_at_the_chord_and_stays_bounded)
{
    Signal in ((size_t) samples (1.5), 0.0f);
    const auto burst = noise (0.05, -12.0);
    std::copy (burst.begin(), burst.end(), in.begin());
    const auto out = run (Resonator, with (Resonator, { { 0, 9.0f }, { 1, 0.0f }, { 2, 8.0f }, { 4, 100.0f } }), in); // A
    const double on = ampDb (out, 220.0, 0.3, 0.8), off = ampDb (out, 260.0, 0.3, 0.8);
    const auto hot = run (Resonator, with (Resonator, { { 2, 10.0f }, { 3, 10.0f }, { 4, 100.0f } }), tone (4.0, 130.81, 0.0));
    std::printf ("    resonator: %.1f dB at 220 Hz, %.1f dB at 260 Hz; full drive peak %.2f\n", on, off, peak (hot, 3.0, 4.0));
    OFX_CHECK (on > off + 20.0 && peak (hot, 0.0, 4.0) < 1.5);
}

OFX_TEST (guitar_synth_tracks_the_note)
{
    const auto k = with (GuitarSynth, { { 0, 100.0f }, { 1, 0.0f }, { 2, 0.0f }, { 3, 5000.0f }, { 5, 100.0f } });
    const auto sub = run (GuitarSynth, k, tone (1.5, 220.0));
    const auto up = run (GuitarSynth, with (GuitarSynth, { { 0, 0.0f }, { 1, 100.0f }, { 2, 0.0f }, { 3, 5000.0f }, { 5, 100.0f } }), tone (1.5, 220.0));
    std::printf ("    synth: sub %.1f dB at 110 Hz, octave %.1f dB at 440 Hz\n", ampDb (sub, 110.0, 0.5, 1.5), ampDb (up, 440.0, 0.5, 1.5));
    OFX_CHECK (ampDb (sub, 110.0, 0.5, 1.5) > -30.0 && ampDb (up, 440.0, 0.5, 1.5) > -30.0);
    OFX_CHECK (ampDb (sub, 220.0, 0.5, 1.5) < ampDb (sub, 110.0, 0.5, 1.5) - 20.0);
}

// ---------------------------------------------------------------- modulation
OFX_TEST (rotary_speeds)
{
    // the level of a high tone follows the horn: count its swings in 4 s
    const auto swings = [] (float speed)
    {
        const auto out = run (Rotary, with (Rotary, { { 0, speed }, { 7, 100.0f } }), tone (5.0, 3000.0));
        std::vector<double> env;
        for (int i = 0; i < 400; ++i)
            env.push_back (rms (out, 1.0 + 0.01 * i, 1.01 + 0.01 * i));
        const double mean = std::accumulate (env.begin(), env.end(), 0.0) / (double) env.size();
        int count = 0;
        for (size_t i = 1; i < env.size(); ++i)
            count += env[i - 1] < mean && env[i] >= mean ? 1 : 0;
        return count / 4.0;
    };
    const double slow = swings (1.0f), fast = swings (2.0f);
    const auto braked = run (Rotary, with (Rotary, { { 0, 0.0f } }), tone (2.0, 3000.0));
    std::printf ("    rotary: %.2f Hz slow, %.2f Hz fast; brake level change %.3f dB\n", slow, fast,
                 rmsDb (braked, 1.0, 1.1) - rmsDb (braked, 1.8, 1.9));
    OFX_CHECK_NEAR (slow, 0.8, 0.3);
    OFX_CHECK_NEAR (fast, 6.7, 0.5);
    OFX_CHECK_NEAR (rmsDb (braked, 1.0, 1.1), rmsDb (braked, 1.8, 1.9), 0.05);
}

OFX_TEST (ring_modulator_sum_and_difference)
{
    const auto out = run (RingMod, with (RingMod, { { 0, 300.0f }, { 1, 10.0f }, { 4, 100.0f } }), tone (1.0, 440.0));
    const double low = ampDb (out, 140.0, 0.3, 1.0), high = ampDb (out, 740.0, 0.3, 1.0), in = ampDb (out, 440.0, 0.3, 1.0);
    std::printf ("    ring: %.1f dB at 140 Hz, %.1f at 740 Hz, %.1f at 440 Hz\n", low, high, in);
    OFX_CHECK (low > -27.0 && high > -27.0 && in < low - 40.0);
}

OFX_TEST (doubler_detunes_each_side)
{
    const auto in = tone (4.0, 1000.0);
    const auto k = with (Doubler, { { 0, 25.0f }, { 3, 100.0f }, { 4, 100.0f } });
    const auto out = run (Doubler, k, in, in);
    const auto crossings = [] (const Signal& s)
    {
        int count = 0, first = -1, last = 0;
        for (int i = samples (1.0); i < samples (4.0); ++i)
            if (s[(size_t) i - 1] < 0.0f && s[(size_t) i] >= 0.0f)
            {
                if (first < 0)
                    first = i;
                else
                    ++count;
                last = i;
            }
        return count * fs() / (last - first);
    };
    const double l = crossings (out.l), r = crossings (out.r);
    std::printf ("    doubler: left %.2f Hz, right %.2f Hz from 1000 Hz at 25 cents\n", l, r);
    OFX_CHECK (l > 1005.0 && r < 995.0);
}

OFX_TEST (auto_pan_constant_power)
{
    OFX_CHECK (sameAsInput (AutoPan, with (AutoPan, { { 3, 0.0f } })));
    const auto in = tone (2.0, 500.0);
    const auto out = run (AutoPan, with (AutoPan, { { 0, 1.0f }, { 3, 100.0f } }), in, in);
    const double l = rmsDb (out.l, 0.24, 0.26), r = rmsDb (out.r, 0.24, 0.26);
    double worst = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        worst = std::max (worst, std::abs ((double) out.l[i] * out.l[i] + (double) out.r[i] * out.r[i] - 2.0 * in[i] * in[i]));
    std::printf ("    auto pan: left %.1f dB, right %.1f dB at the extreme; power error %g\n", l, r, worst);
    OFX_CHECK (r > l + 30.0 && worst < 1.0e-5);
}

OFX_TEST (ensemble_moves_the_pitch)
{
    const auto in = tone (3.0, 1000.0);
    const auto out = run (Ensemble, with (Ensemble, { { 1, 100.0f }, { 4, 100.0f } }), in);
    const double at = amp (out, 1000.0, 0.5, 3.0) / amp (in, 1000.0, 0.5, 3.0);
    std::printf ("    ensemble: %.2f of the tone stays at its frequency, rms %.2f\n", at, rms (out, 0.5, 3.0) / rms (in, 0.5, 3.0));
    OFX_CHECK (at < 0.5 && rms (out, 0.5, 3.0) > 0.4 * rms (in, 0.5, 3.0));
}

OFX_TEST (slicer_follows_the_pattern)
{
    // pattern 2 is every other sixteenth: 0.125 s steps at 120 BPM
    const auto out = run (Slicer, with (Slicer, { { 0, 1.0f }, { 3, 100.0f }, { 4, 0.0f } }), tone (1.0, 1000.0));
    const double on = rms (out, 0.03, 0.1), off = rms (out, 0.155, 0.225), again = rms (out, 0.28, 0.35);
    std::printf ("    slicer: %.4f open, %.6f closed, %.4f open\n", on, off, again);
    OFX_CHECK (off < 0.001 * on && again > 0.9 * on);
}

OFX_TEST (widener_keeps_the_mono_sum)
{
    const auto in = noise (1.0, -20.0);
    const auto out = run (Widener, with (Widener, { { 0, 100.0f }, { 1, 100.0f } }), in, in);
    double sum = 0.0, side = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
    {
        sum = std::max (sum, std::abs (0.5 * ((double) out.l[i] + out.r[i]) - in[i]));
        side += std::pow (0.5 * ((double) out.l[i] - out.r[i]), 2);
    }
    const double s = std::sqrt (side / (double) in.size()) / rms (in, 0.0, 1.0);
    const auto mono = run (Widener, with (Widener, { { 0, 0.0f } }), noise (0.5, -20.0, 1), noise (0.5, -20.0, 2));
    std::printf ("    widener: mono sum error %g, side over mid %.2f\n", sum, s);
    OFX_CHECK (sum < 1.0e-6 && s > 0.3);
    OFX_CHECK (mono.l == mono.r);
}

// ---------------------------------------------------------------- time
OFX_TEST (reverse_delay_plays_backwards)
{
    // a burst with a falling envelope comes back with a rising one
    Signal in ((size_t) samples (2.0), 0.0f);
    const auto t = tone (0.4, 500.0, -6.0);
    for (size_t i = 0; i < t.size(); ++i)
        in[i] = t[i] * (float) (1.0 - (double) i / (double) t.size());
    const auto out = run (ReverseDelay, with (ReverseDelay, { { 0, 1000.0f }, { 2, 0.0f }, { 3, 10.0f }, { 4, 100.0f } }), in);
    double best = 0.0, at = 0.0;
    int rising = 0, total = 0;
    double last = 0.0;
    for (double s = 0.0; s < 1.9; s += 0.02)
        if (const double v = rms (out, s, s + 0.02); v > best)
        {
            best = v;
            at = s;
        }
    for (double s = at - 0.1; s < at; s += 0.02, ++total)
    {
        const double v = rms (out, s, s + 0.02);
        rising += v >= last ? 1 : 0;
        last = v;
    }
    std::printf ("    reverse delay: loudest at %.2f s, rising in %d of %d steps before it\n", at, rising, total);
    OFX_CHECK (best > 0.05 && at > 0.4 && rising >= total - 1);
}

OFX_TEST (multi_delay_taps)
{
    Signal in ((size_t) samples (1.5), 0.0f);
    in[0] = 1.0f;
    const auto out = run (MultiDelay, with (MultiDelay, { { 0, 800.0f }, { 2, 2.0f }, { 4, 0.0f }, { 5, 100.0f } }), in, in);
    for (int tap = 1; tap <= 4; ++tap)
    {
        const double t = 0.2 * tap, l = peak (out.l, t - 0.002, t + 0.002), r = peak (out.r, t - 0.002, t + 0.002);
        std::printf ("    tap at %.1f s: left %.3f, right %.3f\n", t, l, r);
        OFX_CHECK (l + r > 0.1 && ((tap & 1) != 0 ? l > r : r > l));
    }
    OFX_CHECK (peak (out.l, 0.01, 0.19) < 1.0e-6);
}

OFX_TEST (pitch_delay_shifts_every_repeat)
{
    Signal in = tone (0.3, 440.0);
    in.resize ((size_t) samples (2.0), 0.0f);
    const auto out = run (GrainDelay, with (GrainDelay, { { 0, 500.0f }, { 2, 12.0f }, { 3, 100.0f }, { 4, 10.0f }, { 5, 100.0f } }), in);
    const double first = ampDb (out, 880.0, 0.55, 0.75), second = ampDb (out, 1760.0, 1.05, 1.25);
    std::printf ("    pitch delay: first repeat %.1f dB at 880 Hz, second %.1f dB at 1760 Hz\n", first, second);
    OFX_CHECK (first > -30.0 && second > -35.0);
}

OFX_TEST (shimmer_adds_the_octave_and_stays_bounded)
{
    Signal in = tone (1.0, 440.0);
    in.resize ((size_t) samples (4.0), 0.0f);
    const auto with12 = run (Shimmer, with (Shimmer, { { 1, 100.0f }, { 4, 100.0f } }), in);
    const auto without = run (Shimmer, with (Shimmer, { { 1, 0.0f }, { 4, 100.0f } }), in);
    const double a = nearDb (with12, 880.0, 1.0, 2.0), b = nearDb (without, 880.0, 1.0, 2.0);
    const auto hot = run (Shimmer, with (Shimmer, { { 0, 10.0f }, { 1, 100.0f }, { 3, 10.0f }, { 4, 100.0f } }), noise (12.0, -12.0));
    std::printf ("    shimmer: tail %.1f dB at 880 Hz, %.1f without; full settings peak %.2f\n", a, b, peak (hot, 8.0, 12.0));
    OFX_CHECK (a > b + 15.0 && peak (hot, 0.0, 12.0) < 8.0);
}

OFX_TEST (reverse_reverb_rises_then_stops)
{
    Signal in ((size_t) samples (1.5), 0.0f);
    in[0] = 1.0f;
    const auto out = run (ReverseVerb, with (ReverseVerb, { { 0, 800.0f }, { 2, 100.0f } }), in);
    const double early = rms (out, 0.0, 0.2), late = rms (out, 0.6, 0.8), after = rms (out, 0.85, 1.4);
    std::printf ("    reverse reverb: %.5f early, %.5f late, %.7f after\n", early, late, after);
    OFX_CHECK (late > 3.0 * early && after < 0.02 * late);
}

OFX_TEST (stutter_repeats_the_slice)
{
    // 120 BPM, every half note (2 beats = 1 s), slice 1/8 (0.25 s)
    const auto in = noise (1.0, -20.0);
    const auto out = run (Stutter, with (Stutter, { { 2, 0.0f } }), in);
    const auto back = run (Stutter, with (Stutter, { { 2, 0.0f }, { 3, 1.0f } }), in);
    const int len = samples (0.25);
    double error = 0.0, reversed = 0.0;
    for (int i = samples (0.01); i < len - samples (0.01); ++i)
    {
        error = std::max (error, std::abs ((double) out[(size_t) (i + 2 * len)] - in[(size_t) i]));
        reversed = std::max (reversed, std::abs ((double) back[(size_t) (i + len)] - in[(size_t) (len - 1 - i)]));
    }
    // a steady tone: no step at the ends of the slices
    const auto steady = run (Stutter, with (Stutter, { { 2, 0.0f } }), tone (2.5, 100.0));
    double step = 0.0;
    for (size_t i = 1; i < steady.size(); ++i)
        step = std::max (step, std::abs ((double) steady[i] - steady[i - 1]));
    std::printf ("    stutter: largest step %.5f (tone alone %.5f)\n", step, 0.1 * 2.0 * ofxtest::kTestPi * 100.0 / fs());
    OFX_CHECK (step < 0.1 * 2.0 * ofxtest::kTestPi * 100.0 / fs() + 0.1 / (0.003 * fs()));
    std::printf ("    stutter: repeat error %g, reversed %g\n", error, reversed);
    OFX_CHECK (error < 1.0e-6 && reversed < 1.0e-3);
}

// ---------------------------------------------------------------- cost
OFX_TEST (cpu_per_pedal)
{
    if (fs() != 44100.0 || ofxtest::skipCpuCheck())
        return;
    std::printf ("    cpu per pedal, stereo, %% of real time    48 kHz   96 kHz\n");
    for (int type = 1; type < kNumPedalTypes; ++type)
    {
        if (type == NamPedal)
            continue;
        double load[2] = { 1.0e9, 1.0e9 };
        for (int r = 0; r < 2; ++r)
        {
            const double rate = r == 0 ? 48000.0 : 96000.0;
            const int n = (int) rate / 2;
            Signal in ((size_t) n);
            std::mt19937 rng (4);
            ofxtest::PortableGauss g (0.0, 0.03);
            for (int i = 0; i < n; ++i)
                in[(size_t) i] = (float) (0.1 * std::sin (2.0 * ofxtest::kTestPi * 196.0 * i / rate) + g (rng));
            for (int pass = 0; pass < 3; ++pass) // the best: other programs only add time
            {
                auto pedal = createPedal (type);
                pedal->prepare (rate, 128);
                auto l = in, right = in;
                const auto k = defaults (type);
                const auto start = std::chrono::steady_clock::now();
                for (int i = 0; i + 128 <= n; i += 128)
                {
                    pedal->setKnobs (k.data(), {});
                    pedal->process (l.data() + i, right.data() + i, 128);
                }
                load[r] = std::min (load[r], 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count() / 0.5);
            }
        }
        std::printf ("    cpu %-18s %6.2f %8.2f\n", pedalInfo (type).name, load[0], load[1]);
        // a guard against runaway cost, not the target: slower build servers must pass
        const double limit = type == Shimmer || type == Harmonizer || type == GuitarSynth ? 16.0 : 12.0;
        OFX_CHECK (load[0] <= limit);
    }
}

// ---------------------------------------------------------------- rotary, the knobs added later
namespace
{
/** The Rotary pedal as it was before those knobs (constant knobs, speed step given per block). */
Stereo oldRotary (const Knobs& k, const Signal& in, const std::function<int (size_t)>& step)
{
    ofx::dsp::Crossover split;
    split.prepare (fs(), 2);
    split.setFrequency (0, 800.0);
    ofx::dsp::FractionalDelay horn, drum;
    horn.prepare ((int) (0.004 * fs()) + 8);
    drum.prepare ((int) (0.004 * fs()) + 8);
    double phase[2] = {}, speed[2] = { -1.0, -1.0 }, target[2] = {};
    const double inertia[2] = { 1.0 - std::exp (-1.0 / (0.3 * fs())), 1.0 - std::exp (-1.0 / (1.3 * fs())) };
    static constexpr double rates[3][2] = { { 0.8, 0.7 }, { 6.7, 5.7 }, { 0.0, 0.0 } };
    const double drive = k[6], bal = k[7], distance = k[8];
    Stereo s { in, in };
    for (size_t i = 0; i < in.size(); ++i)
    {
        if (i % 128 == 0)
            for (int r = 0; r < 2; ++r)
                target[r] = rates[step (i)][r];
        const double g = 1.0 + 8.0 * drive;
        double band[ofx::dsp::Crossover::kMaxBands];
        split.process (std::tanh ((double) in[i] * g) / std::pow (g, 0.7), band);
        for (int r = 0; r < 2; ++r)
        {
            speed[r] = speed[r] < 0.0 ? target[r] : speed[r] + inertia[r] * (target[r] - speed[r]);
            phase[r] += speed[r] / fs();
            phase[r] -= std::floor (phase[r]);
        }
        const double near = 1.0 - 0.6 * distance;
        const double high = std::min (1.0, 2.0 * bal), low = std::min (1.0, 2.0 * (1.0 - bal));
        horn.write (band[1]);
        drum.write (band[0]);
        double out[2];
        for (int c = 0; c < 2; ++c)
        {
            const double a = juce::MathConstants<double>::twoPi * (phase[0] + 0.25 * c);
            const double b = juce::MathConstants<double>::twoPi * (-phase[1] + 0.25 * c);
            const double h = horn.read ((0.0008 + 0.00045 * near * std::sin (a)) * fs()) * (1.0 - 0.6 * near * (0.5 - 0.5 * std::cos (a)));
            const double d = drum.read ((0.0008 + 0.00012 * near * std::sin (b)) * fs()) * (1.0 - 0.45 * near * (0.5 - 0.5 * std::cos (b)));
            out[c] = 1.35 * (high * h + low * d);
        }
        horn.advance();
        drum.advance();
        s.l[i] = (float) out[0];
        s.r[i] = (float) out[1];
    }
    return s;
}

/** The pedal with knobs that change while it runs. */
Stereo rotaryWith (const std::function<Knobs (size_t)>& knobs, const Signal& in)
{
    auto pedal = createPedal (Rotary);
    pedal->prepare (fs(), 128);
    Stereo s { in, in };
    for (size_t i = 0; i < in.size(); i += 128)
    {
        const auto k = knobs (i);
        pedal->setKnobs (k.data(), {});
        pedal->process (s.l.data() + i, s.r.data() + i, (int) std::min<size_t> (128, in.size() - i));
    }
    return s;
}

/** Spread of the period of a tone between `from` and `to` seconds, relative to its mean. */
double wobble (const Signal& s, double from, double to)
{
    std::vector<double> at;
    for (int i = samples (from); i < samples (to); ++i)
        if (s[(size_t) i - 1] < 0.0f && s[(size_t) i] >= 0.0f)
            at.push_back (i - (double) s[(size_t) i] / ((double) s[(size_t) i] - s[(size_t) i - 1]));
    double lo = 1.0e9, hi = 0.0;
    for (size_t i = 1; i < at.size(); ++i)
    {
        lo = std::min (lo, at[i] - at[i - 1]);
        hi = std::max (hi, at[i] - at[i - 1]);
    }
    return (hi - lo) / (at.back() - at.front()) * (double) (at.size() - 1);
}
} // namespace

OFX_TEST (rotary_at_the_default_positions_sounds_as_before)
{
    const auto in = noise (4.0, -18.0);
    // slow, fast from 1 s, brake from 2.5 s
    const auto step = [] (size_t i) { return (int) i < samples (1.0) ? 0 : (int) i < samples (2.5) ? 1 : 2; };
    const auto k = defaults (Rotary);
    const auto now = rotaryWith ([&] (size_t i) { static constexpr float now[3] = { 0.5f, 1.0f, 0.0f }; // the old steps were slow, fast, brake
                                   auto v = k; v[0] = now[step (i)]; return v; }, in);
    const auto before = oldRotary (k, in, step);
    const double l = ofxtest::nullDb (now.l, before.l), r = ofxtest::nullDb (now.r, before.r);
    std::printf ("    rotary against the old one: L %.1f dB, R %.1f dB\n", l, r);
    OFX_CHECK (l < -80.0 && r < -80.0);
}

OFX_TEST (rotary_speed_spin_and_doppler_knobs_work)
{
    const auto swings = [] (const Signal& out, double from, double to)
    {
        std::vector<double> env;
        for (double t = from; t < to; t += 0.01)
            env.push_back (rms (out, t, t + 0.01));
        const double mean = std::accumulate (env.begin(), env.end(), 0.0) / (double) env.size();
        int count = 0;
        for (size_t i = 1; i < env.size(); ++i)
            count += env[i - 1] < mean && env[i] >= mean ? 1 : 0;
        return count / (to - from);
    };
    const auto high = tone (6.0, 3000.0);
    const double slow = swings (run (Rotary, with (Rotary, { { 0, 1.0f }, { 7, 100.0f }, { 1, 1.8f } }), high), 1.0, 5.0);
    const double fast = swings (run (Rotary, with (Rotary, { { 0, 2.0f }, { 7, 100.0f }, { 2, 9.5f } }), high), 1.0, 5.0);
    OFX_CHECK_NEAR (slow, 1.8, 0.3);
    OFX_CHECK_NEAR (fast, 9.5, 0.6);

    // the second after the change from slow to fast, then the one after the change back
    const auto change = [&] (int knob, float seconds, bool down)
    {
        const auto out = rotaryWith ([&] (size_t i)
        {
            const bool first = (int) i < samples (1.0);
            return with (Rotary, { { 0, first == down ? 2.0f : 1.0f }, { 7, 100.0f }, { knob, seconds } });
        }, high);
        return swings (out.l, 1.0, 3.0);
    };
    const double quickUp = change (3, 0.05f, false), slowUp = change (3, 3.0f, false);
    const double quickDown = change (4, 0.05f, true), slowDown = change (4, 3.0f, true);
    std::printf ("    rotary: %.2f / %.2f Hz; spin up %.1f / %.1f, down %.1f / %.1f Hz in 2 s\n", slow, fast, quickUp, slowUp, quickDown, slowDown);
    OFX_CHECK (quickUp > slowUp + 2.0);
    OFX_CHECK (quickDown < slowDown - 2.0);

    const auto deviation = [&] (float percent)
    { return wobble (run (Rotary, with (Rotary, { { 0, 2.0f }, { 7, 100.0f }, { 5, percent } }), high), 1.0, 4.0); };
    const double none = deviation (0.0f), normal = deviation (100.0f), twice = deviation (200.0f);
    std::printf ("    rotary doppler: period spread %.4f at 0 %%, %.4f at 100 %%, %.4f at 200 %%\n", none, normal, twice);
    OFX_CHECK (none < 0.25 * normal);
    OFX_CHECK_NEAR (twice / normal, 2.0, 0.3);
}

OFX_TEST (rotary_extreme_doppler_is_finite_and_does_not_click)
{
    const auto in = tone (3.0, 200.0, -12.0);
    const auto worstBend = [] (const Signal& s)
    {
        double worst = 0.0;
        for (size_t i = (size_t) samples (0.1); i < s.size(); ++i)
        {
            OFX_CHECK (std::isfinite (s[i]));
            worst = std::max (worst, std::abs ((double) s[i] - 2.0 * s[i - 1] + s[i - 2]));
        }
        return worst;
    };
    const auto at = [] (float doppler) { return with (Rotary, { { 0, 2.0f }, { 8, 0.0f }, { 2, 10.0f }, { 5, doppler } }); };
    const double still = worstBend (run (Rotary, at (0.0f), in));
    const double extreme = worstBend (run (Rotary, at (200.0f), in));
    const double turned = worstBend (rotaryWith ([&] (size_t i) { return at ((int) i < samples (1.5) ? 0.0f : 200.0f); }, in).l);
    std::printf ("    rotary bend: %.5f still, %.5f at 200 %%, %.5f switched\n", still, extreme, turned);
    OFX_CHECK (extreme < 2.0 * still && turned < 2.0 * still);
}
