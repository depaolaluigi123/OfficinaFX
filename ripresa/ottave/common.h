#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <atomic>
#include <vector>
struct Note { double on, off, midi; int flag; };
struct File { std::string name, path; int shift = 0; double fs = 44100; std::vector<float> x; std::vector<Note> notes; };
inline bool readWav (const std::string& p, std::vector<float>& x, double& fs)
{
    std::ifstream f (p, std::ios::binary); std::vector<char> b ((std::istreambuf_iterator<char> (f)), {});
    if (b.size() < 44) return false;
    int fmt = 1, ch = 1, bits = 16; size_t i = 12;
    auto u32 = [&] (size_t a) { uint32_t v; memcpy (&v, &b[a], 4); return v; };
    auto u16 = [&] (size_t a) { uint16_t v; memcpy (&v, &b[a], 2); return (int) v; };
    while (i + 8 <= b.size())
    {
        std::string id (&b[i], 4); size_t n = u32 (i + 4); size_t d = i + 8;
        if (id == "fmt ") { fmt = u16 (d); ch = u16 (d + 2); fs = u32 (d + 4); bits = u16 (d + 14); if (fmt == 65534) fmt = u16 (d + 24); }
        if (id == "data")
        {
            const int by = bits / 8; const size_t frames = std::min (n, b.size() - d) / (by * ch);
            x.resize (frames);
            for (size_t s = 0; s < frames; ++s)
            {
                double sum = 0;
                for (int c = 0; c < ch; ++c)
                {
                    const unsigned char* q = (const unsigned char*) &b[d + (s * ch + c) * by];
                    double v = 0;
                    if (fmt == 3) { float t; memcpy (&t, q, 4); v = t; }
                    else if (by == 2) v = (int16_t) (q[0] | (q[1] << 8)) / 32768.0;
                    else if (by == 3) v = ((int32_t) ((q[0] << 8) | (q[1] << 16) | ((uint32_t) q[2] << 24))) / 2147483648.0;
                    else { int32_t t; memcpy (&t, q, 4); v = t / 2147483648.0; }
                    sum += v;
                }
                x[s] = (float) (sum / ch);
            }
            return true;
        }
        i = d + n + (n & 1);
    }
    return false;
}
/** Constant offset of the annotation, from the rises of the level. */
inline void align (File& f)
{
    const int h = (int) (0.005 * f.fs); const size_t n = f.x.size() / h; std::vector<double> e (n), flux (n);
    for (size_t i = 0; i < n; ++i) { double s = 1e-7; for (int k = 0; k < h; ++k) s += (double) f.x[i * h + k] * f.x[i * h + k]; e[i] = std::log (s / h + 1e-6); }
    for (size_t i = 1; i < n; ++i) flux[i] = std::max (0.0, e[i] - e[i - 1]);
    double best = -1, at = 0; const double step = (double) h / f.fs;
    for (double o = -0.08; o <= 0.08; o += 0.002)
    {
        double s = 0;
        for (auto& no : f.notes) { const double pos = (no.on + o) / step; const long i = (long) pos; if (i > 0 && i + 1 < (long) n) s += flux[i] + (pos - i) * (flux[i + 1] - flux[i]); }
        if (s > best) { best = s; at = o; }
    }
    for (auto& no : f.notes) { no.on += at; no.off += at; }
}
inline std::vector<File> loadList (const char* path, bool (*want) (const std::string&))
{
    std::ifstream in (path); std::string line; std::vector<File> files; bool take = false;
    while (std::getline (in, line))
    {
        std::istringstream s (line); std::string k; s >> k;
        if (k == "F")
        {
            File f; s >> f.name >> f.shift; std::getline (s >> std::ws, f.path);
            take = want (f.name);
            if (take) files.push_back (f);
        }
        else if (k == "N" && take) { Note n; s >> n.on >> n.off >> n.midi >> n.flag; files.back().notes.push_back (n); }
    }
    for (auto& f : files) { if (! readWav (f.path, f.x, f.fs)) printf ("cannot read %s\n", f.path.c_str()); else if (f.shift) align (f); }
    return files;
}
template <class F> void parallel (int n, F fn)
{
    std::atomic<int> next { 0 }; std::vector<std::thread> t;
    for (int k = 0; k < 4; ++k) t.emplace_back ([&] { for (int i; (i = next++) < n;) fn (i); });
    for (auto& th : t) th.join();
}
