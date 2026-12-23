#include <ofx/test/ProcessorTests.h>

#include <LoudnessWaveshaperIds.h>
#include <LoudnessWaveshaperProcessor.h>
#include <LoudnessWaveshaperCurve.h>

using namespace ofx::loudnesswaveshaper;
using ofxtest::Rig;
using Plugin = LoudnessWaveshaperProcessor;

namespace
{
// pink-ish noise (Kellet filter on white noise), scaled to a given peak
ofxtest::Signal pink (int n, float peak)
{
    auto w = ofxtest::noise (n, 1.0f, 7);
    double b0 = 0, b1 = 0, b2 = 0;
    for (auto& s : w)
    {
        b0 = 0.99765 * b0 + s * 0.0990460;
        b1 = 0.96300 * b1 + s * 0.2965164;
        b2 = 0.57000 * b2 + s * 1.0526913;
        s = (float) (b0 + b1 + b2 + s * 0.1848);
    }
    float m = 1e-9f;
    for (auto s : w)
        m = std::max (m, std::abs (s));
    for (auto& s : w)
        s *= peak / m;
    return w;
}

double nullAgainstDelayed (Rig<Plugin>& rig, const ofxtest::Signal& in)
{
    const auto out = rig.run (in);
    const size_t lat = (size_t) rig.proc.getLatencySamples();
    const size_t skip = (size_t) ofxtest::samples (0.1); // parameter smoothing has settled
    ofxtest::Signal a (out.l.begin() + (long) (skip + lat), out.l.end());
    ofxtest::Signal b (in.begin() + (long) skip, in.end() - (long) lat);
    return ofxtest::nullDb (a, b);
}
} // namespace

OFX_TEST (effect_zero_is_null)
{
    Rig<Plugin> rig;
    rig.set (ids::effect, 0.f);
    rig.set (ids::clip0dB, 0.f);
    OFX_CHECK (nullAgainstDelayed (rig, pink (ofxtest::samples (1.0), 0.5f)) < -100.0);
    Rig<Plugin> rig2;
    rig2.set (ids::effect, 0.f);
    rig2.set (ids::bandSplit, 1.f);
    OFX_CHECK (nullAgainstDelayed (rig2, pink (ofxtest::samples (1.0), 0.5f)) < -100.0);
}

OFX_TEST (effect_off_switch_is_null)
{
    Rig<Plugin> rig;
    rig.set (ids::inOn, 0.f);
    rig.set (ids::inGain, 9.f); // ignored while the effect is off
    OFX_CHECK (nullAgainstDelayed (rig, pink (ofxtest::samples (1.0), 0.5f)) < -100.0);
}

OFX_TEST (transfer_is_monotonic_bounded_and_lifting)
{
    for (double e : { 0.0, 0.25, 0.6, 1.0 })
        for (double c : { -50.0, -25.0, 0.0, 25.0, 50.0 })
        {
            double prev = -2.0;
            for (int i = -2000; i <= 2000; ++i)
            {
                const double x = i / 2000.0;
                const double y = shaperTransfer (x, e, c / 50.0);
                OFX_CHECK (y >= prev - 1e-12);
                OFX_CHECK (std::abs (y) <= 1.0 + 1e-12);
                prev = y;
            }
            if (e > 0.0)
                OFX_CHECK (shaperTransfer (0.01, e, c / 50.0) / 0.01 > 1.0);
        }
}

OFX_TEST (effect_raises_rms_and_clip_holds_peak)
{
    const auto in = pink (ofxtest::samples (1.5), 0.5f);
    Rig<Plugin> rig0;
    rig0.set (ids::effect, 0.f);
    rig0.set (ids::inGain, 6.f);
    const auto o0 = rig0.run (in);
    Rig<Plugin> rig1;
    rig1.set (ids::effect, 100.f);
    rig1.set (ids::inGain, 6.f);
    const auto o1 = rig1.run (in);
    const size_t from = (size_t) ofxtest::samples (0.2);
    OFX_CHECK (ofxtest::rmsDb (o1.l, from) > ofxtest::rmsDb (o0.l, from) + 1.0);
    OFX_CHECK (ofxtest::peakDb (o1.l) <= 1.0e-6);
    OFX_CHECK (ofxtest::peakDb (o1.r) <= 1.0e-6);
}

OFX_TEST (band_split_also_raises_rms)
{
    const auto in = pink (ofxtest::samples (1.5), 0.4f);
    Rig<Plugin> a, b;
    a.set (ids::effect, 0.f);
    b.set (ids::effect, 100.f);
    b.set (ids::bandSplit, 1.f);
    const size_t from = (size_t) ofxtest::samples (0.2);
    OFX_CHECK (ofxtest::rmsDb (b.run (in).l, from) > ofxtest::rmsDb (a.run (in).l, from) + 0.5);
}

OFX_TEST (small_signals_keep_a_flat_response)
{
    // The shaper's difference is added to the delayed input: they must line up up to the treble.
    auto gain = [] (double hz)
    {
        Rig<Plugin> rig;
        rig.set (ids::effect, 100.f);
        const auto in = ofxtest::sine (ofxtest::samples (0.8), hz, -50.0);
        const auto out = rig.run (in);
        return ofxtest::rmsDb (out.l, out.l.size() - (size_t) ofxtest::samples (0.3)) - ofxtest::rmsDb (in, in.size() - (size_t) ofxtest::samples (0.3));
    };
    const double ref = gain (1000.0), a = gain (8000.0) - ref, b = gain (12000.0) - ref, c = gain (16000.0) - ref;
    std::printf ("    re 1 kHz: 8 kHz %+.3f, 12 kHz %+.3f, 16 kHz %+.3f dB\n", a, b, c);
    OFX_CHECK (std::abs (a) < 0.1 && std::abs (b) < 0.1 && std::abs (c) < 0.2);
}

OFX_TEST (latency_matches_impulse)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::effect, 0.f); }, 1);
}

OFX_TEST (large_host_blocks)
{
    // "Vocal Presence", and band split: a host on Linux used 2048-sample blocks, larger than the old dry ring
    ofxtest::checkBlockSizeIndependence<Plugin> ([] (Rig<Plugin>& r) {
        r.set (ids::inGain, 1.f);
        r.set (ids::effect, 35.f);
        r.set (ids::curve, -45.f);
    });
    ofxtest::checkBlockSizeIndependence<Plugin> ([] (Rig<Plugin>& r) {
        r.set (ids::effect, 60.f);
        r.set (ids::bandSplit, 1.f);
    });
}

OFX_TEST (reset_clears_state)
{
    // the host resets on transport stop: the next start must not replay the old dry/oversampler tail (click)
    ofxtest::checkResetClearsState<Plugin> ([] (Rig<Plugin>& r) {
        r.set (ids::effect, 35.f);
        r.set (ids::curve, -45.f);
        r.set (ids::bandSplit, 1.f);
    });
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }
