#include "common.h"
#include "OctaveBank.h"
#include <ofx/dsp/Fft.h>
static std::vector<double> spec (const float* x, int n, int nfft)
{
    ofx::dsp::Fft f (14); std::vector<ofx::dsp::Cpx> b ((size_t) nfft);
    for (int i = 0; i < nfft; ++i) b[i] = { i < n ? x[i] * (0.5 - 0.5 * std::cos (6.283185307 * i / n)) : 0.0, 0.0 };
    f.forward (b.data());
    std::vector<double> p ((size_t) nfft / 2);
    for (size_t i = 0; i < p.size(); ++i) p[i] = b[i].re * b[i].re + b[i].im * b[i].im;
    return p;
}
struct Acc { double right = 0, orig = 0, other = 0, level = 0, warble = 0, drop = 0, frames = 0, delay = 0; std::vector<float> cents; int n = 0, nd = 0; };
static const char* voiceName[4] = { "up+1", "up+2", "sub-1", "sub-2" };
static const double factor[4] = { 2.0, 4.0, 0.5, 0.25 };
static double envDelay (const float* x, size_t a, size_t n, double fs)
{
    std::vector<double> e; double s = 0; const double k = std::exp (-1.0 / (0.004 * fs));
    for (size_t i = a; i < a + n; ++i) { s = k * s + (1 - k) * (double) x[i] * x[i]; e.push_back (s); }
    double mx = 0; for (double v : e) mx = std::max (mx, v);
    for (size_t i = 0; i < e.size(); ++i) if (e[i] > 0.25 * mx) return (double) i / fs * 1000;
    return 0;
}
int main (int argc, char** argv)
{
    auto files = loadList (argv[1], [] (const std::string& n) { return (n.find ("P2") != std::string::npos && n.find ("Harm") == std::string::npos) || n.find ("P3") != std::string::npos || n.find ("bass:") != std::string::npos; });
    std::vector<std::map<std::string, Acc>> res (files.size());
    parallel ((int) files.size(), [&] (int fi) {
        auto& f = files[fi]; auto& out = res[fi];
        ofx::octaver::OctaveBank bank; bank.prepare (f.fs);
        std::vector<float> y[4]; for (auto& v : y) v.resize (f.x.size());
        for (size_t i = 0; i < f.x.size(); ++i) { const auto o = bank.process (f.x[i], true); y[0][i] = o.up1; y[1][i] = o.up2; y[2][i] = o.sub1; y[3][i] = o.sub2; }
        const bool bass = f.name.find ("bass:") != std::string::npos, chords = f.name.find ("chords") != std::string::npos, music = f.name.find ("P3") != std::string::npos;
        double lastOn = -1;
        for (size_t k = 0; k < f.notes.size(); ++k)
        {
            const auto& no = f.notes[k];
            int together = 0; for (size_t j = 0; j < f.notes.size(); ++j) if (j != k) { const auto& o = f.notes[j]; if (std::min (no.off, o.off) - std::max (no.on, o.on) > 0.04) ++together; }
            if (chords ? (together < 2 || no.on - lastOn < 0.3) : together > 0) continue;
            if (no.flag) continue;
            lastOn = no.on;
            const double end = std::min (no.off, no.on + 0.6);
            if (end - no.on < 0.2) continue;
            const size_t a = (size_t) ((no.on + 0.05) * f.fs), n = std::min ((size_t) 16384, (size_t) ((end - no.on - 0.05) * f.fs));
            if (a + n >= f.x.size()) continue;
            double in2 = 0; for (size_t i = a; i < a + n; ++i) in2 += (double) f.x[i] * f.x[i];
            if (10 * std::log10 (in2 / n + 1e-20) < -45) continue;
            const auto X = spec (f.x.data() + a, (int) n, 16384);
            const double bin = f.fs / 16384, lobe = 2.2 * f.fs / (double) n;
            double mx = 0; for (double v : X) mx = std::max (mx, v);
            std::vector<double> peaks;
            for (size_t i = 3; i + 1 < X.size() && i * bin < 5000; ++i)
                if (X[i] > mx * 1e-4 && X[i] >= X[i - 1] && X[i] > X[i + 1] && i * bin > 25)
                {
                    const double al = std::log (X[i - 1] + 1e-30), be = std::log (X[i]), ga = std::log (X[i + 1] + 1e-30);
                    peaks.push_back ((i + 0.5 * (al - ga) / (al - 2 * be + ga)) * bin);
                }
            const double f0 = 440 * std::pow (2.0, (no.midi - 69) / 12.0);
            const std::string group = chords ? "chords" : bass ? "bass" : music ? "solo" : "single";
            const std::string reg = no.midi < 39.5 ? "low<40" : no.midi < 52 ? "40-51" : no.midi < 64 ? "52-63" : no.midi < 76 ? "64-75" : "76+";
            for (int v = 0; v < 4; ++v)
            {
                const auto Y = spec (y[v].data() + a, (int) n, 16384);
                double right = 0, orig = 0, other = 0;
                for (size_t i = 2; i < Y.size(); ++i)
                {
                    const double hz = i * bin; bool r = false, o = false;
                    for (double p : peaks) { r = r || std::abs (hz - p * factor[v]) < std::max (lobe, 0.015 * hz); o = o || std::abs (hz - p) < std::max (lobe, 0.015 * hz); }
                    (r ? right : o ? orig : other) += Y[i];
                }
                double o2 = 0; for (size_t i = a; i < a + n; ++i) o2 += (double) y[v][i] * y[v][i];
                for (const auto& key : { std::string (voiceName[v]) + " " + group, std::string (voiceName[v]) + (chords ? " zchord-reg " : " reg ") + reg })
                {
                    auto& s = out[key]; const double t = right + orig + other + 1e-30;
                    ++s.n; s.right += right / t; s.orig += orig / t; s.other += other / t; s.level += 10 * std::log10 ((o2 + 1e-20) / in2);
                    if (! chords)
                    {
                        // tuning: the peak next to the octave of the fundamental
                        double p0 = 0; for (double p : peaks) if (std::abs (12 * std::log2 (p / f0)) < 0.6) p0 = p;
                        if (p0 > 0)
                        {
                            const double want = p0 * factor[v]; size_t best = 0;
                            for (size_t i = std::max (2.0, want * 0.97 / bin - 1); i < std::min ((double) Y.size() - 2, want * 1.03 / bin + 2); ++i) if (best == 0 || Y[i] > Y[best]) best = i;
                            if (best > 0 && Y[best] >= Y[best - 1] && Y[best] >= Y[best + 1])
                            {
                                const double al = std::log (Y[best - 1] + 1e-30), be = std::log (Y[best] + 1e-30), ga = std::log (Y[best + 1] + 1e-30);
                                s.cents.push_back ((float) std::abs (1200 * std::log2 ((best + 0.5 * (al - ga) / (al - 2 * be + ga)) * bin / want)));
                            }
                        }
                        // the level of the voice against the input, every 20 ms over the whole note
                        const size_t h = (size_t) (0.02 * f.fs); std::vector<double> q;
                        for (size_t t0 = a; t0 + h < std::min (f.x.size(), (size_t) (no.off * f.fs)); t0 += h)
                        {
                            double i2 = 0, v2 = 0; for (size_t i = t0; i < t0 + h; ++i) { i2 += (double) f.x[i] * f.x[i]; v2 += (double) y[v][i] * y[v][i]; }
                            if (10 * std::log10 (i2 / h + 1e-20) > -55) q.push_back (10 * std::log10 ((v2 + 1e-20) / i2));
                        }
                        if (q.size() > 3)
                        {
                            auto c = q; std::sort (c.begin(), c.end()); const double med = c[c.size() / 2];
                            double dev = 0; for (size_t i = 1; i < q.size(); ++i) dev += std::abs (q[i] - q[i - 1]);
                            s.warble += dev / (q.size() - 1); for (double d : q) s.drop += d < med - 12; s.frames += q.size();
                        }
                        const size_t on = (size_t) (std::max (0.0, no.on - 0.03) * f.fs), len = (size_t) (0.18 * f.fs);
                        if (on + len < f.x.size()) { s.delay += envDelay (y[v].data(), on, len, f.fs) - envDelay (f.x.data(), on, len, f.fs); ++s.nd; }
                    }
                }
            }
        }
    });
    std::map<std::string, Acc> all;
    for (auto& r : res) for (auto& [k, s] : r) { auto& d = all[k]; d.right += s.right; d.orig += s.orig; d.other += s.other; d.level += s.level; d.warble += s.warble; d.drop += s.drop; d.frames += s.frames; d.delay += s.delay; d.n += s.n; d.nd += s.nd; d.cents.insert (d.cents.end(), s.cents.begin(), s.cents.end()); }
    printf ("voice set            octave%% orig%% other%% level dB cents med/p90 warble dB  drop%% delay ms (n)\n");
    for (auto& [k, s] : all)
    {
        std::sort (s.cents.begin(), s.cents.end());
        const auto q = [&] (double p) { return s.cents.empty() ? 0.0f : s.cents[(size_t) (p * (s.cents.size() - 1))]; };
        printf ("%-20s %6.1f %5.1f %6.1f %7.1f %7.1f/%-5.1f %7.2f %6.2f %6.1f (%d)\n", k.c_str(), 100 * s.right / s.n, 100 * s.orig / s.n, 100 * s.other / s.n, s.level / s.n, q (0.5), q (0.9), s.nd ? s.warble / s.nd : 0.0, s.frames ? 100 * s.drop / s.frames : 0.0, s.nd ? s.delay / s.nd : 0.0, s.n);
    }
    // synthetic: aliasing of high notes and the level down to the low B
    for (double fs : { 44100.0, 96000.0 })
        for (double hz : { 30.87, 41.2, 82.4, 329.6, 1318.5, 2637.0, 4000.0 })
        {
            ofx::octaver::OctaveBank bank; bank.prepare (fs);
            const int n = (int) fs; std::vector<float> y[4]; for (auto& v : y) v.resize (n);
            for (int i = 0; i < n; ++i) { const auto o = bank.process ((float) (0.5 * std::sin (6.283185307 * hz * i / fs)), true); y[0][i] = o.up1; y[1][i] = o.up2; y[2][i] = o.sub1; y[3][i] = o.sub2; }
            printf ("sine %7.1f Hz @%.0f:", hz, fs);
            for (int v = 0; v < 4; ++v)
            {
                const auto Y = spec (y[v].data() + n / 2, 16384, 16384);
                double good = 0, total = 0, rms = 0;
                for (size_t i = 2; i < Y.size(); ++i) { total += Y[i]; if (std::abs (i * fs / 16384 - hz * factor[v]) < 2.2 * fs / 16384) good += Y[i]; }
                for (int i = n / 2; i < n; ++i) rms += (double) y[v][i] * y[v][i];
                printf ("  %s %.1f dB, spurious %.0f", voiceName[v], 10 * std::log10 (rms / (n / 2) / 0.125 + 1e-20), 10 * std::log10 ((total - good) / (total + 1e-30) + 1e-9));
            }
            printf ("\n");
        }
}
