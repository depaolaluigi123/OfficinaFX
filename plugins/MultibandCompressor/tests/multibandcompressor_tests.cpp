// Tests of Officina Multiband Compressor. Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <MultibandCompressorIds.h>
#include <MultibandCompressorProcessor.h>

#include <chrono>
#include <thread>

using namespace ofx::multibandcompressor;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = MultibandCompressorProcessor;

/** Neutral settings: no band reacts (thresholds at 0 dBFS, test signals stay below). */
void neutral (Rig<Plugin>& rig, int nb = 4)
{
    rig.set (ids::bands, (float) nb);
    for (int k = 0; k < kMaxBands; ++k)
        rig.set (ids::thr[k], 0.0f);
}

/** Lets the engine pick up the parameters and the worker thread redesign the FIR kernels. */
void prime (Rig<Plugin>& rig)
{
    rig.run (ofxtest::silence (512));
    std::this_thread::sleep_for (std::chrono::milliseconds (150));
    rig.run (ofxtest::noise (ofxtest::samples (0.25), 0.2f, 3)); // lets the new kernels take over
}

double toneGainDb (Rig<Plugin>& rig, double freq, double levelDb = -10.0)
{
    const auto in = ofxtest::sine (ofxtest::samples (1.0), freq, levelDb);
    const auto out = rig.run (in);
    const size_t a = (size_t) ofxtest::samples (0.6), b = in.size();
    return ofxtest::rmsDb (out.l, a, b) - ofxtest::rmsDb (in, a, b);
}

/** Difference (dB, relative to the reference) between `out` delayed by `latency` and `in`. */
double delayedNullDb (const Signal& out, const Signal& in, int latency, size_t from)
{
    double e = 0.0, r = 0.0;
    for (size_t i = from; i + (size_t) latency < out.size() && i < in.size(); ++i)
    {
        const double d = (double) out[i + (size_t) latency] - (double) in[i];
        e += d * d;
        r += (double) in[i] * (double) in[i];
    }
    return ofxtest::toDb (std::sqrt (e / std::max (r, 1.0e-30)));
}
} // namespace

OFX_TEST (flat_sum_minimum_phase_all_band_counts)
{
    for (int nb = 2; nb <= 6; ++nb)
    {
        Rig<Plugin> rig;
        neutral (rig, nb);
        for (double f : { 50.0, 200.0, 1000.0, 5000.0, 12000.0 })
        {
            const double g = toneGainDb (rig, f);
            OFX_CHECK_NEAR (g, 0.0, 0.05);
        }
    }
}

OFX_TEST (flat_sum_linear_phase_is_a_delayed_copy)
{
    for (int nb : { 2, 4, 6 })
    {
        Rig<Plugin> rig;
        neutral (rig, nb);
        rig.set (ids::xoverMode, (float) kLinearPhase);
        prime (rig);
        const int latency = rig.proc.getLatencySamples();
        OFX_CHECK (latency > 0);
        const auto in = ofxtest::noise (ofxtest::samples (0.6), 0.2f, 21);
        const auto out = rig.run (ofxtest::concat ({ in, ofxtest::silence (latency + 64) }));
        OFX_CHECK (delayedNullDb (out.l, in, latency, (size_t) ofxtest::samples (0.05)) < -80.0);
    }
}

OFX_TEST (band_compression_matches_the_ratio)
{
    Rig<Plugin> rig;
    neutral (rig, 4);
    rig.set (ids::xover[0], 300.0f);
    rig.set (ids::xover[1], 6000.0f);
    rig.set (ids::knee, 0.0f);
    rig.set (ids::thr[1], -20.0f);
    rig.set (ids::ratio[1], 4.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0, -10.0), -7.5, 0.5);
    OFX_CHECK_NEAR (toneGainDb (rig, 100.0, -10.0), 0.0, 0.2);
}

OFX_TEST (positive_range_expands)
{
    Rig<Plugin> rig;
    neutral (rig, 4);
    rig.set (ids::xover[0], 400.0f);
    rig.set (ids::xover[1], 3000.0f);
    rig.set (ids::knee, 0.0f);
    rig.set (ids::thr[1], -30.0f);
    rig.set (ids::ratio[1], 2.0f);
    rig.set (ids::range[1], 12.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0, -20.0), 5.0, 0.7);
    // a negative range limits the reduction
    Rig<Plugin> limited;
    neutral (limited, 4);
    limited.set (ids::xover[0], 400.0f);
    limited.set (ids::xover[1], 3000.0f);
    limited.set (ids::knee, 0.0f);
    limited.set (ids::thr[1], -40.0f);
    limited.set (ids::ratio[1], 20.0f);
    limited.set (ids::range[1], -6.0f);
    OFX_CHECK_NEAR (toneGainDb (limited, 1000.0, -10.0), -6.0, 0.5);
}

OFX_TEST (solo_isolates_a_band)
{
    Rig<Plugin> rig;
    neutral (rig, 4);
    rig.set (ids::xover[0], 400.0f);
    rig.set (ids::xover[1], 3000.0f);
    rig.set (ids::solo[0], 1.0f);
    OFX_CHECK (toneGainDb (rig, 5000.0) < -40.0);
    OFX_CHECK_NEAR (toneGainDb (rig, 100.0), 0.0, 0.5);
}

OFX_TEST (mute_gain_and_bypass_of_a_band)
{
    auto setup = [] (Rig<Plugin>& rig)
    {
        neutral (rig, 4);
        rig.set (ids::xover[0], 400.0f);
        rig.set (ids::xover[1], 3000.0f);
    };
    {
        Rig<Plugin> rig;
        setup (rig);
        rig.set (ids::xover[0], 200.0f);
        rig.set (ids::xover[1], 6000.0f);
        rig.set (ids::mute[1], 1.0f);
        OFX_CHECK (toneGainDb (rig, 1000.0) < -40.0);
    }
    {
        Rig<Plugin> rig;
        setup (rig);
        rig.set (ids::gain[1], 6.0f);
        OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), 6.0, 0.3);
    }
    {
        Rig<Plugin> rig;
        setup (rig);
        rig.set (ids::thr[1], -60.0f);
        rig.set (ids::ratio[1], 20.0f);
        rig.set (ids::gain[1], 6.0f);
        rig.set (ids::bypass[1], 1.0f);
        OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), 0.0, 0.2);
    }
}

OFX_TEST (detector_listens_to_the_band_or_the_whole_signal)
{
    // a loud low tone plus a quiet mid tone: with a wide detector the mid band is squashed too
    const auto low = ofxtest::sine (ofxtest::samples (1.0), 80.0, -6.0);
    const auto mid = ofxtest::sine (ofxtest::samples (1.0), 1000.0, -30.0);
    Signal mix (low.size());
    for (size_t i = 0; i < mix.size(); ++i)
        mix[i] = low[i] + mid[i];
    auto midLevel = [&] (int detector)
    {
        Rig<Plugin> rig;
        neutral (rig, 4);
        rig.set (ids::xover[0], 400.0f);
        rig.set (ids::xover[1], 3000.0f);
        rig.set (ids::knee, 0.0f);
        rig.set (ids::thr[1], -20.0f);
        rig.set (ids::ratio[1], 4.0f);
        rig.set (ids::sc[1], (float) detector);
        const auto out = rig.run (mix);
        // amplitude of the 1 kHz component (quadrature correlation: the crossover shifts the phase)
        double si = 0.0, co = 0.0;
        const size_t a = (size_t) ofxtest::samples (0.6);
        for (size_t i = a; i < mix.size(); ++i)
        {
            const double ph = 2.0 * ofxtest::kTestPi * 1000.0 * (double) i / ofxtest::sampleRate();
            si += (double) out.l[i] * std::sin (ph);
            co += (double) out.l[i] * std::cos (ph);
        }
        const double amp = 2.0 * std::sqrt (si * si + co * co) / (double) (mix.size() - a);
        return amp / ofxtest::fromDb (-30.0);
    };
    OFX_CHECK (midLevel (kScBand) > 0.9);  // band detector: mid tone is far below the threshold
    OFX_CHECK (midLevel (kScWide) < 0.75); // wide detector: the loud low tone drives the reduction
}

OFX_TEST (external_sidechain_drives_the_detector)
{
    const auto in = ofxtest::sine (ofxtest::samples (1.0), 1000.0, -30.0);
    const auto key = ofxtest::sine (ofxtest::samples (1.0), 1000.0, -6.0);
    auto gainFor = [&] (int source)
    {
        Rig<Plugin> rig (true);
        neutral (rig, 4);
        rig.set (ids::xover[0], 400.0f);
        rig.set (ids::xover[1], 3000.0f);
        rig.set (ids::knee, 0.0f);
        rig.set (ids::thr[1], -20.0f);
        rig.set (ids::ratio[1], 4.0f);
        rig.set (ids::scSource, (float) source);
        const auto out = rig.run (in, in, &key, &key, 480);
        const size_t a = (size_t) ofxtest::samples (0.6);
        return ofxtest::rmsDb (out.l, a, in.size()) - ofxtest::rmsDb (in, a, in.size());
    };
    OFX_CHECK_NEAR (gainFor (kInternal), 0.0, 0.2);
    OFX_CHECK (gainFor (kExternal) < -6.0);
}

OFX_TEST (dynamic_band_reduces_its_frequency_only)
{
    Rig<Plugin> rig;
    neutral (rig, 4);
    rig.set (ids::dynOn[0], 1.0f);
    rig.set (ids::dynFreq[0], 2000.0f);
    rig.set (ids::dynQ[0], 2.0f);
    rig.set (ids::dynThr[0], -30.0f);
    rig.set (ids::dynRange[0], -12.0f);
    rig.set (ids::dynAttack[0], 2.0f);
    OFX_CHECK (toneGainDb (rig, 2000.0, -10.0) < -9.0);
    OFX_CHECK_NEAR (toneGainDb (rig, 200.0, -10.0), 0.0, 0.3);

    Rig<Plugin> off;
    neutral (off, 4);
    off.set (ids::dynFreq[0], 2000.0f);
    off.set (ids::dynThr[0], -30.0f);
    OFX_CHECK_NEAR (toneGainDb (off, 2000.0, -10.0), 0.0, 0.05);

    Rig<Plugin> boost;
    neutral (boost, 4);
    boost.set (ids::dynOn[1], 1.0f);
    boost.set (ids::dynFreq[1], 1000.0f);
    boost.set (ids::dynThr[1], 0.0f);
    boost.set (ids::dynGain[1], 6.0f);
    OFX_CHECK_NEAR (toneGainDb (boost, 1000.0, -10.0), 6.0, 0.5);
}

OFX_TEST (mix_zero_is_the_dry_signal)
{
    {
        Rig<Plugin> rig;
        rig.set (ids::mix, 0.0f);
        rig.set (ids::thr[1], -60.0f);
        const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.3f, 8);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::nullDb (out.l, in) < -90.0);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::mix, 0.0f);
        rig.set (ids::xoverMode, (float) kLinearPhase);
        rig.set (ids::lookahead, 2.0f);
        prime (rig);
        const int latency = rig.proc.getLatencySamples();
        const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.3f, 8);
        const auto out = rig.run (ofxtest::concat ({ in, ofxtest::silence (latency + 8) }));
        OFX_CHECK (delayedNullDb (out.l, in, latency, 0) < -90.0);
    }
}

OFX_TEST (latency_follows_mode_and_lookahead)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
    rig.set (ids::lookahead, 2.0f);
    OFX_CHECK (rig.proc.getLatencySamples() == Engine::lookaheadSamples (2.0f, ofxtest::sampleRate()));
    rig.set (ids::xoverMode, (float) kLinearPhase);
    OFX_CHECK (rig.proc.getLatencySamples()
               == Engine::lookaheadSamples (2.0f, ofxtest::sampleRate()) + Engine::linearLatency (ofxtest::sampleRate()));
}

OFX_TEST (latency_matches_impulse_linear_phase)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> (
        [] (Rig<Plugin>& rig)
        {
            neutral (rig, 4);
            rig.set (ids::xoverMode, (float) kLinearPhase);
            prime (rig);
        });
}

OFX_TEST (latency_matches_impulse_linear_phase_with_lookahead)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> (
        [] (Rig<Plugin>& rig)
        {
            neutral (rig, 4);
            rig.set (ids::xoverMode, (float) kLinearPhase);
            rig.set (ids::lookahead, 3.0f);
            prime (rig);
        });
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (fuzz_with_sidechain)
{
    ofxtest::FuzzOptions o;
    o.sidechain = true;
    ofxtest::checkFuzz<Plugin> (o);
}
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (bypass_linear_phase)
{
    ofxtest::checkBypass<Plugin> ([] (Rig<Plugin>& rig) { rig.set (ids::xoverMode, (float) kLinearPhase); });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::multibandcompressor::MultibandCompressorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::multibandcompressor::MultibandCompressorProcessor>(); }
