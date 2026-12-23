// Measurement helpers for the stepped-EQ plugin tests (copied between the plugins).
#pragma once

#include <ofx/test/ProcessorTests.h>

#include <cmath>
#include <vector>

namespace eqtest
{
inline std::vector<double> logFreqs (double lo, double hi, int n)
{
    std::vector<double> f ((size_t) n);
    for (int i = 0; i < n; ++i)
        f[(size_t) i] = lo * std::pow (hi / lo, (double) i / (n - 1));
    return f;
}

/** Magnitude response in dB (left channel) of a rig, measured with an impulse after letting the
    parameters settle. The plugin must be linear for the current settings (analog drive off). */
template <class Rig>
std::vector<double> measureDb (Rig& rig, const std::vector<double>& freqs, double seconds = 0.5)
{
    rig.run (ofxtest::silence (ofxtest::samples (0.4)));
    const int n = ofxtest::samples (seconds);
    const auto out = rig.run (ofxtest::impulse (n, 0, 0.5f));
    const double fs = ofxtest::sampleRate();
    std::vector<double> r;
    for (double f : freqs)
    {
        double re = 0.0, im = 0.0;
        const double w = 2.0 * ofxtest::kTestPi * f / fs;
        for (int i = 0; i < n; ++i)
        {
            re += out.l[(size_t) i] * std::cos (w * i);
            im -= out.l[(size_t) i] * std::sin (w * i);
        }
        r.push_back (20.0 * std::log10 (std::max (1.0e-12, std::sqrt (re * re + im * im) / 0.5)));
    }
    return r;
}

template <class Rig>
double measureDbAt (Rig& rig, double f)
{
    return measureDb (rig, { f })[0];
}

/** Total harmonic distortion (ratio of harmonics 2..8 to the fundamental, dB) of a steady sine, left channel. */
template <class Rig>
double thdDb (Rig& rig, double freq, double levelDb)
{
    const double fs = ofxtest::sampleRate();
    // use a whole number of cycles in the analysed window
    const int cycles = std::max (4, (int) std::round (freq * 0.4));
    const int n = (int) std::round (cycles * fs / freq);
    const auto warm = ofxtest::sine (ofxtest::samples (0.3), freq, levelDb);
    rig.run (warm);
    const auto in = ofxtest::sine (n, freq, levelDb, fs, 2.0 * ofxtest::kTestPi * freq * (double) warm.size() / fs);
    const auto out = rig.run (in);
    auto bin = [&] (double f)
    {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double win = 0.5 - 0.5 * std::cos (2.0 * ofxtest::kTestPi * i / n);
            re += win * out.l[(size_t) i] * std::cos (2.0 * ofxtest::kTestPi * f * i / fs);
            im += win * out.l[(size_t) i] * std::sin (2.0 * ofxtest::kTestPi * f * i / fs);
        }
        return std::sqrt (re * re + im * im);
    };
    const double fund = bin (freq);
    double h = 0.0;
    for (int k = 2; k <= 8 && k * freq < 0.45 * fs; ++k)
        h += std::pow (bin (k * freq), 2.0);
    return 10.0 * std::log10 (std::max (1.0e-20, h) / std::max (1.0e-20, fund * fund));
}
} // namespace eqtest
