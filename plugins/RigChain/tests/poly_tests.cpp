// OfficinaFX Rig Chain - the Poly mode of the guitar synth, with scripted notes in place of the detector. GPLv3.
#include <ofx/test/OfxTest.h>

#include <SynthPedal.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <complex>
#include <initializer_list>
#include <vector>

using namespace ofx::rigchain;
using ofxtest::Signal;

namespace
{
using Knobs = std::array<float, kMaxKnobs>;
enum { kSub, kOctave, kVoice, kFilter, kSens, kMix, kDetune, kShape, kRes, kAttack, kSustain, kRelease, kGlide, kRate, kDepth,
       kWave, kSubWave, kType, kTarget, kMode, kInput };

double fs() { return ofxtest::sampleRate(); }
int samples (double s) { return ofxtest::samples (s); }
double toDb (double v) { return ofxtest::toDb (std::max (v, 1.0e-12)); }
double hzOf (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }

struct Note
{
    int note;
    double from, to;
    float level;
};

/** Plays a list of notes on the time line of the pushed samples; like a real detector it reports
    them a little after their attack. */
class Scripted : public PolyTracker
{
public:
    explicit Scripted (std::vector<Note> n, int* count = nullptr) : list (std::move (n)), pushes (count) {}
    void prepare (double rate, bool) override
    {
        sr = rate;
        reset();
    }
    void reset() override
    {
        time = 0;
        events.clear();
        size = 0;
    }
    void push (float) override
    {
        if (pushes != nullptr)
            ++*pushes;
        for (const auto& n : list)
        {
            if (time == (long) ((n.from + kLate) * sr))
                events.push_back ({ true, n.note, n.level * 4.0f, 0.0f, time });
            if (time == (long) (n.to * sr))
                events.push_back ({ false, n.note, 0.0f, 0.0f, time });
        }
        ++time;
    }
    static constexpr double kLate = 0.02;
    bool pop (Event& e) override
    {
        if (events.empty())
            return false;
        e = events.front();
        events.erase (events.begin());
        return true;
    }
    Notes notes() const override
    {
        size = 0;
        for (const auto& n : list)
            if (time > (long) ((n.from + kLate) * sr) && time <= (long) (n.to * sr) && size < (int) active.size())
                active[(size_t) size++] = { n.note, n.level, (float) hzOf (n.note), 1.0f };
        return { active.data(), size };
    }

private:
    std::vector<Note> list;
    int* pushes;
    double sr = 48000.0;
    long time = 0;
    std::vector<Event> events;
    mutable std::array<ofx::dsp::PolyPitchDetector::ActiveNote, 16> active {};
    mutable int size = 0;
};

Knobs plain (std::initializer_list<std::pair<int, float>> changes = {})
{
    const auto& info = pedalInfo (GuitarSynth);
    Knobs k {};
    for (int i = 0; i < kMaxKnobs; ++i)
        k[(size_t) i] = info.knobs[i].def;
    const auto set = [&] (int i, float v) { k[(size_t) i] = knobPosition (info.knobs[i], v); };
    set (kSub, 0.0f);
    set (kVoice, 100.0f);
    set (kFilter, 12000.0f);
    set (kSens, 0.0f);
    set (kMix, 100.0f);
    set (kDetune, 0.0f);
    set (kRes, 1.09f);
    set (kSustain, 0.0f);
    set (kGlide, 0.0f);
    set (kMode, 1.0f);
    for (const auto& c : changes)
        set (c.first, c.second);
    return k;
}

std::unique_ptr<GuitarSynthPedal> synthWith (const std::vector<Note>& notes, int* pushes = nullptr, double rate = 0.0)
{
    auto pedal = std::make_unique<GuitarSynthPedal>();
    pedal->setTrackers (std::make_unique<Scripted> (notes, pushes), std::make_unique<Scripted> (notes, pushes));
    pedal->prepare (rate > 0.0 ? rate : fs(), 128);
    return pedal;
}

/** The input of a strum: a sine per note, with the level the script reports. */
Signal strum (const std::vector<Note>& notes, double seconds)
{
    Signal s ((size_t) samples (seconds), 0.0f);
    for (const auto& n : notes)
        for (int i = samples (n.from); i < std::min ((int) s.size(), samples (n.to)); ++i)
        {
            const double t = i / fs() - n.from;
            s[(size_t) i] += (float) (n.level * std::min (1.0, t / 0.003) * std::min (1.0, (n.to - i / fs()) / 0.003)
                                      * std::sin (2.0 * ofxtest::kTestPi * hzOf (n.note) * t));
        }
    return s;
}

Signal run (GuitarSynthPedal& pedal, const Knobs& k, const Signal& in)
{
    Signal l = in, r = in;
    for (size_t i = 0; i < in.size(); i += 128)
    {
        pedal.setKnobs (k.data(), {});
        pedal.process (l.data() + i, r.data() + i, (int) std::min<size_t> (128, in.size() - i));
    }
    return l;
}

double rms (const Signal& s, double from, double to)
{
    double e = 0.0;
    const int a = samples (from), b = std::min ((int) s.size(), samples (to));
    for (int i = a; i < b; ++i)
        e += (double) s[(size_t) i] * s[(size_t) i];
    return std::sqrt (e / std::max (1, b - a));
}

double amp (const Signal& s, double hz, double from, double to)
{
    std::complex<double> sum {};
    const int a = samples (from), b = std::min ((int) s.size(), samples (to));
    double norm = 0.0;
    for (int i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * (i - a) / (b - a));
        sum += w * s[(size_t) i] * std::polar (1.0, -2.0 * ofxtest::kTestPi * hz * i / fs());
        norm += w;
    }
    return 2.0 * std::abs (sum) / norm;
}

double largestStep (const Signal& s, double from, double to)
{
    double m = 0.0;
    for (int i = std::max (1, samples (from)); i < std::min ((int) s.size(), samples (to)); ++i)
        m = std::max (m, (double) std::abs (s[(size_t) i] - s[(size_t) i - 1]));
    return m;
}

/** A six string chord, 15 ms from string to string. */
std::vector<Note> chord (double from, double to, float level)
{
    std::vector<Note> n;
    int i = 0;
    for (int note : { 40, 47, 52, 56, 59, 64 })
        n.push_back ({ note, from + 0.015 * i++, to, level });
    return n;
}

int held (const GuitarSynthPedal& p)
{
    int n = 0;
    for (int i = 0; i < GuitarSynthPedal::kVoices; ++i)
        n += p.isVoiceHeld (i) ? 1 : 0;
    return n;
}
} // namespace

OFX_TEST (poly_plays_the_notes_of_a_strummed_chord)
{
    const auto notes = chord (0.1, 1.2, 0.05f);
    auto pedal = synthWith (notes);
    const auto out = run (*pedal, plain ({ { kWave, 0.0f } }), strum (notes, 1.1)); // sines: only the notes
    OFX_CHECK (held (*pedal) == 6);
    std::vector<int> sounding;
    for (int i = 0; i < GuitarSynthPedal::kVoices; ++i)
        sounding.push_back (pedal->getVoiceNote (i));
    std::sort (sounding.begin(), sounding.end());
    OFX_CHECK ((sounding == std::vector<int> { 40, 47, 52, 56, 59, 64 }));
    double weakest = 1.0e9, other = 0.0;
    for (const auto& n : notes)
        weakest = std::min (weakest, amp (out, hzOf (n.note), 0.4, 1.0));
    for (int wrong : { 45, 50, 54, 61, 63 })
        other = std::max (other, amp (out, hzOf (wrong), 0.4, 1.0));
    std::printf ("    chord: weakest note %.1f dB, strongest line of a note that is not played %.1f dB\n", toDb (weakest), toDb (other));
    OFX_CHECK (toDb (weakest / other) > 30.0);
}

OFX_TEST (poly_loudness_against_mono)
{
    const std::vector<Note> one { { 57, 0.05, 2.0, 0.1f } };
    const auto in = strum (one, 1.2);
    auto a = synthWith (one), b = synthWith (one);
    const double mono = rms (run (*a, plain ({ { kMode, 0.0f } }), in), 0.5, 1.1), poly = rms (run (*b, plain(), in), 0.5, 1.1);
    const auto six = chord (0.05, 2.0, 0.05f);
    const auto in6 = strum (six, 1.2);
    auto c = synthWith (six);
    const auto out = run (*c, plain ({ { kOctave, 100.0f }, { kSub, 100.0f } }), in6);
    double peak = 0.0, peakIn = 0.0;
    for (size_t i = 0; i < out.size(); ++i)
    {
        peak = std::max (peak, (double) std::abs (out[i]));
        peakIn = std::max (peakIn, (double) std::abs (in6[i]));
    }
    auto d = synthWith (six);
    const double chordLevel = rms (run (*d, plain(), in6), 0.5, 1.1);
    std::printf ("    one note: poly %+.1f dB against mono; chord against its input %+.1f dB (mono note %+.1f dB); peak of six with all parts %.1f dBFS (input %.1f)\n",
                 toDb (poly / mono), toDb (chordLevel / rms (in6, 0.5, 1.1)), toDb (mono / rms (in, 0.5, 1.1)), toDb (peak), toDb (peakIn));
    OFX_CHECK (std::abs (toDb (poly / mono)) <= 3.0);
    OFX_CHECK (peak < 1.0);
}

OFX_TEST (poly_voices_are_reused_and_released_without_clicks)
{
    auto notes = chord (0.1, 0.6, 0.05f);
    const auto next = chord (0.7, 1.2, 0.05f);
    for (auto n : next)
    {
        n.note += 2;
        notes.push_back (n);
    }
    notes.push_back ({ 76, 0.9, 1.1, 0.05f }); // a seventh note: a voice is taken over
    auto pedal = synthWith (notes);
    const auto in = strum (notes, 1.8);
    const auto out = run (*pedal, plain ({ { kRelease, 60.0f } }), in);
    OFX_CHECK (held (*pedal) == 0);
    for (int i = 0; i < GuitarSynthPedal::kVoices; ++i)
        OFX_CHECK (pedal->getVoiceNote (i) == -1);
    const double steady = largestStep (out, 0.35, 0.55), all = largestStep (out, 0.0, 1.8);
    std::printf ("    largest step %.2f of the one of the held chord; left after the release %.1f dBFS\n", all / steady, toDb (rms (out, 1.7, 1.8)));
    OFX_CHECK (all < 1.6 * steady);
    OFX_CHECK (toDb (rms (out, 1.7, 1.8)) < -90.0);

    auto bass = synthWith (chord (0.0, 1.0, 0.05f));
    run (*bass, plain ({ { kInput, 1.0f } }), strum (chord (0.0, 1.0, 0.05f), 0.5));
    OFX_CHECK (held (*bass) == 4);
}

OFX_TEST (mono_does_not_feed_the_poly_detector_and_changes_do_not_click)
{
    const std::vector<Note> one { { 57, 0.05, 3.0, 0.1f } };
    const auto in = strum (one, 1.2);
    int pushes = 0;
    auto pedal = synthWith (one, &pushes);
    run (*pedal, plain ({ { kMode, 0.0f } }), in);
    OFX_CHECK (pushes == 0);

    auto changing = synthWith (one);
    Signal l = in, r = in;
    const auto mono = plain ({ { kMode, 0.0f } }), poly = plain();
    for (size_t i = 0; i + 128 <= l.size(); i += 128)
    {
        const double t = (double) i / fs();
        changing->setKnobs ((t > 0.4 && t < 0.8 ? poly : mono).data(), {});
        changing->process (l.data() + i, r.data() + i, 128);
    }
    const double steady = largestStep (l, 0.2, 0.39), all = largestStep (l, 0.39, 1.19);
    std::printf ("    mono <-> poly: largest step %.2f of the steady one\n", all / steady);
    OFX_CHECK (all < 1.6 * steady);
}

OFX_TEST (poly_cpu_and_the_real_detector)
{
    const auto six = chord (0.0, 10.0, 0.05f);
    const double rate = 48000.0;
    Signal in (48000, 0.0f);
    for (const auto& n : six)
        for (size_t i = 0; i < in.size(); ++i)
            for (int h = 1; h <= 4; ++h)
                in[i] += (float) (0.03 / h * std::sin (2.0 * ofxtest::kTestPi * hzOf (n.note) * h * (double) i / rate));
    const auto all = plain ({ { kOctave, 70.0f }, { kSub, 50.0f }, { kDetune, 12.0f }, { kFilter, 2000.0f }, { kSens, 50.0f } });
    for (int real = 0; real < 2; ++real)
    {
        std::vector<double> blocks (48000 / 128, 1.0e9); // every block timed in five runs, its best taken
        int voices = 0;
        for (int pass = 0; pass < 5; ++pass)
        {
            std::unique_ptr<GuitarSynthPedal> pedal;
            if (real == 0)
                pedal = synthWith (six, nullptr, rate);
            else
            {
                pedal = std::make_unique<GuitarSynthPedal>();
                pedal->prepare (rate, 128);
            }
            Signal l = in, r = in;
            for (size_t i = 0; i < blocks.size(); ++i)
            {
                const auto start = std::chrono::steady_clock::now();
                pedal->setKnobs (all.data(), {});
                pedal->process (l.data() + 128 * i, r.data() + 128 * i, 128);
                blocks[i] = std::min (blocks[i], std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count());
            }
            voices = held (*pedal);
        }
        double best = 0.0;
        for (double t : blocks)
            best += 100.0 * t / (128.0 * (double) blocks.size() / rate);
        std::printf ("    poly, six voices with all parts, 48 kHz: %.2f %% with %s (%d voices held)\n", best,
                     real == 0 ? "scripted notes" : "the detector", voices);
        OFX_CHECK (real == 1 || ofxtest::skipCpuCheck() || best <= 30.0);
    }
}

OFX_TEST (poly_knobs_of_an_older_state_keep_the_former_sound)
{
    // states saved before Mode and Input existed hold 0.5 there
    auto former = plain ({ { kMode, 0.0f }, { kInput, 1.0f } }), older = former;
    older[kMode] = older[kInput] = 0.5f;
    const std::vector<Note> one { { 33, 0.05, 1.0, 0.1f } };
    auto a = synthWith (one), b = synthWith (one);
    const auto in = strum (one, 1.0);
    OFX_CHECK (run (*a, older, in) == run (*b, former, in));
}
