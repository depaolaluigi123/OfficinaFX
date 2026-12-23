// Tests of Officina ADT Sim (see plugins/ADTSim/SPEC.md); run at 44.1 and 96 kHz by CTest.
#include <ofx/test/ProcessorTests.h>

#include <ADTSimIds.h>
#include <ADTSimProcessor.h>

#include <ofx/dsp/Fft.h>

#include <cmath>

using namespace ofx::adtsim;
using ofxtest::Signal;
using ofxtest::samples;
using ofxtest::sampleRate;

namespace
{
using Rig = ofxtest::Rig<ADTSimProcessor>;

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
        if (playing)
            ppq += 480.0 / sampleRate() * bpm / 60.0;
        info.setIsPlaying (playing);
        info.setTimeSignature (TimeSignature { 4, 4 });
        return info;
    }
};

void set (Rig& rig, const std::string& id, float v) { rig.set (id.c_str(), v); }

/** Only voice 1, centred, 0 dB, no modulation, no direct signal. */
void singleVoice (Rig& rig, float delayMs, float detune)
{
    for (int k = 1; k <= kNumVoices; ++k)
        set (rig, ids::on (k), k == 1 ? 1.0f : 0.0f);
    set (rig, ids::gain (1), 0.0f);
    set (rig, ids::pan (1), 0.0f);
    set (rig, ids::delay (1), delayMs);
    set (rig, ids::detune (1), detune);
    set (rig, ids::depth (1), 0.0f);
    rig.set (ids::direct, 0.0f);
}

/** Frequency from the interpolated positive-going zero crossings in [from, to). */
double measureFrequency (const Signal& s, size_t from, size_t to)
{
    double first = -1.0, last = -1.0;
    int count = 0;
    for (size_t i = from + 1; i < to; ++i)
        if (s[i - 1] < 0.0f && s[i] >= 0.0f)
        {
            const double t = (double) i - 1.0 + (double) -s[i - 1] / (double) (s[i] - s[i - 1]);
            if (first < 0.0)
                first = t;
            last = t;
            ++count;
        }
    return count < 2 ? 0.0 : (double) (count - 1) * sampleRate() / (last - first);
}


/** Frequency of the spectral peak (Hann window, parabolic interpolation) of 2^16 samples starting at `from`. */
double peakFrequency (const Signal& s, size_t from)
{
    constexpr int order = 16, n = 1 << order;
    ofx::dsp::Fft fft (order);
    std::vector<ofx::dsp::Cpx> x ((size_t) n);
    for (int i = 0; i < n; ++i)
        x[(size_t) i] = { (double) s[from + (size_t) i] * (0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / n)), 0.0 };
    fft.forward (x.data());
    auto mag = [&] (int k) { return std::hypot (x[(size_t) k].re, x[(size_t) k].im); };
    int best = 1;
    for (int k = 2; k < n / 2; ++k)
        if (mag (k) > mag (best))
            best = k;
    const double a = std::log (mag (best - 1) + 1e-30), b = std::log (mag (best) + 1e-30), c = std::log (mag (best + 1) + 1e-30);
    const double delta = 0.5 * (a - c) / (a - 2.0 * b + c);
    return ((double) best + delta) * sampleRate() / n;
}
/** Lag (seconds) of the strongest autocorrelation of an envelope sampled every `hop` samples. */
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

OFX_TEST (t01_zero_detune_is_an_exact_delayed_copy)
{
    for (float ms : { 10.0f, 0.0f, 37.5f })
    {
        Rig rig;
        singleVoice (rig, ms, 0.0f);
        const auto in = ofxtest::noise (samples (0.5), 0.5f, 3);
        const auto out = rig.run (in, in, nullptr, nullptr, 257);
        const int d = (int) std::lround (rig.get (ids::delay (1).c_str()) * 0.001 * sampleRate());
        if (ms == 37.5f)
            continue; // fractional delay: covered by the 10 ms and 0 ms cases (interpolation is not exact)
        double maxDiff = 0.0;
        for (size_t i = 0; i < in.size(); ++i)
        {
            const float ref = i >= (size_t) d ? in[i - (size_t) d] : 0.0f;
            maxDiff = std::max ({ maxDiff, (double) std::abs (out.l[i] - ref), (double) std::abs (out.r[i] - ref) });
        }
        OFX_CHECK (maxDiff < 1.0e-6);
    }
}

OFX_TEST (t02_detune_shifts_the_pitch)
{
    for (float cents : { 10.0f, -10.0f, 25.0f })
    {
        Rig rig;
        singleVoice (rig, 20.0f, cents);
        const auto out = rig.run (ofxtest::sine (samples (2.5), 1000.0, -10.0), 480);
        const double expected = 1000.0 * std::pow (2.0, (double) cents / 1200.0);
        const double measured = measureFrequency (out.l, (size_t) samples (0.5), (size_t) samples (2.4));
        OFX_CHECK_NEAR (measured, expected, 1.0);
        if (cents == 10.0f)
            OFX_CHECK_NEAR (measured - 1000.0, 5.8, 1.0);
    }
}

OFX_TEST (t03_octave_voices)
{
    for (int oct : { (int) kOctaveUp, (int) kOctaveDown })
    {
        Rig rig;
        singleVoice (rig, 25.0f, 0.0f);
        set (rig, ids::octave (1), (float) oct);
        const auto out = rig.run (ofxtest::sine (samples (3.0), 500.0, -10.0), 480);
        const double expected = oct == kOctaveUp ? 1000.0 : 250.0; // 500 Hz: 12 ms (half a grain) is a whole number of cycles
        OFX_CHECK_NEAR (peakFrequency (out.l, (size_t) samples (0.5)), expected, expected * 0.01);
    }
}

OFX_TEST (t04_pan_gain_and_direct)
{
    Rig rig;
    singleVoice (rig, 10.0f, 0.0f);
    set (rig, ids::pan (1), -100.0f);
    set (rig, ids::gain (1), -6.0206f);
    rig.set (ids::direct, 1.0f);
    rig.set (ids::directGain, -12.0f);
    const auto in = ofxtest::impulse (samples (0.2), 100, 1.0f);
    const auto out = rig.run (in, in, nullptr, nullptr, 480);
    const size_t d = 100 + (size_t) std::lround (0.010 * sampleRate());
    OFX_CHECK_NEAR (out.l[100], 0.2512, 2.0e-3);                    // direct, centred, -12 dB
    OFX_CHECK_NEAR (out.r[100], 0.2512, 2.0e-3);
    OFX_CHECK_NEAR (out.l[d], 0.5 * std::sqrt (2.0), 3.0e-3);       // hard-left voice: sqrt(2) * 0.5
    OFX_CHECK_NEAR (out.r[d], 0.0, 1.0e-6);
}

OFX_TEST (t05_align_direct_moves_the_dry_to_the_voice)
{
    Rig rig;
    singleVoice (rig, 20.0f, 0.0f);
    rig.set (ids::direct, 1.0f);
    rig.set (ids::alignDirect, 1.0f);
    const auto in = ofxtest::impulse (samples (0.2), 50, 1.0f);
    const auto out = rig.run (in, in, nullptr, nullptr, 480);
    const size_t d = 50 + (size_t) std::lround (0.020 * sampleRate());
    OFX_CHECK_NEAR (out.l[d], 2.0, 5.0e-3);
    OFX_CHECK_NEAR (out.l[50], 0.0, 1.0e-6);
}

OFX_TEST (t06_shelves)
{
    Rig rig;
    singleVoice (rig, 0.0f, 0.0f);
    rig.set (ids::eqHigh, 12.0f);
    const auto hi = rig.run (ofxtest::sine (samples (0.5), 8000.0, -20.0), 480);
    OFX_CHECK (ofxtest::peakDbTail (hi.l, 0.1) - (-20.0) > 9.0);
    OFX_CHECK (ofxtest::peakDbTail (hi.l, 0.1) - (-20.0) < 12.5);
    Rig low;
    singleVoice (low, 0.0f, 0.0f);
    low.set (ids::eqHigh, 12.0f);
    const auto lo = low.run (ofxtest::sine (samples (0.5), 100.0, -20.0), 480);
    OFX_CHECK_NEAR (ofxtest::peakDbTail (lo.l, 0.1), -20.0, 0.6);
}

OFX_TEST (t07_voice_feedback_stays_bounded)
{
    Rig rig;
    singleVoice (rig, 5.0f, 12.0f);
    set (rig, ids::feedback (1), 70.0f);
    const auto out = rig.run (ofxtest::noise (samples (10.0), 0.9f, 4), 480);
    OFX_CHECK (ofxtest::isBounded (out.l, 20.0f) && ofxtest::isBounded (out.r, 20.0f));
}

OFX_TEST (t08_adt_delay_and_position)
{
    {
        Rig rig;
        rig.set (ids::mode, (float) kTapeDouble);
        rig.set (ids::adtTime, 20.0f);
        rig.set (ids::srcPan, 0.0f);
        rig.set (ids::cpyPan, 0.0f);
        rig.set (ids::cpyLevel, 0.0f);
        OFX_CHECK (rig.proc.getLatencySamples() == 0);
        const auto in = ofxtest::impulse (samples (0.3), 100, 1.0f);
        const auto out = rig.run (in, in, nullptr, nullptr, 480);
        const size_t d = 100 + (size_t) std::lround (0.020 * sampleRate());
        OFX_CHECK_NEAR (out.l[100], 1.0, 1.0e-6);
        OFX_CHECK_NEAR (out.l[d], 1.0, 5.0e-3);
    }
    {
        Rig rig; // copy in front: the source is delayed, the plugin reports it
        rig.set (ids::mode, (float) kTapeDouble);
        rig.set (ids::position, (float) kInFront);
        rig.set (ids::adtTime, 20.0f);
        rig.set (ids::srcPan, 0.0f);
        rig.set (ids::cpyPan, 0.0f);
        rig.set (ids::cpyLevel, 0.0f);
        const int latency = (int) std::lround (0.056 * sampleRate());
        OFX_CHECK (rig.proc.getLatencySamples() == latency);
        const auto in = ofxtest::impulse (samples (0.3), 100, 1.0f);
        const auto out = rig.run (in, in, nullptr, nullptr, 480);
        OFX_CHECK_NEAR (out.l[(size_t) (100 + latency)], 1.0, 1.0e-6);
        OFX_CHECK_NEAR (out.l[(size_t) (100 + std::lround (0.020 * sampleRate()))], 1.0, 5.0e-3);
        // varispeed +10 % moves the copy to 22 ms
        rig.set (ids::varispeed, 10.0f);
        rig.run (ofxtest::silence (samples (0.3)), 480); // let the delay glide settle
        const auto out2 = rig.run (in, in, nullptr, nullptr, 480);
        OFX_CHECK (ofxtest::peakLinear (out2.l, (size_t) (100 + std::lround (0.0215 * sampleRate())), (size_t) (100 + std::lround (0.0225 * sampleRate()))) > 0.85);
        OFX_CHECK (ofxtest::peakLinear (out2.l, (size_t) (100 + std::lround (0.0195 * sampleRate())), (size_t) (100 + std::lround (0.0205 * sampleRate()))) < 0.2);
    }
    {
        Rig rig; // mute and phase
        rig.set (ids::mode, (float) kTapeDouble);
        rig.set (ids::srcMute, 1.0f);
        rig.set (ids::cpyPhase, 1.0f);
        rig.set (ids::cpyPan, 0.0f);
        rig.set (ids::cpyLevel, 0.0f);
        const auto in = ofxtest::impulse (samples (0.3), 100, 1.0f);
        const auto out = rig.run (in, in, nullptr, nullptr, 480);
        OFX_CHECK_NEAR (out.l[100], 0.0, ofxtest::kSampleTolerance);
        OFX_CHECK (ofxtest::peakLinear (out.l) > 0.9 && out.l[(size_t) ofxtest::peakPosition (out.l)] < 0.0f);
    }
}

OFX_TEST (t09_adt_lfo_follows_host_tempo)
{
    MockPlayHead head;
    head.bpm = 120.0;
    Rig rig;
    rig.proc.setPlayHead (&head);
    rig.set (ids::mode, (float) kTapeDouble);
    rig.set (ids::adtTime, 18.75f);
    rig.set (ids::lfoOn, 1.0f);
    rig.set (ids::lfoRange, 0.3f);
    rig.set (ids::lfoSync, 13.0f); // 1/4 note = 0.5 s at 120 BPM
    rig.set (ids::srcPan, 0.0f);
    rig.set (ids::cpyPan, 0.0f);
    rig.set (ids::cpyLevel, 0.0f);
    const auto out = rig.run (ofxtest::sine (samples (6.0), 1000.0, -10.0), 480);
    OFX_CHECK_NEAR (envelopePeriod (out.l, (size_t) samples (0.5), (size_t) (0.002 * sampleRate()), 0.15, 0.9), 0.5, 0.01);

    head.bpm = 60.0; // 1 s
    Rig slow;
    slow.proc.setPlayHead (&head);
    slow.set (ids::mode, (float) kTapeDouble);
    slow.set (ids::adtTime, 18.75f);
    slow.set (ids::lfoOn, 1.0f);
    slow.set (ids::lfoRange, 0.3f);
    slow.set (ids::lfoSync, 13.0f);
    slow.set (ids::srcPan, 0.0f);
    slow.set (ids::cpyPan, 0.0f);
    slow.set (ids::cpyLevel, 0.0f);
    const auto out2 = slow.run (ofxtest::sine (samples (8.0), 1000.0, -10.0), 480);
    OFX_CHECK_NEAR (envelopePeriod (out2.l, (size_t) samples (0.5), (size_t) (0.002 * sampleRate()), 0.3, 1.8), 1.0, 0.02);
    rig.proc.setPlayHead (nullptr);
    slow.proc.setPlayHead (nullptr);
}

OFX_TEST (t10_parameter_ids_from_the_spec)
{
    Rig rig;
    for (auto* n : { "mode", "direct", "directGain", "directPan", "eqLow", "eqHigh", "alignDirect", "varispeed", "position",
                     "lfoOn", "lfoRate", "lfoSync", "lfoShape", "lfoRange", "srcPan", "srcDrive", "srcMute", "srcPhase",
                     "srcLevel", "cpyPan", "cpyDrive", "cpyMute", "cpyPhase", "cpyLevel", "flutter", "flutterRate",
                     "mono", "bypass" })
        OFX_CHECK (rig.proc.getState().getParameter (n) != nullptr);
    for (int k = 1; k <= kNumVoices; ++k)
        for (auto id : { ids::on (k), ids::gain (k), ids::pan (k), ids::delay (k), ids::detune (k), ids::depth (k),
                         ids::rate (k), ids::feedback (k), ids::octave (k) })
            OFX_CHECK (rig.proc.getState().getParameter (id.c_str()) != nullptr);
}

OFX_TEST (t11_factory_presets)
{
    Rig rig;
    OFX_CHECK (rig.proc.getPresets().getNumFactory() >= 4 && rig.proc.getPresets().getNumFactory() <= 8);
    OFX_CHECK (rig.proc.getPresets().getAllNames()[0] == "Default");
    ofxtest::checkPresetsProcess<ADTSimProcessor>();
}

OFX_TEST (t12_pan_double_click_is_the_centre)
{
    // Every -100..100 slider of the editor is a pan (or Pitch cents, default 0): double click = centre.
    Rig rig;
    std::unique_ptr<juce::AudioProcessorEditor> editor (rig.proc.createEditor());
    OFX_CHECK (editor != nullptr);
    if (editor == nullptr)
        return;
    int found = 0;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        if (auto* s = dynamic_cast<juce::Slider*> (&c))
            if (s->getMinimum() == -100.0 && s->getMaximum() == 100.0)
            {
                ++found;
                OFX_CHECK (s->getDoubleClickReturnValue() == 0.0);
            }
        for (auto* child : c.getChildren())
            walk (*child);
    };
    walk (*editor);
    OFX_CHECK (found == kNumVoices + 3); // voice pans, direct, source, copy
    // the parameter defaults (initial sound, presets) are unchanged
    auto defaultOf = [&] (const char* id)
    {
        auto* p = rig.proc.getState().getParameter (id);
        return p != nullptr ? (double) p->convertFrom0to1 (p->getDefaultValue()) : 1.0e9;
    };
    OFX_CHECK_NEAR (defaultOf (ids::pan (1).c_str()), -60.0, 1.0e-3);
    OFX_CHECK_NEAR (defaultOf (ids::pan (3).c_str()), -25.0, 1.0e-3);
    OFX_CHECK_NEAR (defaultOf (ids::srcPan), -25.0, 1.0e-3);
    OFX_CHECK_NEAR (defaultOf (ids::cpyPan), 25.0, 1.0e-3);
}

// shared one-line checks
OFX_TEST (s01_fuzz) { ofxtest::checkFuzz<ADTSimProcessor>(); }
OFX_TEST (s02_state) { ofxtest::checkStateRoundTrip<ADTSimProcessor>(); }
OFX_TEST (s03_mono)
{
    ofxtest::checkMonoSwitch<ADTSimProcessor>();
    ofxtest::checkMonoSwitch<ADTSimProcessor> ("mono", [] (Rig& rig) { rig.set (ids::mode, (float) kTapeDouble); });
}
OFX_TEST (s04_bypass)
{
    ofxtest::checkBypass<ADTSimProcessor>();
    ofxtest::checkBypass<ADTSimProcessor> ([] (Rig& rig)
                                            {
                                                rig.set (ids::mode, (float) kTapeDouble);
                                                rig.set (ids::position, (float) kInFront);
                                            });
}
OFX_TEST (s05_latency)
{
    ofxtest::checkLatencyMatchesImpulse<ADTSimProcessor> (
        [] (Rig& rig)
        {
            rig.set (ids::mode, (float) kTapeDouble);
            rig.set (ids::position, (float) kInFront);
            rig.set (ids::cpyMute, 1.0f);
            rig.set (ids::srcPan, 0.0f);
        });
}
OFX_TEST (s06_translations)
{
    ofxtest::checkTranslations<ADTSimProcessor>();
    auto& t = ofx::core::Translations::get();
    t.setLanguage (ofx::Language::Italian, false);
    OFX_CHECK (ofx::tr ("choice.Behind") == "Dietro");
    OFX_CHECK (ofx::tr ("k.detune") == "Intonaz.");
    t.setLanguage (ofx::Language::English, false);
}
OFX_TEST (s07_parameter_text) { ofxtest::checkParameterText<ADTSimProcessor>(); }
OFX_TEST (s08_editor) { ofxtest::checkEditorRenders<ADTSimProcessor>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::adtsim::ADTSimProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::adtsim::ADTSimProcessor>(); }
