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
