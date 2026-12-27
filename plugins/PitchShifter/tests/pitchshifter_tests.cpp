// Tests of Officina Pitch Shifter. Thresholds come from the spec or from theory (stated per test), never from measurements.
#include <ofx/dsp/Biquad.h>
#include <ofx/dsp/Fft.h>
#include <ofx/test/ProcessorTests.h>

#include <PitchShifterIds.h>
#include <PitchShifterProcessor.h>

#include <cmath>
#include <vector>

using namespace ofx::pitchshifter;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = PitchShifterProcessor;
constexpr int kOrder = 16, kN = 1 << kOrder;

/** Hann-windowed power spectrum of kN samples starting at `from`. Bin width = fs / kN. */
std::vector<double> powerSpectrum (const Signal& x, size_t from)
{
    ofx::dsp::Fft fft;
    fft.setOrder (kOrder);
    std::vector<ofx::dsp::Cpx> a ((size_t) kN);
    std::vector<double> w ((size_t) kN);
    ofx::dsp::makeHannWindow (w.data(), kN);
    for (int i = 0; i < kN; ++i)
        a[(size_t) i] = { (double) x[from + (size_t) i] * w[(size_t) i], 0.0 };
    fft.forward (a.data());
    std::vector<double> p ((size_t) kN / 2);
    for (size_t k = 0; k < p.size(); ++k)
        p[k] = a[k].re * a[k].re + a[k].im * a[k].im;
    return p;
}

double binHz() { return ofxtest::sampleRate() / kN; }

double dominantHz (const std::vector<double>& p, double minHz = 30.0)
{
    size_t best = (size_t) (minHz / binHz());
    for (size_t k = best; k + 1 < p.size(); ++k)
        if (p[k] > p[best])
            best = k;
    const double a = std::log (p[best - 1] + 1e-30), b = std::log (p[best] + 1e-30), c = std::log (p[best + 1] + 1e-30);
    const double d = 0.5 * (a - c) / (a - 2.0 * b + c);
    return (best + d) * binHz();
}

double energyNear (const std::vector<double>& p, double hz, double relTol)
{
    double e = 0.0;
    for (size_t k = 1; k < p.size(); ++k)
        if (std::abs ((double) k * binHz() - hz) <= hz * relTol)
            e += p[k];
    return e;
}

double totalEnergy (const std::vector<double>& p)
{
    double e = 0.0;
    for (size_t k = (size_t) (20.0 / binHz()); k < p.size(); ++k)
        e += p[k];
    return e;
}

Signal runShift (double semitones, int quality, const Signal& in, bool preserve = false, double cents = 0.0)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kShift);
    rig.set (ids::quality, (float) quality);
    rig.set (ids::semitones, (float) semitones);
    rig.set (ids::cents, (float) cents);
    rig.set (ids::mix, 100.0f);
    rig.set (ids::formant, preserve ? 1.0f : 0.0f);
    return rig.run (in).l;
}

size_t analysisStart() { return (size_t) ofxtest::samples (1.2); }
Signal tone() { return ofxtest::sine (ofxtest::samples (3.0), 440.0, -6.0); }
} // namespace

// Spec: +12 st on 440 Hz -> dominant 880 Hz (+-1 %), -12 st -> 220 Hz.
OFX_TEST (octave_up_and_down_dominant_frequency)
{
    for (int q : { (int) kLowLatency, (int) kHighQuality })
    {
        const auto up = powerSpectrum (runShift (12.0, q, tone()), analysisStart());
        const auto dn = powerSpectrum (runShift (-12.0, q, tone()), analysisStart());
        OFX_CHECK_NEAR (dominantHz (up), 880.0, 8.8);
        OFX_CHECK_NEAR (dominantHz (dn), 220.0, 2.2);
    }
}

// Low latency must be in tune: the dominant frequency within +-5 cents of the true target (220 and 880 Hz).
OFX_TEST (low_latency_octaves_are_within_five_cents)
{
    for (double st : { 12.0, -12.0 })
    {
        const double target = 440.0 * std::pow (2.0, st / 12.0);
        const double hz = dominantHz (powerSpectrum (runShift (st, kLowLatency, tone()), analysisStart()));
        const double cents = 1200.0 * std::log2 (hz / target);
        OFX_CHECK (std::abs (cents) <= 5.0);
        if (std::abs (cents) > 5.0)
            std::printf ("    target %.1f Hz: measured %.3f Hz (%.2f cents)\n", target, hz, cents);
    }
}

// A fractional shift: +7.37 st (ratio 1.5301...) must land on 440 * 2^(7.37/12) within 1 %.
OFX_TEST (fractional_shift_with_cents)
{
    const double target = 440.0 * std::pow (2.0, 7.37 / 12.0);
    const auto p = powerSpectrum (runShift (7.0, kHighQuality, tone(), false, 37.0), analysisStart());
    OFX_CHECK_NEAR (dominantHz (p), target, target * 0.01);
}

// Theory: a stationary sine must stay (almost) a sine. High quality: >= 95 % of the energy within +-2 % of the
// target frequency. Both modes: no clicks, i.e. |x[n]-x[n-1]| <= 1.5 * peak * 2 pi f / fs (a pure sine reaches 1.0 x).
OFX_TEST (sustained_sine_is_clean)
{
    for (int q : { (int) kLowLatency, (int) kHighQuality })
        for (double st : { 7.0, -5.0, 12.0 })
        {
            const auto out = runShift (st, q, tone());
            const double target = 440.0 * std::pow (2.0, st / 12.0);
            if (q == kHighQuality)
            {
                const auto p = powerSpectrum (out, analysisStart());
                const double frac = energyNear (p, target, 0.02) / totalEnergy (p);
                OFX_CHECK (frac >= 0.95);
                if (frac < 0.95)
                    std::printf ("    quality %d st %.0f: energy fraction %.4f\n", q, st, frac);
            }
            const size_t from = analysisStart();
            double peak = 0.0, maxStep = 0.0;
            for (size_t i = from; i < out.size(); ++i)
            {
                peak = std::max (peak, (double) std::abs (out[i]));
                maxStep = std::max (maxStep, (double) std::abs (out[i] - out[i - 1]));
            }
            const double bound = 1.5 * peak * 2.0 * ofxtest::kTestPi * target / ofxtest::sampleRate();
            OFX_CHECK (maxStep <= bound);
            if (maxStep > bound)
                std::printf ("    quality %d st %.0f: max step %.5f > bound %.5f\n", q, st, maxStep, bound);
        }
}

// Spec: with formant preservation the spectral-envelope peak of a formant-filtered pulse train stays within +-15 %.
// Control: without it, +5 st moves the peak by ~ +33 %, so the check is meaningful.
OFX_TEST (formant_preserve_keeps_envelope_peak)
{
    const double fs = ofxtest::sampleRate();
    const auto bp = ofx::dsp::makeBiquadCoeffs (ofx::dsp::BiquadType::BandPass, fs, 1200.0, 3.0);
    ofx::dsp::Biquad filter;
    filter.setCoeffs (bp);
    Signal in ((size_t) ofxtest::samples (3.0));
    double phase = 0.0;
    for (auto& s : in)
    {
        double pulse = 0.0;
        phase += 110.0 / fs;
        if (phase >= 1.0)
            phase -= 1.0, pulse = 1.0;
        s = (float) (0.5 * filter.process (pulse) * 4.0);
    }
    auto envelopePeak = [] (const std::vector<double>& p)
    {
        const int half = (int) (250.0 / binHz());
        double best = 0.0, bestHz = 0.0;
        for (size_t k = (size_t) (300.0 / binHz()); k < (size_t) (3500.0 / binHz()); k += 4)
        {
            double e = 0.0;
            for (int j = -half; j <= half; j += 2)
                e += p[(size_t) ((int) k + j)];
            if (e > best)
                best = e, bestHz = (double) k * binHz();
        }
        return bestHz;
    };
    const double ref = envelopePeak (powerSpectrum (in, analysisStart()));
    const double kept = envelopePeak (powerSpectrum (runShift (5.0, kHighQuality, in, true), analysisStart()));
    const double moved = envelopePeak (powerSpectrum (runShift (5.0, kHighQuality, in, false), analysisStart()));
    OFX_CHECK (std::abs (kept - ref) <= 0.15 * ref);
    OFX_CHECK (std::abs (moved - ref) > 0.15 * ref);
    if (std::abs (kept - ref) > 0.15 * ref || std::abs (moved - ref) <= 0.15 * ref)
        std::printf ("    envelope peak: input %.0f Hz, preserved %.0f Hz, not preserved %.0f Hz\n", ref, kept, moved);
}

// Theory: at 0 st the phase vocoder is an exact pass-through, so the output is the input delayed by the reported latency.
OFX_TEST (zero_shift_is_delayed_input)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 100.0f);
    const auto in = ofxtest::noise (ofxtest::samples (1.0), 0.3f, 5);
    const auto out = rig.run (in).l;
    const int lat = rig.proc.getLatencySamples();
    double maxDiff = 0.0;
    for (size_t i = (size_t) lat + 2048; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out[i] - in[i - (size_t) lat]));
    OFX_CHECK (maxDiff < 1.0e-4);
}

// Harmony: direct (440 Hz) + voices at +7 and +12 st; voice 3 (-5 st) is off and must stay silent.
OFX_TEST (harmony_voices)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kHarmony);
    rig.set (ids::directLevel, 0.0f);
    rig.set (ids::voice (ids::vOn, 1), 1.0f);
    rig.set (ids::voice (ids::vPitch, 1), 7.0f);
    rig.set (ids::voice (ids::vLevel, 1), 0.0f);
    rig.set (ids::voice (ids::vPan, 1), 0.0f);
    rig.set (ids::voice (ids::vOn, 2), 1.0f);
    rig.set (ids::voice (ids::vPitch, 2), 12.0f);
    rig.set (ids::voice (ids::vLevel, 2), 0.0f);
    rig.set (ids::voice (ids::vPan, 2), 0.0f);
    const auto p = powerSpectrum (rig.run (tone()).l, analysisStart());
    const double e0 = energyNear (p, 440.0, 0.02);
    const double e7 = energyNear (p, 440.0 * std::pow (2.0, 7.0 / 12.0), 0.02);
    const double e12 = energyNear (p, 880.0, 0.02);
    const double eOff = energyNear (p, 440.0 * std::pow (2.0, -5.0 / 12.0), 0.02);
    // voices are 3 dB down at centre pan (constant power): all three within 12 dB of the strongest
    const double strongest = std::max ({ e0, e7, e12 });
    OFX_CHECK (e0 > strongest * 0.063 && e7 > strongest * 0.063 && e12 > strongest * 0.063);
    OFX_CHECK (eOff < strongest * 1.0e-4);
}

OFX_TEST (pan_double_click_is_the_centre)
{
    // Every -100..100 slider of the editor is a pan (or Pitch cents, default 0): double click = centre.
    Rig<Plugin> rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    OFX_CHECK (editor != nullptr);
    if (editor == nullptr)
        return;
    int found = 0;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        if (auto* s = dynamic_cast<juce::Slider*> (&c))
            if (s->getMinimum() == -100.0 && s->getMaximum() == 100.0)
            {
                ++found;
                OFX_CHECK (s->getDoubleClickReturnValue() == 0.0);
            }
        for (auto* child : c.getChildren())
            walk (*child);
    };
    walk (*editor);
    OFX_CHECK (found == 2 * (ids::kVoices + 1)); // pans and cents of the direct signal and of every voice
    auto* p = rig.proc.getState().getParameter (ids::voice (ids::vPan, 1));
    OFX_CHECK (p != nullptr && p->convertFrom0to1 (p->getDefaultValue()) < -50.0f); // default unchanged
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_harmony)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono", [] (Rig<Plugin>& r) { r.set (ids::mode, (float) kHarmony); });
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (bypass_low_latency)
{
    ofxtest::checkBypass<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::quality, (float) kLowLatency); });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::pitchshifter::PitchShifterProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::pitchshifter::PitchShifterProcessor>(); }

// ------------------------------------------------------------------------------ follow the scale
namespace
{
double midiHz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

/** A harmonic tone: each note (MIDI number, may be fractional) lasts `seconds`. */
Signal melody (const std::vector<double>& notes, double seconds)
{
    const int len = ofxtest::samples (seconds);
    Signal s ((size_t) len * notes.size());
    double phase = 0.0;
    for (size_t k = 0; k < notes.size(); ++k)
        for (int i = 0; i < len; ++i)
        {
            phase += 2.0 * ofxtest::kTestPi * midiHz (notes[k]) / ofxtest::sampleRate();
            const double env = std::min (1.0, std::min (i, len - i) / (0.005 * ofxtest::sampleRate()));
            double v = 0.0;
            for (int h = 1; h <= 4; ++h)
                v += std::sin (h * phase) / h;
            s[k * (size_t) len + (size_t) i] = (float) (0.2 * env * v);
        }
    return s;
}

/** Strongest frequency in `length` samples from `from` (Hann window, zero padded). */
double pitchOf (const Signal& x, size_t from, int length)
{
    ofx::dsp::Fft fft;
    fft.setOrder (kOrder);
    std::vector<ofx::dsp::Cpx> a ((size_t) kN, ofx::dsp::Cpx {});
    for (int i = 0; i < length; ++i)
        a[(size_t) i] = { x[from + (size_t) i] * (0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / length)), 0.0 };
    fft.forward (a.data());
    std::vector<double> p ((size_t) kN / 2);
    for (size_t k = 0; k < p.size(); ++k)
        p[k] = a[k].re * a[k].re + a[k].im * a[k].im;
    return dominantHz (p, 60.0);
}

/** One voice `semis` above (Harmony) or the Shift knob, C major unless changed, everything else off. */
void scaleRig (Rig<Plugin>& rig, int mode, int quality, int semis)
{
    rig.set (ids::mode, (float) mode);
    rig.set (ids::quality, (float) quality);
    rig.set (ids::semitones, (float) semis);
    rig.set (ids::direct, 0.0f);
    rig.set (ids::voice (ids::vOn, 1), 1.0f);
    rig.set (ids::voice (ids::vOn, 2), 0.0f);
    rig.set (ids::voice (ids::vPitch, 1), (float) semis);
    rig.set (ids::voice (ids::vPan, 1), 0.0f);
    rig.set (ids::voice (ids::vLevel, 1), 0.0f);
}

/** Cents between the sounding and the expected note at the end of each note of the melody. */
double worstCents (Rig<Plugin>& rig, const std::vector<double>& notes, const std::vector<int>& intervals)
{
    const double seconds = 0.5;
    const auto out = rig.run (melody (notes, seconds)).l;
    const int len = ofxtest::samples (seconds), window = ofxtest::samples (0.25);
    double worst = 0.0;
    for (size_t k = 0; k < notes.size(); ++k)
    {
        const double hz = pitchOf (out, k * (size_t) len + (size_t) (len - window), window);
        const double cents = 1200.0 * std::log2 (hz / midiHz (notes[k] + intervals[k]));
        if (std::abs (cents) > std::abs (worst))
            worst = cents;
    }
    return worst;
}
} // namespace

// C major, +4: thirds of the key (C-E, D-F, E-G, F-A, G-B, A-C, B-D), two octaves.
OFX_TEST (scale_thirds_in_c_major_both_modes_and_qualities)
{
    const std::vector<double> notes { 48, 50, 52, 53, 55, 57, 59, 60, 62, 64, 65, 67, 69, 71 };
    const std::vector<int> thirds { 4, 3, 3, 4, 4, 3, 3, 4, 3, 3, 4, 4, 3, 3 };
    for (int mode : { (int) kShift, (int) kHarmony })
        for (int q : { (int) kLowLatency, (int) kHighQuality })
        {
            Rig<Plugin> rig;
            scaleRig (rig, mode, q, 4);
            const double c = worstCents (rig, notes, thirds);
            OFX_CHECK (std::abs (c) < 20.0);
            OFX_CHECK (rig.proc.getSoundingInterval (mode == kShift ? 0 : 1) == 3); // the last note is B
            std::printf ("    %s, %s: worst %.1f cents\n", mode == kShift ? "shift" : "harmony",
                         q == kHighQuality ? "high quality" : "low latency", c);
        }
}

OFX_TEST (scale_interval_arithmetic)
{
    constexpr int major = 0, minor = 1, harmonic = 2, dorian = 4, majorPent = 9, blues = 11;
    // A minor, third above: A-C, B-D, C-E, E-G
    OFX_CHECK (scaleInterval (69, 4, 9, minor) == 3 && scaleInterval (71, 4, 9, minor) == 3);
    OFX_CHECK (scaleInterval (60, 4, 9, minor) == 4 && scaleInterval (64, 4, 9, minor) == 3);
    OFX_CHECK (scaleInterval (64, 4, 9, harmonic) == 4);  // E-G#
    OFX_CHECK (scaleInterval (62, 4, 0, dorian) == 3);    // C dorian: D-F
    OFX_CHECK (scaleInterval (60, 7, 0, major) == 7 && scaleInterval (71, 7, 0, major) == 6); // B-F
    OFX_CHECK (scaleInterval (60, 4, 0, majorPent) == 4 && scaleInterval (67, 4, 0, majorPent) == 5); // G-C
    OFX_CHECK (scaleInterval (65, 1, 0, blues) == 1);     // F-F#
    OFX_CHECK (scaleInterval (60, -3, 0, major) == -3 && scaleInterval (64, -4, 0, major) == -4); // C-A, E-C
    // outside the scale: the degree of the nearest scale note (the lower one of two)
    OFX_CHECK (scaleInterval (61, 4, 0, major) == scaleInterval (60, 4, 0, major));
    for (int key = 0; key < 12; ++key)
        for (int type = 0; type < kNumScales; ++type)
            for (int note = 36; note < 84; ++note)
                for (int s = -24; s <= 24; ++s)
                {
                    const int iv = scaleInterval (note, s, key, type);
                    if (s % 12 == 0)
                        OFX_CHECK (iv == s);
                    else if (inScale (note, key, type))
                        OFX_CHECK (inScale (note + iv, key, type) && std::abs (iv - s) <= 1);
                }
}

OFX_TEST (scale_keeps_bends_octaves_and_cents)
{
    for (int q : { (int) kLowLatency, (int) kHighQuality })
    {
        // E bent 40 cents up and down stays an E: the deviation is carried to the harmony (G)
        Rig<Plugin> rig;
        scaleRig (rig, kShift, q, 4);
        OFX_CHECK (std::abs (worstCents (rig, { 64.0, 64.4, 63.6 }, { 3, 3, 3 })) < 20.0);
        // octaves and unison, on notes outside the scale too
        for (int s : { 12, -12, 0 })
        {
            Rig<Plugin> oct;
            scaleRig (oct, kShift, q, s);
            OFX_CHECK (std::abs (worstCents (oct, { 61.0, 66.0 }, { s, s })) < 12.0);
        }
        // cents stay on top
        Rig<Plugin> c;
        scaleRig (c, kShift, q, 4);
        c.set (ids::cents, 30.0f);
        const auto out = c.run (melody ({ 62.0 }, 0.8)).l;
        const double hz = pitchOf (out, (size_t) ofxtest::samples (0.4), ofxtest::samples (0.35));
        OFX_CHECK (std::abs (1200.0 * std::log2 (hz / midiHz (65.3))) < 20.0);
    }
}

// A chord or silence keeps the last interval, and after half a second the set one returns.
OFX_TEST (scale_without_a_clear_note_falls_back_to_the_fixed_interval)
{
    const int n = ofxtest::samples (0.3);
    Signal chord = melody ({ 60.0 }, 2.0);
    const auto e = melody ({ 64.0 }, 2.0), g = melody ({ 67.0 }, 2.0);
    for (size_t i = 0; i < chord.size(); ++i)
        chord[i] = 0.6f * (chord[i] + e[i] * 0.9f + g[i] * 0.8f);
    for (const bool silent : { false, true })
    {
        Rig<Plugin> rig;
        scaleRig (rig, kHarmony, kLowLatency, 4);
        rig.run (melody ({ 64.0 }, 0.5));
        OFX_CHECK (rig.proc.getSoundingInterval (1) == 3);
        const Signal quiet ((size_t) n, 0.0f);
        rig.run (silent ? quiet : Signal (chord.begin(), chord.begin() + n));
        OFX_CHECK (rig.proc.getSoundingInterval (1) == 3);
        rig.run (silent ? quiet : Signal (chord.begin() + n, chord.begin() + 2 * n));
        rig.run (silent ? quiet : Signal (chord.begin() + 2 * n, chord.begin() + 3 * n));
        OFX_CHECK (rig.proc.getSoundingInterval (1) == 4);
    }
    // chords that repeat with the period of a low note which is not there, and chords of a low register
    for (const auto& notes : { std::vector<double> { 60, 64, 67 }, { 48, 55, 60 }, { 40, 47, 52, 56, 59, 64 },
                               { 57, 60, 64 }, { 72, 76, 79 } })
    {
        Rig<Plugin> rig;
        scaleRig (rig, kShift, kLowLatency, 4);
        Signal x ((size_t) ofxtest::samples (1.5), 0.0f);
        for (double note : notes)
        {
            const auto one = melody ({ note }, 1.5);
            for (size_t i = 0; i < x.size(); ++i)
                x[i] += one[i] / (float) notes.size();
        }
        rig.run (x);
        std::printf ("    chord on %.0f: interval %d\n", notes[0], rig.proc.getSoundingInterval (0));
        OFX_CHECK (rig.proc.getSoundingInterval (0) == 4);
    }

    Rig<Plugin> noisy;
    scaleRig (noisy, kShift, kLowLatency, 4);
    noisy.run (ofxtest::noise (ofxtest::samples (1.0), 0.3f, 5));
    OFX_CHECK (noisy.proc.getSoundingInterval (0) == 4);
}

// How long after a new note arrives at the input the new interval is decided (C -> D: +4 becomes +3), and in
// High quality, how long after that note comes out it is heard (the STFT latency is the look-ahead).
OFX_TEST (scale_change_timing)
{
    const double fs = ofxtest::sampleRate();
    for (double low : { 36.0, 48.0, 60.0, 72.0 })
    {
        Rig<Plugin> rig;
        scaleRig (rig, kShift, kHighQuality, 4);
        const auto in = melody ({ low, low + 2 }, 0.5);
        const size_t change = (size_t) ofxtest::samples (0.5);
        Signal out;
        int decided = -1;
        for (size_t at = 0; at < in.size(); at += 64)
        {
            const Signal block (in.begin() + (long long) at, in.begin() + (long long) std::min (in.size(), at + 64));
            const auto o = rig.run (block).l;
            out.insert (out.end(), o.begin(), o.end());
            const bool isNew = rig.proc.getSoundingInterval (0) == 3;
            if (at >= change && isNew && decided < 0)
                decided = (int) (at + 64 - change);
            else if (! isNew)
                decided = -1;
        }
        const int window = ofxtest::samples (0.03), latency = rig.proc.getLatencySamples();
        int settled = -1;
        for (size_t at = change + (size_t) latency; at < change + (size_t) latency + (size_t) ofxtest::samples (0.3); at += 64)
        {
            const bool good = std::abs (1200.0 * std::log2 (pitchOf (out, at, window) / midiHz (low + 5))) < 40.0;
            if (good && settled < 0)
                settled = (int) at;
            else if (! good)
                settled = -1;
        }
        const double decisionMs = 1000.0 * decided / fs;
        const double heardMs = 1000.0 * (settled - (int) change - latency + window / 2) / fs;
        std::printf ("    from MIDI note %.0f: decided %.0f ms after the note, heard %.0f ms after it (latency %.0f ms)\n",
                     low, decisionMs, heardMs, 1000.0 * latency / fs);
        OFX_CHECK (decided >= 0 && decisionMs < 90.0);
        OFX_CHECK (settled >= 0 && heardMs < 60.0);
    }
}

OFX_TEST (scale_is_on_for_new_instances_and_off_in_old_states_and_presets)
{
    Rig<Plugin> fresh;
    OFX_CHECK (fresh.get (ids::followScale) == 1.0f);
    OFX_CHECK (fresh.get (ids::scaleKey) == 0.0f && fresh.get (ids::scaleType) == 0.0f);

    fresh.set (ids::semitones, 7.0f);
    juce::MemoryBlock data;
    fresh.proc.getStateInformation (data);
    auto xml = juce::AudioProcessor::getXmlFromBinary (data.getData(), (int) data.getSize());
    OFX_CHECK (xml != nullptr);
    for (const auto* id : { "followScale", "scaleKey", "scaleType" })
        if (auto* e = xml->getChildByAttribute ("id", id))
            xml->removeChildElement (e, true);
    juce::MemoryBlock stripped;
    juce::AudioProcessor::copyXmlToBinary (*xml, stripped);
    Rig<Plugin> loaded;
    loaded.proc.setStateInformation (stripped.getData(), (int) stripped.getSize());
    OFX_CHECK (loaded.get (ids::followScale) == 0.0f);
    OFX_CHECK (loaded.get (ids::semitones) == 7.0f);

    Rig<Plugin> rig;
    const auto names = rig.proc.getPresets().getAllNames();
    for (int i = 0; i < rig.proc.getPresets().getNumFactory(); ++i)
    {
        rig.proc.getPresets().loadPreset (i);
        OFX_CHECK (rig.get (ids::followScale) == (names[i] == "Default" || names[i] == "Scale Harmony" ? 1.0f : 0.0f));
    }
}

// Switched off, key and scale change nothing (bit for bit).
OFX_TEST (scale_off_ignores_key_and_scale)
{
    for (int q : { (int) kLowLatency, (int) kHighQuality })
    {
        Rig<Plugin> a, b;
        for (auto* rig : { &a, &b })
        {
            scaleRig (*rig, kShift, q, 4);
            rig->set (ids::followScale, 0.0f);
        }
        b.set (ids::scaleKey, 3.0f);
        b.set (ids::scaleType, 7.0f);
        const auto in = melody ({ 61.0, 66.0 }, 0.4);
        OFX_CHECK (a.run (in).l == b.run (in).l);
    }
}

OFX_TEST (scale_block_sizes_and_cpu)
{
    const auto in = melody ({ 57, 60, 62, 64, 67, 69 }, 0.3);
    Signal first;
    for (int block : { 64, 480, 1531 })
    {
        Rig<Plugin> rig;
        scaleRig (rig, kShift, kHighQuality, 4);
        const auto out = rig.run (in, block).l;
        if (first.empty())
            first = out;
        OFX_CHECK (out == first);
    }
    if (ofxtest::skipCpuCheck())
        return;
    double load[2] = { 1.0e9, 1.0e9 };
    const auto longIn = melody ({ 57, 60, 62, 64, 67, 69, 71, 72 }, 0.5);
    for (int take = 0; take < 3; ++take)
        for (int on : { 0, 1 })
        {
            Rig<Plugin> rig;
            rig.set (ids::mode, (float) kHarmony);
            rig.set (ids::followScale, (float) on);
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            rig.run (longIn);
            load[on] = std::min (load[on], (juce::Time::getMillisecondCounterHiRes() - t0) / 40.0);
        }
    std::printf ("    cpu, two voices high quality: fixed %.2f %%, following %.2f %%\n", load[0], load[1]);
    OFX_CHECK (load[1] < load[0] + 20.0);
}

// The interval does not flutter: decaying strings from the low B of a five string bass up,with stretched partials, a
// fundamental weaker than the upper partials, vibrato and a little noise.
OFX_TEST (scale_interval_is_steady_on_string_like_notes)
{
    const double fs = ofxtest::sampleRate();
    const auto hiss = ofxtest::noise (ofxtest::samples (1.5), 0.002f, 11);
    for (int note : { 23, 28, 33, 40, 45, 52, 59, 64, 71, 76 })
    {
        Signal x (hiss.size(), 0.0f);
        const double amp[6] = { 0.35, 0.8, 1.0, 0.6, 0.4, 0.25 };
        double phase = 0.0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / fs;
            phase += 2.0 * ofxtest::kTestPi * midiHz (note + 0.3 * std::sin (2.0 * ofxtest::kTestPi * 5.0 * t)) / fs;
            double v = 0.0;
            for (int h = 1; h <= 6; ++h)
                v += amp[h - 1] * std::exp (-t * 0.6 * h) * std::sin (phase * h * std::sqrt (1.0 + 0.0001 * h * h));
            x[i] = (float) (0.15 * v) + hiss[i];
        }
        Rig<Plugin> rig;
        scaleRig (rig, kShift, kHighQuality, 4);
        const int expected = scaleInterval (note, 4, 0, 0);
        int wrong = 0, blocks = 0;
        for (size_t at = 0; at + 256 <= x.size(); at += 256)
        {
            rig.run (Signal (x.begin() + (long long) at, x.begin() + (long long) at + 256));
            if (at > (size_t) ofxtest::samples (0.15))
                ++blocks, wrong += rig.proc.getSoundingInterval (0) != expected;
        }
        std::printf ("    MIDI note %d: %d of %d blocks away from %+d\n", note, wrong, blocks, expected);
        OFX_CHECK (wrong <= blocks / 50);
    }
}

// A plucked low string may have its fundamental far under its 4th harmonic: the note must still be heard.
OFX_TEST (scale_follows_a_weak_fundamental)
{
    const double fs = ofxtest::sampleRate();
    for (double weak : { -21.0, -25.0 })
        for (int note : { 40, 45, 52 })
        {
            const double amp[5] = { std::pow (10.0, weak / 20.0), 0.45, 0.6, 1.0, 0.35 };
            NoteTracker tracker;
            tracker.prepare (fs);
            double phase = 0.0;
            int wrong = 0;
            for (int i = 0; i < ofxtest::samples (0.6); ++i)
            {
                phase += 2.0 * ofxtest::kTestPi * midiHz (note) / fs;
                double v = 0.0;
                for (int h = 1; h <= 5; ++h)
                    v += amp[h - 1] * std::sin (h * phase);
                const int heard = tracker.push (0.15 * v);
                if (i > ofxtest::samples (0.2))
                    wrong += heard < 0 || (heard - note) % 12 != 0;
            }
            OFX_CHECK (wrong == 0);
        }
}

// A damped or buzzing bass string repeats less exactly than a clean one (a buzz beside its harmonics here): still followed.
OFX_TEST (scale_follows_a_buzzing_low_note)
{
    const double fs = ofxtest::sampleRate();
    for (int note : { 31, 36, 40, 43 })
    {
        NoteTracker tracker;
        tracker.prepare (fs);
        double phase = 0.0;
        int right = 0, total = 0;
        for (int i = 0; i < ofxtest::samples (1.0); ++i)
        {
            phase += 2.0 * ofxtest::kTestPi * midiHz (note) / fs;
            const double v = 0.6 * std::sin (phase) + std::sin (2.0 * phase) + 0.5 * std::sin (3.0 * phase);
            // the buzz is not periodic with the note: a clarity of about 0.93
            const int heard = tracker.push (0.15 * (v + 0.24 * std::sin (2.53 * phase)));
            if (i > ofxtest::samples (0.3))
            {
                ++total;
                right += heard >= 0 && (heard - note) % 12 == 0;
            }
        }
        std::printf ("    MIDI note %d with a buzz: right %.1f %% of the time\n", note, 100.0 * right / total);
        OFX_CHECK (right > 0.95 * total);
    }
}

// Down to the low B of a five string bass (30.9 Hz), with the fundamental 10 and 20 dB under the second
// harmonic as on a real instrument: the right note in the right octave, and how long it takes.
OFX_TEST (scale_hears_the_low_notes_of_a_five_string_bass)
{
    const double fs = ofxtest::sampleRate();
    for (double weak : { 0.0, -10.0, -20.0 })
        for (int note = 23; note <= 28; ++note)
        {
            const double amp[5] = { std::pow (10.0, weak / 20.0), 1.0, 0.6, 0.4, 0.25 };
            NoteTracker tracker;
            tracker.prepare (fs);
            double phase = 0.0;
            int decided = -1, wrong = 0;
            for (int i = 0; i < ofxtest::samples (1.0); ++i)
            {
                phase += 2.0 * ofxtest::kTestPi * midiHz (note) / fs;
                double v = 0.0;
                for (int h = 1; h <= 5; ++h)
                    v += amp[h - 1] * std::sin (h * phase);
                const int heard = tracker.push (0.15 * v);
                if (heard == note && decided < 0)
                    decided = i;
                if (heard != note && decided >= 0)
                    ++wrong;
                if (i > ofxtest::samples (0.3))
                    wrong += heard != note;
            }
            std::printf ("    MIDI note %d, fundamental %+.0f dB: decided in %.0f ms, %d samples wrong\n", note, weak,
                         1000.0 * decided / fs, wrong);
            OFX_CHECK (decided >= 0 && decided < ofxtest::samples (0.2) && wrong == 0);
        }
}

// ------------------------------------------------------------------------------ mouse clicks on the switches
namespace
{
juce::Button* findButton (juce::Component& parent, const juce::String& text)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* b = dynamic_cast<juce::Button*> (child))
            if (b->getButtonText() == text)
                return b;
        if (auto* found = findButton (*child, text))
            return found;
    }
    return nullptr;
}

/** A left click in the middle of the button, which must be what the editor shows at that point. */
void click (juce::AudioProcessorEditor& editor, const juce::String& text)
{
    auto* button = findButton (editor, text);
    OFX_CHECK (button != nullptr);
    if (button == nullptr)
        return;
    const auto centre = button->getLocalBounds().getCentre();
    OFX_CHECK (editor.getComponentAt (editor.getLocalPoint (button, centre)) == button);
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), centre.toFloat(),
                              juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0.5f, 0.0f, 0.0f, 0.0f, 0.0f,
                              button, button, now, centre.toFloat(), now, 1, false);
    juce::Component& target = *button;
    target.mouseDown (e);
    target.mouseUp (e);
}
} // namespace

OFX_TEST (scale_switch_by_mouse_click_in_both_modes)
{
    Rig<Plugin> rig;
    for (int mode : { (int) kShift, (int) kHarmony })
    {
        rig.set (ids::mode, (float) mode);
        std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
        editor->setVisible (true);
        const float start = rig.get (ids::followScale);
        click (*editor, "Follow scale");
        OFX_CHECK (rig.get (ids::followScale) == 1.0f - start);
        click (*editor, "Follow scale");
        OFX_CHECK (rig.get (ids::followScale) == start);
    }
}

// A user preset written by the previous version does not list the new parameters: loaded from its file on
// disk, it must give the old sound although a new instance has them set otherwise.
OFX_TEST (scale_old_user_preset_file_keeps_fixed_intervals)
{
    const juce::String name = "ofx test old preset " + juce::String (juce::Random::getSystemRandom().nextInt (1000000000));
    Rig<Plugin> before;
    before.set (ids::semitones, 4.0f);
    before.set (ids::followScale, 0.0f);
    const auto folder = before.proc.getPresets().getUserFolder();
    const bool hadFolder = folder.isDirectory();
    const auto file = folder.getChildFile (name + ".ofxpreset");
    OFX_CHECK (! file.existsAsFile());
    OFX_CHECK (before.proc.getPresets().saveUserPreset (name));
    auto xml = juce::parseXML (file);
    OFX_CHECK (xml != nullptr);
    if (xml != nullptr)
    {
        for (const auto* id : { "followScale", "scaleKey", "scaleType" })
        {
            auto* e = xml->getChildByAttribute ("id", id);
            OFX_CHECK (e != nullptr);
            if (e != nullptr)
                xml->removeChildElement (e, true);
        }
        OFX_CHECK (xml->writeTo (file));
        Rig<Plugin> after;
        after.proc.getPresets().refreshUserPresets();
        const int index = after.proc.getPresets().getAllNames().indexOf (name);
        OFX_CHECK (index >= 0 && after.proc.getPresets().loadPreset (index));
        OFX_CHECK (after.get (ids::semitones) == 4.0f);
        OFX_CHECK (after.get (ids::followScale) == 0.0f);
        const auto in = melody ({ 62.0, 65.0 }, 0.4);
        OFX_CHECK (after.run (in).l == before.run (in).l);
    }
    file.deleteFile();
    if (! hadFolder && folder.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0)
        folder.deleteFile();
}
