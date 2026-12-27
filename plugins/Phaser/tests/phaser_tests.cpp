// Tests of Officina Phaser (see plugins/Phaser/SPEC.md); run at 44.1 and 96 kHz by CTest.
#include <ofx/test/ProcessorTests.h>

#include <ofx/dsp/Fft.h>

#include <PhaserEngine.h>
#include <PhaserIds.h>
#include <PhaserProcessor.h>

#include <cmath>

using namespace ofx::phaser;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;

namespace
{
using Rig = ofxtest::Rig<PhaserProcessor>;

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

/** Static phaser: no sweep, no feedback, mix 50 %. */
void staticPhaser (Rig& rig, int notches, float minF, float maxF)
{
    rig.set (ids::structure, (float) kByNotches);
    rig.set (ids::notches, (float) notches);
    rig.set (ids::minFreq, minF);
    rig.set (ids::maxFreq, maxF);
    rig.set (ids::depth, 0.0f);
    rig.set (ids::feedback, 0.0f);
    rig.set (ids::mix, 50.0f);
    rig.set (ids::stereo, 0.0f);
}

constexpr int kOrder = 16;

/** Magnitude spectrum (linear) of the impulse response of the left channel; bin spacing fs / 2^16. */
std::vector<double> impulseSpectrum (Rig& rig)
{
    constexpr int n = 1 << kOrder;
    const auto out = rig.run (ofxtest::impulse (n, 0, 1.0f), 480);
    ofx::dsp::Fft fft (kOrder);
    std::vector<ofx::dsp::Cpx> x ((size_t) n);
    for (int i = 0; i < n; ++i)
        x[(size_t) i] = { (double) out.l[(size_t) i], 0.0 };
    fft.forward (x.data());
    std::vector<double> mag ((size_t) n / 2);
    for (size_t k = 0; k < mag.size(); ++k)
        mag[k] = std::hypot (x[k].re, x[k].im);
    return mag;
}

/** Frequencies of the deep notches (local minima below -12 dB: a sharp low-frequency notch falls between two bins and a bin can miss its floor by 15 dB or more) found between 20 Hz and 0.45 fs. */
std::vector<double> findNotches (const std::vector<double>& mag)
{
    const double binHz = sampleRate() / (double) (1 << kOrder);
    std::vector<double> result;
    const size_t first = (size_t) (20.0 / binHz), last = (size_t) (0.45 * sampleRate() / binHz);
    for (size_t k = first; k < last; ++k)
        if (mag[k] < 0.25 && mag[k] <= mag[k - 1] && mag[k] <= mag[k + 1])
            result.push_back ((double) k * binHz);
    return result;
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

OFX_TEST (t01_notch_count_and_range_with_depth_zero)
{
    struct Case { int notches; float minF, maxF; };
    for (const Case c : { Case { 2, 300.0f, 3000.0f }, Case { 4, 200.0f, 4000.0f }, Case { 6, 200.0f, 4000.0f },
                          Case { 8, 500.0f, 6000.0f }, Case { 12, 150.0f, 8000.0f }, Case { 24, 100.0f, 10000.0f } })
    {
        Rig rig;
        staticPhaser (rig, c.notches, c.minF, c.maxF);
        const auto found = findNotches (impulseSpectrum (rig));
        OFX_CHECK (found.size() == (size_t) c.notches);
        for (double f : found)
            OFX_CHECK (f >= c.minF * 0.98 && f <= c.maxF * 1.02);
        if (found.size() == (size_t) c.notches)
        {
            // the notches are spread over the log-frequency range, in increasing order
            for (size_t k = 1; k < found.size(); ++k)
                OFX_CHECK (found[k] > found[k - 1] * 1.02);
            // the nominal centres are exact for sparse networks (neighbouring stages barely overlap)
            if (c.notches <= 6)
                for (int k = 0; k < c.notches; ++k)
                {
                    const double expected = Engine::notchFrequency (c.minF, c.maxF, c.notches, k, 0.5);
                    OFX_CHECK_NEAR (found[(size_t) k], expected, expected * 0.15);
                }
        }
    }
}

OFX_TEST (t01b_notches_stay_inside_range_at_sweep_extremes)
{
    // Sweep position 0 and 1 (full depth, LFO at its extremes): the outermost notches, pulled outwards by their
    // neighbours, must still lie within +-2 % of [minFreq, maxFreq].
    struct Case { int notches; double minF, maxF; };
    for (const Case c : { Case { 2, 300.0, 3000.0 }, Case { 4, 200.0, 4000.0 }, Case { 6, 200.0, 4000.0 },
                          Case { 8, 500.0, 6000.0 }, Case { 12, 150.0, 8000.0 }, Case { 24, 100.0, 10000.0 } })
        for (double s : { 0.0, 0.5, 1.0 })
        {
            Engine engine;
            engine.prepare (sampleRate());
            Params p;
            p.notches = c.notches;
            p.minFreq = c.minF;
            p.maxFreq = c.maxF;
            p.depth = 1.0;
            p.sweepHold = s;
            p.mix = 0.5;
            p.stereoDegrees = 0.0;
            constexpr int n = 1 << kOrder;
            std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
            l[0] = r[0] = 1.0f;
            BlockMeters meters;
            ofx::dsp::HostTempo tempo;
            for (int pos = 0; pos < n; pos += 480)
                engine.process (p, tempo, l.data() + pos, r.data() + pos, std::min (480, n - pos), meters);
            ofx::dsp::Fft fft (kOrder);
            std::vector<ofx::dsp::Cpx> x ((size_t) n);
            for (int i = 0; i < n; ++i)
                x[(size_t) i] = { (double) l[(size_t) i], 0.0 };
            fft.forward (x.data());
            std::vector<double> mag ((size_t) n / 2);
            for (size_t k = 0; k < mag.size(); ++k)
                mag[k] = std::hypot (x[k].re, x[k].im);
            const auto found = findNotches (mag);
            OFX_CHECK (found.size() == (size_t) c.notches);
            if (found.size() == (size_t) c.notches)
            {
                OFX_CHECK (found.front() >= c.minF * 0.98);
                OFX_CHECK (found.back() <= c.maxF * 1.02);
                if (s == 0.0)
                    OFX_CHECK_NEAR (found.front(), c.minF, c.minF * 0.02);
                if (s == 1.0)
                    OFX_CHECK_NEAR (found.back(), c.maxF, c.maxF * 0.02);
            }
        }
}

OFX_TEST (t02_wet_only_is_an_allpass)
{
    Rig rig;
    staticPhaser (rig, 8, 200.0f, 4000.0f);
    rig.set (ids::wetMode, 1.0f);
    const auto mag = impulseSpectrum (rig);
    const double binHz = sampleRate() / (double) (1 << kOrder);
    for (size_t k = (size_t) (30.0 / binHz); k < (size_t) (0.4 * sampleRate() / binHz); k += 50)
        OFX_CHECK_NEAR (20.0 * std::log10 (mag[k]), 0.0, 0.3);
}

OFX_TEST (t03_extreme_feedback_stays_bounded)
{
    for (float fb : { 99.0f, -99.0f })
        for (int wave = 0; wave < 6; ++wave)
        {
            Rig rig;
            rig.set (ids::notches, wave % 2 == 0 ? 24.0f : 3.0f);
            rig.set (ids::rate, 4.0f);
            rig.set (ids::waveform, (float) wave);
            rig.set (ids::feedback, fb);
            rig.set (ids::fbDelay, wave < 3 ? 0.0f : 50.0f);
            rig.set (ids::fbDensity, 100.0f);
            rig.set (ids::preDelay, 25.0f);
            rig.set (ids::mix, 100.0f);
            rig.set (ids::gain, 12.0f);
            auto in = ofxtest::noise (samples (8.0), 1.0f, 8);
            const auto sine = ofxtest::sine (samples (4.0), 333.0, 0.0);
            std::copy (sine.begin(), sine.end(), in.begin() + samples (2.0));
            const auto out = rig.run (in, 480);
            OFX_CHECK (ofxtest::isBounded (out.l, 20.0f) && ofxtest::isBounded (out.r, 20.0f));
        }
}

OFX_TEST (t04_feedback_delay_creates_a_late_echo)
{
    // two high stages have almost no group delay, so the loop delay is the feedback delay plus one sample
    auto build = [] (Rig& rig, float fbDelay)
    {
        staticPhaser (rig, 2, 8000.0f, 16000.0f);
        rig.set (ids::wetMode, 1.0f);
        rig.set (ids::feedback, 80.0f);
        rig.set (ids::fbDelay, fbDelay);
    };
    Rig rig;
    build (rig, 20.0f);
    const auto out = rig.run (ofxtest::impulse (samples (0.1), 0, 1.0f), 480);
    const size_t d = (size_t) std::lround (0.020 * sampleRate());
    OFX_CHECK (ofxtest::peakLinear (out.l, d - 3, d + 6) > 0.3);
    OFX_CHECK (ofxtest::peakLinear (out.l, (size_t) samples (0.004), d - 8) < 0.02);
}

OFX_TEST (t05_pre_delay_shifts_the_wet_signal)
{
    Rig rig;
    staticPhaser (rig, 2, 8000.0f, 16000.0f);
    rig.set (ids::wetMode, 1.0f);
    rig.set (ids::preDelay, 10.0f);
    const auto out = rig.run (ofxtest::impulse (samples (0.1), 0, 1.0f), 480);
    const size_t d = (size_t) std::lround (0.010 * sampleRate());
    OFX_CHECK (ofxtest::peakLinear (out.l, 0, d - 4) < 1.0e-3);
    OFX_CHECK (ofxtest::peakLinear (out.l, d - 2, d + 30) > 0.3);
}

OFX_TEST (t06_pause_freezes_the_sweep)
{
    auto spreadDb = [] (bool pause)
    {
        Rig rig;
        rig.set (ids::notches, 2.0f);
        rig.set (ids::minFreq, 300.0f);
        rig.set (ids::maxFreq, 3000.0f);
        rig.set (ids::rate, 2.0f);
        rig.set (ids::pause, pause ? 1.0f : 0.0f);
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
    OFX_CHECK (spreadDb (true) < 0.5);
    OFX_CHECK (spreadDb (false) > 6.0);
}

OFX_TEST (t07_sync_follows_host_tempo)
{
    for (double bpm : { 120.0, 75.0 })
    {
        MockPlayHead head;
        head.bpm = bpm;
        Rig rig;
        rig.proc.setPlayHead (&head);
        rig.set (ids::notches, 2.0f);
        rig.set (ids::minFreq, 300.0f);
        rig.set (ids::maxFreq, 3000.0f);
        rig.set (ids::feedback, 0.0f);
        rig.set (ids::stereo, 0.0f);
        rig.set (ids::sync, 13.0f); // 1/4 note
        const auto out = rig.run (ofxtest::sine (samples (8.0), 700.0, -10.0), 480);
        const double expected = 60.0 / bpm;
        OFX_CHECK_NEAR (envelopePeriod (out.l, (size_t) samples (0.5), (size_t) (0.002 * sampleRate()), expected * 0.3, expected * 1.8),
                        expected, expected * 0.03);
        rig.proc.setPlayHead (nullptr);
    }
}

OFX_TEST (t08_stereo_phase_offsets_the_channels)
{
    const auto in = ofxtest::noise (samples (1.0), 0.4f, 9);
    auto channelsDiffer = [&] (float stereo)
    {
        Rig rig;
        rig.set (ids::rate, 1.5f);
        rig.set (ids::stereo, stereo);
        const auto out = rig.run (in, 480);
        return ofxtest::nullDb (out.l, out.r) > -60.0;
    };
    OFX_CHECK (! channelsDiffer (0.0f));
    OFX_CHECK (channelsDiffer (120.0f));
}

OFX_TEST (t09_feedback_polarity_and_filters)
{
    // positive and negative feedback give mirrored responses: the resonance sits on opposite sides of the notches
    auto levelAt = [] (float fb, bool invert, double hz)
    {
        Rig rig;
        staticPhaser (rig, 4, 500.0f, 2000.0f);
        rig.set (ids::feedback, fb);
        rig.set (ids::invFeedback, invert ? 1.0f : 0.0f);
        const auto out = rig.run (ofxtest::sine (samples (0.8), hz, -20.0), 480);
        return ofxtest::peakDbTail (out.l, 0.1);
    };
    const double f = 700.0;
    OFX_CHECK_NEAR (levelAt (-50.0f, false, f), levelAt (50.0f, true, f), 1.0e-3); // the invert switch flips the sign
    OFX_CHECK (std::abs (levelAt (50.0f, false, f) - levelAt (-50.0f, false, f)) > 1.0);

    // a low cut in the loop removes the low-frequency resonance
    auto bass = [] (float lowCut)
    {
        Rig rig;
        staticPhaser (rig, 2, 8000.0f, 16000.0f);
        rig.set (ids::feedback, 90.0f);
        rig.set (ids::fbLowCut, lowCut);
        rig.set (ids::wetMode, 1.0f);
        const auto out = rig.run (ofxtest::sine (samples (1.0), 100.0, -20.0), 480);
        return ofxtest::peakDbTail (out.l, 0.1);
    };
    OFX_CHECK (bass (1500.0f) < bass (20.0f) - 6.0);
}

OFX_TEST (t10_parameter_ids_from_the_spec)
{
    Rig rig;
    for (auto* n : { "notches", "minFreq", "maxFreq", "rate", "sync", "waveform", "depth", "feedback", "invFeedback",
                     "fbDelay", "fbDecay", "fbDensity", "fbLowCut", "fbHighCut", "stereo", "preDelay", "wetMode",
                     "mix", "gain", "pause", "mono", "bypass", "structure", "stages" })
        OFX_CHECK (rig.proc.getState().getParameter (n) != nullptr);
}

OFX_TEST (t11_factory_presets)
{
    Rig rig;
    OFX_CHECK (rig.proc.getPresets().getNumFactory() >= 4 && rig.proc.getPresets().getNumFactory() <= 8);
    OFX_CHECK (rig.proc.getPresets().getAllNames()[0] == "Default");
    ofxtest::checkPresetsProcess<PhaserProcessor>();
}

// shared one-line checks
OFX_TEST (s01_fuzz) { ofxtest::checkFuzz<PhaserProcessor>(); }
OFX_TEST (s02_state) { ofxtest::checkStateRoundTrip<PhaserProcessor>(); }
OFX_TEST (s03_mono) { ofxtest::checkMonoSwitch<PhaserProcessor>(); }
OFX_TEST (s04_bypass) { ofxtest::checkBypass<PhaserProcessor>(); }
OFX_TEST (s05_latency)
{
    ofxtest::checkLatencyMatchesImpulse<PhaserProcessor> ([] (Rig& rig) { rig.set (ids::mix, 0.0f); });
}
OFX_TEST (s06_translations)
{
    ofxtest::checkTranslations<PhaserProcessor>();
    auto& t = ofx::core::Translations::get();
    t.setLanguage (ofx::Language::Italian, false);
    OFX_CHECK (ofx::tr ("k.notches") == "Avvallamenti");
    OFX_CHECK (ofx::tr ("choice.Wet only") == "Solo wet");
    t.setLanguage (ofx::Language::English, false);
}
OFX_TEST (s07_parameter_text) { ofxtest::checkParameterText<PhaserProcessor>(); }
OFX_TEST (s08_editor) { ofxtest::checkEditorRenders<PhaserProcessor>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::phaser::PhaserProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::phaser::PhaserProcessor>(); }

// ------------------------------------------------------------------------------ structure: stages or notches
namespace
{
void staticStages (Rig& rig, int stages, float minF, float maxF)
{
    staticPhaser (rig, 6, minF, maxF);
    rig.set (ids::structure, (float) kByStages);
    rig.set (ids::stages, (float) (stages / 2 - 1));
}

double largestStep (const Signal& s, size_t from, size_t to)
{
    double m = 0.0;
    for (size_t i = from + 1; i < to; ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}
} // namespace

// N first order stages against the dry signal: N / 2 notches, where the phase -2 N atan (x) is an odd
// multiple of 180 degrees, x = tan (pi f / fs) / tan (pi fc / fs) and fc the geometric middle of the range.
OFX_TEST (classic_stages_give_half_as_many_notches)
{
    const double fs = sampleRate(), pi = 3.14159265358979323846;
    for (int stages : { 2, 4, 6, 8 })
    {
        Rig rig;
        staticStages (rig, stages, 200.0f, 3200.0f);
        const auto found = findNotches (impulseSpectrum (rig));
        OFX_CHECK (found.size() == (size_t) (stages / 2));
        if (found.size() != (size_t) (stages / 2))
            continue;
        for (int k = 0; k < stages / 2; ++k)
        {
            const double x = std::tan ((2 * k + 1) * pi / (2.0 * stages));
            const double expected = std::atan (x * std::tan (pi * 800.0 / fs)) * fs / pi;
            OFX_CHECK_NEAR (found[(size_t) k], expected, expected * 0.01);
        }
        std::printf ("    %d stages: %d notches, first at %.0f Hz\n", stages, (int) found.size(), found[0]);
    }
}

OFX_TEST (classic_extreme_feedback_stays_bounded)
{
    for (int stages : { 2, 4, 6, 8 })
        for (float fb : { -99.0f, 99.0f })
        {
            Rig rig;
            rig.set (ids::stages, (float) (stages / 2 - 1));
            rig.set (ids::feedback, fb);
            rig.set (ids::rate, 8.0f);
            rig.set (ids::mix, 100.0f);
            const auto out = rig.run (ofxtest::noise (samples (3.0), 1.0f, 3), 480);
            OFX_CHECK (ofxtest::isBounded (out.l, 16.0f) && ofxtest::isBounded (out.r, 16.0f));
            const auto tail = rig.run (ofxtest::silence (samples (3.0)), 480);
            OFX_CHECK (ofxtest::peakLinear (tail.l, (size_t) samples (2.5), tail.l.size()) < 1.0e-3);
        }
}

OFX_TEST (new_instance_is_in_stages_and_old_states_load_as_notches)
{
    Rig fresh;
    OFX_CHECK (fresh.get (ids::structure) == (float) kByStages);
    OFX_CHECK (fresh.get (ids::stages) == 1.0f);

    // a session saved before the parameters existed
    Rig old;
    old.set (ids::structure, (float) kByNotches);
    old.set (ids::notches, 10.0f);
    juce::MemoryBlock data;
    old.proc.getStateInformation (data);
    auto xml = juce::AudioProcessor::getXmlFromBinary (data.getData(), (int) data.getSize());
    OFX_CHECK (xml != nullptr);
    for (const auto* id : { "structure", "stages" })
        if (auto* e = xml->getChildByAttribute ("id", id))
            xml->removeChildElement (e, true);
    juce::MemoryBlock stripped;
    juce::AudioProcessor::copyXmlToBinary (*xml, stripped);
    Rig loaded;
    loaded.proc.setStateInformation (stripped.getData(), (int) stripped.getSize());
    OFX_CHECK (loaded.get (ids::structure) == (float) kByNotches);
    OFX_CHECK (loaded.get (ids::notches) == 10.0f);

    // the factory presets that existed stay on the notch network, Default is the new instance
    Rig rig;
    const auto names = rig.proc.getPresets().getAllNames();
    for (int i = 0; i < rig.proc.getPresets().getNumFactory(); ++i)
    {
        rig.proc.getPresets().loadPreset (i);
        OFX_CHECK (rig.get (ids::structure) == (float) (names[i] == "Default" ? kByStages : kByNotches));
    }
}

OFX_TEST (changing_structure_or_stages_does_not_click)
{
    Rig rig;
    rig.set (ids::depth, 0.0f);
    rig.set (ids::feedback, 30.0f);
    const int n = samples (0.2);
    const auto tone = ofxtest::sine (n * 8, 500.0, -12.0);
    auto run = [&] (int part)
    {
        const Signal in (tone.begin() + part * n, tone.begin() + (part + 1) * n);
        return rig.run (in, 480).l;
    };
    run (0);
    const double steady = largestStep (run (1), 0, (size_t) n);
    int part = 2;
    for (auto [id, value] : { std::pair { ids::stages, 3.0f }, std::pair { ids::structure, (float) kByNotches },
                              std::pair { ids::structure, (float) kByStages }, std::pair { ids::stages, 0.0f } })
    {
        rig.set (id, value);
        const auto out = run (part++);
        const double step = largestStep (out, 0, out.size());
        // a sine of up to twice the input level
        OFX_CHECK (step < 2.5 * std::max (steady, 2.0 * 0.251 * 6.2832 * 500.0 / sampleRate() * 0.5));
    }
}

// ------------------------------------------------------------------------------ mouse clicks on the switches
namespace
{
juce::Button* findButton (juce::Component& parent, const juce::String& text)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* b = dynamic_cast<juce::Button*> (child))
            if (b->getButtonText() == text)
                return b;
        if (auto* found = findButton (*child, text))
            return found;
    }
    return nullptr;
}

/** A left click in the middle of the button, which must be what the editor shows at that point. */
void click (juce::AudioProcessorEditor& editor, const juce::String& text)
{
    auto* button = findButton (editor, text);
    OFX_CHECK (button != nullptr);
    if (button == nullptr)
        return;
    const auto centre = button->getLocalBounds().getCentre();
    OFX_CHECK (editor.getComponentAt (editor.getLocalPoint (button, centre)) == button);
    const auto now = juce::Time::getCurrentTime();
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), centre.toFloat(),
                              juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0.5f, 0.0f, 0.0f, 0.0f, 0.0f,
                              button, button, now, centre.toFloat(), now, 1, false);
    juce::Component& target = *button;
    target.mouseDown (e);
    target.mouseUp (e);
}
} // namespace

OFX_TEST (structure_switch_by_mouse_click)
{
    Rig rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    editor->setVisible (true);
    click (*editor, "Notches");
    OFX_CHECK (rig.get (ids::structure) == (float) kByNotches);
    click (*editor, "Stages");
    OFX_CHECK (rig.get (ids::structure) == (float) kByStages);
}

// A user preset written by the previous version does not list the new parameters: loaded from its file on
// disk, it must give the old sound although a new instance has them set otherwise.
OFX_TEST (old_user_preset_file_loads_as_notches)
{
    const juce::String name = "ofx test old preset " + juce::String (juce::Random::getSystemRandom().nextInt (1000000000));
    Rig before;
    before.set (ids::structure, (float) kByNotches);
    before.set (ids::notches, 9.0f);
    const auto folder = before.proc.getPresets().getUserFolder();
    const bool hadFolder = folder.isDirectory();
    const auto file = folder.getChildFile (name + ".ofxpreset");
    OFX_CHECK (! file.existsAsFile());
    OFX_CHECK (before.proc.getPresets().saveUserPreset (name));
    auto xml = juce::parseXML (file);
    OFX_CHECK (xml != nullptr);
    if (xml != nullptr)
    {
        for (const auto* id : { "structure", "stages" })
        {
            auto* e = xml->getChildByAttribute ("id", id);
            OFX_CHECK (e != nullptr);
            if (e != nullptr)
                xml->removeChildElement (e, true);
        }
        OFX_CHECK (xml->writeTo (file));
        Rig after;
        after.proc.getPresets().refreshUserPresets();
        const int index = after.proc.getPresets().getAllNames().indexOf (name);
        OFX_CHECK (index >= 0 && after.proc.getPresets().loadPreset (index));
        OFX_CHECK (after.get (ids::structure) == (float) kByNotches);
        OFX_CHECK (after.get (ids::notches) == 9.0f);
        const auto in = ofxtest::noise (samples (0.5), 0.3f, 21);
        // the values pass through the text of the file: equal to within rounding
        const auto got = after.run (in).l, want = before.run (in).l;
        double differs = 0.0;
        for (size_t i = 0; i < got.size(); ++i)
            differs = std::max (differs, (double) std::abs (got[i] - want[i]));
        std::printf ("    loaded preset against the settings: max difference %.2e\n", differs);
        OFX_CHECK (differs < 1.0e-5);
    }
    file.deleteFile();
    if (! hadFolder && folder.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0)
        folder.deleteFile();
}
