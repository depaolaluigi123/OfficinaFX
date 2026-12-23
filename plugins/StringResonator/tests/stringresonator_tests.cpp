// Tests of Officina String Resonator. Thresholds come from the sheet or from theory (stated per test), never from measurements.
#include <ofx/dsp/Fft.h>
#include <ofx/test/ProcessorTests.h>

#include <StringResonatorDsp.h>
#include <StringResonatorIds.h>
#include <StringResonatorProcessor.h>

#include <cmath>
#include <complex>
#include <vector>

using namespace ofx::stringresonator;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = StringResonatorProcessor;
constexpr double kPi = 3.14159265358979323846;

/** One voice, no detune, wet only, low cut at its minimum. */
void single (Rig<Plugin>& r, int note, double decay, double brightness, int mode = kStrings, int polarity = kPositive)
{
    r.set (ids::mode, (float) mode);
    r.set (ids::chord, (float) kCustom);
    r.set (ids::note (1), (float) note);
    r.set (ids::level (1), 0.0f);
    r.set (ids::pan (1), 0.0f);
    for (int k = 2; k <= kVoices; ++k)
        r.set (ids::level (k), -60.0f);
    r.set (ids::mix, 100.0f);
    r.set (ids::detune, 0.0f);
    r.set (ids::lowCut, 20.0f);
    r.set (ids::decay, (float) decay);
    r.set (ids::brightness, (float) brightness);
    r.set (ids::polarity, (float) polarity);
}

std::complex<double> dft (const Signal& x, double hz, double centre, double width)
{
    const double w = 2.0 * kPi * hz / ofxtest::sampleRate();
    const long a = (long) (centre - 0.5 * width), n = (long) width;
    std::complex<double> acc (0.0, 0.0);
    for (long i = 0; i < n; ++i)
    {
        const long idx = a + i;
        if (idx < 0 || idx >= (long) x.size())
            continue;
        const double win = 0.5 - 0.5 * std::cos (2.0 * kPi * (double) i / (double) n);
        acc += (double) x[(size_t) idx] * win * std::polar (1.0, -w * (double) idx);
    }
    return acc;
}

/** Frequency of the partial near `nominal` by phase advance between two frames `k` samples apart. */
double measureFreq (const Signal& x, double nominal, double start, double width, double k)
{
    const auto a = dft (x, nominal, start, width), b = dft (x, nominal, start + k, width);
    const double dphi = std::arg (b / a);
    return nominal + dphi / (2.0 * kPi * k / ofxtest::sampleRate());
}

double cents (double f, double ref) { return 1200.0 * std::log2 (f / ref); }

Signal impulseAt (double seconds, double total, float amp = 0.5f)
{
    return ofxtest::impulse (ofxtest::samples (total), ofxtest::samples (seconds), amp);
}

Signal runMidi (Rig<Plugin>& rig, const Signal& in, const juce::MidiBuffer& first, int block = 480)
{
    Signal out (in.size());
    size_t pos = 0;
    bool firstBlock = true;
    while (pos < in.size())
    {
        const int n = (int) std::min<size_t> ((size_t) block, in.size() - pos);
        rig.buffer.clear();
        for (int i = 0; i < n; ++i)
        {
            rig.buffer.setSample (0, i, in[pos + (size_t) i]);
            rig.buffer.setSample (1, i, in[pos + (size_t) i]);
        }
        juce::AudioBuffer<float> view (rig.buffer.getArrayOfWritePointers(), 2, n);
        juce::MidiBuffer empty;
        rig.proc.processBlock (view, firstBlock ? const_cast<juce::MidiBuffer&> (first) : empty);
        firstBlock = false;
        for (int i = 0; i < n; ++i)
            out[pos + (size_t) i] = rig.buffer.getSample (0, i);
        pos += (size_t) n;
    }
    return out;
}

double maxDiff (const Signal& s, size_t from, size_t to)
{
    double m = 0.0;
    for (size_t i = std::max<size_t> (from, 1); i < std::min (to, s.size()); ++i)
        m = std::max (m, (double) std::abs (s[i] - s[i - 1]));
    return m;
}
} // namespace

OFX_TEST (defaults)
{
    Rig<Plugin> rig;
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::mode), (float) kStrings));
    OFX_CHECK (ofxtest::paramNear (rig.get (ids::chord), (float) kFifths));
    OFX_CHECK_NEAR (rig.get (ids::root), 45.0, 1.0e-4);
    OFX_CHECK_NEAR (rig.get (ids::decay), 2.0, 1.0e-3);
    OFX_CHECK_NEAR (rig.get (ids::mix), 40.0, 1.0e-4);
    OFX_CHECK (rig.proc.getLatencySamples() == 0);
}

// Sheet: pitch of the ringing within +-2 cents from 55 to 880 Hz at brightness 10, 50, 100.
OFX_TEST (pitch_within_two_cents)
{
    const double fs = ofxtest::sampleRate();
    double worst = 0.0;
    for (int note : { 33, 45, 57, 69, 81 })
        for (double b : { 10.0, 50.0, 100.0 })
            for (int polarity : { kPositive, kNegative })
            {
                Rig<Plugin> rig;
                single (rig, note, 1.0, b, kStrings, polarity);
                const auto out = rig.run (impulseAt (0.3, 1.2));
                const double f0 = noteToHz (note);
                const double start = (0.3 + 0.03) * fs + 3.0 * fs / f0;
                const double f = measureFreq (out.l, f0, start, 6.0 * fs / f0, 0.1 * fs);
                const double c = cents (f, f0);
                worst = std::max (worst, std::abs (c));
                OFX_CHECK (std::abs (c) <= 2.0);
                if (std::abs (c) > 2.0)
                    std::printf ("    note %d brightness %.0f polarity %d: %.3f Hz, %.2f cents\n", note, b, polarity, f, c);
            }
    std::printf ("    worst pitch error %.3f cents\n", worst);
}

// Sheet: T60 of the fundamental within 10 % of `decay` for 0.2, 1, 5 s at brightness 100 and 60, 110..880 Hz.
OFX_TEST (t60_within_ten_percent)
{
    const double fs = ofxtest::sampleRate();
    double worst = 0.0;
    for (double decay : { 0.2, 1.0, 5.0 })
        for (double b : { 100.0, 60.0 })
            for (int note : { 45, 57, 69, 81 })
            {
                Rig<Plugin> rig;
                single (rig, note, decay, b);
                const auto out = rig.run (impulseAt (0.3, 0.3 + 0.2 + 0.6 * decay + 0.2));
                const double f0 = noteToHz (note), w = 8.0 * fs / f0;
                const double c1 = (0.3 + 0.08) * fs, c2 = c1 + 0.5 * decay * fs;
                const double a1 = std::abs (dft (out.l, f0, c1, w)), a2 = std::abs (dft (out.l, f0, c2, w));
                const double drop = 20.0 * std::log10 (a1 / a2);
                const double t60 = 60.0 * (0.5 * decay) / drop;
                const double err = t60 / decay - 1.0;
                worst = std::max (worst, std::abs (err));
                OFX_CHECK (std::abs (err) <= 0.10);
                if (std::abs (err) > 0.10)
                    std::printf ("    decay %.1f brightness %.0f note %d: T60 %.3f s (%.1f %%)\n", decay, b, note, t60, err * 100.0);
            }
    std::printf ("    worst T60 error %.2f %%\n", worst * 100.0);
}

// Theory: a loop of half the length with an inverted sign keeps only odd harmonics; the notch depth is (1 + g) / (1 - g).
OFX_TEST (negative_keeps_odd_harmonics)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    single (rig, 45, 2.0, 100.0, kStrings, kNegative);
    const int total = 1 << 18;
    const int at = ofxtest::samples (0.3);
    const auto out = rig.run (ofxtest::impulse (at + total, at, 0.5f));
    ofx::dsp::Fft fft;
    fft.setOrder (18);
    std::vector<ofx::dsp::Cpx> a ((size_t) total);
    for (int i = 0; i < total; ++i)
        a[(size_t) i] = { (double) out.l[(size_t) (at + i)], 0.0 };
    fft.forward (a.data());
    const double f0 = noteToHz (45);
    auto level = [&] (int h)
    {
        double best = 0.0;
        for (int k = (int) (h * f0 * 0.985 / fs * total); k <= (int) (h * f0 * 1.015 / fs * total); ++k)
            best = std::max (best, std::hypot (a[(size_t) k].re, a[(size_t) k].im));
        return ofxtest::toDb (best);
    };
    double oddMin = 1.0e9, evenMax = -1.0e9;
    for (int h = 1; h <= 8; ++h)
    {
        (h % 2 ? oddMin : evenMax) = h % 2 ? std::min (oddMin, level (h)) : std::max (evenMax, level (h));
    }
    std::printf ("    weakest odd %.1f dB, strongest even %.1f dB, gap %.1f dB\n", oddMin, evenMax, oddMin - evenMax);
    OFX_CHECK (oddMin - evenMax >= 30.0);
}

// Sheet: MIDI notes 60 / 64 / 67 ring at these pitches (also after the keys are released).
OFX_TEST (midi_notes_ring_at_their_pitch)
{
    const double fs = ofxtest::sampleRate();
    Rig<Plugin> rig;
    rig.set (ids::midi, 1.0f);
    rig.set (ids::detune, 0.0f);
    rig.set (ids::mix, 100.0f);
    rig.set (ids::lowCut, 20.0f);
    rig.set (ids::decay, 3.0f);
    rig.set (ids::brightness, 100.0f);
    juce::MidiBuffer first;
    for (int n : { 60, 64, 67 })
        first.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);

    // block 0 carries the note-ons; the key release is sent with the block that starts at 0.15 s
    Signal in = impulseAt (0.1, 0.8);
    Signal out (in.size());
    size_t pos = 0;
    bool released = false;
    bool firstBlock = true;
    while (pos < in.size())
    {
        const int n = (int) std::min<size_t> (480, in.size() - pos);
        rig.buffer.clear();
        for (int i = 0; i < n; ++i)
            rig.buffer.setSample (0, i, in[pos + (size_t) i]), rig.buffer.setSample (1, i, in[pos + (size_t) i]);
        juce::AudioBuffer<float> view (rig.buffer.getArrayOfWritePointers(), 2, n);
        juce::MidiBuffer m;
        if (firstBlock)
            m = first;
        if (! released && pos >= (size_t) (0.15 * fs))
        {
            for (int k : { 60, 64, 67 })
                m.addEvent (juce::MidiMessage::noteOff (1, k), 0);
            released = true;
        }
        rig.proc.processBlock (view, m);
        firstBlock = false;
        for (int i = 0; i < n; ++i)
            out[pos + (size_t) i] = rig.buffer.getSample (0, i);
        pos += (size_t) n;
    }
    const double tail = ofxtest::peakDb (out, (size_t) (0.3 * fs), (size_t) (0.4 * fs));
    std::printf ("    ring after release (0.3..0.4 s): %.1f dBFS\n", tail);
    OFX_CHECK (tail > -60.0 && "the strings keep ringing after the keys are released");
    for (int n : { 60, 64, 67 })
    {
        const double f0 = noteToHz (n);
        const double f = measureFreq (out, f0, 0.3 * fs, 0.25 * fs, 0.1 * fs);
        std::printf ("    note %d: %.3f Hz (%.2f cents)\n", n, f, cents (f, f0));
        OFX_CHECK (std::abs (cents (f, f0)) <= 2.0);
    }
}

// Sheet: mix 0 is an exact null against the input.
OFX_TEST (mix_zero_is_exact)
{
    Rig<Plugin> rig;
    rig.set (ids::mix, 0.0f);
    const auto in = ofxtest::noise (ofxtest::samples (1.0), 0.5f, 3);
    const auto out = rig.run (in, 480);
    bool same = true;
    for (size_t i = 0; i < in.size(); ++i)
        same = same && ofxtest::sampleNear (out.l[i], in[i]) && ofxtest::sampleNear (out.r[i], in[i]);
    OFX_CHECK (same);
}

// Sheet: decay 20 s, all voices, full-scale noise for 10 s stays bounded and finite.
OFX_TEST (long_decay_full_scale_noise_is_bounded)
{
    for (int mode : { kStrings, kComb })
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) mode);
        rig.set (ids::decay, 20.0f);
        rig.set (ids::brightness, 100.0f);
        rig.set (ids::mix, 100.0f);
        rig.set (ids::chord, (float) kOctaves);
        const auto in = ofxtest::noise (ofxtest::samples (10.0), 1.0f, 8);
        const auto out = rig.run (in, ofxtest::noise (ofxtest::samples (10.0), 1.0f, 9), nullptr, nullptr, 480);
        const double pk = std::max (ofxtest::peakLinear (out.l), ofxtest::peakLinear (out.r));
        std::printf ("    mode %d: peak %.2f\n", mode, pk);
        OFX_CHECK (ofxtest::allFinite (out.l) && ofxtest::allFinite (out.r));
        OFX_CHECK (pk < 16.0);
    }
}

// Sheet: no clicks on chord change. Derived threshold: the largest sample step in the 150 ms after the change is at
// most 1.5 times the larger of the steps in the 0.8 s before it and in the settled state 0.5 s later (a click is an outlier, resonant noise is stationary).
OFX_TEST (no_clicks_on_changes)
{
    const double fs = ofxtest::sampleRate();
    struct Change
    {
        const char* name;
        const char* id;
        float value;
    };
    const Change changes[] = { { "chord", ids::chord, (float) kMinor }, { "root", ids::root, 50.0f }, { "mode", ids::mode, (float) kComb },
                               { "polarity", ids::polarity, (float) kNegative }, { "decay", ids::decay, 0.3f } };
    for (const auto& ch : changes)
    {
        Rig<Plugin> rig;
        rig.set (ids::mix, 100.0f);
        const auto in = ofxtest::noise (ofxtest::samples (1.9), 0.1f, 5);
        Signal a (in.begin(), in.begin() + ofxtest::samples (1.0)), b (in.begin() + ofxtest::samples (1.0), in.end());
        const auto o1 = rig.run (a);
        rig.set (ch.id, ch.value);
        const auto o2 = rig.run (b);
        Signal all = o1.l;
        all.insert (all.end(), o2.l.begin(), o2.l.end());
        const double before = maxDiff (all, (size_t) (0.2 * fs), (size_t) fs);
        const double after = maxDiff (all, (size_t) fs, (size_t) (1.15 * fs));
        const double settled = maxDiff (all, (size_t) (1.5 * fs), all.size());
        const double ref = std::max (before, settled);
        std::printf ("    %s: step before %.4f, after %.4f, settled %.4f (ratio %.2f)\n", ch.name, before, after, settled, after / ref);
        OFX_CHECK (after <= 1.5 * ref);
    }
}

OFX_TEST (block_size_independent)
{
    const auto in = ofxtest::noise (ofxtest::samples (1.5), 0.3f, 12);
    Rig<Plugin> a, b;
    for (auto* r : { &a, &b })
    {
        r->set (ids::mix, 100.0f);
        r->set (ids::chord, (float) kMajor7);
    }
    const auto oa = a.run (in, in, nullptr, nullptr, std::vector<int> { 1, 7, 64, 333 });
    const auto ob = b.run (in, in, nullptr, nullptr, std::vector<int> { 4096 });
    const double db = ofxtest::nullDb (oa.l, ob.l);
    std::printf ("    block sizes 1..333 vs 4096: %.1f dB\n", db);
    OFX_CHECK (db < -100.0);
}

OFX_TEST (loop_design_is_exact)
{
    // The total loop delay (integer + all-pass + low-pass phase delay) is the period, for any pitch and rate.
    const double fs = ofxtest::sampleRate();
    double worst = 0.0;
    for (double note = 24.0; note <= 96.0; note += 1.7)
        for (bool neg : { false, true })
        {
            const double f0 = noteToHz (note), w = 2.0 * kPi * f0 / fs;
            const auto d = designLoop (fs, f0, neg, 2.0, poleForCutoff (fs, 6000.0));
            const double f = (1.0 - d.a) / (1.0 + d.a);
            const double tauAp = 2.0 / w * std::atan (f * std::tan (0.5 * w));
            const double total = d.n + tauAp + onePolePhaseDelay (d.p, w);
            worst = std::max (worst, std::abs (total - (neg ? 0.5 : 1.0) * fs / f0));
            OFX_CHECK (d.g * (neg ? -1.0 : 1.0) <= kMaxLoopGain + 1.0e-12);
        }
    std::printf ("    worst loop delay error %.2e samples\n", worst);
    OFX_CHECK (worst < 1.0e-6);
}

OFX_TEST (fuzz) { ofxtest::checkFuzz<Plugin>(); }
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (latency)
{
    ofxtest::checkLatencyMatchesImpulse<Plugin> ([] (Rig<Plugin>& r) { r.set (ids::mix, 0.0f); });
}
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

OFX_TEST (note_names_and_text)
{
    Rig<Plugin> rig;
    auto* root = rig.proc.getState().getParameter (ids::root);
    OFX_CHECK (root->getText (root->getDefaultValue(), 16) == "A2");
    OFX_CHECK_NEAR (root->convertFrom0to1 (root->getValueForText ("C#3")), 49.0, 1.0e-3);
    OFX_CHECK_NEAR (root->convertFrom0to1 (root->getValueForText ("Bb2")), 46.0, 1.0e-3);
}

OFX_TEST (processing_cost_information)
{
    if (ofxtest::skipCpuCheck())
        return;
    const auto in = ofxtest::noise (ofxtest::samples (4.0), 0.3f, 5);
    for (int mode : { kStrings, kComb })
    {
        Rig<Plugin> rig;
        rig.set (ids::mode, (float) mode);
        const double start = juce::Time::getMillisecondCounterHiRes();
        rig.run (in);
        std::printf ("    mode %d, six voices stereo: %.2f %% of one core\n", mode,
                     (juce::Time::getMillisecondCounterHiRes() - start) / 40.0);
    }
}

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::stringresonator::StringResonatorProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::stringresonator::StringResonatorProcessor>(); }
