// Tests of Officina Tremolo Vibrato Pan (see plugins/TremoloVibratoPan/SPEC.md); run at 44.1 and 96 kHz by CTest.
#include <ofx/test/ProcessorTests.h>

#include <TremoloVibratoPanEngine.h>
#include <TremoloVibratoPanIds.h>
#include <TremoloVibratoPanProcessor.h>

#include <cmath>

using namespace ofx::tremolovibratopan;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;

namespace
{
using Rig = ofxtest::Rig<TremoloVibratoPanProcessor>;

struct MockPlayHead : juce::AudioPlayHead
{
    // Like a host: the position advances by one block (480 samples) every time it is read.
    double bpm = 120.0;
    mutable double ppq = 0.0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition (ppq);
        info.setIsPlaying (playing);
        info.setTimeSignature (TimeSignature { 4, 4 });
        if (playing)
            ppq += 480.0 / sampleRate() * bpm / 60.0;
        return info;
    }
};

std::vector<double> envelope (const Signal& s, size_t from, size_t hop)
{
    std::vector<double> env;
    for (size_t i = from; i + hop <= s.size(); i += hop)
        env.push_back (ofxtest::rmsLinear (s, i, i + hop));
    return env;
}

double envelopePeriod (const Signal& s, size_t from, size_t hop, double minLag, double maxLag)
{
    auto env = envelope (s, from, hop);
    double mean = 0.0;
    for (double v : env)
        mean += v;
    mean /= (double) env.size();
    for (double& v : env)
        v -= mean;
    double best = -1.0e30, bestLag = 0.0;
    for (size_t lag = (size_t) (minLag * sampleRate() / (double) hop); lag <= (size_t) (maxLag * sampleRate() / (double) hop); ++lag)
    {
        double acc = 0.0;
        for (size_t i = 0; i + lag < env.size(); ++i)
            acc += env[i] * env[i + lag];
        acc /= (double) (env.size() - lag);
        if (acc > best)
        {
            best = acc;
            bestLag = (double) lag * (double) hop / sampleRate();
        }
    }
    return bestLag;
}

/** Instantaneous frequency (Hz) from the spacing of interpolated positive-going zero crossings, averaged over 4 cycles. */
std::vector<double> instantFrequencies (const Signal& s, size_t from)
{
    std::vector<double> crossings;
    for (size_t i = from + 1; i < s.size(); ++i)
        if (s[i - 1] < 0.0f && s[i] >= 0.0f)
            crossings.push_back ((double) (i - 1) + (double) (-s[i - 1]) / (double) (s[i] - s[i - 1]));
    std::vector<double> freqs;
    for (size_t k = 4; k < crossings.size(); ++k)
        freqs.push_back (4.0 * sampleRate() / (crossings[k] - crossings[k - 4]));
    return freqs;
}

void amOnly (Rig& rig, float rate, float depth)
{
    rig.set (ids::amOn, 1.0f);
    rig.set (ids::amDepth, depth);
    rig.set (ids::rate, rate);
    rig.set (ids::waveform, (float) kSine);
    rig.set (ids::mix, 100.0f);
}
} // namespace

OFX_TEST (t01_am_envelope_period_follows_the_rate)
{
    for (float rate : { 2.0f, 5.0f })
    {
        Rig rig;
        amOnly (rig, rate, 100.0f);
        const auto out = rig.run (ofxtest::sine (samples (6.0), 1000.0, -6.0), 480);
        const double expected = 1.0 / rate;
        OFX_CHECK_NEAR (envelopePeriod (out.l, (size_t) samples (0.2), (size_t) (0.002 * sampleRate()), expected * 0.5, expected * 1.6),
                        expected, expected * 0.02);
        // 100 % depth: the envelope falls to silence
        const auto env = envelope (out.l, (size_t) samples (0.2), (size_t) (0.002 * sampleRate()));
        double lo = 1.0e9, hi = 0.0;
        for (double v : env)
        {
            lo = std::min (lo, v);
            hi = std::max (hi, v);
        }
        OFX_CHECK (lo < 0.02 * hi);
    }
}

OFX_TEST (t02_am_depth_and_phase)
{
    auto peakToTrough = [] (float depth)
    {
        Rig rig;
        amOnly (rig, 3.0f, depth);
        const auto out = rig.run (ofxtest::sine (samples (4.0), 1000.0, -6.0), 480);
        const auto env = envelope (out.l, (size_t) samples (0.3), (size_t) (0.002 * sampleRate()));
        double lo = 1.0e9, hi = 0.0;
        for (double v : env)
        {
            lo = std::min (lo, v);
            hi = std::max (hi, v);
        }
        return 20.0 * std::log10 (hi / lo);
    };
    OFX_CHECK_NEAR (peakToTrough (50.0f), 6.02, 0.4); // gain between 1 and 0.5
    OFX_CHECK_NEAR (peakToTrough (0.0f), 0.0, 0.2);

    // phase: with a 2 Hz sine the LFO peaks at 0.125 s, so the gain is 1 there, and 0 for a 180 degree phase
    auto levelAtQuarter = [] (float phase)
    {
        Rig rig;
        amOnly (rig, 2.0f, 100.0f);
        rig.set (ids::amPhase, phase);
        const auto out = rig.run (ofxtest::sine (samples (1.0), 1000.0, -6.0), 480);
        const size_t centre = (size_t) samples (0.125);
        return ofxtest::rmsLinear (out.l, centre - 200, centre + 200);
    };
    OFX_CHECK (levelAtQuarter (0.0f) > 0.9 * 0.5 * 0.7071);
    OFX_CHECK (levelAtQuarter (180.0f) < 0.05 * 0.5 * 0.7071);
}

OFX_TEST (t03_fm_deviation_matches_the_depth_in_cents)
{
    for (float cents : { 50.0f, 120.0f })
    {
        Rig rig;
        rig.set (ids::amOn, 0.0f);
        rig.set (ids::fmOn, 1.0f);
        rig.set (ids::fmDepth, cents);
        rig.set (ids::rate, 5.0f);
        rig.set (ids::waveform, (float) kSine);
        rig.set (ids::mix, 100.0f);
        const auto out = rig.run (ofxtest::sine (samples (3.0), 1000.0, -6.0), 480);
        const auto freqs = instantFrequencies (out.l, (size_t) samples (0.6));
        OFX_CHECK (freqs.size() > 100);
        double lo = 1.0e9, hi = 0.0;
        for (double f : freqs)
        {
            lo = std::min (lo, f);
            hi = std::max (hi, f);
        }
        const double deviation = 600.0 * std::log2 (hi / lo); // half of the peak-to-peak spread, in cents
        OFX_CHECK_NEAR (deviation, (double) cents, 0.05 * cents);
        // centred on the original pitch
        OFX_CHECK_NEAR (1200.0 * std::log2 (std::sqrt (hi * lo) / 1000.0), 0.0, 3.0);
    }
}

OFX_TEST (t04_fm_latency_is_reported_only_while_fm_is_on)
{
    Rig rig;
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
    rig.set (ids::fmOn, 1.0f);
    const int expected = Engine::fmLatencySamples (sampleRate());
    OFX_CHECK (rig.proc.getLatencySamples() == expected);
    rig.set (ids::amOn, 0.0f);
    rig.set (ids::fmDepth, 0.0f);
    rig.set (ids::mix, 100.0f);
    const auto out = rig.run (ofxtest::impulse (samples (0.2), 0, 1.0f), 480);
    OFX_CHECK (ofxtest::peakLinear (out.l, (size_t) expected - 3, (size_t) expected + 4) > 0.9);
    OFX_CHECK (ofxtest::peakLinear (out.l, 0, (size_t) expected - 8) < 0.02);
    rig.set (ids::fmOn, 0.0f);
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
}

OFX_TEST (t05_pan_centre_and_sweep)
{
    // static offset: the balance law
    {
        Rig rig;
        rig.set (ids::amOn, 0.0f);
        rig.set (ids::panOn, 1.0f);
        rig.set (ids::panRange, 0.0f);
        rig.set (ids::panCenter, 50.0f);
        rig.set (ids::mix, 100.0f);
        const auto out = rig.run (ofxtest::sine (samples (0.5), 500.0, -10.0), 480);
        double gl, gr;
        util::panGains (0.5, gl, gr);
        const double ratio = ofxtest::rmsLinear (out.r, samples (0.2), samples (0.5)) / ofxtest::rmsLinear (out.l, samples (0.2), samples (0.5));
        OFX_CHECK_NEAR (ratio, gr / gl, 0.02 * gr / gl);
    }
    // full range at 1 Hz: the left channel is silent a quarter cycle in, the right one three quarters in
    {
        Rig rig;
        rig.set (ids::amOn, 0.0f);
        rig.set (ids::panOn, 1.0f);
        rig.set (ids::panRange, 100.0f);
        rig.set (ids::rate, 1.0f);
        rig.set (ids::mix, 100.0f);
        const auto out = rig.run (ofxtest::sine (samples (2.0), 500.0, -10.0), 480);
        const size_t q1 = (size_t) samples (0.25), q3 = (size_t) samples (0.75);
        const double ref = 0.3162 * 0.7071;
        OFX_CHECK (ofxtest::rmsLinear (out.l, q1 - 200, q1 + 200) < 0.05 * ref);
        OFX_CHECK (ofxtest::rmsLinear (out.r, q1 - 200, q1 + 200) > 1.3 * ref);
        OFX_CHECK (ofxtest::rmsLinear (out.r, q3 - 200, q3 + 200) < 0.05 * ref);
        OFX_CHECK (ofxtest::rmsLinear (out.l, q3 - 200, q3 + 200) > 1.3 * ref);
    }
}

OFX_TEST (t06_x_factor_scales_the_pan_rate)
{
    for (float x : { 2.0f, 0.5f })
    {
        Rig rig;
        rig.set (ids::amOn, 0.0f);
        rig.set (ids::panOn, 1.0f);
        rig.set (ids::panRange, 100.0f);
        rig.set (ids::rate, 2.0f);
        rig.set (ids::xFactor, x);
        rig.set (ids::mix, 100.0f);
        const auto out = rig.run (ofxtest::sine (samples (8.0), 500.0, -10.0), 480);
        const double expected = 1.0 / (2.0 * x);
        OFX_CHECK_NEAR (envelopePeriod (out.l, (size_t) samples (0.2), (size_t) (0.002 * sampleRate()), expected * 0.5, expected * 1.6),
                        expected, expected * 0.03);
    }
}

OFX_TEST (t07_sync_follows_host_tempo)
{
    for (double bpm : { 120.0, 75.0 })
    {
        MockPlayHead head;
        head.bpm = bpm;
        Rig rig;
        rig.proc.setPlayHead (&head);
        amOnly (rig, 1.0f, 100.0f);
        rig.set (ids::sync, 13.0f); // 1/4 note
        const auto out = rig.run (ofxtest::sine (samples (8.0), 1000.0, -10.0), 480);
        const double expected = 60.0 / bpm;
        OFX_CHECK_NEAR (envelopePeriod (out.l, (size_t) samples (0.3), (size_t) (0.002 * sampleRate()), expected * 0.5, expected * 1.6),
                        expected, expected * 0.03);
        rig.proc.setPlayHead (nullptr);
    }
}

OFX_TEST (t08_mix_zero_passes_the_input)
{
    Rig rig;
    rig.set (ids::amDepth, 100.0f);
    rig.set (ids::panOn, 1.0f);
    rig.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (samples (0.5), 0.5f, 3);
    const auto out = rig.run (in, 480);
    OFX_CHECK (ofxtest::nullDb (out.l, in) < -90.0);
}

OFX_TEST (t09_every_waveform_stays_bounded)
{
    for (int wave = 0; wave < 6; ++wave)
    {
        Rig rig;
        rig.set (ids::waveform, (float) wave);
        rig.set (ids::amDepth, 100.0f);
        rig.set (ids::fmOn, 1.0f);
        rig.set (ids::fmDepth, 400.0f);
        rig.set (ids::panOn, 1.0f);
        rig.set (ids::panRange, 100.0f);
        rig.set (ids::rate, 0.05f + (float) wave * 5.0f);
        rig.set (ids::gain, 12.0f);
        const auto out = rig.run (ofxtest::noise (samples (6.0), 1.0f, 4), 480);
        OFX_CHECK (ofxtest::isBounded (out.l, 30.0f) && ofxtest::isBounded (out.r, 30.0f));
    }
}

OFX_TEST (t10_parameter_ids_from_the_spec)
{
    Rig rig;
    for (auto* n : { "rate", "sync", "waveform", "amOn", "amDepth", "amPhase", "fmOn", "fmDepth", "fmPhase", "panOn",
                     "panRange", "panCenter", "xFactor", "mix", "gain", "mono", "bypass" })
        OFX_CHECK (rig.proc.getState().getParameter (n) != nullptr);
}

OFX_TEST (t11_factory_presets)
{
    Rig rig;
    OFX_CHECK (rig.proc.getPresets().getNumFactory() >= 4 && rig.proc.getPresets().getNumFactory() <= 8);
    OFX_CHECK (rig.proc.getPresets().getAllNames()[0] == "Default");
    ofxtest::checkPresetsProcess<TremoloVibratoPanProcessor>();
}

// shared one-line checks
OFX_TEST (s01_fuzz) { ofxtest::checkFuzz<TremoloVibratoPanProcessor>(); }
OFX_TEST (s02_state) { ofxtest::checkStateRoundTrip<TremoloVibratoPanProcessor>(); }
OFX_TEST (s03_mono) { ofxtest::checkMonoSwitch<TremoloVibratoPanProcessor>(); }
OFX_TEST (s04_bypass) { ofxtest::checkBypass<TremoloVibratoPanProcessor>(); }
OFX_TEST (s05_latency)
{
    ofxtest::checkLatencyMatchesImpulse<TremoloVibratoPanProcessor> ([] (Rig& rig) { rig.set (ids::amOn, 0.0f); });
}
OFX_TEST (s06_translations)
{
    ofxtest::checkTranslations<TremoloVibratoPanProcessor>();
    auto& t = ofx::core::Translations::get();
    t.setLanguage (ofx::Language::Italian, false);
    OFX_CHECK (ofx::tr ("k.xFactor") == "Vel. pan x");
    t.setLanguage (ofx::Language::English, false);
}
OFX_TEST (s07_parameter_text) { ofxtest::checkParameterText<TremoloVibratoPanProcessor>(); }
OFX_TEST (s08_editor) { ofxtest::checkEditorRenders<TremoloVibratoPanProcessor>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::tremolovibratopan::TremoloVibratoPanProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::tremolovibratopan::TremoloVibratoPanProcessor>(); }
