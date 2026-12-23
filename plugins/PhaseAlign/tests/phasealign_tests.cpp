#include <ofx/test/ProcessorTests.h>

#include <PhaseAlignIds.h>
#include <PhaseAlignProcessor.h>

using namespace ofx::phasealign;
using ofxtest::Rig;

namespace
{
using Plugin = PhaseAlignProcessor;

ofxtest::Signal delayed (const ofxtest::Signal& s, int d)
{
    ofxtest::Signal o (s.size(), 0.0f);
    for (int i = 0; i < (int) s.size(); ++i)
    {
        const int j = i - d;
        if (j >= 0 && j < (int) s.size())
            o[(size_t) i] = s[(size_t) j];
    }
    return o;
}

CaptureResult doCapture (const ofxtest::Signal& a, const ofxtest::Signal& b)
{
    Rig<Plugin> rig;
    rig.set (ids::capture, 1.0f);
    rig.run (a, b);
    OFX_CHECK (rig.proc.isCaptureReady());
    return rig.proc.computeCapture();
}
} // namespace

OFX_TEST (capture_finds_37_samples)
{
    const auto a = ofxtest::noise (ofxtest::samples (2.3), 0.4f, 7);
    const auto r = doCapture (a, delayed (a, 37));
    OFX_CHECK (r.valid);
    OFX_CHECK (std::abs (r.lagSamples - 37) <= 1);
    OFX_CHECK (! r.inverted);
    OFX_CHECK (r.correlation > 0.95);
}

OFX_TEST (capture_detects_polarity_and_negative_lag)
{
    const auto a = ofxtest::noise (ofxtest::samples (2.3), 0.4f, 8);
    auto b = delayed (a, 37);
    for (auto& v : b)
        v = -v;
    const auto r = doCapture (a, b);
    OFX_CHECK (std::abs (r.lagSamples - 37) <= 1);
    OFX_CHECK (r.inverted);
    OFX_CHECK (r.correlation < -0.95);

    const auto r2 = doCapture (delayed (a, 50), a); // B leads A by 50 samples
    OFX_CHECK (std::abs (r2.lagSamples + 50) <= 1);
}

OFX_TEST (allpass_sections_keep_magnitude_flat)
{
    for (int type = 1; type <= 3; ++type)
        for (double f : { 250.0, 1000.0, 4000.0 })
        {
            Rig<Plugin> rig;
            rig.set (ids::monitor, (float) kMonA);
            rig.set (ids::aApType1, (float) type);
            rig.set (ids::aApFreq1, 900.0f);
            rig.set (ids::aApQ1, 1.5f);
            rig.set (ids::aApType2, (float) kAp2nd);
            rig.set (ids::aApFreq2, 3000.0f);
            const auto in = ofxtest::sine (ofxtest::samples (1.5), f, -12.0);
            const auto out = rig.run (in);
            const double g = ofxtest::rmsDb (out.l, in.size() - (size_t) ofxtest::samples (0.5)) -
                             ofxtest::rmsDb (in, in.size() - (size_t) ofxtest::samples (0.5));
            OFX_CHECK_NEAR (g, 0.0, 0.01);
        }
}

OFX_TEST (second_order_allpass_inverts_at_its_frequency)
{
    Rig<Plugin> rig;
    rig.set (ids::monitor, (float) kMonA);
    rig.set (ids::aApType1, (float) kAp2nd);
    rig.set (ids::aApFreq1, 1000.0f);
    const auto in = ofxtest::sine (ofxtest::samples (1.0), 1000.0, -12.0);
    const auto out = rig.run (in);
    const size_t from = in.size() - (size_t) ofxtest::samples (0.2);
    ofxtest::Signal sum (in.size() - from);
    for (size_t i = from; i < in.size(); ++i)
        sum[i - from] = in[i] + out.l[i];
    OFX_CHECK (ofxtest::rmsDb (sum) < ofxtest::rmsDb (in, from) - 40.0);
}

OFX_TEST (delays_are_sample_accurate_and_negative_delay_moves_the_other_path)
{
    const int pos = 100;
    {
        Rig<Plugin> rig;
        rig.set (ids::monitor, (float) kMonB);
        rig.set (ids::bDelay, 1.0f);
        const auto out = rig.run (ofxtest::impulse (ofxtest::samples (0.2), pos, 0.8f), 256);
        OFX_CHECK ((int) ofxtest::peakPosition (out.l) == pos + (int) std::lround (0.001 * ofxtest::sampleRate()));
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::aDelay, -2.0f);
        rig.set (ids::monitor, (float) kMonA);
        const auto a = rig.run (ofxtest::impulse (ofxtest::samples (0.2), pos, 0.8f), 256);
        OFX_CHECK ((int) ofxtest::peakPosition (a.l) == pos);
        Rig<Plugin> rig2;
        rig2.set (ids::aDelay, -2.0f);
        rig2.set (ids::monitor, (float) kMonB);
        const auto b = rig2.run (ofxtest::impulse (ofxtest::samples (0.2), pos, 0.8f), 256);
        OFX_CHECK ((int) ofxtest::peakPosition (b.l) == pos + (int) std::lround (0.002 * ofxtest::sampleRate()));
    }
}

OFX_TEST (sum_difference_and_flip)
{
    Rig<Plugin> rig;
    rig.set (ids::bPhaseFlip, 1.0f);
    rig.set (ids::monitor, (float) kMonSum);
    const auto in = ofxtest::sine (ofxtest::samples (0.3), 500.0, -6.0);
    const auto out = rig.run (in);
    OFX_CHECK (ofxtest::peakDb (out.l) < -100.0); // A + (-A) cancels
    Rig<Plugin> rig2;
    rig2.set (ids::monitor, (float) kMonDiff);
    const auto out2 = rig2.run (in);
    OFX_CHECK (ofxtest::peakDb (out2.l) < -100.0); // A - A
}

OFX_TEST (sub_top_split_is_flat)
{
    for (double f : { 50.0, 100.0, 200.0, 1000.0 })
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kSubTop);
        rig.set (ids::xover, 100.0f);
        const auto in = ofxtest::sine (ofxtest::samples (1.5), f, -12.0);
        const auto out = rig.run (in);
        const size_t from = in.size() - (size_t) ofxtest::samples (0.5);
        OFX_CHECK_NEAR (ofxtest::rmsDb (out.l, from) - ofxtest::rmsDb (in, from), 0.0, 0.05);
    }
}

OFX_TEST (sub_top_solos_isolate_the_bands)
{
    const size_t tail = (size_t) ofxtest::samples (0.5);
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kSubTop);
        rig.set (ids::xover, 100.0f);
        rig.set (ids::soloSubs, 1.0f);
        const auto in = ofxtest::sine (ofxtest::samples (1.5), 1000.0, -6.0);
        const auto out = rig.run (in);
        // 4th-order low-pass, 3.3 octaves above the corner: more than 60 dB down
        OFX_CHECK (ofxtest::rmsDb (out.l, in.size() - tail) < -66.0);
    }
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) kSubTop);
        rig.set (ids::xover, 100.0f);
        rig.set (ids::soloTops, 1.0f);
        const auto in = ofxtest::sine (ofxtest::samples (1.5), 25.0, -6.0);
        const auto out = rig.run (in);
        OFX_CHECK (ofxtest::rmsDb (out.l, in.size() - tail) < -6.0 - 3.0 - 45.0);
    }
}

OFX_TEST (sub_delay_and_polarity)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kSubTop);
    rig.set (ids::soloSubs, 1.0f);
    rig.set (ids::subPhaseL, 1.0f);
    const auto in = ofxtest::sine (ofxtest::samples (1.0), 40.0, -6.0);
    const auto out = rig.run (in);
    // linked: both sides identical; polarity inverted vs the same setting without flip
    Rig<Plugin> ref;
    ref.set (ids::mode, (float) kSubTop);
    ref.set (ids::soloSubs, 1.0f);
    const auto o2 = ref.run (in);
    double err = 0.0;
    for (size_t i = 0; i < in.size(); ++i)
        err = std::max (err, (double) std::abs (out.l[i] + o2.l[i]));
    OFX_CHECK (err < 1.0e-5);
    OFX_CHECK (ofxtest::peakDb (out.l) == ofxtest::peakDb (out.r));
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (fuzz_sidechain) { ofxtest::FuzzOptions o; o.sidechain = true; ofxtest::checkFuzz<Plugin> (o); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (editor_sub_top_page_renders)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kSubTop);
    const auto image = ofxtest::renderEditor (rig);
    OFX_CHECK (image.isValid());
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isNotEmpty() && image.isValid())
    {
        juce::FileOutputStream os (juce::File (dir).getChildFile ("PhaseAlign_subtop.png"));
        if (os.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, os);
    }
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::phasealign::PhaseAlignProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::phasealign::PhaseAlignProcessor>(); }
