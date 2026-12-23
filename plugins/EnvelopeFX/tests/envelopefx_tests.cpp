// Tests of Officina EnvelopeFX (see plugins/EnvelopeFX/SPEC.md); run at 44.1 and 96 kHz by CTest.
#include <ofx/test/ProcessorTests.h>

#include <EnvelopeFXIds.h>
#include <EnvelopeFXProcessor.h>

#include <cmath>

using namespace ofx::envelopefx;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;

namespace
{
using Rig = ofxtest::Rig<EnvelopeFXProcessor>;

size_t at (double seconds) { return (size_t) (seconds * sampleRate()); }

/** Neutral settings: no sweep, no glitch, no delay, mix 100 %, volume swept by `vol` % only. */
void neutral (Rig& rig, float vol = 0.0f, float lengthMs = 300.0f)
{
    rig.set (ids::envLength, lengthMs);
    rig.set (ids::sensitivity, 50.0f);
    rig.set (ids::volumeRange, vol);
    rig.set (ids::lowCutRange, 0.0f);
    rig.set (ids::highCutRange, 0.0f);
    rig.set (ids::glitchRange, 0.0f);
    rig.set (ids::delayRange, 0.0f);
    rig.set (ids::mix, 100.0f);
}

Signal clickTrain (double seconds, double first, double period, float amp = 0.9f)
{
    Signal s = ofxtest::silence (samples (seconds));
    for (double t = first; t < seconds - 0.01; t += period)
        s[at (t)] = amp;
    return s;
}

/** Silence for `onset` seconds, then `body`. */
Signal after (double onset, const Signal& body)
{
    return ofxtest::concat ({ ofxtest::silence (samples (onset)), body });
}

double rmsAt (const Signal& s, double t0, double t1) { return ofxtest::rmsDb (s, at (t0), at (t1)); }

double maxDiff (const Signal& a, const Signal& b)
{
    double d = 0.0;
    for (size_t i = 0; i < a.size(); ++i)
        d = std::max (d, (double) std::abs (a[i] - b[i]));
    return d;
}

double correlation (const Signal& s, size_t a, size_t b, size_t len)
{
    double ab = 0.0, aa = 0.0, bb = 0.0;
    for (size_t i = 0; i < len; ++i)
    {
        ab += (double) s[a + i] * s[b + i];
        aa += (double) s[a + i] * s[a + i];
        bb += (double) s[b + i] * s[b + i];
    }
    return ab / std::sqrt (aa * bb + 1.0e-30);
}
} // namespace

OFX_TEST (no_transients_means_idle)
{
    Rig rig;
    neutral (rig, -100.0f);
    rig.set (ids::lowCutRange, 100.0f);
    rig.set (ids::delayRange, 100.0f);
    const auto out = rig.run (ofxtest::silence (samples (1.0)));
    OFX_CHECK (rig.proc.getTriggerCount() == 0);
    OFX_CHECK (rig.proc.getEnvProgress() < 0.0f);
    OFX_CHECK (ofxtest::peakLinear (out.l) <= ofxtest::kSampleTolerance && ofxtest::peakLinear (out.r) <= ofxtest::kSampleTolerance);
}

OFX_TEST (click_train_at_2hz_triggers_two_envelopes_per_second)
{
    Rig rig;
    neutral (rig, -100.0f, 100.0f);
    rig.run (clickTrain (5.0, 0.1, 0.5)); // clicks at 0.1, 0.6, ... 4.6 s: ten of them in five seconds
    OFX_CHECK (rig.proc.getTriggerCount() == 10);
}

OFX_TEST (sensitivity_sets_the_detector_floor)
{
    const float quiet = (float) ofxtest::fromDb (-45.0);
    int counts[2] = {};
    for (int k = 0; k < 2; ++k)
    {
        Rig rig;
        neutral (rig, -100.0f, 100.0f);
        rig.set (ids::sensitivity, k == 0 ? 0.0f : 100.0f);
        rig.run (clickTrain (2.0, 0.1, 0.5, quiet));
        counts[k] = rig.proc.getTriggerCount();
    }
    OFX_CHECK (counts[0] == 0); // floor -20 dBFS: a -45 dBFS click is ignored
    OFX_CHECK (counts[1] == 4); // floor -60 dBFS: all four clicks (0.1, 0.6, 1.1, 1.6 s) are caught
}

OFX_TEST (mix_zero_returns_the_input_exactly)
{
    Rig rig;
    rig.set (ids::volumeRange, -100.0f);
    rig.set (ids::lowCutRange, 100.0f);
    rig.set (ids::highCutRange, 100.0f);
    rig.set (ids::glitchRange, 100.0f);
    rig.set (ids::delayRange, 100.0f);
    rig.set (ids::mix, 0.0f);
    auto in = clickTrain (2.0, 0.1, 0.3);
    const auto n = ofxtest::noise (samples (2.0), 0.1f);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] += n[i];
    const auto out = rig.run (in);
    OFX_CHECK (rig.proc.getTriggerCount() > 0);
    OFX_CHECK (maxDiff (out.l, in) <= ofxtest::kSampleTolerance);
}

OFX_TEST (zero_ranges_return_the_input)
{
    Rig rig;
    neutral (rig);
    rig.set (ids::lowCutRes, 100.0f);
    rig.set (ids::delayFeedback, 90.0f);
    auto in = clickTrain (2.0, 0.1, 0.3);
    const auto n = ofxtest::noise (samples (2.0), 0.1f);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] += n[i];
    const auto out = rig.run (in);
    OFX_CHECK (rig.proc.getTriggerCount() > 0);
    OFX_CHECK (maxDiff (out.l, in) < 1.0e-6);
}

OFX_TEST (volume_envelope_swells_back_to_unity)
{
    for (int syncChoice : { 0, 13 }) // free 300 ms, and 1/4 note = 500 ms at the 120 BPM fallback
    {
        Rig rig;
        const double len = syncChoice == 0 ? 0.3 : 0.5;
        neutral (rig, -100.0f, syncChoice == 0 ? 300.0f : 4000.0f);
        rig.set (ids::sync, (float) syncChoice);
        const double t0 = 0.2;
        const auto in = after (t0, ofxtest::sine (samples (1.2), 1000.0, -12.0));
        const auto out = rig.run (in);
        OFX_CHECK (rig.proc.getTriggerCount() == 1);
        // gain = 1 - e = progress: half way through the envelope it is 0.5 (-6.02 dB)
        const double mid = t0 + 0.5 * len;
        OFX_CHECK_NEAR (rmsAt (out.l, mid - 0.01, mid + 0.01) - rmsAt (in, mid - 0.01, mid + 0.01), -6.02, 1.0);
        OFX_CHECK_NEAR (rmsAt (out.l, t0 + len + 0.05, t0 + len + 0.25) - rmsAt (in, t0 + len + 0.05, t0 + len + 0.25), 0.0, 0.2);
    }
}

OFX_TEST (positive_volume_range_boosts_the_hit)
{
    Rig rig;
    neutral (rig, 100.0f, 300.0f);
    const auto in = after (0.2, ofxtest::sine (samples (1.0), 1000.0, -24.0));
    const auto out = rig.run (in);
    // gain = 1 + e: close to +6 dB just after the hit, unity afterwards
    OFX_CHECK_NEAR (rmsAt (out.l, 0.205, 0.215) - rmsAt (in, 0.205, 0.215), 6.0, 0.5);
    OFX_CHECK_NEAR (rmsAt (out.l, 0.6, 1.0) - rmsAt (in, 0.6, 1.0), 0.0, 0.2);
}

OFX_TEST (low_cut_sweeps_down_to_nothing)
{
    Rig rig;
    neutral (rig);
    rig.set (ids::lowCutRange, 100.0f);
    const auto in = after (0.2, ofxtest::sine (samples (1.0), 200.0, -12.0));
    const auto out = rig.run (in);
    // cutoff starts near 12 kHz (2nd order high-pass: far beyond -30 dB at 200 Hz) and falls back to 20 Hz
    OFX_CHECK (rmsAt (out.l, 0.205, 0.215) - rmsAt (in, 0.205, 0.215) < -30.0);
    OFX_CHECK_NEAR (rmsAt (out.l, 0.7, 1.1) - rmsAt (in, 0.7, 1.1), 0.0, 0.2);
}

OFX_TEST (high_cut_sweeps_up_from_a_dark_start)
{
    Rig rig;
    neutral (rig);
    rig.set (ids::highCutRange, 100.0f);
    const auto in = after (0.2, ofxtest::sine (samples (1.0), 8000.0, -12.0));
    const auto out = rig.run (in);
    // cutoff starts near 100 Hz (2nd order low-pass: far beyond -30 dB at 8 kHz) and returns to 20 kHz
    OFX_CHECK (rmsAt (out.l, 0.205, 0.215) - rmsAt (in, 0.205, 0.215) < -30.0);
    OFX_CHECK_NEAR (rmsAt (out.l, 0.7, 1.1) - rmsAt (in, 0.7, 1.1), 0.0, 0.2);
}

OFX_TEST (delay_echoes_the_hit_at_a_fraction_of_the_envelope)
{
    // envelope 400 ms, factor 0.25: echo 100 ms after a 40 ms noise burst that starts at 0.1 s
    double echo[2] = {};
    double gap[2] = {};
    for (int on = 0; on < 2; ++on)
    {
        Rig rig;
        neutral (rig, 0.0f, 400.0f);
        rig.set (ids::delayRange, on ? 100.0f : 0.0f);
        rig.set (ids::delayTimeFactor, 0.25f);
        rig.set (ids::delayFeedback, 0.0f);
        rig.set (ids::delayLowCut, 20.0f);
        rig.set (ids::delayHighCut, 20000.0f);
        const auto in = after (0.1, ofxtest::concat ({ ofxtest::noise (samples (0.04), 0.25f), ofxtest::silence (samples (0.6)) }));
        const auto out = rig.run (in);
        echo[on] = rmsAt (out.l, 0.205, 0.235);
        gap[on] = rmsAt (out.l, 0.15, 0.19);
        if (on)
            OFX_CHECK (echo[on] > rmsAt (in, 0.105, 0.135) - 6.0); // send = envelope, about 0.85
    }
    OFX_CHECK (echo[0] < -120.0);
    OFX_CHECK (gap[1] < -80.0);
}

OFX_TEST (delay_feedback_repeats_and_decays)
{
    Rig rig;
    neutral (rig, 0.0f, 400.0f);
    rig.set (ids::delayRange, 100.0f);
    rig.set (ids::delayTimeFactor, 0.25f);
    rig.set (ids::delayFeedback, 60.0f);
    rig.set (ids::delayLowCut, 20.0f);
    rig.set (ids::delayHighCut, 20000.0f);
    const auto in = after (0.1, ofxtest::concat ({ ofxtest::noise (samples (0.04), 0.25f), ofxtest::silence (samples (1.0)) }));
    const auto out = rig.run (in);
    const double e1 = rmsAt (out.l, 0.205, 0.235), e2 = rmsAt (out.l, 0.305, 0.335), e3 = rmsAt (out.l, 0.405, 0.435);
    OFX_CHECK (e2 < e1 - 2.0 && e2 > e1 - 12.0); // each repeat is 0.6 (-4.4 dB) of the previous one
    OFX_CHECK (e3 < e2 - 2.0);
}

OFX_TEST (glitch_repeats_the_first_slice)
{
    const double t0 = 0.1, slice = 0.05; // envelope 400 ms -> slice 400 / 8 = 50 ms
    double corr[2] = {};
    for (int on = 0; on < 2; ++on)
    {
        Rig rig;
        neutral (rig, 0.0f, 400.0f);
        rig.set (ids::glitchRange, on ? 100.0f : 0.0f);
        const auto in = after (t0, ofxtest::noise (samples (1.0), 0.25f));
        const auto out = rig.run (in);
        const size_t a = at (t0 + slice + 0.01);
        corr[on] = correlation (out.l, a, a + at (slice), at (0.02));
    }
    OFX_CHECK (corr[1] > 0.98);
    OFX_CHECK (std::abs (corr[0]) < 0.2);
}

OFX_TEST (extreme_settings_stay_bounded)
{
    Rig rig;
    rig.set (ids::envLength, 10.0f);
    rig.set (ids::sensitivity, 100.0f);
    rig.set (ids::volumeRange, 100.0f);
    rig.set (ids::lowCutRange, 100.0f);
    rig.set (ids::lowCutRes, 100.0f);
    rig.set (ids::highCutRange, 100.0f);
    rig.set (ids::highCutRes, 100.0f);
    rig.set (ids::glitchRange, 100.0f);
    rig.set (ids::delayRange, 100.0f);
    rig.set (ids::delayTimeFactor, 0.0625f);
    rig.set (ids::delayFeedback, 95.0f);
    rig.set (ids::delayLowRes, 100.0f);
    rig.set (ids::delayHighRes, 100.0f);
    rig.set (ids::delayLowCut, 2000.0f);
    rig.set (ids::delayHighCut, 500.0f);
    auto in = ofxtest::noise (samples (3.0), 0.9f);
    const auto clicks = clickTrain (3.0, 0.05, 0.1);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] += clicks[i];
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::allFinite (out.l) && ofxtest::allFinite (out.r));
    OFX_CHECK (ofxtest::isBounded (out.l, 16.0f) && ofxtest::isBounded (out.r, 16.0f));
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<EnvelopeFXProcessor>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<EnvelopeFXProcessor>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<EnvelopeFXProcessor>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<EnvelopeFXProcessor>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<EnvelopeFXProcessor>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<EnvelopeFXProcessor>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<EnvelopeFXProcessor>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<EnvelopeFXProcessor>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::envelopefx::EnvelopeFXProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::envelopefx::EnvelopeFXProcessor>(); }
