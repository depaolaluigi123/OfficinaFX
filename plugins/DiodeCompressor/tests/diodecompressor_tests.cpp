// Tests of Officina Diode Compressor (see plugins/DiodeCompressor/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <DiodeCompressorIds.h>
#include <DiodeCompressorProcessor.h>

using namespace ofx::diodecompressor;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = DiodeCompressorProcessor;

/** Magnitude (linear amplitude) of the component at `freq` in the last `seconds` of the signal (Goertzel-style DFT). */
double toneAmplitude (const Signal& s, double freq, double seconds)
{
    const double fs = ofxtest::sampleRate();
    const size_t n = (size_t) (seconds * fs), start = s.size() - n;
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * freq * (double) i / fs;
        re += s[start + i] * std::cos (ph);
        im -= s[start + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) n;
}

/** Steady-state compressor reduction (dB) for a tone, read from the meters. */
double steadyGr (Rig<Plugin>& rig, double levelDb, double freq)
{
    rig.run (ofxtest::sine (ofxtest::samples (1.0), freq, levelDb));
    rig.proc.getMeters().take (kMeterGr);
    rig.run (ofxtest::sine (ofxtest::samples (0.4), freq, levelDb));
    return rig.proc.getMeters().take (kMeterGr);
}
} // namespace

OFX_TEST (limiter_level_is_respected)
{
    for (double ceiling : { -6.0, -12.0 })
    {
        Rig<Plugin> rig;
        rig.set (ids::compress, 0.0f);
        rig.set (ids::limit, 1.0f);
        rig.set (ids::limitLevel, (float) ceiling);
        const auto sine = rig.run (ofxtest::sine (ofxtest::samples (0.8), 1000.0, 0.0));
        OFX_CHECK (ofxtest::peakDb (sine.l, (size_t) ofxtest::samples (0.02)) <= ceiling + 0.5);
        OFX_CHECK (ofxtest::peakDbTail (sine.l, 0.2) > ceiling - 1.5); // not over-limiting
    }
    Rig<Plugin> rig;
    rig.set (ids::limit, 1.0f);
    rig.set (ids::limitLevel, -6.0f);
    rig.set (ids::input, 12.0f);
    const auto noise = rig.run (ofxtest::noise (ofxtest::samples (0.8), 1.0f, 3));
    OFX_CHECK (ofxtest::peakDb (noise.l) <= -6.0 + 0.01); // brickwall even for isolated peaks
}

OFX_TEST (sibilance_emphasis_increases_the_reduction_for_highs)
{
    Rig<Plugin> rig;
    rig.set (ids::compress, 60.0f); // -24 dB
    rig.set (ids::ratio, 6.0f);
    rig.set (ids::deEss, (float) k8k);
    const double high = steadyGr (rig, -26.0, 8000.0);
    Rig<Plugin> rig2;
    rig2.set (ids::compress, 60.0f);
    rig2.set (ids::ratio, 6.0f);
    rig2.set (ids::deEss, (float) k8k);
    const double low = steadyGr (rig2, -26.0, 500.0);
    std::printf ("    sibilance cut 8k: GR %.2f dB at 8 kHz, %.2f dB at 500 Hz\n", high, low);
    OFX_CHECK (high > low + 3.0);

    Rig<Plugin> off; // without emphasis both tones are treated alike
    off.set (ids::compress, 60.0f);
    off.set (ids::ratio, 6.0f);
    Rig<Plugin> off2;
    off2.set (ids::compress, 60.0f);
    off2.set (ids::ratio, 6.0f);
    OFX_CHECK_NEAR (steadyGr (off, -26.0, 8000.0), steadyGr (off2, -26.0, 500.0), 0.5);
}

OFX_TEST (static_ratio)
{
    Rig<Plugin> rig;
    rig.set (ids::compress, 50.0f); // -20 dB
    rig.set (ids::ratio, 4.0f);
    rig.set (ids::attack, 1.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -8.0));
    OFX_CHECK_NEAR (ofxtest::peakDbTail (out.l, 0.2), -20.0 + 12.0 / 4.0, 0.6);
}

OFX_TEST (compress_knob_sets_the_threshold)
{
    double gr[2];
    int k = 0;
    for (float c : { 20.0f, 60.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::compress, c);
        gr[k++] = steadyGr (rig, -12.0, 1000.0);
    }
    OFX_CHECK (gr[1] > gr[0] + 4.0);
}

OFX_TEST (analog_adds_odd_harmonics_only)
{
    Rig<Plugin> rig;
    rig.set (ids::compress, 0.0f);
    rig.set (ids::analog, 100.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.0), 1000.0, -6.0));
    const double fundamental = toneAmplitude (out.l, 1000.0, 0.5);
    const double third = toneAmplitude (out.l, 3000.0, 0.5), second = toneAmplitude (out.l, 2000.0, 0.5);
    std::printf ("    3rd: %.1f dB, 2nd: %.1f dB below the fundamental\n", ofxtest::toDb (third / fundamental),
                 ofxtest::toDb (second / fundamental));
    OFX_CHECK (third / fundamental > 0.01);
    OFX_CHECK (second < third * 0.1);
}

OFX_TEST (mix_zero_is_dry)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    rig.set (ids::compress, 80.0f);
    rig.set (ids::limit, 1.0f);
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.5f, 5);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (in[i] - out.l[i]));
    OFX_CHECK (maxDiff < 1.0e-6);
}

OFX_TEST (latency_is_zero) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::diodecompressor::DiodeCompressorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::diodecompressor::DiodeCompressorProcessor>(); }
