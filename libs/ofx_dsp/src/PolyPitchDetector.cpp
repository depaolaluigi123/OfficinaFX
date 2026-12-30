// OfficinaFX - streaming polyphonic note tracker for plucked strings. GPLv3.
//
// Every 8 ms the last 40, 90 and 180 ms of the (decimated) input are turned into spectra; a small network, the same for
// every note, reads what they hold at the note's sub harmonics, fundamental and harmonics and says how likely the note
// is to be sounding and to have just been plucked (PolyPitchNet.h). Around it, this file finds the attacks on the time
// signal, decides when a note starts, is plucked again or ends, and places those events on the input time line.
#include <ofx/dsp/PolyPitchDetector.h>

#include "PolyPitchNet.h"
#include "PolyPitchVerify.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace ofx::dsp
{
using namespace polyimpl;

namespace
{
constexpr int kQueue = 128;
constexpr int kRecord = 64;           // frames of what the network said, for the decisions that listen long
constexpr int kOnsets = 24;
constexpr int kEnergyRing = 1024;   // blocks of 1 ms
constexpr int kSignalRing = 8192;   // decimated samples kept to find when a note came
constexpr double kMarginSeconds = 0.012; // added to the look-ahead to make up the latency
constexpr int kStartHarm[] = { 1, 3, 4, 5, 6 };  // fundamental and harmonics 2..5 in kHarmonics
constexpr int kRelatives[] = { -24, -19, -12, -7, -2, -1, 1, 2, 7, 12, 19, 24 };
constexpr int kHeld = 256;             // events waiting for their second look
constexpr double kReviewFrom = 0.15;   // listening this long or more: decide early, look again at the end
constexpr double kFirstWait = 0.09;    // the early decision
constexpr float kCandidate = 0.3f;  // probability from which a silent note is put before the second classifier
}

struct PolyPitchDetector::Impl
{
    static constexpr int kDescription = verify::kIn;

    struct Voice
    {
        bool on = false;
        std::int64_t start = 0;  // decimated samples
        std::int64_t lastOff = -1000000;
        int low = 0;             // frames in a row under the release threshold
        float level = 0.0f, peak = 0.0f, hz = 0.0f, confidence = 0.0f;
        int number = 0;          // tells one start of a note from the next
    };

    struct Onset
    {
        std::int64_t at = -1000000;  // decimated samples
        std::int64_t frame = 0;
        float strength = 0.0f;       // how much the treble jumped, dB
        bool judged = false;         // the sounding notes have been asked whether it plucked them again
    };

    struct Waiting
    {
        NoteEvent event;
        std::int64_t at = 0;     // decimated samples
        int p = 0, voice = 0;    // which note, and which of its starts
        bool dead = false;
        float first = 0.0f;      // what the second classifier said at the early decision
    };

    std::array<Waiting, kHeld> waitingEvents {};
    int numWaiting = 0, voiceCount = 0;
    float reviewThreshold = 0.5f;
    mutable float lastVerdict = 0.0f;

    Config cfg;
    Analyzer analyzer;
    Net net;
    double fs = 48000.0, a4 = 440.0;
    double sensitivity = 0.5, lookAhead = 0.05, gateDb = -60.0, retrigger = 0.5, releaseDb = 34.0;
    int maxNotes = 6, lowest = 38, highest = 88;

    std::array<Voice, kPitches> voices {};
    std::array<float, kPitches> active {}, struck {}, smooth {};
    std::array<std::array<float, kPitches>, kRecord> struckPast {}, activePast {};
    struct Pending
    {
        std::int64_t at = -1, onsets = -1;
        float ratio = 1.0f;
    };
    std::array<Pending, kPitches> pending {}; // where a candidate that is still being listened to began
    std::int64_t onsetCount = 0;
    std::array<ActiveNote, kMaxNotes + 1> sounding {};
    int numSounding = 0;

    std::array<NoteEvent, kQueue> queue {};
    int qRead = 0, qWrite = 0;

    // input time and attacks
    std::int64_t inputCount = 0, decCount = 0;
    std::array<float, kSignalRing> signal {};
    std::vector<float> taper;       // window of the two sides of the onset search
    std::array<int, kPitches> above {}; // frames in a row over the threshold
    std::array<int, kPitches> sure {};  // frames in a row the first network had no doubt
    int blockLen = 12, blockFill = 0;
    double blockHf = 0.0, blockAll = 0.0, prevSample = 0.0;
    std::array<float, kEnergyRing> hf {}, all {};
    std::int64_t blocks = 0;
    std::array<Onset, kOnsets> onsets {};
    int onsetPos = 0;
    std::vector<float> lastLog[3];
    int logPos = 0;
    std::array<float, 64> flux {};
    float inputRms = 0.0f;

    bool reviewing() const noexcept { return lookAhead >= kReviewFrom; }
    /** How long after an attack a note is first decided. */
    double firstWait() const noexcept { return reviewing() ? kFirstWait : lookAhead; }

    void emit (bool on, int p, std::int64_t at, float velocity, float cents) noexcept
    {
        const NoteEvent event { on, kLow + p, velocity, cents,
                                at * analyzer.getDecimation() - analyzer.filterDelay() };
        if (reviewing() && numWaiting < kHeld)
        {
            waitingEvents[(size_t) numWaiting++] = { event, at, p, voices[(size_t) p].number, false, lastVerdict };
            return;
        }
        deliver (event);
    }

    void deliver (NoteEvent event) noexcept
    {
        const auto latency = latencyFor (lookAhead);
        event.sample = std::clamp (event.sample, std::max<std::int64_t> (0, inputCount - latency), inputCount);
        const int next = (qWrite + 1) % kQueue;
        if (next == qRead) // full: drop the oldest
            qRead = (qRead + 1) % kQueue;
        queue[(size_t) qWrite] = event;
        qWrite = next;
    }

    /** How long the note waiting at index i has lasted (decimated samples). */
    std::int64_t lastedFor (const Waiting& w, int i) const noexcept
    {
        for (int j = i + 1; j < numWaiting; ++j)
        {
            const auto& other = waitingEvents[(size_t) j];
            if (other.p == w.p && other.voice == w.voice && ! other.event.on)
                return other.at - w.at;
        }
        return decCount - w.at;
    }

    /** Long listening: a note decided early is looked at again when its time has come, with all that was heard since,
        and only then let out (or dropped, with its end). */
    void review() noexcept
    {
        if (numWaiting == 0)
            return;
        const auto hold = (std::int64_t) (lookAhead * analyzer.getRate()) - analyzer.getHop();
        int kept = 0;
        for (int i = 0; i < numWaiting; ++i)
        {
            const auto w = waitingEvents[(size_t) i];
            if (w.dead) // the end of a note that was dropped
                continue;
            if (reviewing() && decCount - w.at < hold)
            {
                waitingEvents[(size_t) kept++] = w;
                continue;
            }
            if (w.event.on && w.first < 1.0f && ! accepted (w.p, w.at, false, true, 1.0f, // the two looks are weighed together
                                         std::max (0.02f, 2.0f * reviewThreshold - w.first), lastedFor (w, i)))
            {
                for (int j = i + 1; j < numWaiting; ++j)
                {
                    auto& other = waitingEvents[(size_t) j];
                    if (other.p == w.p && other.voice == w.voice && ! other.event.on)
                        other.dead = true;
                }
                auto& v = voices[(size_t) w.p];
                if (v.on && v.number == w.voice)
                {
                    v.on = false;
                    v.low = 0;
                    v.lastOff = decCount;
                }
                continue;
            }
            deliver (w.event);
        }
        numWaiting = kept;
    }

    int latencyFor (double seconds) const noexcept
    {
        return (int) std::ceil ((seconds + kMarginSeconds) * fs) + analyzer.filterDelay();
    }

    void reset() noexcept
    {
        analyzer.reset();
        for (auto& v : voices)
            v = Voice {};
        active.fill (0.0f);
        struck.fill (0.0f);
        smooth.fill (0.0f);
        for (auto& s : struckPast)
            s.fill (0.0f);
        for (auto& s : activePast)
            s.fill (0.0f);
        pending.fill (Pending {});
        onsetCount = 0;
        numSounding = 0;
        numWaiting = 0;
        voiceCount = 0;
        qRead = qWrite = 0;
        inputCount = decCount = 0;
        signal.fill (0.0f);
        above.fill (0);
        sure.fill (0);
        blockFill = 0;
        blockHf = blockAll = prevSample = 0.0;
        hf.fill (0.0f);
        all.fill (0.0f);
        blocks = 0;
        onsets.fill (Onset {});
        onsetPos = 0;
        for (auto& l : lastLog)
            std::fill (l.begin(), l.end(), 0.0f);
        logPos = 0;
        flux.fill (0.0f);
        inputRms = 0.0f;
    }

    void sample (float x) noexcept
    {
        ++inputCount;
        if (! analyzer.decimate (std::isfinite (x) ? std::clamp ((double) x, -16.0, 16.0) : 0.0))
            return;
        ++decCount;
        const double y = analyzer.last();
        signal[(size_t) ((decCount - 1) % kSignalRing)] = (float) y;
        const double d = y - prevSample;
        prevSample = y;
        blockHf += d * d;
        blockAll += y * y;
        if (++blockFill >= blockLen)
        {
            hf[(size_t) (blocks % kEnergyRing)] = (float) (blockHf / blockLen);
            all[(size_t) (blocks % kEnergyRing)] = (float) (blockAll / blockLen);
            ++blocks;
            blockFill = 0;
            blockHf = blockAll = 0.0;
        }
        if (analyzer.push (y))
            frame();
    }

    /** The place (decimated samples) of the sharpest rise of the energy in the last 45 ms. */
    std::int64_t locateAttack() const noexcept
    {
        double best = -1.0;
        std::int64_t where = blocks - 3;
        for (std::int64_t b = std::max<std::int64_t> (0, blocks - 45); b < blocks; ++b)
        {
            double after = 0.0, before = 0.0, afterAll = 0.0, beforeAll = 0.0;
            int na = 0, nb = 0;
            for (std::int64_t i = b; i < std::min (blocks, b + 6); ++i, ++na)
            {
                after += hf[(size_t) (i % kEnergyRing)];
                afterAll += all[(size_t) (i % kEnergyRing)];
            }
            for (std::int64_t i = std::max<std::int64_t> (0, b - 14); i < b; ++i, ++nb)
            {
                before += hf[(size_t) (i % kEnergyRing)];
                beforeAll += all[(size_t) (i % kEnergyRing)];
            }
            after /= std::max (1, na);
            before /= std::max (1, nb);
            afterAll /= std::max (1, na);
            beforeAll /= std::max (1, nb);
            const double rise = std::log ((after + 1.0e-9) / (before + 1.0e-9))
                                + std::log ((afterAll + 1.0e-8) / (beforeAll + 1.0e-8));
            // the first block of the rise must itself carry energy
            const auto own = hf[(size_t) (b % kEnergyRing)];
            const double weighted = rise * (own > 0.25 * after ? 1.0 : 0.6);
            if (weighted > best)
            {
                best = weighted;
                where = b;
            }
        }
        return where * blockLen;
    }

    void detectOnset() noexcept
    {
        const float* s = analyzer.spectrum (0);
        const auto& past = lastLog[logPos];
        float f = 0.0f;
        auto& now = lastLog[(logPos + 2) % 3];
        float value[1024];
        for (int k = 0; k < 1024; ++k)
        {
            value[k] = std::log1p (300.0f * s[k + 8]);
            const float ref = std::max ({ past[(size_t) std::max (0, k - 2)], past[(size_t) k], past[(size_t) std::min (1023, k + 2)] });
            f += std::max (0.0f, value[k] - ref);
        }
        std::copy (value, value + 1024, now.begin());
        logPos = (logPos + 1) % 3;

        const auto frames = analyzer.frameCount();
        flux[(size_t) (frames % 64)] = f;
        // the previous frame is an attack if it is a peak well above the recent median
        const float c = flux[(size_t) ((frames - 1) % 64)];
        if (frames < 3 || c <= f || c < flux[(size_t) ((frames - 2) % 64)])
            return;
        float recent[24];
        for (int i = 0; i < 24; ++i)
            recent[i] = flux[(size_t) ((frames - 3 - i + 640) % 64)];
        std::nth_element (recent, recent + 12, recent + 24);
        if (c < 1.6f * recent[12] + 6.0f)
            return;
        const auto at = locateAttack();
        auto& last = onsets[(size_t) ((onsetPos + kOnsets - 1) % kOnsets)];
        if (at - last.at < (std::int64_t) (0.022 * analyzer.getRate()))
            return;
        double after = 0.0, before = 0.0;
        const std::int64_t block = at / blockLen;
        for (int i = 0; i < 12; ++i)
        {
            after += hf[(size_t) ((block + std::min<std::int64_t> (i, blocks - 1 - block) + kEnergyRing) % kEnergyRing)] / 12.0;
            before += hf[(size_t) ((block - 1 - i + 4 * kEnergyRing) % kEnergyRing)] / 12.0;
        }
        onsets[(size_t) onsetPos] = { at, frames, (float) (10.0 * std::log10 ((after + 1.0e-10) / (before + 1.0e-10))), false };
        onsetPos = (onsetPos + 1) % kOnsets;
        ++onsetCount;
    }

    /** Energy of the note's own partials in window w, `age` frames ago, as an amplitude. */
    float partials (int p, int age, int w) const noexcept
    {
        const float* v = analyzer.at (age, p);
        double sum = 0.0;
        for (int h : kStartHarm)
            sum += (double) v[h * kValues + w] * v[h * kValues + w];
        return (float) std::sqrt (sum);
    }

    /** Amplitude of note p's harmonics 1..5 in the taper-long stretch of signal starting at `from`. */
    float heard (int p, std::int64_t from) const noexcept
    {
        const int n = (int) taper.size();
        const double f0 = a4 * std::pow (2.0, (kLow + p - 69) / 12.0);
        double sum = 0.0;
        for (int h = 1; h <= 5; ++h)
        {
            const double w = kTwoPi * f0 * h / analyzer.getRate();
            if (w > 2.8)
                break;
            const double c = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const std::int64_t at = from + i;
                const double x = at >= 0 && at < decCount ? (double) signal[(size_t) (at % kSignalRing)] * taper[(size_t) i] : 0.0;
                const double v = x + c * s1 - s2;
                s2 = s1;
                s1 = v;
            }
            sum += std::max (0.0, s1 * s1 + s2 * s2 - c * s1 * s2);
        }
        return (float) (std::sqrt (sum) * 4.0 / n);
    }

    /** When note p came: where its own harmonics grew the most (searched back over the listening time), moved onto a
        detected attack if there is one close by. False if they did not clearly grow anywhere. */
    bool ownOnset (int p, std::int64_t notBefore, std::int64_t& at, float& ratio) const noexcept
    {
        const int n = (int) taper.size();
        const auto step = std::max<std::int64_t> (1, (std::int64_t) (0.003 * analyzer.getRate()));
        const auto newest = decCount - (std::int64_t) (0.008 * analyzer.getRate());
        const auto oldest = std::max<std::int64_t> ({ 0, notBefore, decCount - (std::int64_t) ((firstWait() + 0.09) * analyzer.getRate()) });
        float best = 0.0f, bestAfter = 0.0f, bestBefore = 0.0f;
        std::int64_t where = -1;
        for (auto t = newest; t >= oldest; t -= step)
        {
            const float after = heard (p, t), before = heard (p, t - n);
            if (after - before > best)
            {
                best = after - before;
                bestAfter = after;
                bestBefore = before;
                where = t;
            }
        }
        if (where < 0 || bestAfter < 1.3f * bestBefore)
            return false;
        ratio = bestAfter / (bestBefore + 1.0e-9f);
        std::int64_t nearest = -1;
        const auto reach = (std::int64_t) (0.012 * analyzer.getRate());
        for (const auto& o : onsets)
            if (o.at >= notBefore && std::abs (o.at - where) <= reach && (nearest < 0 || std::abs (o.at - where) < std::abs (nearest - where)))
                nearest = o.at;
        at = nearest >= 0 ? nearest : where;
        return true;
    }

    /** Frequency of note p from the peaks at its first harmonics in the long window. */
    float refine (int p) const noexcept
    {
        const double perHz = kNfft / analyzer.getRate();
        const double f0 = a4 * std::pow (2.0, (kLow + p - 69) / 12.0);
        const float* m = analyzer.spectrum (2);
        double sum = 0.0, weight = 0.0;
        for (int h = 1; h <= 4; ++h)
        {
            const double r = std::pow (2.0, 45.0 / 1200.0);
            const int lo = std::max (2, (int) std::floor (f0 * h / r * perHz));
            const int hi = std::min (kBins - 3, (int) std::ceil (f0 * h * r * perHz));
            int best = lo;
            for (int k = lo + 1; k <= hi; ++k)
                if (m[k] > m[best])
                    best = k;
            if (! (m[best] >= m[best - 1] && m[best] >= m[best + 1]) || m[best] <= 0.0f)
                continue;
            const double a = std::log (m[best - 1] + 1.0e-12), b = std::log (m[best] + 1.0e-12), c = std::log (m[best + 1] + 1.0e-12);
            const double den = a - 2.0 * b + c;
            const double d = den < -1.0e-9 ? std::clamp (0.5 * (a - c) / den, -0.5, 0.5) : 0.0;
            const double f = (best + d) / perHz / h;
            if (std::abs (1200.0 * std::log2 (f / f0)) > 60.0)
                continue;
            sum += f * m[best];
            weight += m[best];
        }
        return (float) (weight > 0.0 ? sum / weight : f0);
    }

    float centsOf (int p, float hz) const noexcept
    {
        return (float) (1200.0 * std::log2 (hz / (a4 * std::pow (2.0, (kLow + p - 69) / 12.0))));
    }

    static float velocityFor (float amplitude) noexcept
    {
        return std::clamp ((float) (20.0 * std::log10 (amplitude + 1.0e-6f) + 50.0f) / 44.0f, 0.02f, 1.0f);
    }

    void stop (int p, std::int64_t at) noexcept
    {
        auto& v = voices[(size_t) p];
        v.on = false;
        v.low = 0;
        v.lastOff = decCount;
        emit (false, p, std::max (at, v.start + blockLen), 0.0f, 0.0f);
    }

    void start (int p, std::int64_t at) noexcept
    {
        auto& v = voices[(size_t) p];
        v.on = true;
        v.number = ++voiceCount;
        v.low = 0;
        v.start = at;
        v.level = std::max (partials (p, 0, 0), partials (p, 0, 1));
        v.peak = v.level;
        v.hz = refine (p);
        v.confidence = active[(size_t) p];
        emit (true, p, at, velocityFor (v.level), std::clamp (centsOf (p, v.hz), -50.0f, 50.0f));
    }

    /** A decision taken late may be about a note that is already over: end it where it ended. */
    void endIfGone (int p, std::int64_t at, float offAt) noexcept
    {
        const auto frames = analyzer.frameCount();
        const int span = (int) std::min<std::int64_t> ((decCount - at) / analyzer.getHop(), kRecord - 1);
        int low = 0;
        for (int k = span - 4; k >= 0; --k)
        {
            low = activePast[(size_t) ((frames - k + 4 * kRecord) % kRecord)][(size_t) p] < offAt ? low + 1 : 0;
            if (low >= 8)
            {
                stop (p, decCount - (std::int64_t) (k + low) * analyzer.getHop());
                return;
            }
        }
    }

    /** Energy of harmonics 6..13 in the short window. */
    float treble (int p, int age) const noexcept
    {
        const float* v = analyzer.at (age, p);
        double sum = 1.0e-12;
        for (int h = 7; h < kHarm; ++h)
            sum += (double) v[h * kValues] * v[h * kValues];
        return (float) std::sqrt (sum);
    }

    /** Did the harmonics of note p go on as they were across `at`, or did something new start there? Each harmonic is
        measured twice before `at`, its frequency and decay carried forward, and compared with what is found after.
        Returns the part that was not expected (0..1) and, in `rise`, how much the harmonics grew (dB). */
    float surprise (int p, std::int64_t at, int first, int last, float& rise) const noexcept
    {
        const int n = (int) taper.size(), hopBack = n / 2;
        const double f0 = a4 * std::pow (2.0, (kLow + p - 69) / 12.0);
        double unexpected = 0.0, total = 0.0, before = 0.0, after = 0.0;
        for (int h = first; h <= last; ++h)
        {
            const double w = kTwoPi * f0 * h / analyzer.getRate();
            if (w > 2.8)
                break;
            const Cpx step { std::cos (w), -std::sin (w) };
            auto measure = [&] (std::int64_t from)
            {
                Cpx turn { 1.0, 0.0 }, sum;
                for (int i = 0; i < n; ++i)
                {
                    const std::int64_t t = from + i;
                    const double x = t >= 0 && t < decCount ? (double) signal[(size_t) (t % kSignalRing)] * taper[(size_t) i] : 0.0;
                    sum.re += x * turn.re;
                    sum.im += x * turn.im;
                    turn = turn * step;
                }
                // phase as heard from time 0
                const double start = -w * (double) from;
                return sum * Cpx { std::cos (start), std::sin (start) };
            };
            const Cpx early = measure (at - n - hopBack), late = measure (at - n), then = measure (at);
            const double a = std::sqrt (early.re * early.re + early.im * early.im), b = std::sqrt (late.re * late.re + late.im * late.im),
                         c = std::sqrt (then.re * then.re + then.im * then.im);
            const Cpx turned = late * conj (early); // phase gained in hopBack samples beyond w
            const double drift = std::atan2 (turned.im, turned.re) / hopBack * n;
            const double decay = std::clamp (std::pow ((b + 1.0e-9) / (a + 1.0e-9), (double) n / hopBack), 0.3, 1.2);
            const Cpx expected = late * Cpx { decay * std::cos (drift), decay * std::sin (drift) };
            const Cpx off = then - expected;
            unexpected += off.re * off.re + off.im * off.im;
            total += c * c + decay * decay * b * b;
            before += b * b;
            after += c * c;
        }
        rise = (float) (10.0 * std::log10 ((after + 1.0e-12) / (before + 1.0e-12)));
        return (float) std::min (1.0, unexpected / (total + 1.0e-12));
    }

    /** How much `measure` (a level, so many frames ago) has grown since before `age` frames ago, in dB / 20. */
    template <typename Measure>
    static float grown (int age, Measure&& measure) noexcept
    {
        float before = 1.0e9f, after = 1.0e-9f;
        for (int k = 1; k <= 4; ++k)
            before = std::min (before, measure (age + k));
        for (int k = 0; k <= age; ++k)
            after = std::max (after, measure (k));
        return std::log10 ((after + 1.0e-6f) / (before + 1.0e-6f));
    }

    /** What the second classifier is told about "note p starts (or starts again) at `at`". */
    void describe (int p, std::int64_t at, bool again, bool found, float ratio, std::int64_t lasted, float* x) const noexcept
    {
        const auto frames = analyzer.frameCount();
        const float rate = (float) analyzer.getRate();
        const auto& v = voices[(size_t) p];
        const int age = (int) std::clamp<std::int64_t> ((decCount - at) / analyzer.getHop() + 1, 1, kHistory - 16);
        float struckNear = 0.0f, struckSince = 0.0f;
        const int span = (int) std::clamp<std::int64_t> ((decCount - at) / analyzer.getHop() + 1, 1, kRecord - 1);
        const auto past = [this, frames] (int k) { return (size_t) ((frames - k + 4 * kRecord) % kRecord); };
        float mean = 0.0f, most = 0.0f, least = 1.0f, high = 0.0f;
        std::array<float, 12> relatives {};
        for (int k = 0; k <= span; ++k)
        {
            const float a = activePast[past (k)][(size_t) p];
            const float st = struckPast[past (k)][(size_t) p];
            mean += a;
            most = std::max (most, a);
            if (2 * k <= span)
                least = std::min (least, a);
            high += a > 0.5f ? 1.0f : 0.0f;
            if (k < 16)
                struckNear = std::max (struckNear, st);
            struckSince = std::max (struckSince, st);
            for (int r = 0; r < 12; ++r)
                if (p + kRelatives[r] >= 0 && p + kRelatives[r] < kPitches)
                    relatives[(size_t) r] += activePast[past (k)][(size_t) (p + kRelatives[r])];
        }
        const float inverse = 1.0f / (float) (span + 1);
        float loudestSince = 0.0f;
        for (int k = 0; k <= std::min (span, kHistory - 2); ++k)
            loudestSince = std::max (loudestSince, partials (p, k, 0));
        const float gate = (float) dbToGain (gateDb);
        const float reference = analyzer.reference() + 1.0e-6f;
        const float mine = std::max (partials (p, 0, 0), partials (p, 0, 1));
        float loudest = 0.0f;
        int count = 0;
        for (const auto& other : voices)
            if (other.on)
            {
                loudest = std::max (loudest, other.level);
                ++count;
            }
        float strength = 0.0f, distance = 1.0f;
        for (const auto& o : onsets)
        {
            const float away = (float) std::abs (o.at - at) / (0.1f * rate);
            if (away < distance)
            {
                distance = away;
                strength = o.strength;
            }
        }
        float lowRise = 0.0f, highRise = 0.0f;
        const float lowNew = surprise (p, at, 1, 4, lowRise), highNew = surprise (p, at, 5, 10, highRise);

        int i = 0;
        x[i++] = again ? 1.0f : 0.0f;
        x[i++] = found ? 1.0f : 0.0f;
        x[i++] = std::log10 (std::clamp (ratio, 1.0f, 100.0f));
        x[i++] = std::min (3.0f, 5.0f * (float) (decCount - at) / rate);
        x[i++] = active[(size_t) p];
        x[i++] = smooth[(size_t) p];
        x[i++] = struck[(size_t) p];
        x[i++] = struckNear;
        x[i++] = struckSince;
        x[i++] = std::min (2.0f, (float) above[(size_t) p] / 20.0f);
        for (int w = 0; w < kWin; ++w)
            x[i++] = std::log10 (partials (p, 0, w) / reference + 1.0e-4f);
        x[i++] = std::log10 (mine / gate + 1.0e-3f) / 3.0f;
        x[i++] = grown (age, [&] (int k) { return partials (p, k, 0); });
        x[i++] = grown (age, [&] (int k) { return partials (p, k, 1); });
        x[i++] = grown (age, [&] (int k) { return treble (p, k); });
        x[i++] = lowNew;
        x[i++] = highNew;
        x[i++] = lowRise / 20.0f;
        x[i++] = highRise / 20.0f;
        x[i++] = strength / 20.0f;
        x[i++] = distance;
        x[i++] = std::min (2.0f, (float) (decCount - v.lastOff) / rate);
        x[i++] = again ? std::min (2.0f, (float) (at - v.start) / rate) : 0.0f;
        x[i++] = again ? (float) std::log10 ((v.level + 1.0e-6f) / (v.peak + 1.0e-6f)) : 0.0f;
        x[i++] = (float) count / 6.0f;
        x[i++] = (float) p / (float) kPitches;
        x[i++] = cfg.instrument == Instrument::Bass ? 1.0f : 0.0f;
        x[i++] = loudest > 0.0f ? std::log10 (mine / loudest + 1.0e-3f) : 1.0f;
        for (int k : kRelatives)
        {
            const bool inside = p + k >= 0 && p + k < kPitches;
            const bool on = inside && voices[(size_t) (p + k)].on;
            x[i++] = inside ? active[(size_t) (p + k)] : 0.0f;
            x[i++] = on ? 1.0f : 0.0f;
            x[i++] = on ? std::max (0.0f, 1.0f - (float) std::abs (voices[(size_t) (p + k)].start - at) / (0.1f * rate)) : 0.0f;
            x[i++] = inside ? std::clamp (std::log10 ((partials (p + k, 0, 1) + 1.0e-6f) / (partials (p, 0, 1) + 1.0e-6f)), -2.0f, 2.0f) : 0.0f;
        }
        for (int h = 0; h < Net::kH; ++h)
            x[i++] = std::clamp (0.2f * net.hidden[(size_t) (p * Net::kH + h)], -3.0f, 3.0f);
        const float* now = analyzer.at (0, p);
        for (int h = 0; h < 7; ++h)
            for (int w = 0; w < kWin; ++w)
                x[i++] = std::min (2.0f, now[h * kValues + w] / (mine + 1.0e-6f));
        x[i++] = mean * inverse;
        x[i++] = most;
        x[i++] = least;
        x[i++] = high * inverse;
        x[i++] = (float) span / (float) kRecord;
        x[i++] = std::log10 ((partials (p, 0, 0) + 1.0e-6f) / (loudestSince + 1.0e-6f));
        for (float r : relatives)
            x[i++] = r * inverse;
        x[i++] = lasted >= 0 ? 1.0f : 0.0f; // the second look at a note decided before
        x[i++] = lasted >= 0 ? std::min (2.0f, 4.0f * (float) lasted / rate) : 0.0f;
        static_assert (kDescription == 10 + kWin + 17 + 4 * 12 + Net::kH + 7 * kWin + 6 + 12 + 2);
        assert (i == kDescription);
        (void) i;
    }

    /** The second classifier: how likely the description is of a real start. */
    static float verdict (const float* x) noexcept
    {
        float a[verify::kH1], b[verify::kH2], out[1];
        layer<verify::kIn, verify::kH1> (x, verify::w0, verify::b0, a);
        layer<verify::kH1, verify::kH2> (a, verify::w1, verify::b1, b);
        layer<verify::kH2, 1, false> (b, verify::w2, verify::b2, out);
        return 1.0f / (1.0f + std::exp (-out[0]));
    }

    bool accepted (int p, std::int64_t at, bool again, bool found, float ratio, float threshold, std::int64_t lasted = -1) const noexcept
    {
        float x[kDescription];
        describe (p, at, again, found, ratio, lasted, x);
#ifdef OFX_POLY_DUMP
        const auto seconds = [this] (std::int64_t t) { return (double) (t * analyzer.getDecimation() - analyzer.filterDelay()) / fs; };
        const float head[] = { (float) (kLow + p), (float) seconds (at), (float) ((double) inputCount / fs), again ? 1.0f : lasted >= 0 ? 2.0f : 0.0f };
        std::fwrite (head, sizeof (float), 4, stderr);
        std::fwrite (x, sizeof (float), kDescription, stderr);
#endif
        if constexpr (! verify::kTrained) // only used to collect the first training material
            return lasted >= 0 || active[(size_t) p] > (again ? 0.5f : 0.75f) && (! again || x[8] > 0.5f);
        lastVerdict = verdict (x);
        return lastVerdict > threshold;
    }

    /** Once for every attack, after listening for a while: which of the notes that were already sounding did it pluck? */
    void judgeRepeats (std::int64_t wait) noexcept
    {
        const float threshold = (float) std::clamp (0.5 - 0.6 * (retrigger - 0.5) - 0.3 * (sensitivity - 0.5), 0.05, 0.95);
        for (auto& o : onsets)
        {
            if (o.judged || o.at < 0 || decCount - o.at < wait)
                continue;
            o.judged = true;
            for (int i = 0; i < kPitches; ++i)
            {
                auto& v = voices[(size_t) i];
                if (! v.on || v.start > o.at - (std::int64_t) (0.08 * analyzer.getRate()) || active[(size_t) i] < 0.15f)
                    continue;
                if (accepted (i, o.at, true, true, 1.0f, threshold))
                {
                    stop (i, o.at);
                    start (i, o.at);
                }
            }
        }
    }

    void frame() noexcept
    {
        detectOnset();

        double e = 0.0;
        for (std::int64_t i = std::max<std::int64_t> (0, blocks - 30); i < blocks; ++i)
            e += all[(size_t) (i % kEnergyRing)];
        inputRms = (float) std::sqrt (e / 30.0);
        const float gate = (float) dbToGain (gateDb);
        const bool quiet = inputRms < gate || analyzer.reference() < 0.5f * gate;

        bool ran = false;
        if (quiet)
        {
            active.fill (0.0f);
            struck.fill (0.0f);
        }
        else
        {
            // the network at every frame for a while after an attack (where notes are decided), else every fourth
            const auto& latest = onsets[(size_t) ((onsetPos + kOnsets - 1) % kOnsets)];
            if (decCount - latest.at < (std::int64_t) (0.2 * analyzer.getRate()) || analyzer.frameCount() % 4 == 0)
            {
                net.run (analyzer, active.data(), struck.data());
                ran = true;
            }
        }

        // sensitivity .5 is the middle one
        const float offAt = (float) std::clamp (0.27 - 0.3 * (sensitivity - 0.5), 0.08, 0.5);
        float threshold = (float) std::clamp (0.62 - 0.7 * (sensitivity - 0.5), 0.1, 0.95);
        reviewThreshold = 0.65f * threshold;
        if (reviewing())
            threshold *= 0.6f; // generous now, the second look is the strict one
        struckPast[(size_t) (analyzer.frameCount() % kRecord)] = struck;
        activePast[(size_t) (analyzer.frameCount() % kRecord)] = active;
        const double rate = analyzer.getRate();
        const auto wait = (std::int64_t) (firstWait() * rate);
        const float releaseGain = (float) dbToGain (-releaseDb);

        // notes that end or are plucked again
        for (int i = 0; i < kPitches; ++i)
        {
            auto& v = voices[(size_t) i];
            smooth[(size_t) i] = 0.5f * (smooth[(size_t) i] + active[(size_t) i]);
            if (! v.on)
                continue;
            const float level = std::max (partials (i, 0, 0), partials (i, 0, 1));
            v.peak = std::max (v.peak, level);
            v.level += 0.5f * (level - v.level);
            v.confidence = smooth[(size_t) i];
            const bool faded = level < v.peak * releaseGain || level < 0.35f * gate;
            v.low = active[(size_t) i] < offAt || faded ? v.low + 1 : 0;
            if (quiet || v.low >= 8)
            {
                stop (i, decCount - (std::int64_t) v.low * analyzer.getHop());
                continue;
            }
            if (analyzer.frameCount() % 4 == 0)
                v.hz = refine (i);

        }

        judgeRepeats (wait);
        review();

        if (quiet)
        {
            collect();
            return;
        }

        // notes that start, most likely first. A second classifier has the last word, on the frames the first one ran
        for (int i = 0; i < kPitches; ++i)
        {
            above[(size_t) i] = active[(size_t) i] > kCandidate ? above[(size_t) i] + 1 : 0;
            sure[(size_t) i] = active[(size_t) i] > 0.98f ? sure[(size_t) i] + 1 : 0;
        }
        std::array<bool, kPitches> passed {};
        while (ran)
        {
            int best = -1;
            float bestP = kCandidate;
            for (int i = 0; i < kPitches; ++i)
            {
                const int note = kLow + i;
                const float p = active[(size_t) i];
                if (voices[(size_t) i].on || passed[(size_t) i] || note < lowest || note > highest || p <= bestP)
                    continue;
                if (decCount - voices[(size_t) i].lastOff < (std::int64_t) (0.03 * rate))
                    continue;
                if (std::max (partials (i, 0, 0), partials (i, 0, 1)) < 0.35f * gate)
                    continue;
                best = i;
                bestP = p;
            }
            if (best < 0)
                break;
            passed[(size_t) best] = true;
            std::int64_t at = 0;
            float ratio = 1.0f;
            bool found = false;
            auto& waiting = pending[(size_t) best];
            if (waiting.at >= 0 && waiting.onsets == onsetCount && waiting.at >= voices[(size_t) best].lastOff
                && decCount - waiting.at < (std::int64_t) ((firstWait() + 0.09) * rate))
            {
                at = waiting.at;
                ratio = waiting.ratio;
                found = true;
            }
            else
            {
                found = ownOnset (best, voices[(size_t) best].lastOff, at, ratio);
                waiting = { found ? at : -1, onsetCount, ratio };
            }
            if (found)
            {
                if (decCount - at < wait)
                    continue; // still listening
            }
            else
            {
                // no attack to be seen: wait for steady evidence
                if (above[(size_t) best] < 4 || decCount - voices[(size_t) best].lastOff < (std::int64_t) (0.1 * rate))
                    continue;
                at = decCount - wait;
            }
            // Silence before it and the first network certain for a long while: a note, even if it is like nothing the
            // second one has learned (a steady electronic tone)
            bool alone = sure[(size_t) best] >= 30;
            for (const auto& v : voices)
                alone = alone && ! v.on;
            if (! accepted (best, at, false, found, ratio, threshold) && ! alone)
                continue;
            if (alone)
                lastVerdict = 1.0f;

            // no more than the allowed number of notes: the weakest of the older ones gives way
            int count = 0, weakest = -1;
            float weakestScore = 1.0e9f;
            for (int i = 0; i < kPitches; ++i)
            {
                const auto& v = voices[(size_t) i];
                if (! v.on)
                    continue;
                ++count;
                const float score = v.confidence * std::sqrt (v.level);
                if (score < weakestScore)
                {
                    weakestScore = score;
                    weakest = i;
                }
            }
            if (count >= maxNotes)
            {
                const float mine = bestP * std::sqrt (std::max (partials (best, 0, 0), partials (best, 0, 1)));
                if (weakest < 0 || (maxNotes > 1 && mine <= 1.2f * weakestScore)) // one voice: the new note takes over
                    continue;
                stop (weakest, at);
            }
            start (best, at);
            pending[(size_t) best] = {};
            endIfGone (best, at, offAt);
            if (maxNotes == 1)
                break;
        }
        collect();
    }

    void collect() noexcept
    {
        numSounding = 0;
        for (int i = 0; i < kPitches && numSounding < kMaxNotes; ++i)
        {
            const auto& v = voices[(size_t) i];
            if (v.on)
                sounding[(size_t) numSounding++] = { kLow + i, v.level, v.hz, v.confidence };
        }
    }

    /** Ends every note outside the range or above the allowed number. */
    void enforce() noexcept
    {
        int count = 0;
        for (int i = 0; i < kPitches; ++i)
        {
            if (! voices[(size_t) i].on)
                continue;
            if (kLow + i < lowest || kLow + i > highest || ++count > maxNotes)
                stop (i, decCount);
        }
        collect();
    }
};

PolyPitchDetector::PolyPitchDetector() : impl (new Impl) { prepare (48000.0, Config {}); }
PolyPitchDetector::~PolyPitchDetector() = default;
PolyPitchDetector::PolyPitchDetector (PolyPitchDetector&&) noexcept = default;
PolyPitchDetector& PolyPitchDetector::operator= (PolyPitchDetector&&) noexcept = default;

void PolyPitchDetector::prepare (double sampleRate, const Config& config)
{
    auto& s = *impl;
    s.cfg = config;
    s.fs = std::max (8000.0, sampleRate);
    s.analyzer.prepare (s.fs);
    s.blockLen = std::max (1, (int) std::lround (0.001 * s.analyzer.getRate()));
    for (auto& l : s.lastLog)
        l.assign (1024, 0.0f);
    s.taper.assign ((size_t) std::lround (0.028 * s.analyzer.getRate()), 0.0f);
    for (size_t i = 0; i < s.taper.size(); ++i)
        s.taper[i] = (float) (0.5 - 0.5 * std::cos (kTwoPi * ((double) i + 0.5) / (double) s.taper.size()));
    s.lowest = config.instrument == Instrument::Bass ? 26 : 38;
    s.highest = config.instrument == Instrument::Bass ? 67 : 88;
    s.maxNotes = std::clamp (config.maxNotes, 1, kMaxNotes);
    s.sensitivity = std::clamp (config.sensitivity, 0.0, 1.0);
    s.lookAhead = std::clamp (config.lookAheadSeconds, 0.01, 0.45);
    s.reset();
}

void PolyPitchDetector::reset() noexcept { impl->reset(); }
void PolyPitchDetector::setSensitivity (double v) noexcept { impl->sensitivity = std::clamp (v, 0.0, 1.0); }
void PolyPitchDetector::setLookAheadSeconds (double v) noexcept { impl->lookAhead = std::clamp (v, 0.01, 0.45); }

void PolyPitchDetector::setMaxNotes (int notes) noexcept
{
    impl->maxNotes = std::clamp (notes, 1, kMaxNotes);
    impl->enforce();
}

void PolyPitchDetector::setNoteRange (int low, int high) noexcept
{
    const bool bass = impl->cfg.instrument == Instrument::Bass;
    impl->lowest = std::max (low, bass ? 26 : 38);
    impl->highest = std::min (high, bass ? 67 : 88);
    impl->enforce();
}

void PolyPitchDetector::setGateDb (double db) noexcept { impl->gateDb = std::clamp (db, -90.0, 0.0); }
void PolyPitchDetector::setRetriggerSensitivity (double v) noexcept { impl->retrigger = std::clamp (v, 0.0, 1.0); }
void PolyPitchDetector::setReleaseDb (double db) noexcept { impl->releaseDb = std::clamp (db, 6.0, 80.0); }

void PolyPitchDetector::setTuningA4 (double hz) noexcept
{
    hz = std::clamp (hz, 400.0, 480.0);
    if (std::abs (hz - impl->a4) < 0.005)
        return;
    impl->a4 = hz;
    impl->analyzer.setTuning (hz);
}

void PolyPitchDetector::push (const float* mono, int n) noexcept
{
    for (int i = 0; i < n; ++i)
        impl->sample (mono[i]);
}

bool PolyPitchDetector::popEvent (NoteEvent& event) noexcept
{
    auto& s = *impl;
    if (s.qRead == s.qWrite)
        return false;
    event = s.queue[(size_t) s.qRead];
    s.qRead = (s.qRead + 1) % kQueue;
    return true;
}

PolyPitchDetector::Notes PolyPitchDetector::notes() const noexcept { return { impl->sounding.data(), impl->numSounding }; }
int PolyPitchDetector::latencySamples() const noexcept { return impl->latencyFor (impl->lookAhead); }
int PolyPitchDetector::latencySamplesFor (double seconds) const noexcept
{
    return impl->latencyFor (std::clamp (seconds, 0.01, 0.45));
}
} // namespace ofx::dsp
