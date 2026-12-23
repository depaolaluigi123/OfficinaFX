// Tests of Officina RIAA Phono EQ (see plugins/RIAAPhonoEQ/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <RIAAPhonoEQIds.h>
#include <RIAAPhonoEQProcessor.h>

using namespace ofx::riaaphonoeq;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = RiaaProcessor;

/** RMS level (dB) of the last `seconds` of a signal (exact for whole numbers of sine cycles; peak sampling would
    under-read sines with few samples per cycle). */
double tailRmsDb (const Signal& s, double seconds)
{
    const size_t len = std::min (s.size(), (size_t) (seconds * ofxtest::sampleRate()));
    return ofxtest::rmsDb (s, s.size() - len, s.size());
}

/** Steady-state gain in dB of a sine through the rig. */
double gainAt (Rig<Plugin>& rig, double hz, double levelDb = -40.0)
{
    const double seconds = hz < 60.0 ? 3.0 : 1.0;
    const auto in = ofxtest::sine (ofxtest::samples (seconds), hz, levelDb);
    const auto out = rig.run (in);
    return tailRmsDb (out.l, 0.2) - tailRmsDb (in, 0.2);
}

/** Analogue prototype magnitude (dB) relative to 1 kHz. */
double analogDb (double hz)
{
    auto mag = [] (double f)
    {
        const double w = 2.0 * ofxtest::kTestPi * f;
        return std::sqrt ((1.0 + std::pow (w * 318e-6, 2.0)) / ((1.0 + std::pow (w * 3180e-6, 2.0)) * (1.0 + std::pow (w * 75e-6, 2.0))));
    };
    return ofxtest::toDb (mag (hz) / mag (1000.0));
}
} // namespace

OFX_TEST (playback_known_points)
{
    Rig<Plugin> rig;
    const double ref = gainAt (rig, 1000.0);
    OFX_CHECK_NEAR (ref, 0.0, 0.05);
    OFX_CHECK_NEAR (gainAt (rig, 20.0) - ref, 19.3, 0.5);
    OFX_CHECK_NEAR (gainAt (rig, 20000.0) - ref, -19.6, 0.5);
}

OFX_TEST (playback_follows_analogue_curve)
{
    // The matched sections must follow the analogue prototype closely over the whole audio band.
    Rig<Plugin> rig;
    const double ref = gainAt (rig, 1000.0);
    for (double hz : { 30.0, 50.0, 100.0, 300.0, 1000.0, 3000.0, 5000.0, 8000.0, 12000.0, 16000.0, 20000.0 })
    {
        const double measured = gainAt (rig, hz) - ref;
        OFX_CHECK_NEAR (measured, analogDb (hz), 0.5);
        if (std::abs (measured - analogDb (hz)) > 0.5)
            std::printf ("    %.0f Hz: measured %.2f dB, analogue %.2f dB\n", hz, measured, analogDb (hz));
    }
}

OFX_TEST (record_then_playback_is_flat)
{
    Rig<Plugin> rec, play;
    rec.set (ids::mode, (float) kRecord);
    for (double hz : { 20.0, 50.0, 200.0, 1000.0, 5000.0, 10000.0, 20000.0 })
    {
        const double seconds = hz < 60.0 ? 3.0 : 1.0;
        const auto in = ofxtest::sine (ofxtest::samples (seconds), hz, -30.0);
        const auto mid = rec.run (in);
        const auto out = play.run (mid.l);
        OFX_CHECK_NEAR (tailRmsDb (out.l, 0.2) - tailRmsDb (in, 0.2), 0.0, 0.2);
    }
}

OFX_TEST (record_is_inverse_of_playback_shape)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kRecord);
    const double ref = gainAt (rig, 1000.0, -50.0);
    OFX_CHECK_NEAR (gainAt (rig, 20.0, -50.0) - ref, -19.3, 0.5);
    OFX_CHECK_NEAR (gainAt (rig, 20000.0, -50.0) - ref, 19.6, 0.5);
}

OFX_TEST (iec_adds_a_20_hz_rolloff)
{
    Rig<Plugin> riaa, iec;
    iec.set (ids::curve, (float) kRiaaIec);
    const double diff = gainAt (iec, 20.0) - gainAt (riaa, 20.0);
    OFX_CHECK_NEAR (diff, -3.0, 0.4);
    OFX_CHECK_NEAR (gainAt (iec, 1000.0) - gainAt (riaa, 1000.0), 0.0, 0.05);
}

OFX_TEST (off_is_transparent_and_gain_applies)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kOff);
    const auto in = ofxtest::noise (ofxtest::samples (0.3), 0.3f, 3);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::nullDb (out.l, in) < -120.0);
    rig.set (ids::gain, 6.0f);
    const auto out2 = rig.run (ofxtest::sine (ofxtest::samples (0.6), 1000.0, -20.0));
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out2.l, 0.1), -20.0 + 6.0, 0.1);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& rig) { rig.set (ids::mode, (float) kOff); });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::riaaphonoeq::RiaaProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::riaaphonoeq::RiaaProcessor>(); }
