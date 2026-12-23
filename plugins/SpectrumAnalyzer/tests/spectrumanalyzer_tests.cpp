#include <ofx/test/ProcessorTests.h>

#include <SpectrumAnalyzerDisplay.h>
#include <SpectrumAnalyzerIds.h>
#include <SpectrumAnalyzerProcessor.h>

using namespace ofx::spectrumanalyzer;
using ofxtest::Rig;

namespace
{
using Plugin = SpectrumAnalyzerProcessor;

int peakBin (const std::vector<float>& db)
{
    int best = 1;
    for (int k = 1; k < (int) db.size(); ++k)
        if (db[(size_t) k] > db[(size_t) best])
            best = k;
    return best;
}
} // namespace

OFX_TEST (audio_passes_bit_exact)
{
    Rig<Plugin> rig;
    const auto l = ofxtest::noise (ofxtest::samples (1.0), 0.8f, 3);
    const auto r = ofxtest::noise (ofxtest::samples (1.0), 0.8f, 4);
    const auto out = rig.run (l, r, nullptr, nullptr, 333);
    OFX_CHECK (out.l == l);
    OFX_CHECK (out.r == r);
}

OFX_TEST (sine_peak_bin_is_at_1khz_and_level_is_calibrated)
{
    for (int res = 0; res <= 3; ++res)
    {
        Rig<Plugin> rig;
        rig.set (ids::resolution, (float) res);
        rig.set (ids::detector, (float) kDetPeak); // no averaging: the last full frame is not diluted by the start-up frames
        rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -6.0), 480);
        rig.proc.pump();
        const auto& a = rig.proc.getAnalyser (0);
        const int bin = peakBin (a.getSpectrumDb());
        OFX_CHECK (std::abs (bin - (int) std::lround (1000.0 / (a.binToHz (1)))) <= 1);
        OFX_CHECK (std::abs (a.binToHz (bin) - 1000.0) <= a.binToHz (1));
        // a Hann window loses at most 1.42 dB between bins (scalloping)
        OFX_CHECK_NEAR (a.getSpectrumDb()[(size_t) bin], -6.0, 1.5);
    }
}

OFX_TEST (mid_and_side_analysers)
{
    Rig<Plugin> rig;
    const auto s = ofxtest::sine (ofxtest::samples (1.0), 1000.0, -6.0);
    auto inv = s;
    for (auto& v : inv)
        v = -v;
    rig.run (s, inv, nullptr, nullptr, 480); // pure side signal
    rig.proc.pump();
    const auto& mid = rig.proc.getAnalyser (2);
    const auto& side = rig.proc.getAnalyser (3);
    OFX_CHECK (side.getSpectrumDb()[(size_t) peakBin (side.getSpectrumDb())] > -8.0f);
    OFX_CHECK (mid.getSpectrumDb()[(size_t) peakBin (mid.getSpectrumDb())] < -120.0f);
}

OFX_TEST (correlation_of_identical_and_inverted_channels)
{
    const auto s = ofxtest::noise (ofxtest::samples (1.5), 0.4f, 9);
    {
        Rig<Plugin> rig;
        rig.run (s, s, nullptr, nullptr, 480);
        OFX_CHECK_NEAR (rig.proc.takeMeters().correlation, 1.0, 0.001);
    }
    {
        auto inv = s;
        for (auto& v : inv)
            v = -v;
        Rig<Plugin> rig;
        rig.run (s, inv, nullptr, nullptr, 480);
        OFX_CHECK_NEAR (rig.proc.takeMeters().correlation, -1.0, 0.001);
    }
}

OFX_TEST (level_meters)
{
    Rig<Plugin> rig;
    const auto s = ofxtest::sine (ofxtest::samples (1.5), 1000.0, -12.0);
    rig.run (s, ofxtest::silence ((int) s.size()), nullptr, nullptr, 480);
    const auto m = rig.proc.takeMeters();
    OFX_CHECK_NEAR (m.peakL, -12.0, 0.01);
    OFX_CHECK (m.peakR < -150.0);
    OFX_CHECK_NEAR (m.rmsL, -15.0103, 0.05); // sine RMS = peak - 3.01 dB
    OFX_CHECK (m.truePeakL >= -12.05 && m.truePeakL <= -11.5);
    OFX_CHECK_NEAR (m.balance, -1.0, 0.01);
    OFX_CHECK (rig.proc.takeMeters().peakL < -150.0); // peak fields are cleared by take
}

OFX_TEST (weighting_curves_follow_the_public_definitions)
{
    OFX_CHECK_NEAR (weightingDb (kWeightA, 1000.0), 0.0, 0.05);
    OFX_CHECK_NEAR (weightingDb (kWeightA, 100.0), -19.1, 0.1);
    OFX_CHECK_NEAR (weightingDb (kWeightA, 10000.0), -2.5, 0.1);
    OFX_CHECK_NEAR (weightingDb (kWeightC, 1000.0), 0.0, 0.05);
    OFX_CHECK_NEAR (weightingDb (kWeightC, 100.0), -0.3, 0.1);
    OFX_CHECK_NEAR (weightingDb (kWeightPink, 2000.0) - weightingDb (kWeightPink, 1000.0), 3.0103, 0.001);
    OFX_CHECK_NEAR (weightingDb (kWeightFlat, 123.0), 0.0, 1.0e-9);
}

OFX_TEST (octave_banding_keeps_total_power_of_a_tone)
{
    Rig<Plugin> rig;
    rig.run (ofxtest::sine (ofxtest::samples (1.5), 1000.0, -6.0), 480);
    rig.proc.pump();
    const auto& a = rig.proc.getAnalyser (0);
    std::vector<float> out;
    std::vector<double> scratch;
    buildDisplay (a.getSpectrumDb(), a.getSampleRate(), kBandsOct3, kWeightFlat, out, scratch);
    OFX_CHECK (out.size() == a.getSpectrumDb().size());
    const int bin = peakBin (out);
    // the band holding the tone sums the Hann main lobe: between the bin peak and +4.3 dB (3 bins of noise-equivalent width 1.5)
    OFX_CHECK (out[(size_t) bin] >= -7.5f && out[(size_t) bin] <= -6.0f + 4.3f);
    OFX_CHECK (std::abs (a.binToHz (bin) - 1000.0) < 0.13 * 1000.0);
}

OFX_TEST (stereo_position_per_band)
{
    const auto s = ofxtest::sine (ofxtest::samples (1.5), 1000.0, -6.0);
    std::vector<BandPosition> pos;
    auto at1k = [&] (const std::vector<BandPosition>& v)
    {
        for (const auto& b : v)
            if (std::abs (b.hz - 1000.0f) < 5.0f)
                return b;
        return BandPosition {};
    };
    {
        Rig<Plugin> rig;
        rig.run (s, ofxtest::silence ((int) s.size()), nullptr, nullptr, 480);
        rig.proc.pump();
        computePositions (rig.proc.getAnalyser (0), rig.proc.getAnalyser (1), pos);
        OFX_CHECK (at1k (pos).position < -0.99f);
    }
    {
        Rig<Plugin> rig;
        rig.run (s, s, nullptr, nullptr, 480);
        rig.proc.pump();
        computePositions (rig.proc.getAnalyser (0), rig.proc.getAnalyser (1), pos);
        OFX_CHECK (std::abs (at1k (pos).position) < 0.01f);
    }
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (editor_pages_render)
{
    for (int view = 1; view <= 2; ++view)
    {
        Rig<Plugin> rig;
        rig.set (ids::view, (float) view);
        rig.run (ofxtest::sine (ofxtest::samples (0.5), 1000.0, -12.0), 480);
        const auto image = ofxtest::renderEditor (rig);
        OFX_CHECK (image.isValid());
        const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
        if (dir.isNotEmpty() && image.isValid())
        {
            juce::FileOutputStream os (juce::File (dir).getChildFile ("SpectrumAnalyzer_view" + juce::String (view) + ".png"));
            if (os.openedOk())
                juce::PNGImageFormat().writeImageToStream (image, os);
        }
    }
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::spectrumanalyzer::SpectrumAnalyzerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::spectrumanalyzer::SpectrumAnalyzerProcessor>(); }
