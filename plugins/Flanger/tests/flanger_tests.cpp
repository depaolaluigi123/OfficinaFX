// Tests of Officina Flanger (see plugins/Flanger/SPEC.md); run at 44.1 and 96 kHz by CTest.
#include <ofx/test/ProcessorTests.h>

#include <FlangerIds.h>
#include <FlangerProcessor.h>

#include <cmath>

using namespace ofx::flanger;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;

namespace
{
using Rig = ofxtest::Rig<FlangerProcessor>;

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

/** Fixed comb: no sweep, no feedback, mix 50 %. */
void fixedComb (Rig& rig, float delayMs)
{
    rig.set (ids::delay, delayMs);
    rig.set (ids::depth, 0.0f);
    rig.set (ids::feedback, 0.0f);
    rig.set (ids::mix, 50.0f);
    rig.set (ids::stereo, 0.0f);
}

double gainDbAt (Rig& rig, double hz)
{
    const auto out = rig.run (ofxtest::sine (samples (0.6), hz, -12.0), 480);
    return ofxtest::peakDbTail (out.l, 0.1) + 12.0;
}

double envelopePeriod (const Signal& s, size_t from, size_t hop, double minLag, double maxLag)
{
    std::vector<double> env;
    for (size_t i = from; i + hop <= s.size(); i += hop)
        env.push_back (ofxtest::rmsLinear (s, i, i + hop));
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
} // namespace

OFX_TEST (t01_comb_notches_at_the_expected_frequencies)
{
    // delay 1 ms, mix 50 %: |H| = |cos(pi f d)|, notches at odd multiples of 1/(2 d) = 500, 1500 Hz
    for (double d : { 1.0, 2.0 })
    {
        const double first = 500.0 / d;
        Rig rig;
        fixedComb (rig, (float) d);
        OFX_CHECK (gainDbAt (rig, first) < -30.0);
        OFX_CHECK (gainDbAt (rig, 3.0 * first) < -30.0);
        OFX_CHECK_NEAR (gainDbAt (rig, 2.0 * first), 0.0, 0.3);
        OFX_CHECK_NEAR (gainDbAt (rig, 4.0 * first), 0.0, 0.3);

        Rig inv; // inverted mix: the notches move to the even multiples
        fixedComb (inv, (float) d);
        inv.set (ids::invertMix, 1.0f);
        OFX_CHECK (gainDbAt (inv, 2.0 * first) < -30.0);
        OFX_CHECK_NEAR (gainDbAt (inv, first), 0.0, 0.3);
    }

    // positive feedback sharpens the peaks: |H| = 0.5 + 0.5 / (1 - fb) at the peak (3.52 dB for fb = 0.5)
    Rig fb;
    fixedComb (fb, 1.0f);
    fb.set (ids::feedback, 50.0f);
    OFX_CHECK_NEAR (gainDbAt (fb, 1000.0), 20.0 * std::log10 (1.5), 0.4);
    // negative feedback does the same on the notch frequencies
    Rig neg;
    fixedComb (neg, 1.0f);
    neg.set (ids::feedback, -50.0f);
    OFX_CHECK_NEAR (gainDbAt (neg, 500.0), 20.0 * std::log10 (0.5), 0.4); // 0.5 + 0.5 * (-2)
}

OFX_TEST (t02_feedback_extremes_stay_bounded)
{
    for (float fb : { 99.0f, -99.0f })
        for (int wave = 0; wave < 4; ++wave)
        {
            Rig rig;
            rig.set (ids::delay, 3.0f);
            rig.set (ids::depth, 100.0f);
            rig.set (ids::rate, 3.0f);
            rig.set (ids::waveform, (float) wave);
            rig.set (ids::feedback, fb);
            rig.set (ids::feedbackR, fb);
            rig.set (ids::independentLR, wave % 2 == 0 ? 0.0f : 1.0f);
            rig.set (ids::mix, 100.0f);
            rig.set (ids::gain, 12.0f);
            auto in = ofxtest::noise (samples (8.0), 1.0f, 5);
            const auto sine = ofxtest::sine (samples (4.0), 333.0, 0.0);
            std::copy (sine.begin(), sine.end(), in.begin() + samples (2.0));
            const auto out = rig.run (in, 480);
            OFX_CHECK (ofxtest::isBounded (out.l, 20.0f) && ofxtest::isBounded (out.r, 20.0f));
        }
}

OFX_TEST (t03_through_zero_delays_the_dry_by_the_centre)
{
    Rig rig;
    fixedComb (rig, 10.0f);
    rig.set (ids::tapeMode, 1.0f); // dry and wet both at 10 ms and mix 50 %: a plain delayed copy
    const auto in = ofxtest::sine (samples (0.5), 300.0, -6.0);
    const auto out = rig.run (in, 480);
    const size_t d = (size_t) std::lround (0.010 * sampleRate());
    double maxDiff = 0.0;
    for (size_t i = d + 50; i < in.size(); ++i)
        maxDiff = std::max (maxDiff, (double) std::abs (out.l[i] - in[i - d]));
    OFX_CHECK (maxDiff < 1.0e-3);

    // with the mix inverted the sweep crosses zero: the output nulls when the wet delay equals the centre
    Rig inv;
    fixedComb (inv, 10.0f);
    inv.set (ids::tapeMode, 1.0f);
    inv.set (ids::invertMix, 1.0f);
    const auto out2 = inv.run (in, 480);
    OFX_CHECK (ofxtest::peakLinear (out2.l, d + 50, out2.l.size()) < 1.0e-3);
}

OFX_TEST (t04_stop_freezes_the_sweep)
{
    auto envelopeSpreadDb = [] (bool stop)
    {
        Rig rig;
        rig.set (ids::delay, 3.0f);
        rig.set (ids::depth, 100.0f);
        rig.set (ids::rate, 2.0f);
        rig.set (ids::stop, stop ? 1.0f : 0.0f);
        const auto out = rig.run (ofxtest::sine (samples (2.0), 700.0, -10.0), 480);
        double lo = 1.0e9, hi = 0.0;
        const size_t hop = (size_t) samples (0.02);
        for (size_t i = (size_t) samples (0.3); i + hop < out.l.size(); i += hop)
        {
            const double r = ofxtest::rmsLinear (out.l, i, i + hop);
            lo = std::min (lo, r);
            hi = std::max (hi, r);
        }
        return 20.0 * std::log10 (hi / std::max (lo, 1.0e-9));
    };
    OFX_CHECK (envelopeSpreadDb (true) < 0.5);
    OFX_CHECK (envelopeSpreadDb (false) > 6.0);
}

OFX_TEST (t05_sync_follows_host_tempo)
{
    for (double bpm : { 120.0, 75.0 })
    {
        MockPlayHead head;
        head.bpm = bpm;
        Rig rig;
        rig.proc.setPlayHead (&head);
        rig.set (ids::delay, 18.75f);
        rig.set (ids::depth, 1.6f); // +-0.3 ms
        rig.set (ids::feedback, 0.0f);
        rig.set (ids::stereo, 0.0f);
        rig.set (ids::sync, 13.0f); // 1/4 note
        const auto out = rig.run (ofxtest::sine (samples (8.0), 1000.0, -10.0), 480);
        const double expected = 60.0 / bpm;
        OFX_CHECK_NEAR (envelopePeriod (out.l, (size_t) samples (0.5), (size_t) (0.002 * sampleRate()), expected * 0.3, expected * 1.8),
                        expected, expected * 0.03);
        rig.proc.setPlayHead (nullptr);
    }
}

OFX_TEST (t06_stereo_phase_and_independent_channels)
{
    const auto in = ofxtest::noise (samples (1.0), 0.4f, 6);
    auto channelsDiffer = [&] (float stereo, bool independent)
    {
        Rig rig;
        rig.set (ids::delay, 4.0f);
        rig.set (ids::depth, 80.0f);
        rig.set (ids::rate, 1.5f);
        rig.set (ids::stereo, stereo);
        rig.set (ids::rateR, 2.7f);
        rig.set (ids::independentLR, independent ? 1.0f : 0.0f);
        const auto out = rig.run (in, 480);
        return ofxtest::nullDb (out.l, out.r) > -60.0;
    };
    OFX_CHECK (! channelsDiffer (0.0f, false));
    OFX_CHECK (channelsDiffer (120.0f, false));
    OFX_CHECK (channelsDiffer (0.0f, true));
}

OFX_TEST (t07_feedback_filter_darkens_the_loop)
{
    auto level = [] (bool filter)
    {
        Rig rig;
        fixedComb (rig, 1.0f);
        rig.set (ids::feedback, 90.0f);
        rig.set (ids::filterOn, filter ? 1.0f : 0.0f);
        rig.set (ids::filterType, 0.0f);
        rig.set (ids::filterFreq, 800.0f);
        rig.set (ids::mix, 100.0f);
        const auto out = rig.run (ofxtest::sine (samples (1.0), 6000.0, -20.0), 480);
        return ofxtest::peakDbTail (out.l, 0.1);
    };
    OFX_CHECK (level (true) < level (false) - 10.0);
}

OFX_TEST (t08_parameter_ids_from_the_spec)
{
    Rig rig;
    for (auto* n : { "delay", "depth", "rate", "sync", "waveform", "feedback", "invertMix", "stereo", "independentLR",
                     "filterOn", "filterType", "filterFreq", "tapeMode", "stop", "mix", "gain", "mono", "bypass" })
        OFX_CHECK (rig.proc.getState().getParameter (n) != nullptr);
}

OFX_TEST (t09_factory_presets)
{
    Rig rig;
    OFX_CHECK (rig.proc.getPresets().getNumFactory() >= 4 && rig.proc.getPresets().getNumFactory() <= 8);
    OFX_CHECK (rig.proc.getPresets().getAllNames()[0] == "Default");
    ofxtest::checkPresetsProcess<FlangerProcessor>();
}

// shared one-line checks
OFX_TEST (s01_fuzz) { ofxtest::checkFuzz<FlangerProcessor>(); }
OFX_TEST (s02_state) { ofxtest::checkStateRoundTrip<FlangerProcessor>(); }
OFX_TEST (s03_mono) { ofxtest::checkMonoSwitch<FlangerProcessor>(); }
OFX_TEST (s04_bypass) { ofxtest::checkBypass<FlangerProcessor>(); }
OFX_TEST (s05_latency)
{
    ofxtest::checkLatencyMatchesImpulse<FlangerProcessor> ([] (Rig& rig) { rig.set (ids::mix, 0.0f); });
}
OFX_TEST (s06_translations)
{
    ofxtest::checkTranslations<FlangerProcessor>();
    auto& t = ofx::core::Translations::get();
    t.setLanguage (ofx::Language::Italian, false);
    OFX_CHECK (ofx::tr ("k.delay") == "Ritardo");
    OFX_CHECK (ofx::tr ("choice.Random") == "Casuale");
    t.setLanguage (ofx::Language::English, false);
}
OFX_TEST (s07_parameter_text) { ofxtest::checkParameterText<FlangerProcessor>(); }
OFX_TEST (s08_editor) { ofxtest::checkEditorRenders<FlangerProcessor>(); }
// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::flanger::FlangerProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::flanger::FlangerProcessor>(); }
