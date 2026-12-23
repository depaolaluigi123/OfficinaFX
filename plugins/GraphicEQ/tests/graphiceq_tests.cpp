#include <ofx/test/ProcessorTests.h>

#include <GraphicEQDsp.h>
#include <GraphicEQIds.h>
#include <GraphicEQProcessor.h>

#include <algorithm>
#include <cmath>

using namespace ofx::graphiceq;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = GraphicEQProcessor;
constexpr double kPi = 3.14159265358979323846;

int bandIndex (double hz)
{
    for (int b = 0; b < 30; ++b)
        if (std::abs (kCentres[b] - hz) < 0.01)
            return b;
    return 0;
}

void setBand (Rig<Plugin>& r, double hz, double gainDb, int set = 0)
{
    r.set (ids::band (bandIndex (hz), set), (float) gainDb);
}

double toneAmplitude (const Signal& s, double freq, size_t from)
{
    const double fs = ofxtest::sampleRate();
    double a = 0.0, b = 0.0;
    for (size_t i = from; i < s.size(); ++i)
    {
        const double w = 2.0 * kPi * freq * (double) i / fs;
        a += s[i] * std::sin (w);
        b += s[i] * std::cos (w);
    }
    return 2.0 * std::hypot (a, b) / (double) (s.size() - from);
}

double toneGainDb (Rig<Plugin>& rig, double freq, bool right = false, double seconds = 0.6)
{
    const int n = ofxtest::samples (seconds);
    const auto in = ofxtest::sine (n, freq, -20.0);
    const auto out = rig.run (in);
    const size_t from = (size_t) n - (size_t) ofxtest::samples (0.2);
    return ofxtest::toDb (toneAmplitude (right ? out.r : out.l, freq, from) / toneAmplitude (in, freq, from));
}

Settings readSettings (Rig<Plugin>& rig)
{
    Settings s;
    rig.proc.readSettings (s);
    return s;
}

/** Highest minus lowest response (dB) of one set between two frequencies. */
double ripple (const Settings& s, double fLo, double fHi)
{
    const double fs = ofxtest::sampleRate();
    double lo = 1.0e9, hi = -1.0e9;
    for (double f = fLo; f <= fHi * 1.0001; f *= 1.01)
    {
        const double r = responseDb (s, 0, fs, f);
        lo = std::min (lo, r);
        hi = std::max (hi, r);
    }
    return hi - lo;
}

/** Width (in octaves) of the region where the response is above half of its peak dB value. */
double halfGainWidthOctaves (const Settings& s, double centre)
{
    const double fs = ofxtest::sampleRate();
    const double peak = responseDb (s, 0, fs, centre);
    double lo = centre, hi = centre;
    while (lo > 10.0 && responseDb (s, 0, fs, lo) > 0.5 * peak)
        lo /= 1.005;
    while (hi < 0.45 * fs && responseDb (s, 0, fs, hi) > 0.5 * peak)
        hi *= 1.005;
    return std::log2 (hi / lo);
}
} // namespace

OFX_TEST (flat_is_a_null)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::noise (ofxtest::samples (0.4), 0.7f, 17);
    const auto out = rig.run (in);
    bool same = true;
    for (size_t i = 0; i < in.size(); ++i)
        same = same && ofxtest::sampleNear (out.l[i], in[i]) && ofxtest::sampleNear (out.r[i], in[i]);
    OFX_CHECK (same && "flat settings must give the input");

    // every link mode, every q mode
    for (int link = 0; link < 3; ++link)
        for (int qm = 0; qm < 2; ++qm)
        {
            Rig<Plugin> r2;
            r2.set (ids::linkMode, (float) link);
            r2.set (ids::qMode, (float) qm);
            const auto o = r2.run (in);
            bool ok = true;
            for (size_t i = 0; i < in.size(); ++i)
                ok = ok && ofxtest::sampleNear (o.l[i], in[i]) && ofxtest::sampleNear (o.r[i], in[i]);
            OFX_CHECK (ok);
        }
}

OFX_TEST (band_matches_analytic_response)
{
    Rig<Plugin> rig;
    rig.set (ids::qMode, (float) kConstantQ);
    rig.set (ids::q, 2.0f);
    setBand (rig, 1000.0, 12.0);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), 12.0, 0.1);
    const auto s = readSettings (rig);
    for (double f : { 100.0, 500.0, 800.0, 1250.0, 2000.0, 8000.0 })
        OFX_CHECK_NEAR (toneGainDb (rig, f), responseDb (s, 0, ofxtest::sampleRate(), f), 0.1);
}

OFX_TEST (adjacent_bands_ripple_proportional)
{
    Rig<Plugin> rig;
    rig.set (ids::qMode, (float) kProportionalQ);
    setBand (rig, 1000.0, 6.0);
    setBand (rig, 1250.0, 6.0);
    const auto s = readSettings (rig);
    OFX_CHECK (ripple (s, 1000.0, 1250.0) <= 2.0);
    // measured through the processor at the two centres and in the middle
    const double mid = std::sqrt (1000.0 * 1250.0);
    const double a = toneGainDb (rig, 1000.0), b = toneGainDb (rig, mid), c = toneGainDb (rig, 1250.0);
    OFX_CHECK (std::max ({ a, b, c }) - std::min ({ a, b, c }) <= 2.0);

    // every pair of adjacent bands at +6 dB, including 16 kHz / 20 kHz at 44.1 kHz
    for (int b2 = 0; b2 < 29; ++b2)
    {
        Rig<Plugin> pair;
        pair.set (ids::band (b2, 0), 6.0f);
        pair.set (ids::band (b2 + 1, 0), 6.0f);
        const double rp = ripple (readSettings (pair), kCentres[b2], kCentres[b2 + 1]);
        OFX_CHECK (rp <= 2.0);
        if (rp > 2.0)
            std::printf ("    pair ripple %.2f dB at %.0f Hz\n", rp, kCentres[b2]);
    }

    // a full row of bands at +6 dB: the sum must be smooth between centres (below 8 kHz; above that the
    // sum of the many overlapping upper bands near Nyquist is not a fair measurement at 44.1 kHz)
    Rig<Plugin> all;
    for (int b2 = 0; b2 < 30; ++b2)
        all.set (ids::band (b2, 0), 6.0f);
    const auto sa = readSettings (all);
    for (int b2 = 2; b2 < bandIndex (8000.0); ++b2)
    {
        const double rp = ripple (sa, kCentres[b2], kCentres[b2 + 1]);
        OFX_CHECK (rp <= 2.0);
        if (rp > 2.0)
            std::printf ("    ripple %.2f dB between %.0f and %.0f Hz\n", rp, kCentres[b2], kCentres[b2 + 1]);
    }
}

OFX_TEST (proportional_q_narrows_with_gain)
{
    Rig<Plugin> rig;
    rig.set (ids::qMode, (float) kProportionalQ);
    setBand (rig, 1000.0, 4.0);
    const double narrow4 = halfGainWidthOctaves (readSettings (rig), 1000.0);
    setBand (rig, 1000.0, 12.0);
    const double narrow12 = halfGainWidthOctaves (readSettings (rig), 1000.0);
    OFX_CHECK (narrow12 < narrow4);

    rig.set (ids::qMode, (float) kConstantQ);
    setBand (rig, 1000.0, 4.0);
    const double c4 = halfGainWidthOctaves (readSettings (rig), 1000.0);
    setBand (rig, 1000.0, 12.0);
    const double c12 = halfGainWidthOctaves (readSettings (rig), 1000.0);
    OFX_CHECK_NEAR (c4, c12, 0.1 * c4);
}

OFX_TEST (link_modes_route_the_sets)
{
    // Linked: the second set is ignored
    Rig<Plugin> linked;
    setBand (linked, 1000.0, 8.0, 0);
    setBand (linked, 1000.0, -8.0, 1);
    OFX_CHECK_NEAR (toneGainDb (linked, 1000.0, false), 8.0, 0.15);
    OFX_CHECK_NEAR (toneGainDb (linked, 1000.0, true), 8.0, 0.15);

    // L/R: set 0 drives left, set 1 right
    Rig<Plugin> lr;
    lr.set (ids::linkMode, (float) kLeftRight);
    setBand (lr, 1000.0, 8.0, 0);
    setBand (lr, 1000.0, -6.0, 1);
    OFX_CHECK_NEAR (toneGainDb (lr, 1000.0, false), 8.0, 0.15);
    OFX_CHECK_NEAR (toneGainDb (lr, 1000.0, true), -6.0, 0.15);

    // M/S: a band on the side set leaves a mono signal untouched, and boosts a pure side signal
    Rig<Plugin> ms;
    ms.set (ids::linkMode, (float) kMidSide);
    setBand (ms, 1000.0, 10.0, 1);
    OFX_CHECK_NEAR (toneGainDb (ms, 1000.0, false), 0.0, 0.01);
    const auto l = ofxtest::sine (ofxtest::samples (0.6), 1000.0, -20.0);
    Signal r (l.size());
    for (size_t i = 0; i < l.size(); ++i)
        r[i] = -l[i];
    const auto o = ms.run (l, r);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (o.l, 0.1) - ofxtest::peakDbTail (l, 0.1), 10.0, 0.2);
}

OFX_TEST (range_scale_and_output_gain)
{
    Rig<Plugin> rig;
    setBand (rig, 1000.0, 18.0);
    rig.set (ids::qMode, (float) kConstantQ);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), 12.0, 0.15); // limited by the 12 dB range
    rig.set (ids::range, 1.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), 18.0, 0.15);
    rig.set (ids::scale, 50.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), 9.0, 0.15);
    rig.set (ids::scale, -100.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), -18.0, 0.15);
    rig.set (ids::scale, 100.0f);
    rig.set (ids::outGain, -6.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 1000.0), 12.0, 0.15);
}

OFX_TEST (all_ranges_reach_their_limit)
{
    for (int i = 0; i < kNumRanges; ++i)
    {
        Rig<Plugin> rig;
        rig.set (ids::range, (float) i);
        rig.set (ids::qMode, (float) kConstantQ);
        for (double sign : { 1.0, -1.0 })
        {
            setBand (rig, 1000.0, sign * 48.0);
            const auto in = ofxtest::sine (ofxtest::samples (0.8), 1000.0, -50.0); // far from the output limiter
            const auto out = rig.run (in);
            const size_t from = in.size() - (size_t) ofxtest::samples (0.2);
            OFX_CHECK_NEAR (ofxtest::toDb (toneAmplitude (out.l, 1000.0, from) / toneAmplitude (in, 1000.0, from)),
                            sign * kRangesDb[i], 0.5); // EqKit fits the analog curve within 0.5 dB
        }
    }
}

OFX_TEST (band_counts_have_rising_defaults_and_no_holes)
{
    for (int i = 0; i < kNumCounts; ++i)
    {
        const int n = kCounts[i];
        for (int b = 1; b < n; ++b)
            OFX_CHECK (defaultFrequency (n, b) > defaultFrequency (n, b - 1));
        OFX_CHECK (defaultFrequency (n, 0) >= 20.0 && defaultFrequency (n, n - 1) <= 20000.0);

        // two neighbours at +6 dB must join: no hole deeper than 2 dB between their centres
        for (int b = 0; b + 1 < n; ++b)
        {
            Rig<Plugin> rig;
            rig.set (ids::bands, (float) i);
            rig.set (ids::band (b, 0), 6.0f);
            rig.set (ids::band (b + 1, 0), 6.0f);
            const double rp = ripple (readSettings (rig), defaultFrequency (n, b), defaultFrequency (n, b + 1));
            OFX_CHECK (rp <= 2.0);
            if (rp > 2.0)
                std::printf ("    %d bands: ripple %.2f dB above %.0f Hz\n", n, rp, defaultFrequency (n, b));
        }
    }
    OFX_CHECK (qScale (30) == 1.0);
}

OFX_TEST (fewer_bands_play_at_their_frequencies)
{
    Rig<Plugin> rig;
    rig.set (ids::bands, 0.0f); // 4 bands: 80, 400, 2000, 10000 Hz
    rig.set (ids::band (2, 0), 9.0f);
    rig.set (ids::band (10, 0), 12.0f); // beyond the count: ignored
    OFX_CHECK_NEAR (toneGainDb (rig, 2000.0), 9.0, 0.1);
    const auto s = readSettings (rig);
    OFX_CHECK (s.bands == 4);
    for (double f : { 100.0, 250.0, 1000.0, 5000.0 })
        OFX_CHECK_NEAR (toneGainDb (rig, f), responseDb (s, 0, ofxtest::sampleRate(), f), 0.1);

    // moving the band moves the gain
    rig.set (ids::freq (2), 700.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 700.0), 9.0, 0.1);
    rig.proc.resetFrequencies();
    OFX_CHECK_NEAR (readSettings (rig).freq[2], 2000.0, 0.01);
}

OFX_TEST (changing_the_count_keeps_the_curve)
{
    Rig<Plugin> rig;
    for (int b = 0; b < 30; ++b) // straight tilt: +6 dB at 25 Hz ... -6 dB at 20 kHz
        rig.set (ids::band (b, 0), (float) (6.0 - 12.0 * std::log (kCentres[b] / 25.0) / std::log (800.0)));
    rig.set (ids::freq (3), 55.0f);
    for (int index : { 5, 0, 11 }) // 10, 4, 31 bands
    {
        rig.proc.changeBandCount (index);
        const auto s = readSettings (rig);
        OFX_CHECK (s.bands == kCounts[index]);
        for (int b = 0; b < s.bands; ++b)
        {
            OFX_CHECK_NEAR (s.freq[b], defaultFrequency (s.bands, b), 0.01);
            if (index == 5) // further on the ends are flat beyond the outermost old band
                OFX_CHECK_NEAR (s.gain[0][b], 6.0 - 12.0 * std::log (s.freq[b] / 25.0) / std::log (800.0), 0.25);
        }
    }
}

OFX_TEST (state_from_before_the_band_count_is_unchanged)
{
    Rig<Plugin> a;
    setBand (a, 1000.0, 15.0);
    a.set (ids::range, 1.0f);
    juce::MemoryBlock block;
    a.proc.getStateInformation (block);
    auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), (int) block.getSize());
    OFX_CHECK (xml != nullptr);
    for (int i = xml->getNumChildElements(); --i >= 0;)
    {
        auto* e = xml->getChildElement (i);
        const auto id = e->getStringAttribute ("id");
        if (id == ids::bands || id.startsWith ("freq") || id == "band31" || id == "bandR31")
            xml->removeChildElement (e, true);
    }
    juce::AudioProcessor::copyXmlToBinary (*xml, block);

    Rig<Plugin> b;
    b.set (ids::bands, 0.0f);
    b.set (ids::freq (0), 500.0f);
    b.proc.setStateInformation (block.getData(), (int) block.getSize());
    const auto s = readSettings (b);
    OFX_CHECK (s.bands == 30 && s.rangeDb == 18);
    for (int k = 0; k < 30; ++k)
        OFX_CHECK_NEAR (s.freq[k], kCentres[k], 0.01);
    OFX_CHECK_NEAR (toneGainDb (b, 1000.0), 15.0, 0.15);
}

OFX_TEST (frequency_and_count_changes_are_click_free)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::sine (ofxtest::samples (0.2), 440.0, -20.0);
    rig.set (ids::bands, 5.0f);
    rig.set (ids::band (4, 0), 12.0f);
    rig.run (in);
    double maxStep = 0.0;
    auto measure = [&]
    {
        const auto out = rig.run (in);
        for (size_t i = 1; i < out.l.size(); ++i)
            maxStep = std::max (maxStep, (double) std::abs (out.l[i] - out.l[i - 1]));
    };
    rig.set (ids::freq (4), 440.0f);
    measure();
    rig.set (ids::freq (4), 6000.0f);
    measure();
    rig.set (ids::bands, 0.0f);
    measure();
    OFX_CHECK (maxStep < 0.4);
}

OFX_TEST (flatten_clears_all_bands)
{
    Rig<Plugin> rig;
    setBand (rig, 250.0, 5.0, 0);
    setBand (rig, 4000.0, -7.0, 1);
    rig.set (ids::flatten, 1.0f);
    rig.proc.finishPendingFlatten();
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::band (bandIndex (250.0), 0)), 0.0));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::band (bandIndex (4000.0), 1)), 0.0));
    OFX_CHECK (rig.get (ids::flatten) < 0.5f);
    const auto in = ofxtest::noise (ofxtest::samples (0.5), 0.5f, 3);
    const auto out = rig.run (in);
    bool same = true;
    for (size_t i = (size_t) ofxtest::samples (0.3); i < in.size(); ++i)
        same = same && std::abs (out.l[i] - in[i]) < 1.0e-6f;
    OFX_CHECK (same);
}

OFX_TEST (high_pass_and_low_pass)
{
    Rig<Plugin> rig;
    rig.set (ids::hpf, 100.0f);
    OFX_CHECK_NEAR (toneGainDb (rig, 100.0), -3.0, 0.5);
    OFX_CHECK (toneGainDb (rig, 25.0) < -20.0);
    OFX_CHECK_NEAR (toneGainDb (rig, 2000.0), 0.0, 0.1);
    Rig<Plugin> lp;
    lp.set (ids::lpf, 5000.0f);
    OFX_CHECK_NEAR (toneGainDb (lp, 5000.0), -3.0, 0.5);
    OFX_CHECK (toneGainDb (lp, 20000.0) < -20.0);
    OFX_CHECK_NEAR (toneGainDb (lp, 500.0), 0.0, 0.1);
}

OFX_TEST (parameter_changes_are_click_free)
{
    Rig<Plugin> rig;
    const auto in = ofxtest::sine (ofxtest::samples (0.2), 440.0, -20.0);
    rig.run (in);
    setBand (rig, 440.0, 12.0);
    const auto out = rig.run (in);
    double maxStep = 0.0;
    for (size_t i = 1; i < out.l.size(); ++i)
        maxStep = std::max (maxStep, (double) std::abs (out.l[i] - out.l[i - 1]));
    OFX_CHECK (maxStep < 0.4);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (mono_switch_with_bands)
{
    ofxtest::checkMonoSwitch<Plugin> ("mono",
                                      [] (Rig<Plugin>& r)
                                      {
                                          r.set (ids::linkMode, (float) kMidSide);
                                          setBand (r, 1000.0, 6.0, 0);
                                          setBand (r, 2000.0, 6.0, 1);
                                      });
}
OFX_TEST (latency_is_zero)
{
    Rig<Plugin> rig;
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
    ofxtest::checkLatencyMatchesImpulse<Plugin>();
}
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }
OFX_TEST (editor_renders_every_band_count)
{
    const auto dir = juce::SystemStats::getEnvironmentVariable ("OFX_SNAPSHOT_DIR", {});
    for (int i = 0; i < kNumCounts; ++i)
    {
        Rig<Plugin> rig;
        rig.set (ids::bands, (float) i);
        rig.set (ids::range, (float) (i % kNumRanges));
        rig.set (ids::band (1, 0), 9.0f);
        rig.set (ids::band (2, 0), -5.5f);
        const auto image = ofxtest::renderEditor (rig);
        OFX_CHECK (image.isValid());
        if (dir.isEmpty())
            continue;
        const auto file = juce::File (dir).getChildFile ("GraphicEQ_" + juce::String (kCounts[i]) + ".png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        if (stream.openedOk())
            juce::PNGImageFormat().writeImageToStream (image, stream);
    }
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::graphiceq::GraphicEQProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::graphiceq::GraphicEQProcessor>(); }
