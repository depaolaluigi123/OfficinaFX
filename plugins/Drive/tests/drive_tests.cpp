// Tests of Officina Drive (see plugins/Drive/SPEC.md). Run by CTest at 44.1 and 96 kHz.
#include <ofx/test/ProcessorTests.h>

#include <DriveIds.h>
#include <DriveProcessor.h>

using namespace ofx::drive;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = DriveProcessor;

double tailRmsDb (const Signal& s, double seconds)
{
    const size_t len = std::min (s.size(), (size_t) (seconds * ofxtest::sampleRate()));
    return ofxtest::rmsDb (s, s.size() - len, s.size());
}

double gainAt (Rig<Plugin>& rig, double hz, double levelDb = -20.0)
{
    const double seconds = hz < 60.0 ? 2.5 : 1.0;
    const auto in = ofxtest::sine (ofxtest::samples (seconds), hz, levelDb);
    const auto out = rig.run (in);
    return tailRmsDb (out.l, 0.2) - tailRmsDb (in, 0.2);
}

double harmonicAmp (const Signal& s, double f0, int k, int cycles)
{
    const double fs = ofxtest::sampleRate();
    const size_t len = (size_t) std::llround (cycles * fs / f0);
    const size_t start = s.size() - len;
    double re = 0.0, im = 0.0;
    for (size_t i = 0; i < len; ++i)
    {
        const double ph = 2.0 * ofxtest::kTestPi * f0 * k * (double) i / fs;
        re += s[start + i] * std::cos (ph);
        im += s[start + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) len;
}

void allDrive (Rig<Plugin>& rig, float value)
{
    for (int k = 1; k <= kMaxBands; ++k)
        rig.set (ids::driveK (k).c_str(), value);
}
} // namespace

OFX_TEST (drive_zero_is_a_null)
{
    for (int bands : { kOneBand, kFourBands })
        for (int shape = kTube; shape <= kRectify; ++shape)
        {
            Rig<Plugin> rig;
            rig.set (ids::bands, (float) bands);
            rig.set (ids::shape, (float) shape);
            allDrive (rig, 0.0f);
            const int latency = rig.proc.getLatencySamples();
            const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.4f, 12);
            const auto out = rig.run (in);
            double maxDiff = 0.0;
            for (size_t i = (size_t) ofxtest::samples (0.05); i < in.size(); ++i)
                maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - (size_t) latency]));
            OFX_CHECK (maxDiff < 1.0e-5);
            if (maxDiff >= 1.0e-5)
                std::printf ("    bands %d shape %d: max difference %g\n", bands, shape, maxDiff);
        }
}

OFX_TEST (drive_adds_harmonics_for_every_shape)
{
    for (int shape = kTube; shape <= kRectify; ++shape)
    {
        Rig<Plugin> rig;
        rig.set (ids::shape, (float) shape);
        allDrive (rig, 70.0f);
        rig.set (ids::autoGain, 0.0f);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -12.0));
        double rest = 0.0;
        for (int k = 2; k <= 6; ++k)
            rest += std::pow (harmonicAmp (out.l, 1000.0, k, 400), 2.0);
        const double thd = 100.0 * std::sqrt (rest) / harmonicAmp (out.l, 1000.0, 1, 400);
        OFX_CHECK (thd > 1.0);
        if (thd <= 1.0)
            std::printf ("    shape %d: THD %.3f %%\n", shape, thd);
    }
}

OFX_TEST (band_drive_only_affects_its_band)
{
    // four bands, only band 3 (800 Hz - 5 kHz) is driven
    Rig<Plugin> rig;
    rig.set (ids::bands, (float) kFourBands);
    rig.set (ids::shape, (float) kTransistor);
    rig.set (ids::autoGain, 0.0f);
    allDrive (rig, 0.0f);
    rig.set (ids::driveK (3).c_str(), 100.0f);
    OFX_CHECK_NEAR (gainAt (rig, 60.0, -10.0), 0.0, 0.1);   // band 1 tone unchanged
    OFX_CHECK_NEAR (gainAt (rig, 12000.0, -10.0), 0.0, 0.1); // band 4 tone unchanged
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 2000.0, -10.0));
    double rest = 0.0;
    for (int k = 2; k <= 5; ++k)
        rest += std::pow (harmonicAmp (out.l, 2000.0, k, 800), 2.0);
    OFX_CHECK (100.0 * std::sqrt (rest) / harmonicAmp (out.l, 2000.0, 1, 800) > 1.0); // band 3 tone distorted
}

OFX_TEST (post_gain_scales_a_band)
{
    Rig<Plugin> rig;
    rig.set (ids::bands, (float) kFourBands);
    allDrive (rig, 0.0f);
    rig.set (ids::autoGain, 0.0f);
    rig.set (ids::postK (1).c_str(), 6.0f);
    OFX_CHECK_NEAR (gainAt (rig, 20.0), 6.0, 0.8); // band filter phase puts the gain slightly below nominal
    OFX_CHECK_NEAR (gainAt (rig, 2000.0), 0.0, 0.3);
}

OFX_TEST (post_gain_is_flat_up_to_the_treble)
{
    // The oversampled difference is added to the delayed input: they must line up up to the treble.
    Rig<Plugin> rig;
    allDrive (rig, 0.f);
    rig.set (ids::autoGain, 0.f);
    for (int k = 1; k <= kMaxBands; ++k)
        rig.set (ids::postK (k).c_str(), 6.f);
    const double ref = gainAt (rig, 1000.0);
    const double a = gainAt (rig, 8000.0) - ref, b = gainAt (rig, 12000.0) - ref, c = gainAt (rig, 16000.0) - ref;
    std::printf ("    1 kHz %+.2f dB; re 1 kHz: 8 kHz %+.3f, 12 kHz %+.3f, 16 kHz %+.3f dB\n", ref, a, b, c);
    OFX_CHECK_NEAR (ref, 6.0, 0.2);
    OFX_CHECK (std::abs (a) < 0.1 && std::abs (b) < 0.1 && std::abs (c) < 0.2);
}

OFX_TEST (auto_gain_keeps_the_level)
{
    auto level = [] (bool autoGain)
    {
        Rig<Plugin> rig;
        allDrive (rig, 90.0f);
        rig.set (ids::autoGain, autoGain ? 1.0f : 0.0f);
        const auto in = ofxtest::sine (ofxtest::samples (3.0), 500.0, -12.0);
        const auto out = rig.run (in);
        return tailRmsDb (out.l, 0.2) - tailRmsDb (in, 0.2);
    };
    OFX_CHECK (std::abs (level (true)) < 1.0);
    OFX_CHECK (std::abs (level (false)) > 1.0);
}

OFX_TEST (even_odd_balance_controls_the_harmonic_family)
{
    auto ratio = [] (float h)
    {
        Rig<Plugin> rig;
        rig.set (ids::shape, (float) kTape);
        allDrive (rig, 60.0f);
        rig.set (ids::harmonics, h);
        rig.set (ids::autoGain, 0.0f);
        const auto out = rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -10.0));
        return harmonicAmp (out.l, 1000.0, 2, 400) / (harmonicAmp (out.l, 1000.0, 3, 400) + 1.0e-9);
    };
    OFX_CHECK (ratio (80.0f) > 5.0 * ratio (-80.0f));
    OFX_CHECK (ratio (-80.0f) < 0.05);
}

OFX_TEST (mix_zero_and_tone)
{
    Rig<Plugin> rig;
    allDrive (rig, 100.0f);
    rig.set (ids::mix, 0.0f);
    const int latency = rig.proc.getLatencySamples();
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.4f, 6);
    const auto out = rig.run (in);
    double maxDiff = 0.0;
    for (size_t i = (size_t) ofxtest::samples (0.05); i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - (size_t) latency]));
    OFX_CHECK (maxDiff < 1.0e-5);

    Rig<Plugin> tilt;
    allDrive (tilt, 0.0f);
    tilt.set (ids::autoGain, 0.0f);
    tilt.set (ids::tone, 100.0f);
    OFX_CHECK (gainAt (tilt, 8000.0) - gainAt (tilt, 100.0) > 8.0);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& rig) { allDrive (rig, 0.0f); });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::drive::DriveProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::drive::DriveProcessor>(); }
