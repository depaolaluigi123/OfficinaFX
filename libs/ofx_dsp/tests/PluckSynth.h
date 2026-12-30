// Test signals for the note tracker: plucked strings (additive with inharmonicity, or a looped delay line), strums, noise.
// Independent of the synthesiser the classifier was trained on. GPLv3.
#pragma once

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

namespace plucktest
{
constexpr double kPi2 = 6.283185307179586;

inline double hz (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }
inline double db (double v) { return std::pow (10.0, v / 20.0); }

struct Pluck
{
    double at = 0.0;       ///< seconds
    int note = 40;
    double seconds = 1.5;  ///< damped after this time
    double amp = 1.0;
    double pick = 0.18;    ///< pick position, fraction of the string
    double cents = 0.0;
    bool looped = false;
};

inline void addPluck (std::vector<float>& out, double fs, const Pluck& p, std::mt19937& rng)
{
    std::uniform_real_distribution<double> uni (0.0, 1.0);
    const size_t start = (size_t) (p.at * fs);
    if (start >= out.size())
        return;
    const size_t length = std::min (out.size() - start, (size_t) ((p.seconds + 0.06) * fs));
    const double f0 = hz (p.note) * std::pow (2.0, p.cents / 1200.0);
    auto envelope = [&] (double t)
    {
        const double attack = std::min (1.0, t / 0.0015);
        return attack * (t > p.seconds ? std::exp (-(t - p.seconds) / 0.008) : 1.0);
    };
    if (p.looped)
    {
        // delay line with a two point average and a first order all-pass for the fractional part
        const double period = fs / f0 - 0.5;
        const int n = std::max (2, (int) period - 1);
        const double frac = period - n, c = (1.0 - frac) / (1.0 + frac);
        std::vector<double> line ((size_t) n);
        double low = 0.0;
        for (int i = 0; i < n; ++i)
        {
            low += 0.55 * ((uni (rng) * 2.0 - 1.0) - low);
            line[(size_t) i] = low;
        }
        const int comb = std::max (1, (int) (p.pick * n));
        std::vector<double> excitation = line;
        double mean = 0.0;
        for (int i = 0; i < n; ++i)
            mean += (line[(size_t) i] = excitation[(size_t) i] - excitation[(size_t) ((i + n - comb) % n)]) / n;
        double peak = 0.0;
        for (auto& v : line)
            peak = std::max (peak, std::abs (v -= mean));
        for (auto& v : line)
            v /= peak + 1.0e-9;
        const double loss = std::pow (10.0, -3.0 / (3.0 * f0)); // 60 dB in 3 s
        double apX = 0.0, apY = 0.0, previous = 0.0;
        int pos = 0;
        for (size_t i = 0; i < length; ++i)
        {
            const double v = line[(size_t) pos];
            const double average = loss * 0.5 * (v + previous);
            previous = v;
            const double y = c * average + apX - c * apY;
            apX = average;
            apY = y;
            line[(size_t) pos] = y;
            pos = (pos + 1) % n;
            out[start + i] += (float) (0.5 * p.amp * v * envelope (i / fs));
        }
    }
    else
    {
        const double b = 1.2e-4 * std::pow (2.0, (p.note - 52) / 20.0);
        double norm = 0.0;
        struct Partial { double f, a, decay, phase; };
        std::vector<Partial> partials;
        for (int k = 1; k <= 24; ++k)
        {
            const double f = k * f0 * std::sqrt (1.0 + b * k * k);
            if (f > 6000.0)
                break;
            const double a = (std::abs (std::sin (kPi2 * 0.5 * k * p.pick)) + 0.05) / std::pow ((double) k, 0.8) * db (3.0 * (uni (rng) - 0.5) * 2.0);
            const double tau = 2.5 / (1.0 + 0.18 * std::pow (k - 1.0, 1.3)) * std::pow (2.0, -(p.note - 52) / 30.0);
            partials.push_back ({ f, a, tau, kPi2 * uni (rng) });
            norm += a * a;
        }
        norm = std::sqrt (norm);
        for (const auto& h : partials)
            for (size_t i = 0; i < length; ++i)
            {
                const double t = i / fs;
                out[start + i] += (float) (p.amp * h.a / norm * std::exp (-t / h.decay) * std::sin (kPi2 * h.f * t + h.phase) * envelope (t));
            }
    }
    // pick noise
    double previous = 0.0;
    for (size_t i = 0; i < std::min (length, (size_t) (0.006 * fs)); ++i)
    {
        const double n = uni (rng) * 2.0 - 1.0;
        out[start + i] += (float) (0.08 * p.amp * (n - previous) * std::exp (-(double) i / (0.0015 * fs)));
        previous = n;
    }
}

/** Renders the plucks, scales the peak to peakDb and adds hiss. */
inline std::vector<float> render (double fs, double seconds, const std::vector<Pluck>& plucks, double peakDb,
                                  unsigned seed = 1, double hissDb = -80.0)
{
    std::mt19937 rng (seed);
    std::vector<float> out ((size_t) (seconds * fs), 0.0f);
    for (const auto& p : plucks)
        addPluck (out, fs, p, rng);
    float peak = 1.0e-9f;
    for (float v : out)
        peak = std::max (peak, std::abs (v));
    std::uniform_real_distribution<double> uni (-1.0, 1.0);
    for (float& v : out)
        v = (float) (v * db (peakDb) / peak + uni (rng) * db (hissDb));
    return out;
}

/** The strings of a chord struck one after the other (lowest first, or highest first). */
inline void strum (std::vector<Pluck>& list, double at, const std::vector<int>& notes, double spread, double seconds,
                   std::mt19937& rng, bool up = false, bool looped = false)
{
    std::uniform_real_distribution<double> uni (0.0, 1.0);
    for (size_t i = 0; i < notes.size(); ++i)
    {
        const int note = notes[up ? notes.size() - 1 - i : i];
        list.push_back ({ at + spread * (double) i * (0.7 + 0.6 * uni (rng)), note, seconds, 0.65 + 0.35 * uni (rng),
                          0.12 + 0.2 * uni (rng), 10.0 * (uni (rng) - 0.5), looped });
    }
}
} // namespace plucktest
