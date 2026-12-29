// Broadband Noise Reducer tests: shared checks, spec tests (learned noise floor, tone preservation, noise-only listen) and
// transparency, adaptive tracking, latency, state persistence and musical-noise checks.
#include <vector>
#include <algorithm>
#include <ofx/dsp/Stft.h>
#include <ofx/test/ProcessorTests.h>

#include <BroadbandNoiseReducerEditor.h>
#include <BroadbandNoiseReducerIds.h>
#include <BroadbandNoiseReducerProcessor.h>

#include <random>

using namespace ofx::broadbandnoisereducer;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = BroadbandNoiseReducerProcessor;

Signal gauss (int n, double rmsDb, unsigned seed)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> d (0.0, ofxtest::fromDb (rmsDb));
    Signal s ((size_t) n);
    for (auto& v : s)
        v = (float) d (rng);
    return s;
}

Signal add (const Signal& a, const Signal& b)
{
    Signal r (a);
    for (size_t i = 0; i < r.size(); ++i)
        r[i] += b[i];
    return r;
}

double tone (const Signal& s, double f, size_t from, size_t to) // amplitude by correlation (Hann weighted)
{
    double re = 0, im = 0, w = 0;
    const double fs = ofxtest::sampleRate();
    for (size_t i = from; i < to; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (double) (i - from) / (double) (to - from));
        re += h * s[i] * std::cos (2.0 * ofxtest::kTestPi * f * (double) i / fs);
        im += h * s[i] * std::sin (2.0 * ofxtest::kTestPi * f * (double) i / fs);
        w += h;
    }
    return 2.0 * std::sqrt (re * re + im * im) / w;
}

double lastRmsDb (const Signal& s, double seconds)
{
    return ofxtest::rmsDb (s, s.size() - (size_t) ofxtest::samples (seconds), s.size());
}

// Manual mode with a 30 dB floor, profile learned from 2 s of white noise at -40 dBFS rms.
void learnNoise (Rig<Plugin>& rig, double noiseDb = -40.0)
{
    rig.set (ids::mode, (float) kManual);
    rig.set (ids::reduction, 30.0f);
    rig.set (ids::learn, 1.0f);
    rig.run (gauss (ofxtest::samples (2.0), noiseDb, 1));
    rig.set (ids::learn, 0.0f);
}
} // namespace

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (editor) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (param_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets) { ofxtest::checkPresetsProcess<Plugin>(); }

OFX_TEST (learned_noise_floor_reduced_tone_kept)
{
    // Spec: after learning, noise reduced >= 15 dB and a -10 dBFS sine changed <= 0.5 dB.
    // Theory for the sine: its bin SNR is >= 50 dB, so the gain is 1 - beta/xi < 1 - 1e-4.
    Rig<Plugin> rig;
    learnNoise (rig);
    const auto nz = gauss (ofxtest::samples (3.0), -40.0, 2);
    const auto out = rig.run (nz).l;
    OFX_CHECK (lastRmsDb (nz, 1.0) - lastRmsDb (out, 1.0) >= 15.0);

    const auto sig = add (gauss (ofxtest::samples (3.0), -40.0, 3), ofxtest::sine (ofxtest::samples (3.0), 1000.0, -10.0));
    const auto o2 = rig.run (sig).l;
    const size_t a = (size_t) ofxtest::samples (1.5), b = sig.size();
    OFX_CHECK (std::abs (ofxtest::toDb (tone (o2, 1000.0, a, b)) - ofxtest::toDb (tone (sig, 1000.0, a, b))) <= 0.5);
}

OFX_TEST (listen_noise_only_of_clean_tone_is_silent)
{
    // A clean sine has no noise: the removed part is the sine times (1 - gain), with 1 - gain <= beta / xi.
    // xi >= 5e4 at the sine bin, so the residual is below -90 dB re the sine; -50 dBFS is required.
    Rig<Plugin> rig;
    learnNoise (rig);
    rig.set (ids::listen, 1.0f);
    const auto out = rig.run (ofxtest::sine (ofxtest::samples (3.0), 1000.0, -10.0)).l;
    OFX_CHECK (ofxtest::peakDbTail (out, 1.0) <= -50.0);
}

OFX_TEST (clean_programme_not_damaged)
{
    // Plucked partials of 233 Hz at about -20 dBFS with smooth fades, no noise; profile learned from noise at
    // -100 dBFS. The error is limited to components at the noise level (about -80 dB re the input) plus
    // beta / xi terms of the partials (< -70 dB); a null of -60 dB re the input is required.
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kManual);
    rig.set (ids::learn, 1.0f);
    rig.run (gauss (ofxtest::samples (2.0), -100.0, 1));
    rig.set (ids::learn, 0.0f);
    const int n = ofxtest::samples (3.0);
    Signal in ((size_t) n, 0.0f);
    const double fs = ofxtest::sampleRate();
    for (int note = 0; note < 6; ++note)
        for (int i = ofxtest::samples (0.5 * note); i < ofxtest::samples (0.5 * note + 0.45); ++i)
        {
            const double t = (double) (i - ofxtest::samples (0.5 * note)) / fs;
            double v = 0.0;
            for (int h = 1; h <= 6; ++h)
                v += std::sin (2.0 * ofxtest::kTestPi * 233.0 * h * (1.0 + 0.1 * note) * t) / h;
            const double toEnd = 0.45 - t, fade = 0.03; // raised-cosine fades: no broadband clicks
            const double edge = std::min ({ 1.0, t / fade, toEnd / fade });
            in[(size_t) i] = (float) (0.05 * v * std::exp (-3.0 * t) * (0.5 - 0.5 * std::cos (ofxtest::kTestPi * std::max (0.0, edge))));
        }
    const auto out = rig.run (in).l;
    const int lat = rig.proc.getLatencySamples();
    double err = 0, ref = 0;
    for (int i = 0; i + lat < n; ++i)
    {
        const double d = (double) out[(size_t) (i + lat)] - in[(size_t) i];
        err += d * d;
        ref += (double) in[(size_t) i] * in[(size_t) i];
    }
    OFX_CHECK (ref > 0.0 && 10.0 * std::log10 (err / ref + 1e-30) <= -60.0);
}

OFX_TEST (zero_amount_is_null_and_latency_follows_resolution)
{
    Rig<Plugin> rig;
    rig.set (ids::amount, 0.0f);
    const auto in = gauss (ofxtest::samples (1.0), -20.0, 5);
    const auto out = rig.run (in).l;
    const int lat = rig.proc.getLatencySamples();
    OFX_CHECK (lat == 2048);
    double err = 0, ref = 0;
    for (size_t i = 0; i + (size_t) lat < in.size(); ++i)
    {
        const double d = (double) out[i + (size_t) lat] - in[i];
        err += d * d;
        ref += (double) in[i] * in[i];
    }
    OFX_CHECK (10.0 * std::log10 (err / ref + 1e-30) <= -80.0);
    for (int r = 0; r < 5; ++r)
    {
        rig.set (ids::resolution, (float) r);
        OFX_CHECK (rig.proc.getLatencySamples() == 512 << r);
    }
}

OFX_TEST (adaptive_tracks_stationary_noise)
{
    // The minimum-statistics estimate is within a factor of 2 (3 dB) of the true level, so the reduction stays
    // within about 5 dB of the learned case (>= 15 dB at a 30 dB floor): 10 dB is required after 6 s.
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kAdaptive);
    rig.set (ids::reduction, 30.0f);
    const auto nz = gauss (ofxtest::samples (6.0), -40.0, 7);
    const auto out = rig.run (nz).l;
    OFX_CHECK (lastRmsDb (nz, 1.0) - lastRmsDb (out, 1.0) >= 10.0);
}

OFX_TEST (profile_survives_state_round_trip)
{
    Rig<Plugin> a;
    learnNoise (a);
    juce::MemoryBlock block;
    a.proc.getStateInformation (block);
    Rig<Plugin> b;
    b.proc.setStateInformation (block.getData(), (int) block.getSize());
    const auto nz = gauss (ofxtest::samples (3.0), -40.0, 9);
    const auto out = b.run (nz).l;
    OFX_CHECK (lastRmsDb (nz, 1.0) - lastRmsDb (out, 1.0) >= 15.0);
}

OFX_TEST (residual_has_no_musical_noise)
{
    // The residual of stationary Gaussian noise is analysed with a 1024-point STFT: for exponentially distributed
    // bin powers the largest of ~1e5 values is about ln(1e5) = 11.5 x the mean (10.6 dB). Gain modulation may add
    // a few dB; isolated surviving tonal blips ("musical noise") would exceed 17 dB.
    // The maximum of one noise changes by several dB from one noise to the next (and the standard library of
    // each system draws different ones from the same seed), so the median over nine noises is checked.
    std::vector<double> peaks;
    for (unsigned seed = 11; seed < 20; ++seed)
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        const auto nz = gauss (ofxtest::samples (6.0), -40.0, seed);
        const auto out = rig.run (nz).l;
        ofx::dsp::Stft st;
        st.prepare (10, 4);
        double sum = 0.0, mx = 0.0;
        long cnt = 0;
        const size_t from = out.size() - (size_t) ofxtest::samples (4.0);
        for (size_t i = from; i < out.size(); ++i)
            st.process (out[i], [&] (ofx::dsp::Cpx* b, int nb) {
                for (int k = 8; k < nb - 8; ++k)
                {
                    const double p = b[k].re * b[k].re + b[k].im * b[k].im;
                    sum += p;
                    mx = std::max (mx, p);
                    ++cnt;
                }
            });
        OFX_CHECK (cnt > 0 && sum > 0.0);
        peaks.push_back (10.0 * std::log10 (mx / (sum / (double) cnt)));
    }
    std::sort (peaks.begin(), peaks.end());
    OFX_CHECK (peaks[peaks.size() / 2] <= 17.0);
}

// ======================================================================================= threshold and graph
OFX_TEST (threshold_range_and_clamp)
{
    Rig<Plugin> rig;
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (rig.proc.getState().getParameter (ids::threshold));
    OFX_CHECK (prm != nullptr);
    OFX_CHECK (ofxtest::paramNear (prm->convertFrom0to1 (0.0f), -50.0) && ofxtest::paramNear (prm->convertFrom0to1 (1.0f), 50.0));
    OFX_CHECK (ofxtest::paramNear (prm->convertFrom0to1 (prm->getDefaultValue()), 0.0));
    rig.set (ids::threshold, 80.0f);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::threshold), 50.0));
    rig.set (ids::threshold, -80.0f);
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::threshold), -50.0f));

    // a session that stores a value outside the range is clamped on load; old values inside it are kept
    for (const auto& pair : { std::pair<double, float> { 75.0, 50.0f }, { -90.0, -50.0f }, { 17.5, 17.5f }, { -20.0, -20.0f } })
    {
        juce::MemoryBlock block;
        rig.proc.getStateInformation (block);
        auto xml = Plugin::getXmlFromBinary (block.getData(), (int) block.getSize());
        OFX_CHECK (xml != nullptr);
        if (xml == nullptr)
            continue;
        for (auto* child : xml->getChildIterator())
            if (child->getStringAttribute ("id") == ids::threshold)
                child->setAttribute ("value", pair.first);
        juce::MemoryBlock edited;
        Plugin::copyXmlToBinary (*xml, edited);
        Rig<Plugin> other;
        other.proc.setStateInformation (edited.getData(), (int) edited.getSize());
        OFX_CHECK (std::abs (other.get (ids::threshold) - pair.second) < 1.0e-3f);
    }
}

OFX_TEST (threshold_extremes_finite_and_monotonic)
{
    double last = -1.0e9;
    for (float thr : { -50.0f, -30.0f, -10.0f, 0.0f, 10.0f, 30.0f, 50.0f })
    {
        Rig<Plugin> rig;
        learnNoise (rig);
        rig.set (ids::threshold, thr);
        const auto nz = gauss (ofxtest::samples (3.0), -40.0, 21);
        const auto out = rig.run (nz).l;
        bool finite = true;
        for (float v : out)
            finite = finite && std::isfinite (v);
        OFX_CHECK (finite);
        const double red = lastRmsDb (nz, 1.0) - lastRmsDb (out, 1.0);
        std::printf ("    threshold %+5.1f dB: noise reduced by %.2f dB\n", (double) thr, red);
        OFX_CHECK (red >= last - 0.1); // higher threshold = at least as much reduction
        last = red;
    }
}

namespace
{
juce::MouseEvent mouseEvent (juce::Component& c, juce::Point<float> pos, int clicks = 1, bool dragged = false)
{
    const auto now = juce::Time::getCurrentTime();
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                             &c, &c, now, pos, now, clicks, dragged);
}

struct GestureCounter : juce::AudioProcessorParameter::Listener
{
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int, bool starting) override { (starting ? begins : ends)++; }
    int begins = 0, ends = 0;
};

void writeSnapshot (juce::AudioProcessorEditor& editor, const char* name)
{
    const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, 1.0f);
    OFX_CHECK (image.isValid());
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    if (dir.isNotEmpty())
    {
        const auto file = juce::File (dir).getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    }
}

Signal programme (int n)
{
    auto sig = gauss (n, -42.0, 3);
    const double fs = ofxtest::sampleRate();
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / fs, env = 0.5 + 0.5 * std::sin (2.0 * ofxtest::kTestPi * 1.5 * t);
        double v = 0.0;
        for (int h = 1; h <= 14; ++h)
            v += std::sin (2.0 * ofxtest::kTestPi * 140.0 * h * t) / (double) h;
        sig[(size_t) i] += (float) (0.08 * env * v);
    }
    return sig;
}
} // namespace

OFX_TEST (graph_line_and_reduction_curve_match_the_engine)
{
    Rig<Plugin> rig;
    learnNoise (rig);
    rig.set (ids::threshold, 6.0f);
    rig.set (ids::bandThreshold[2], 4.0f);
    rig.set (ids::bandReduction[3], -5.0f);
    rig.set (ids::hfShelfGain, 6.0f);
    rig.run (gauss (ofxtest::samples (1.0), -40.0, 4));
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& ed = dynamic_cast<BroadbandNoiseReducerEditor&> (*base);
    for (int i = 0; i < 3; ++i)
        ed.refresh();
    auto& view = ed.getGraph();
    OFX_CHECK (view.getSource() == 1);

    const auto& an = rig.proc.getAnalyzer();
    Shape shape;
    shape.prepare();
    shape.update (rig.proc.readSettings(), 2, ofxtest::sampleRate());
    const double fs = ofxtest::sampleRate(), N = frameSize (2);
    double worstLine = 0.0, worstRed = 0.0;
    int checked = 0;
    for (int p = 0; p < kPoints; ++p)
    {
        const double hz = graphFrequency (p);
        if (hz < 500.0 || hz > 0.45 * fs)
            continue;
        const int k = (int) std::lround (hz * N / fs);
        worstLine = std::max (worstLine, (double) std::abs (view.lineAt (p) - an.line[(size_t) p].load()));
        worstRed = std::max (worstRed, std::abs ((double) view.reductionAt (p) + 20.0 * std::log10 (shape.floorLin[(size_t) k])));
        ++checked;
    }
    std::printf ("    graph vs engine over %d points: line %.3f dB, reduction curve %.3f dB\n", checked, worstLine, worstRed);
    OFX_CHECK (checked > 50 && worstLine < 0.5 && worstRed < 0.3);

    // the line follows the Threshold knob at once, without audio
    const float before = view.lineAt (100);
    rig.set (ids::threshold, 16.0f);
    ed.refresh();
    OFX_CHECK (std::abs ((view.lineAt (100) - before) - 10.0f) < 1.0e-3f);
    // and the reduction curve follows Reduction
    const float redBefore = view.reductionAt (100);
    rig.set (ids::reduction, 40.0f);
    ed.refresh();
    OFX_CHECK (std::abs ((view.reductionAt (100) - redBefore) - 10.0f) < 1.0e-3f);
}

OFX_TEST (graph_marker_gestures)
{
    Rig<Plugin> rig;
    rig.set (ids::mode, (float) kManual);
    GestureCounter gestures;
    for (auto* prm : rig.proc.getParameters())
        prm->addListener (&gestures);
    std::unique_ptr<juce::AudioProcessorEditor> base (rig.proc.createEditor());
    auto& ed = dynamic_cast<BroadbandNoiseReducerEditor&> (*base);
    auto& view = ed.getGraph();
    view.setBounds (0, 0, 824, 208);

    const auto start = view.markerPosition (2);
    OFX_CHECK (view.markerAt (start) == 2);
    view.mouseDown (mouseEvent (view, start));
    OFX_CHECK (view.isDragging());
    const juce::Point<float> target { view.freqToX (3000.0), view.reductionToY (18.0) };
    view.mouseDrag (mouseEvent (view, { (start.x + target.x) * 0.5f, (start.y + target.y) * 0.5f }, 1, true));
    view.mouseDrag (mouseEvent (view, target, 1, true));
    view.mouseUp (mouseEvent (view, target));
    OFX_CHECK (! view.isDragging());
    OFX_CHECK (gestures.begins == 2 && gestures.ends == 2);
    OFX_CHECK (std::abs (rig.get (ids::bandFreq[2]) - 3000.0f) < 30.0f);
    const auto now = view.markerPosition (2);
    std::printf ("    marker 3 dragged to (%.1f, %.1f), target (%.1f, %.1f)\n", now.x, now.y, target.x, target.y);
    OFX_CHECK (now.getDistanceFrom (target) < 2.0f);

    // a band parameter changed from outside moves the marker
    rig.set (ids::bandReduction[2], 0.0f);
    rig.set (ids::bandFreq[2], 400.0f);
    view.refresh();
    OFX_CHECK (std::abs (view.markerPosition (2).x - view.freqToX (400.0)) < 0.01f);

    // double click: the band returns to its defaults, one gesture per parameter
    rig.set (ids::bandThreshold[2], 5.0f);
    gestures.begins = gestures.ends = 0;
    const auto at = view.markerPosition (2);
    view.mouseDown (mouseEvent (view, at));
    view.mouseUp (mouseEvent (view, at));
    view.mouseDoubleClick (mouseEvent (view, at, 2));
    OFX_CHECK (std::abs (rig.get (ids::bandFreq[2]) - 1500.0f) < 0.5f && std::abs (rig.get (ids::bandReduction[2])) < 0.01f
               && std::abs (rig.get (ids::bandThreshold[2])) < 0.01f);
    OFX_CHECK (gestures.begins == gestures.ends && gestures.begins == 5);

    // away from the markers nothing starts
    gestures.begins = gestures.ends = 0;
    view.mouseDown (mouseEvent (view, { 5.0f, 5.0f }));
    view.mouseUp (mouseEvent (view, { 5.0f, 5.0f }));
    OFX_CHECK (gestures.begins == 0 && gestures.ends == 0);
    for (auto* prm : rig.proc.getParameters())
        prm->removeListener (&gestures);
}

OFX_TEST (audio_identical_with_and_without_editor)
{
    const auto in = programme (ofxtest::samples (2.0));
    auto setup = [] (Rig<Plugin>& r) { r.set (ids::mode, (float) kAdaptive); r.set (ids::reduction, 24.0f); r.set (ids::threshold, 12.0f); };
    Rig<Plugin> plain, watched;
    setup (plain);
    setup (watched);
    const auto a = plain.run (in);
    std::unique_ptr<juce::AudioProcessorEditor> base (watched.proc.createEditor());
    auto& ed = dynamic_cast<BroadbandNoiseReducerEditor&> (*base);
    ed.refresh();
    const auto b = watched.run (in);
    ed.refresh();
    OFX_CHECK (a.l.size() == b.l.size() && a.l == b.l && a.r == b.r);
}

OFX_TEST (editor_snapshots_of_the_modes)
{
    auto& t = ofx::core::Translations::get();
    const auto sig = programme (ofxtest::samples (2.5));
    struct Case { const char* name; Mode mode; bool profile; };
    for (const auto& c : { Case { "simple", kSimple, true }, Case { "manual", kManual, true }, Case { "adaptive", kAdaptive, true },
                           Case { "dialogue", kDialogue, true }, Case { "nosource", kManual, false } })
    {
        Rig<Plugin> r;
        if (c.profile)
            learnNoise (r, -45.0);
        r.set (ids::mode, (float) c.mode);
        r.set (ids::reduction, 28.0f);
        r.set (ids::threshold, c.mode == kManual ? 12.0f : 4.0f);
        r.set (ids::amount, 60.0f);
        r.set (ids::deHiss, 1.0f);
        r.set (ids::hfShelfGain, 6.0f);
        r.set (ids::warmth, 30.0f);
        r.set (ids::bandReduction[1], 4.0f);
        r.set (ids::bandThreshold[3], 3.0f);
        r.set (ids::bandReduction[3], -6.0f);
        r.run (sig);
        for (auto language : { ofx::Language::English, ofx::Language::Italian })
        {
            t.setLanguage (language, false);
            std::unique_ptr<juce::AudioProcessorEditor> editor (r.proc.createEditor());
            auto& ed = dynamic_cast<BroadbandNoiseReducerEditor&> (*editor);
            for (int i = 0; i < 6; ++i)
                ed.refresh();
            auto& view = ed.getGraph();
            view.mouseMove (mouseEvent (view, { view.freqToX (3000.0), 100.0f }));
            writeSnapshot (*editor, (juce::String ("BroadbandNoiseReducer_") + c.name + (language == ofx::Language::Italian ? "_it.png" : "_en.png")).toRawUTF8());
        }
    }
    t.setLanguage (ofx::Language::English, false);
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::broadbandnoisereducer::BroadbandNoiseReducerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::broadbandnoisereducer::BroadbandNoiseReducerProcessor>(); }
