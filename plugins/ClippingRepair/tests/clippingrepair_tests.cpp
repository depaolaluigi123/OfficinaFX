// Clipping Repair tests: shared checks plus peak rebuilding on synthetic music, exactness of the untouched samples,
// block-size independence, the clipping finder, extreme signals and the spreading of the work.
#include <ofx/test/ProcessorTests.h>

#include <ClippingRepairIds.h>
#include <ClippingRepairProcessor.h>

#include <cstdio>
#include <random>

using namespace ofx::clippingrepair;
using ofxtest::Rig;
using ofxtest::Signal;

namespace
{
using Plugin = ClippingRepairProcessor;

// ------------------------------------------------------------------------------------------ material
// Decaying harmonic notes re-struck every 0.5 s, a few noise bursts and -54 dB noise, peak normalised to 1.
Signal makeMusic (double fs, double seconds)
{
    const int n = (int) (seconds * fs);
    std::vector<double> acc ((size_t) n, 0.0);
    const double f0s[5] = { 110.0, 220.0, 277.2, 329.6, 440.0 };
    for (int k = 0; k < 5; ++k)
        for (int strike = 0;; ++strike)
        {
            const double t0 = 0.5 * strike + 0.011 * k;
            if (t0 >= seconds)
                break;
            const int i0 = (int) (t0 * fs);
            for (int i = i0; i < n; ++i)
            {
                const double t = (i - i0) / fs;
                if (t > 2.2)
                    break;
                const double env = (t < 0.004 ? t / 0.004 : 1.0) * std::exp (-t / 0.35);
                double v = 0.0;
                for (int h = 1; h <= 8; ++h)
                    v += std::sin (2.0 * ofxtest::kTestPi * h * f0s[k] * t) / std::pow ((double) h, 1.3);
                acc[(size_t) i] += env * v;
            }
        }
    std::mt19937 rng (4242);
    std::uniform_real_distribution<double> uni (-1.0, 1.0);
    for (double tb : { 0.23, 0.74, 1.21 })
    {
        const int i0 = (int) (tb * fs), len = (int) (0.006 * fs);
        for (int i = 0; i < len && i0 + i < n; ++i)
            acc[(size_t) (i0 + i)] += 0.8 * std::exp (-(i / fs) / 0.002) * uni (rng);
    }
    const double floorAmp = ofxtest::fromDb (-54.0);
    double peak = 1.0e-9;
    for (auto& v : acc)
    {
        v += floorAmp * uni (rng);
        peak = std::max (peak, std::abs (v));
    }
    Signal s ((size_t) n);
    for (size_t i = 0; i < s.size(); ++i)
        s[i] = (float) (acc[i] / peak);
    return s;
}

const Signal& music()
{
    static Signal s = makeMusic (ofxtest::sampleRate(), 1.5);
    return s;
}

Signal scaled (const Signal& s, double gain)
{
    Signal o (s.size());
    for (size_t i = 0; i < s.size(); ++i)
        o[i] = (float) (s[i] * gain);
    return o;
}

Signal clipped (const Signal& s, float lo, float hi)
{
    Signal o (s.size());
    for (size_t i = 0; i < s.size(); ++i)
        o[i] = std::min (hi, std::max (lo, s[i]));
    return o;
}

Signal pinkNoise (int n, float peak)
{
    std::mt19937 rng (11);
    std::normal_distribution<double> g (0.0, 1.0);
    Signal s ((size_t) n);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, top = 1.0e-9;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double w = g (rng);
        b0 = 0.99886 * b0 + w * 0.0555179;
        b1 = 0.99332 * b1 + w * 0.0750759;
        b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856;
        b4 = 0.55000 * b4 + w * 0.5329522;
        b5 = -0.7616 * b5 - w * 0.0168980;
        const double v = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362;
        b6 = w * 0.115926;
        s[i] = (float) v;
        top = std::max (top, std::abs (v));
    }
    for (auto& v : s)
        v = (float) (v / top * peak);
    return s;
}

Signal padded (const Signal& s, int extra)
{
    Signal o = s;
    o.resize (s.size() + (size_t) extra, 0.0f);
    return o;
}

// Output of the plugin aligned with the input (the reported latency removed).
Signal aligned (const Signal& out, int latency, size_t length)
{
    Signal o (length, 0.0f);
    for (size_t i = 0; i < length && i + (size_t) latency < out.size(); ++i)
        o[i] = out[i + (size_t) latency];
    return o;
}

// Left channel through the plugin (right silent), a settled state, returns the aligned left output.
Signal throughPlugin (Rig<Plugin>& rig, const Signal& in, const std::vector<int>& blocks = { 480 })
{
    rig.proc.prepareToPlay (ofxtest::sampleRate(), 4096); // starts from the parameters just set (no smoothing left)
    const int lat = rig.proc.getLatencySamples();
    const Signal l = padded (in, lat), r = ofxtest::silence ((int) l.size());
    const auto out = rig.run (l, r, nullptr, nullptr, blocks);
    return aligned (out.l, lat, in.size());
}

double thresholdLinear (Rig<Plugin>& rig)
{
    return std::pow (10.0, (double) rig.get (ids::threshold) * 0.05);
}

bool isFlagged (float x, double thLin)
{
    return std::abs ((double) x) >= thLin * 0.999;
}

struct Repair
{
    Signal clippedIn, out;
    std::vector<char> mask; // samples that were cut by the clipper
    double beforeDb = 0.0, afterDb = 0.0, reductionDb = 0.0;
};

// Clips the music, rebuilds it with the threshold at the clip level and measures the error on the cut samples.
Repair repair (const Signal& original, float lo, float hi, int quality, const char* label)
{
    Repair r;
    r.clippedIn = clipped (original, lo, hi);
    Rig<Plugin> rig;
    rig.set (ids::threshold, (float) ofxtest::toDb (hi));
    rig.set (ids::quality, (float) quality);
    r.out = throughPlugin (rig, r.clippedIn);
    r.mask.assign (original.size(), 0);
    double before = 0.0, after = 0.0;
    for (size_t i = 0; i < original.size(); ++i)
        if (original[i] > hi || original[i] < lo)
        {
            r.mask[i] = 1;
            before += std::pow ((double) r.clippedIn[i] - original[i], 2.0);
            after += std::pow ((double) r.out[i] - original[i], 2.0);
        }
    r.beforeDb = 10.0 * std::log10 (std::max (1.0e-30, before));
    r.afterDb = 10.0 * std::log10 (std::max (1.0e-30, after));
    r.reductionDb = r.afterDb < -290.0 ? 300.0 : r.beforeDb - r.afterDb;
    size_t cut = 0;
    for (char m : r.mask)
        cut += m != 0 ? 1u : 0u;
    std::printf ("    %-28s fs %.0f: %5zu cut samples, error %.1f dB -> %.1f dB, reduction %.1f dB\n", label,
                 ofxtest::sampleRate(), cut, r.beforeDb, r.afterDb, r.reductionDb);
    return r;
}

float levelOf (double db) { return (float) ofxtest::fromDb (db); }
} // namespace

// ------------------------------------------------------------------------------------------ repair
OFX_TEST (repairs_clipped_peaks)
{
    const auto& m = music();
    for (double clipDb : { -6.0, -12.0 })
    {
        const float level = levelOf (clipDb);
        const auto fast = repair (m, -level, level, kFast, clipDb < -9.0 ? "Fast, clip -12 dB" : "Fast, clip -6 dB");
        const auto normal = repair (m, -level, level, kNormal, clipDb < -9.0 ? "Normal, clip -12 dB" : "Normal, clip -6 dB");
        const auto high = repair (m, -level, level, kHigh, clipDb < -9.0 ? "High, clip -12 dB" : "High, clip -6 dB");
        OFX_CHECK (normal.reductionDb >= (clipDb > -9.0 ? 10.0 : 7.0));
        OFX_CHECK (high.reductionDb >= normal.reductionDb - 1.0);
        OFX_CHECK (fast.reductionDb > 0.0);
    }
}

OFX_TEST (asymmetric_clipping_is_repaired)
{
    const float level = levelOf (-6.0);
    const auto r = repair (music(), -2.0f, level, kNormal, "Normal, positive side only");
    OFX_CHECK (r.reductionDb >= 8.0);
}

// ------------------------------------------------------------------------------------------ exactness
OFX_TEST (unflagged_samples_are_bit_exact)
{
    const float level = levelOf (-6.0);
    const auto in = clipped (music(), -level, level);
    Rig<Plugin> rig;
    rig.set (ids::threshold, -6.0f);
    const double th = thresholdLinear (rig);
    const auto out = throughPlugin (rig, in);
    size_t flagged = 0, exact = 0, other = 0;
    for (size_t i = 0; i < in.size(); ++i)
    {
        if (isFlagged (in[i], th))
            ++flagged;
        else
        {
            ++other;
            exact += ofxtest::sampleNear (out[i], in[i]) ? 1u : 0u;
        }
    }
    std::printf ("    %zu flagged, %zu unflagged, %zu of them identical\n", flagged, other, exact);
    OFX_CHECK (flagged > 100);
    OFX_CHECK (exact == other);
}

OFX_TEST (signal_below_threshold_passes_bit_exact)
{
    const auto in = scaled (music(), 0.5); // peak -6 dB
    Rig<Plugin> rig;                       // default threshold -0.3 dB
    const auto out = throughPlugin (rig, in);
    OFX_CHECK (ofxtest::nearlyEqual (out, in));
    Rig<Plugin> rig2;
    rig2.set (ids::threshold, -5.0f);
    OFX_CHECK (ofxtest::nearlyEqual (throughPlugin (rig2, in), in));
}

OFX_TEST (rebuilt_peaks_never_shrink)
{
    const float level = levelOf (-6.0);
    const auto in = clipped (music(), -level, level);
    for (float strength : { 100.0f, 50.0f })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -6.0f);
        rig.set (ids::strength, strength);
        const double th = thresholdLinear (rig);
        const auto out = throughPlugin (rig, in);
        bool ok = true;
        size_t grown = 0;
        for (size_t i = 0; i < in.size(); ++i)
            if (isFlagged (in[i], th))
            {
                ok = ok && (in[i] > 0.0f) == (out[i] > 0.0f) && std::abs (out[i]) >= std::abs (in[i]);
                grown += std::abs (out[i]) > std::abs (in[i]) ? 1u : 0u;
            }
        std::printf ("    strength %.0f %%: %zu flagged samples were raised\n", (double) strength, grown);
        OFX_CHECK (ok);
        OFX_CHECK (grown > 50);
    }
}

OFX_TEST (strength_zero_is_a_null)
{
    const float level = levelOf (-6.0);
    const auto in = clipped (music(), -level, level);
    Rig<Plugin> rig;
    rig.set (ids::threshold, -6.0f);
    rig.set (ids::strength, 0.0f);
    OFX_CHECK (ofxtest::nearlyEqual (throughPlugin (rig, in), in));
}

OFX_TEST (added_only_is_result_minus_input)
{
    const float level = levelOf (-6.0);
    const auto in = clipped (music(), -level, level);
    for (float gainDb : { 0.0f, -6.0f })
    {
        Rig<Plugin> a, b;
        for (auto* rig : { &a, &b })
        {
            rig->set (ids::threshold, -6.0f);
            rig->set (ids::outGain, gainDb);
        }
        b.set (ids::monitor, 1.0f);
        const auto result = throughPlugin (a, in);
        const auto added = throughPlugin (b, in);
        const double g = ofxtest::fromDb ((double) gainDb);
        double worst = 0.0, peakAdded = 0.0;
        for (size_t i = 0; i < in.size(); ++i)
        {
            worst = std::max (worst, std::abs ((double) added[i] - ((double) result[i] - g * in[i])));
            peakAdded = std::max (peakAdded, (double) std::abs (added[i]));
        }
        std::printf ("    gain %.0f dB: largest difference %.2e, added peak %.3f\n", (double) gainDb, worst, peakAdded);
        OFX_CHECK (worst < 2.0e-6);
        OFX_CHECK (peakAdded > 0.01);
    }
}

// ------------------------------------------------------------------------------------------ blocks
OFX_TEST (independent_of_the_block_size)
{
    const float level = levelOf (-6.0);
    const size_t len = (size_t) ofxtest::samples (0.7);
    const Signal base (music().begin(), music().begin() + (long) len);
    const auto inL = clipped (base, -level, level);
    const auto inR = clipped (scaled (base, 0.8), -level, level);
    std::mt19937 rng (5);
    std::uniform_int_distribution<int> size (1, 2000);
    std::vector<int> random;
    for (int i = 0; i < 64; ++i)
        random.push_back (size (rng));

    auto go = [&] (const std::vector<int>& blocks) {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -6.0f);
        const int lat = rig.proc.getLatencySamples();
        return rig.run (padded (inL, lat), padded (inR, lat), nullptr, nullptr, blocks);
    };
    const auto ref = go ({ 480 });
    for (const auto& blocks : { std::vector<int> { 64 }, std::vector<int> { 1024 }, std::vector<int> { 4096 }, random })
    {
        const auto o = go (blocks);
        OFX_CHECK (o.l == ref.l);
        OFX_CHECK (o.r == ref.r);
    }
}

OFX_TEST (work_is_spread_over_the_hop)
{
    const float level = levelOf (-6.0);
    const auto in = clipped (music(), -level, level);
    for (int quality : { (int) kFast, (int) kNormal, (int) kHigh })
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, -6.0f);
        rig.set (ids::quality, (float) quality);
        rig.proc.prepareToPlay (ofxtest::sampleRate(), 4096);
        const int lat = rig.proc.getLatencySamples();
        rig.run (padded (in, lat), padded (in, lat), nullptr, nullptr, 4096); // whole host blocks of 4096
        const int it = rig.proc.getIterationsPerFrame(), hop = rig.proc.getHopSize();
        const int bound = (it * 64 + hop - 1) / hop + 1;
        const int seen = rig.proc.getMaxUnitsPerSlice();
        std::printf ("    quality %d: %d iterations per frame, hop %d, most work in one slice of 64: %d (limit %d)\n",
                     quality, it, hop, seen, bound);
        OFX_CHECK (seen >= 1 && seen <= bound);
    }
}

// ------------------------------------------------------------------------------------------ finder
namespace
{
Counts emptyCounts()
{
    Counts c {};
    return c;
}

// density that falls towards the top, like natural material
void fillBody (Counts& c, int fromBin, int toBin)
{
    for (int b = fromBin; b <= toBin; ++b)
        c[(size_t) b] = (std::uint32_t) (4 + (toBin - b) / 2);
}
} // namespace

OFX_TEST (finder_on_crafted_counts)
{
    // nothing at all
    OFX_CHECK (! findClipping (emptyCounts(), emptyCounts()).found);

    // all the clipped samples in one 0.1 dB bin (bin 340 = -6.0 dB .. -5.9 dB), music-like body under it
    {
        auto c = emptyCounts();
        fillBody (c, 100, 339);
        c[340] = 500;
        const auto f = findClipping (c, emptyCounts());
        OFX_CHECK (f.found);
        OFX_CHECK_NEAR (f.thresholdDb, -40.0 + 0.1 * 338 - 0.1, 1.0e-9);
        // the same on the negative side only, and on both
        OFX_CHECK (findClipping (emptyCounts(), c).found);
        OFX_CHECK (findClipping (c, c).found);
    }
    // the pile spread over three bins
    {
        auto c = emptyCounts();
        fillBody (c, 100, 337);
        c[338] = c[339] = c[340] = 120;
        OFX_CHECK (findClipping (c, emptyCounts()).found);
    }
    // a pile only on the negative side at a lower level: the lowest one wins
    {
        auto p = emptyCounts(), n = emptyCounts();
        fillBody (p, 100, 339);
        p[340] = 500;
        fillBody (n, 100, 279);
        n[280] = 400; // -12 dB
        const auto f = findClipping (p, n);
        OFX_CHECK (f.found);
        OFX_CHECK_NEAR (f.thresholdDb, -40.0 + 0.1 * 278 - 0.1, 1.0e-9);
    }
    // natural material: density grows steadily towards lower levels, no pile
    {
        auto c = emptyCounts();
        for (int b = 40; b < 400; ++b)
            c[(size_t) b] = (std::uint32_t) (3 + (400 - b) / 3);
        OFX_CHECK (! findClipping (c, c).found);
    }
    // sparse top: single peaks (count < 3) are skipped, but 7 samples are not enough, 9 are
    {
        auto c = emptyCounts();
        c[300] = 7;
        OFX_CHECK (! findClipping (c, emptyCounts()).found);
        c[300] = 9;
        c[320] = 2;
        c[321] = 1; // lonely samples above: ignored
        OFX_CHECK (findClipping (c, emptyCounts()).found);
    }
    // limits: above 0 dB the threshold is clamped; a pile below the parameter range is found and clamped
    {
        auto c = emptyCounts();
        fillBody (c, 200, 429);
        c[430] = 300; // +3 dB
        const auto f = findClipping (c, emptyCounts());
        OFX_CHECK (f.found && f.thresholdDb == 0.0);
        auto d = emptyCounts();
        fillBody (d, 5, 19);
        d[20] = 300; // -38 dB
        const auto g = findClipping (d, emptyCounts());
        OFX_CHECK (g.found && g.thresholdDb == -36.0);
        auto e = emptyCounts();
        e[5] = 300; // too low for a 12-bin body below it
        OFX_CHECK (! findClipping (e, emptyCounts()).found);
    }
}

namespace
{
// Plays the signal through the plugin (stereo, same on both channels) and returns what the finder says.
Finding playAndFind (const Signal& in, const char* label)
{
    Rig<Plugin> rig;
    rig.run (in, 1024);
    Counts p {}, n {};
    rig.proc.copyHistogram (p, n);
    const auto f = Plugin::findClipping (p, n);
    std::printf ("    %-34s -> %s %.2f dB\n", label, f.found ? "found" : "not found", f.found ? f.thresholdDb : 0.0);
    return f;
}
} // namespace

OFX_TEST (finder_on_played_material)
{
    const auto& m = music();
    // sharp clipping at -6 dB and at -0.1 dB (the second one with the music pushed up first)
    for (double clipDb : { -6.0, -0.1 })
    {
        const float level = levelOf (clipDb);
        const auto src = clipDb > -1.0 ? scaled (m, 1.5) : m;
        const auto f = playAndFind (clipped (src, -level, level), clipDb > -1.0 ? "music clipped at -0.1 dB" : "music clipped at -6 dB");
        OFX_CHECK (f.found);
        // the result lies 0.3 to 0.4 dB under the level of the pile
        OFX_CHECK (f.found && std::abs (f.thresholdDb - clipDb) <= 0.41);
        OFX_CHECK (f.found && f.thresholdDb <= clipDb);
    }
    // only the positive, only the negative side
    {
        const float level = levelOf (-6.0);
        const auto pos = playAndFind (clipped (m, -2.0f, level), "music, positive side only");
        OFX_CHECK (pos.found && std::abs (pos.thresholdDb + 6.0) <= 0.41);
        const auto neg = playAndFind (clipped (m, -level, 2.0f), "music, negative side only");
        OFX_CHECK (neg.found && std::abs (neg.thresholdDb + 6.0) <= 0.41);
    }
    // nothing clipped: music, pink noise, white noise
    OFX_CHECK (! playAndFind (m, "unclipped music").found);
    OFX_CHECK (! playAndFind (scaled (m, 0.3), "unclipped music, -10 dB").found);
    OFX_CHECK (! playAndFind (pinkNoise (ofxtest::samples (1.5), 0.9f), "pink noise").found);
    OFX_CHECK (! playAndFind (ofxtest::noise (ofxtest::samples (1.5), 0.5f, 3), "white noise (flat to a hard edge)").found);
    // a pure sine piles up near its peak, but only about 3 times denser than just under it: below the criterion
    // (4 times), so it is normally not reported; if it is, the result lies just under the peak. Only printed.
    playAndFind (ofxtest::sine (ofxtest::samples (1.5), 997.0, -1.0), "pure sine at -1 dB (information)");
}

// ------------------------------------------------------------------------------------------ extremes
OFX_TEST (extreme_signals_stay_bounded)
{
    const int n = ofxtest::samples (0.6);
    Signal square (n);
    const int period = (int) (ofxtest::sampleRate() / 100.0);
    for (int i = 0; i < n; ++i)
        square[(size_t) i] = (i / (period / 2)) % 2 == 0 ? 1.0f : -1.0f;

    struct Case
    {
        const char* name;
        Signal in;
        float thresholdDb;
    };
    const Case cases[] = { { "full-scale square", square, -0.3f },
                           { "full-scale square, threshold -36", square, -36.0f },
                           { "loud music, threshold -36", music(), -36.0f },
                           { "DC 1.0", ofxtest::constant (n, 1.0f), -0.3f },
                           { "DC -0.5, threshold -7", ofxtest::constant (n, -0.5f), -7.0f },
                           { "silence", ofxtest::silence (n), -36.0f } };
    for (const auto& c : cases)
    {
        Rig<Plugin> rig;
        rig.set (ids::threshold, c.thresholdDb);
        const Signal in (c.in.begin(), c.in.begin() + std::min ((long) c.in.size(), (long) n));
        const auto out = throughPlugin (rig, in);
        const double peak = ofxtest::peakLinear (out);
        std::printf ("    %-34s output peak %.3f\n", c.name, peak);
        OFX_CHECK (ofxtest::allFinite (out));
        OFX_CHECK (peak <= 4.0 + 1.0e-6); // never more than 4 times the larger of threshold and recorded sample
    }
    // the output of silence is exactly zero
    Rig<Plugin> rig;
    OFX_CHECK (ofxtest::peakLinear (throughPlugin (rig, ofxtest::silence (n))) <= ofxtest::kSampleTolerance);
}

// ------------------------------------------------------------------------------------------ standard
OFX_TEST (latency_is_a_frame_and_a_hop)
{
    Rig<Plugin> rig;
    const int frame = ofxtest::sampleRate() <= 50000.0 ? 2048 : ofxtest::sampleRate() <= 100000.0 ? 4096 : 8192;
    OFX_CHECK (rig.proc.getLatencySamples() == frame + frame / 2);
}

OFX_TEST (latency_matches_impulse) { ofxtest::checkLatencyMatchesImpulse<Plugin>(); }
OFX_TEST (fuzz)
{
    ofxtest::FuzzOptions o;
    o.blocks = 200; // every block is processed at random settings, most of it with work to do
    ofxtest::checkFuzz<Plugin> (o);
}
OFX_TEST (state_round_trip) { ofxtest::checkStateRoundTrip<Plugin>(); }
OFX_TEST (mono_switch) { ofxtest::checkMonoSwitch<Plugin>(); }
OFX_TEST (bypass) { ofxtest::checkBypass<Plugin>(); }
OFX_TEST (translations) { ofxtest::checkTranslations<Plugin>(); }
OFX_TEST (parameter_text) { ofxtest::checkParameterText<Plugin>(); }
OFX_TEST (presets_process) { ofxtest::checkPresetsProcess<Plugin>(); }
OFX_TEST (editor_renders) { ofxtest::checkEditorRenders<Plugin>(); }

// the host resets on transport stop: the next start must not replay audio from before (clicks)
OFX_TEST (reset_clears_state) { ofxtest::checkResetClearsState<ofx::clippingrepair::ClippingRepairProcessor>(); }
// Some hosts change the block size with the CPU load: the output must not change with it
OFX_TEST (host_block_sizes) { ofxtest::checkBlockSizeIndependence<ofx::clippingrepair::ClippingRepairProcessor>(); }
