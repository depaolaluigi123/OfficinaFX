#include "common.h"
#include "NoteFollower.h"
#define private public
#include "OctaverEngine.h"
#include "FeedbackEngine.h"
#include "DrivePedals2.h"
#include "DynPedals.h"
#include "PitchPedals.h"
#include "SynthPedal.h"
#undef private
using namespace ofx;
enum Sys { OCT, HAR, SYN, FBP, FBD, TUN, FOL, NSYS };
static const char* sysName[NSYS] = { "octaver", "harmonizer", "synth", "fb-plugin", "fb-pedal", "tuner", "follower" };
static std::vector<float> knobs (int type) { const auto& i = rigchain::pedalInfo (type); std::vector<float> k; for (const auto& kn : i.knobs) k.push_back (kn.def); return k; }
/** The pitch (MIDI, or -1) each engine holds, once per millisecond. */
static std::vector<float> run (int sys, const std::vector<float>& x, double fs, bool bass)
{
    std::vector<float> est; est.reserve ((size_t) (x.size() / fs * 1000) + 2);
    double due = 0.0; const double step = fs / 1000.0;
    auto midi = [] (double hz) { return hz > 0.0 ? (float) (69.0 + 12.0 * std::log2 (hz / 440.0)) : -1.0f; };
    auto loop = [&] (auto&& one) { for (size_t i = 0; i < x.size(); ++i) { const float v = one (x[i], i); if ((double) i >= due) { due += step; est.push_back (v); } } };
    dsp::HostTempo tempo;
    if (sys == OCT)
    {
        octaver::Divider d; d.prepare (fs); d.setFloor (1.0e-4);
        double sign = 1.0; long last = -1, period = 0;
        loop ([&] (float s, size_t i) {
            double a, b; d.process (s, a, b);
            if (d.sign1 != sign) { sign = d.sign1; if (last >= 0) period = (long) i - last; last = (long) i; }
            return period > 0 && (long) i - last < period * 3 / 2 + 8 && d.env > 1.0e-4 ? midi (fs / period) : -1.0f;
        });
        return est;
    }
    if (sys == FBP)
    {
        auto e = std::make_unique<feedback::Engine>(); e->prepare (fs); feedback::Params p;
        loop ([&] (float s, size_t) { float l = s, r = s; e->process (p, &l, &r, 1); return e->note > 0.0 ? midi (e->hz) : -1.0f; });
        return est;
    }
    if (sys == FOL)
    {
        follow::NoteFollower f; f.prepare (fs);
        loop ([&] (float s, size_t) { f.push (s); return f.hz() > 0.0 && f.silentFor() < 0.06 ? midi (f.hz()) : -1.0f; });
        return est;
    }
    int type = sys == HAR ? rigchain::Harmonizer : sys == SYN ? rigchain::GuitarSynth : sys == FBD ? rigchain::Feedbacker : rigchain::Tuner;
    std::unique_ptr<rigchain::Pedal> ped;
    if (sys == HAR) ped = std::make_unique<rigchain::HarmonizerPedal>();
    if (sys == SYN) ped = std::make_unique<rigchain::GuitarSynthPedal>();
    if (sys == FBD) ped = std::make_unique<rigchain::FeedbackerPedal>();
    if (sys == TUN) ped = std::make_unique<rigchain::TunerPedal>();
    ped->prepare (fs, 64);
    auto k = knobs (type);
    if (sys == SYN) { k[19] = 0.0f; k[20] = bass ? 1.0f : 0.0f; }
    ped->setKnobs (k.data(), tempo);
    loop ([&] (float s, size_t) {
        float l = s, r = s; ped->process (&l, &r, 1);
        if (sys == HAR) return midi (static_cast<rigchain::HarmonizerPedal*> (ped.get())->hz);
        if (sys == SYN) { auto* g = static_cast<rigchain::GuitarSynthPedal*> (ped.get()); return g->gate ? midi (g->hz) : -1.0f; }
        if (sys == FBD) { auto* g = static_cast<rigchain::FeedbackerPedal*> (ped.get()); return g->note > 0.0 ? midi (g->hz) : -1.0f; }
        return midi (ped->tunerHz());
    });
    return est;
}
struct Score
{
    long n = 0, right = 0, oct = 0, drop = 0, wrong = 0, tail = 0, tailBad = 0, notes = 0, missed = 0, extra = 0;
    std::vector<float> delay;
    void add (const Score& o) { n += o.n; right += o.right; oct += o.oct; drop += o.drop; wrong += o.wrong; tail += o.tail; tailBad += o.tailBad; notes += o.notes; missed += o.missed; extra += o.extra; delay.insert (delay.end(), o.delay.begin(), o.delay.end()); }
};
static void score (int sys, const File& f, const std::vector<float>& est, std::map<std::string, Score>& out, const std::string& set)
{
    std::vector<float> lv (est.size(), -100.0f);
    { double p = 0; size_t j = 0; const double a = std::exp (-1.0 / (0.01 * f.fs)); for (size_t i = 0; i < f.x.size() && j < lv.size(); ++i) { p = a * p + (1 - a) * (double) f.x[i] * f.x[i]; if ((double) i >= j * f.fs / 1000.0) lv[j++] = (float) (10 * std::log10 (p + 1e-12)); } }
    const bool pc = sys == HAR;
    const auto right = [&] (float e, double t) { if (e < 0) return false; double d = e - t; if (pc) { d = (std::lround (e) - std::lround (t)) % 12; d = d == 0 ? 0 : 12; } return std::abs (d) <= 0.5; };
    const long len = (long) est.size();
    for (size_t k = 0; k < f.notes.size(); ++k)
    {
        const auto& no = f.notes[k];
        bool overlap = false; double next = 1e9;
        for (size_t j = 0; j < f.notes.size(); ++j) if (j != k) { const auto& o = f.notes[j]; if (std::min (no.off, o.off) - std::max (no.on, o.on) > 0.04) overlap = true; if (o.on > no.on + 0.01) next = std::min (next, o.on); }
        if (overlap || no.off - no.on < 0.06) continue;
        const long on = std::max (0l, std::lround (no.on * 1000)), off = std::min (len, std::lround (std::min (no.off, next) * 1000));
        if (off - on < 50) continue;
        std::string cat = set;
        if (no.flag) cat += no.flag == 4 ? "-harm" : "-muted";
        const std::string reg = no.midi < 27.5 ? "a<28" : no.midi < 39.5 ? "b28-39" : no.midi < 51.5 ? "c40-51" : no.midi < 63.5 ? "d52-63" : no.midi < 75.5 ? "e64-75" : "f76+";
        float peak = -100; for (long t = on; t < std::min (off, on + 80); ++t) peak = std::max (peak, lv[t]);
        if (peak < -45) continue;
        for (const auto& key : { cat, no.flag ? std::string ("zz") : cat.substr (0, 1) + " " + reg })
        {
            auto& s = out[key];
            ++s.notes;
            for (long t = on + 50; t < off; ++t)
            {
                if (lv[t] < -45) continue;
                ++s.n; const float e = est[t];
                if (right (e, no.midi)) ++s.right;
                else if (e < 0) ++s.drop;
                else if (std::abs (std::abs (e - no.midi) - 12) <= 0.6 || std::abs (std::abs (e - no.midi) - 24) <= 0.6) ++s.oct;
                else { ++s.wrong; if (sys == OCT && getenv ("DIAG")) { const double d = e - no.midi; static int hist[16]; static long total; const int b = d < -13 ? 0 : d < -8 ? 1 : d < -6 ? 2 : d < -3 ? 3 : d < -1.5 ? 4 : d < -0.5 ? 5 : d < 1.5 ? 6 : d < 3 ? 7 : d < 6 ? 8 : d < 8 ? 9 : d < 11 ? 10 : d < 13 ? 11 : d < 18 ? 12 : d < 23 ? 13 : 14; ++hist[b]; if (++total % 2000 == 0) { for (int q = 0; q < 15; ++q) fprintf (stderr, "%d ", hist[q]); fprintf (stderr, " age %ld\n", t - on); } } }
            }
            long found = -1; int run_ = 0;
            for (long t = std::max (0l, on - 20); t < off; ++t) { run_ = right (est[t], no.midi) ? run_ + 1 : 0; if (run_ >= 30) { found = t - 29; break; } }
            if (found < 0) ++s.missed; else
            {
                s.delay.push_back ((float) std::max (0l, found - on));
                int held = (int) std::lround (no.midi), cand = -999, c = 0;
                for (long t = found; t < off; ++t) { const int m = est[t] < 0 ? -999 : (int) std::lround (est[t]); c = m == cand ? c + 1 : 1; cand = m; if (m != -999 && c == 5 && ! right ((float) m, held)) { ++s.extra; held = m; } }
            }
            const long end = std::min ({ len, off + 600, next < 1e8 ? std::lround (next * 1000) - 15 : len });
            for (long t = off + 30; t < end; ++t) { if (lv[t] < -55) continue; ++s.tail; if (est[t] >= 0 && ! right (est[t], no.midi)) ++s.tailBad; }
        }
    }
}
static std::string setOf (const std::string& n)
{
    const auto has = [&] (const char* s) { return n.find (s) != std::string::npos; };
    if (has ("chords") || has ("Bendings") || has ("Harmonics")) return "";
    if (has ("P1")) return has ("PalmMute") ? "" : "T guitarP1";
    if (has ("PalmMute")) return "M palm";
    if (has ("gs:")) return "A acoustic";
    if (has ("bass:")) return "B bass";
    return "G guitarP2P3";
}
/** Plucked string with a weak fundamental, for the lowest notes. */
static File model (int lo, int hi)
{
    File f; f.name = "syn"; f.fs = 44100; std::mt19937 r (7); std::uniform_real_distribution<double> u (-1, 1);
    double t = 0.2;
    for (int m = lo; m <= hi; ++m)
    {
        const double hz = 440 * std::pow (2.0, (m - 69) / 12.0), dur = m % 3 == 0 ? 0.22 : 0.7;
        f.notes.push_back ({ t, t + dur, (double) m, 0 });
        const size_t a = (size_t) (t * f.fs), n = (size_t) ((dur + 0.12) * f.fs); f.x.resize (std::max (f.x.size(), a + n), 0.0f);
        double ph[25]; for (auto& p : ph) p = u (r) * 3.14;
        for (size_t i = 0; i < n; ++i)
        {
            const double s = i / f.fs; double y = 0;
            for (int h = 1; h <= 20 && h * hz < 4000; ++h)
                y += (h == 1 ? (m < 36 ? 0.25 : 0.7) : std::abs (std::sin (0.55 * h)) / h) * std::exp (-s * (0.8 + 0.25 * h)) * std::sin (6.283185307 * h * hz * std::sqrt (1 + 0.00008 * h * h) * s + ph[h]);
            const double damp = s > dur ? std::exp (-(s - dur) / 0.025) : 1.0;
            f.x[a + i] += (float) (0.22 * y * damp * std::min (1.0, s / 0.003) + (s < 0.008 ? 0.02 * u (r) : 0.0));
        }
        t += dur + 0.15;
    }
    f.x.resize (f.x.size() + 44100, 0.0f);
    return f;
}
/** Bass lines that are hard on a divider: short, muted and overlapping notes, strong harmonics, a thump at the attack. */
static File hard (int seed)
{
    File f; f.name = "hard"; f.fs = 44100; std::mt19937 r (seed); std::uniform_real_distribution<double> u (-1, 1), v (0, 1);
    double t = 0.2; int m = 35;
    for (int k = 0; k < 80; ++k)
    {
        m = std::clamp (m + (int) std::lround (u (r) * 9), 28, 52);
        const double hz = 440 * std::pow (2.0, (m - 69) / 12.0), dur = 0.14 + 0.45 * v (r) * v (r), kind = v (r);
        const bool muted = v (r) < 0.3;
        const size_t a = (size_t) (t * f.fs), n = (size_t) ((dur + 0.15) * f.fs); f.x.resize (std::max (f.x.size(), a + n), 0.0f);
        double ph[25], amp[25]; for (int h = 1; h < 25; ++h) { ph[h] = u (r) * 3.14; amp[h] = h == 1 ? 0.2 + 0.6 * v (r) : (0.2 + v (r)) / h; }
        const double level = 0.1 + 0.2 * v (r), release = kind < 0.6 ? 0.012 : 0.07; double noise = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double s = i / f.fs; double y = 0;
            for (int h = 1; h <= 20 && h * hz < 3000; ++h)
                y += amp[h] * std::exp (-s * ((muted ? 8.0 : 1.0) + (muted ? 4.0 : 0.5) * h)) * std::sin (6.283185307 * h * hz * std::sqrt (1 + 0.0001 * h * h) * s + ph[h]);
            const double damp = s > dur ? std::exp (-(s - dur) / release) : 1.0;
            noise += 0.15 * (u (r) - noise);
            f.x[a + i] += (float) (level * (y * damp * std::min (1.0, s / 0.004) + 0.5 * noise * std::exp (-s / 0.008)) + 0.0004 * u (r));
        }
        f.notes.push_back ({ t, t + dur, (double) m, 0 });
        t += kind < 0.6 ? dur + 0.005 : kind < 0.85 ? dur + 0.12 : dur - 0.03;
    }
    f.x.resize (f.x.size() + 44100, 0.0f);
    return f;
}
int main (int argc, char** argv)
{
    auto files = loadList (argv[1], [] (const std::string& n) { return ! setOf (n).empty() && (std::getenv ("TUNE") == nullptr || setOf (n)[0] == 'T'); });
    std::vector<std::string> sets; for (auto& f : files) sets.push_back (setOf (f.name));
    // low strings of P1 slowed down: a bass register for tuning
    const size_t real = files.size();
    for (size_t i = 0; i < real; ++i)
        if (sets[i] == "T guitarP1")
            for (double factor : { 2.0, std::pow (2.0, 17.0 / 12.0) })
            {
                File g; g.name = "slow"; g.fs = files[i].fs;
                const bool b0 = factor > 2.5;
                for (const auto& no : files[i].notes)
                {
                    if (no.midi > (b0 ? 45.5 : 52.5) || (i % 2 && b0)) continue;
                    const size_t a = (size_t) (std::max (0.0, no.on - 0.02) * g.fs), b = std::min (files[i].x.size() - 1, (size_t) ((no.off + 0.1) * g.fs));
                    const double at = g.x.size() / g.fs;
                    const size_t len = b > a ? (size_t) ((b - a) * factor) : 0;
                    for (size_t s = 0; s < len; ++s) { const double p = a + s / factor; const size_t q = (size_t) p; g.x.push_back ((float) (files[i].x[q] + (p - q) * (files[i].x[q + 1] - files[i].x[q]))); }
                    g.x.resize (g.x.size() + (size_t) (0.15 * g.fs), 0.0f);
                    g.notes.push_back ({ at + 0.02 * factor, at + (no.off - std::max (0.0, no.on - 0.02)) * factor, no.midi - 12 * std::log2 (factor), 0 });
                    if (g.notes.size() >= 70) break;
                }
                if (! g.notes.empty()) { files.push_back (std::move (g)); sets.push_back ("S slowP1bass"); }
            }
    files.push_back (model (23, 55)); sets.push_back ("S slowP1bass");
    for (int k = 0; k < 6; ++k) { files.push_back (hard (11 + k)); sets.push_back ("H hardbass"); }
    const std::string only = argc > 2 ? argv[2] : "";
    for (int sys = 0; sys < NSYS; ++sys)
    {
        if (! only.empty() && only.find (sysName[sys]) == std::string::npos) continue;
        std::vector<std::map<std::string, Score>> res (files.size());
        parallel ((int) files.size(), [&] (int i) {
            const bool bass = sets[i][0] == 'B' || sets[i][0] == 'S' || sets[i][0] == 'H';
            score (sys, files[i], run (sys, files[i].x, files[i].fs, bass), res[i], sets[i]);
        });
        std::map<std::string, Score> all; for (auto& r : res) for (auto& kv : r) all[kv.first].add (kv.second);
        printf ("== %s: set            right%%  oct%% wrong%%  drop%% tail-bad%% extra/100 missed%% delay med/p90 ms (notes)\n", sysName[sys]);
        for (auto& [key, s] : all)
        {
            if (key == "zz" || s.n == 0) continue;
            if (argc <= 3 && key.size() > 2 && key[1] == ' ' && key.find ("guitar") == std::string::npos && key.find ("bass") == std::string::npos && key.find ("palm") == std::string::npos && key.find ("acou") == std::string::npos && key[0] != 'G' && key[0] != 'B') continue;
            std::sort (s.delay.begin(), s.delay.end());
            const auto q = [&] (double p) { return s.delay.empty() ? 0.0f : s.delay[(size_t) (p * (s.delay.size() - 1))]; };
            printf ("%-20s %6.1f %5.1f %6.1f %6.1f %6.1f %8.1f %7.1f %6.0f/%-4.0f (%ld)\n", key.c_str(), 100.0 * s.right / s.n, 100.0 * s.oct / s.n, 100.0 * s.wrong / s.n, 100.0 * s.drop / s.n,
                    s.tail ? 100.0 * s.tailBad / s.tail : 0.0, 100.0 * s.extra / s.notes, 100.0 * s.missed / s.notes, q (0.5), q (0.9), s.notes);
        }
    }
}
