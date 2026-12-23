#include <ofx/test/ProcessorTests.h>

#include <SingleKnobFXIds.h>
#include <SingleKnobFXProcessor.h>

using namespace ofx::singleknobfx;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = SingleKnobFXProcessor;

/** Level (dB, as an amplitude of a sine) of one frequency, by Goertzel over the tail of the signal. */
double toneDb (const Signal& s, double hz, double fromSec)
{
    const size_t a = (size_t) (fromSec * ofxtest::sampleRate());
    const double w = 2.0 * 3.14159265358979323846 * hz / ofxtest::sampleRate();
    double re = 0.0, im = 0.0;
    for (size_t i = a; i < s.size(); ++i)
    {
        re += s[i] * std::cos (w * (double) i);
        im += s[i] * std::sin (w * (double) i);
    }
    return ofxtest::toDb (2.0 * std::sqrt (re * re + im * im) / (double) (s.size() - a));
}

struct MockHead : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (true);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
    double bpm = 120.0, ppq = 0.0;
};
} // namespace

// Spec: knob 0 = transparent for every type (Sweep: its centre, knob 5), null < -80 dB.
OFX_TEST (knob_zero_is_transparent_for_every_type)
{
    for (int t = 0; t < kNumTypes; ++t)
    {
        Rig<Plugin> rig;
        rig.set (ids::type, (float) t);
        rig.set (ids::knob, t == kFilterSweep ? 5.0f : 0.0f);
        const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.4f, 11);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::nullDb (out.l, in) < -80.0);
        OFX_CHECK (ofxtest::nullDb (out.r, in) < -80.0);
    }
}

// Theory: high shelf +0.6 dB per knob step at 5 kHz -> +6 dB well above it; lows are untouched.
OFX_TEST (bright_lifts_the_highs)
{
    auto gainAt = [] (double f) {
        Rig<Plugin> rig;
        rig.set (ids::type, (float) kTrebleBoost);
        rig.set (ids::knob, 10.0f);
        const auto in = ofxtest::sine (ofxtest::samples (0.5), f, -30.0);
        return ofxtest::peakDbTail (rig.run (in).l, 0.2) - ofxtest::peakDbTail (in, 0.2);
    };
    OFX_CHECK (gainAt (10000.0) > 4.0);
    OFX_CHECK_NEAR (gainAt (200.0), 0.0, 0.5);
}

OFX_TEST (saturate_adds_harmonics)
{
    Rig<Plugin> rig;
    rig.set (ids::type, (float) kSaturation);
    rig.set (ids::knob, 10.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (0.6), 1000.0, -6.0)).l;
    OFX_CHECK (toneDb (out, 3000.0, 0.2) > -40.0);
    OFX_CHECK (ofxtest::isBounded (out, 2.0f));
}

// Theory: a 4th-order low-pass at 80 Hz (knob 0) is >60 dB down at 4 kHz; a 4th-order high-pass at 8 kHz (knob 10) is >60 dB down at 200 Hz.
OFX_TEST (sweep_goes_both_ways)
{
    auto level = [] (float knob, double f) {
        Rig<Plugin> rig;
        rig.set (ids::type, (float) kFilterSweep);
        rig.set (ids::knob, knob);
        rig.set (ids::resonance, 0.0f);
        return ofxtest::peakDbTail (rig.run (ofxtest::sine (ofxtest::samples (0.6), f, -10.0)).l, 0.2);
    };
    OFX_CHECK (level (0.0f, 4000.0) < -10.0 - 40.0);
    OFX_CHECK (level (10.0f, 200.0) < -10.0 - 40.0);
    OFX_CHECK_NEAR (level (0.0f, 20.0), -10.0, 1.0);
    OFX_CHECK_NEAR (level (10.0f, 16000.0), -10.0, 1.0);
}

// Loud: +12 dB drive at knob 10 on a quiet tone; the output never exceeds the 0.966 ceiling on loud material.
OFX_TEST (loud_gains_and_never_exceeds_the_ceiling)
{
    Rig<Plugin> rig;
    rig.set (ids::type, (float) kLimiter);
    rig.set (ids::knob, 10.0f);
    const auto in = ofxtest::sine (ofxtest::samples (0.5), 1000.0, -30.0);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (rig.run (in).l, 0.2) - ofxtest::peakDbTail (in, 0.2), 12.0, 0.3);
    Rig<Plugin> loud;
    loud.set (ids::type, (float) kLimiter);
    loud.set (ids::knob, 10.0f);
    const auto out = loud.run (ofxtest::noise (ofxtest::samples (0.5), 0.9f, 4));
    OFX_CHECK (ofxtest::peakLinear (out.l) <= 0.9661 && ofxtest::peakLinear (out.r) <= 0.9661);
}

// Theory: low shelf +0.8 dB per step at 100 Hz (Q 0.7): at 60 Hz about +6 dB at knob 10 (require > +4); 3 kHz untouched.
OFX_TEST (weight_boosts_the_lows)
{
    auto gainAt = [] (double f) {
        Rig<Plugin> rig;
        rig.set (ids::type, (float) kLowBoost);
        rig.set (ids::knob, 10.0f);
        const auto in = ofxtest::sine (ofxtest::samples (1.0), f, -24.0);
        return ofxtest::rmsDb (rig.run (in).l, (size_t) ofxtest::samples (0.5)) - ofxtest::rmsDb (in, (size_t) ofxtest::samples (0.5));
    };
    OFX_CHECK (gainAt (60.0) > 4.0);
    OFX_CHECK_NEAR (gainAt (3000.0), 0.0, 1.0);
}

// Squeeze: the level difference between a loud and a quiet section shrinks by at least 3 dB (ratio up to 6:1, adaptive threshold).
OFX_TEST (squeeze_reduces_dynamic_range)
{
    const int seg = ofxtest::samples (1.0);
    Signal in;
    for (int k = 0; k < 8; ++k)
    {
        const auto s = ofxtest::sine (seg, 1000.0, k % 2 ? -10.0 : -30.0);
        in.insert (in.end(), s.begin(), s.end());
    }
    auto diff = [&] (float knob) {
        Rig<Plugin> rig;
        rig.set (ids::type, (float) kAutoCompressor);
        rig.set (ids::knob, knob);
        const auto out = rig.run (in).l;
        auto lvl = [&] (int k) { return ofxtest::rmsDb (out, (size_t) (k * seg + seg / 2), (size_t) ((k + 1) * seg - 100)); };
        return lvl (7) - lvl (6);
    };
    OFX_CHECK_NEAR (diff (0.0f), 20.0, 0.1);
    OFX_CHECK (diff (10.0f) < 17.0);
}

// Spec: the Pump period matches the tempo (mock transport at 120 bpm: 1/4 = 0.5 s, 1/8 = 0.25 s, 1 bar = 2 s).
OFX_TEST (pump_period_follows_tempo)
{
    const double fs = ofxtest::sampleRate();
    const float rates[4] = { 0, 1, 2, 3 };
    const double beats[4] = { 1.0, 0.5, 2.0, 4.0 };
    for (int r = 0; r < 4; ++r)
    {
        Rig<Plugin> rig;
        MockHead head;
        rig.proc.setPlayHead (&head);
        rig.set (ids::type, (float) kTempoDucking);
        rig.set (ids::knob, 10.0f);
        rig.set (ids::rate, rates[r]);
        const double period = beats[r] * 0.5 * fs; // seconds per beat at 120 bpm = 0.5
        const int total = (int) (4.0 * period + 0.5);
        const auto in = ofxtest::sine (total, 1000.0, -6.0);
        Signal out ((size_t) total);
        for (int pos = 0; pos < total; pos += 480)
        {
            const int n = std::min (480, total - pos);
            head.ppq = (double) pos / fs * 2.0; // 120 bpm = 2 beats per second
            rig.buffer.clear();
            for (int i = 0; i < n; ++i)
                rig.buffer.setSample (0, i, in[(size_t) (pos + i)]), rig.buffer.setSample (1, i, in[(size_t) (pos + i)]);
            juce::AudioBuffer<float> view (rig.buffer.getArrayOfWritePointers(), 2, n);
            rig.proc.processBlock (view, rig.midi);
            for (int i = 0; i < n; ++i)
                out[(size_t) (pos + i)] = rig.buffer.getSample (0, i);
        }
        rig.proc.setPlayHead (nullptr);
        // deep gain right after each cycle start (3-8 ms in), recovered just before the next one.
        for (int cycle = 1; cycle < 4; ++cycle)
        {
            const size_t start = (size_t) std::llround (cycle * period);
            const size_t a = start + (size_t) (0.003 * fs), b = start + (size_t) (0.008 * fs);
            const double dip = ofxtest::rmsDb (out, a, b);
            const double rec = ofxtest::rmsDb (out, start - (size_t) (0.008 * fs), start - (size_t) (0.003 * fs));
            OFX_CHECK (rec - dip > 15.0); // depth 0.95 -> 26 dB at the start, ~0 dB before the end
        }
    }
}

// Space: a noise burst leaves a tail (theory: RT60 1.1 s, so 0.3 s after the burst the tail is well above -60 dB); knob 0 leaves none.
OFX_TEST (space_adds_a_tail)
{
    auto tail = [] (float knob) {
        Rig<Plugin> rig;
        rig.set (ids::type, (float) kRoomReverb);
        rig.set (ids::knob, knob);
        const auto in = ofxtest::concat ({ ofxtest::noise (ofxtest::samples (0.2), 0.5f, 3), ofxtest::silence (ofxtest::samples (0.6)) });
        const auto out = rig.run (in).l;
        return ofxtest::rmsDb (out, (size_t) ofxtest::samples (0.5), (size_t) ofxtest::samples (0.8));
    };
    OFX_CHECK (tail (10.0f) > -60.0);
    OFX_CHECK (tail (0.0f) < -150.0);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::singleknobfx::SingleKnobFXProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::singleknobfx::SingleKnobFXProcessor>(); }
