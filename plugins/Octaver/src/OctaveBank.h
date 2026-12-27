// Officina Octaver - bank of narrow complex band-pass filters whose phases are multiplied or halved (chords stay
// chords, no pitch is tracked). Each band is a second order low-pass shifted up to its centre; its output is one
// sided, m e^(j phi). One octave up: m cos (2 phi); two: m cos (4 phi); below: m cos (phi / 2) and m cos (phi / 4),
// where the halved phase is followed sample by sample (the root nearest to the previous one).
#pragma once

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>
#include <complex>

namespace ofx::octaver
{
class OctaveBank
{
public:
    static constexpr int kMaxBands = 81;
    struct Out
    {
        float up1 = 0.0f, up2 = 0.0f, sub1 = 0.0f, sub2 = 0.0f;
    };

    void prepare (double sampleRate) noexcept
    {
        // at 88.2 kHz and above the bank runs at half the rate or less
        factor = std::max (1, (int) std::lround (sampleRate / 48000.0));
        const double fs = sampleRate / factor;
        const auto centre = [] (int k) { return 480.0 * std::pow (2.0, 0.027 * k) - 420.0; };
        bands = 0;
        for (int k = -4; k <= 76; ++k) // from 25 Hz: the low B of a five string bass is heard at its level
        {
            const double f = centre (k);
            if (f > std::min (0.22 * fs, 5000.0))
                break;
            const double below = f - centre (k - 1), above = centre (k + 1) - f;
            const double width = 0.95 * 2.0 * below * above / (below + above);
            const double g = std::tan (juce::MathConstants<double>::pi * 0.5 * width / fs);
            const double n = 1.0 / (1.0 + juce::MathConstants<double>::sqrt2 * g + g * g);
            const double b = g * g * n, a1 = 2.0 * (g * g - 1.0) * n, a2 = (1.0 - juce::MathConstants<double>::sqrt2 * g + g * g) * n;
            const auto turn = std::polar (1.0, 2.0 * juce::MathConstants<double>::pi * f / fs);
            const auto c1 = a1 * turn, c2 = a2 * turn * turn, d1 = 2.0 * b * turn, d2 = b * turn * turn;
            b0[bands] = b;
            b1r[bands] = d1.real();
            b1i[bands] = d1.imag();
            b2r[bands] = d2.real();
            b2i[bands] = d2.imag();
            a1r[bands] = c1.real();
            a1i[bands] = c1.imag();
            a2r[bands] = c2.real();
            a2i[bands] = c2.imag();
            ++bands;
        }
        // Neighbouring bands overlap: the level of a doubled sine, averaged over the range, sets the gain
        double sum = 0.0;
        constexpr int probes = 48;
        for (int p = 0; p < probes; ++p)
        {
            const double f = 41.0 * std::pow (1300.0 / 41.0, p / (probes - 1.0));
            const auto z = std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * f / fs);
            std::complex<double> out {};
            for (int i = 0; i < bands; ++i)
            {
                const auto h = ((double) b0[i] + std::complex<double> (b1r[i], b1i[i]) * z + std::complex<double> (b2r[i], b2i[i]) * z * z)
                               / (1.0 + std::complex<double> (a1r[i], a1i[i]) * z + std::complex<double> (a2r[i], a2i[i]) * z * z);
                if (std::abs (h) > 1.0e-9)
                    out += h * h / std::abs (h);
            }
            sum += std::log (0.5 * std::abs (out));
        }
        gain = (float) std::exp (-sum / probes);
        reset();
    }

    void reset() noexcept
    {
        held = 0.0f;
        last = next = {};
        count = 0;
        for (auto* s : { s1r, s1i, s2r, s2i, hi, qi })
            std::fill (s, s + kMaxBands, 0.0);
        std::fill (hr, hr + kMaxBands, 1.0);
        std::fill (qr, qr + kMaxBands, 1.0);
        odd = false;
        subLast[0] = subLast[1] = subNext[0] = subNext[1] = 0.0;
    }

    /** One input sample in. `down` asks for the octaves below (they cost more). */
    Out process (float x, bool down) noexcept
    {
        if (factor == 1)
            return bank (x, down);
        held += x;
        if (++count == factor)
        {
            last = next;
            next = bank (held / (float) factor, down);
            held = 0.0f;
            count = 0;
        }
        const float t = (float) (count + 1) / (float) factor;
        return { last.up1 + (next.up1 - last.up1) * t, last.up2 + (next.up2 - last.up2) * t,
                 last.sub1 + (next.sub1 - last.sub1) * t, last.sub2 + (next.sub2 - last.sub2) * t };
    }

private:
    /** Square root of the unit (or shorter) phasor (c, s), the one nearest to (r, i). One square root: the other part
        follows from s = 2 r i. */
    static void halve (double c, double s, double& r, double& i) noexcept
    {
        const double big = std::sqrt (0.5 * (1.0 + std::abs (c))), small = 0.5 * s / big;
        const bool right = c >= 0.0;
        const double nr = right ? big : std::abs (small), ni = right ? small : std::copysign (big, s);
        const double sign = nr * r + ni * i < 0.0 ? -1.0 : 1.0;
        r = sign * nr;
        i = sign * ni;
    }

    Out bank (float x, bool down) noexcept
    {
        double o1 = 0.0, o2 = 0.0, u1 = 0.0, u2 = 0.0;
        // the halved phases are followed every other sample: the sounds below are slow, the cost is half
        odd = ! odd;
        const bool follow = down && odd;
        for (int i = 0; i < bands; ++i)
        {
            const double yr = b0[i] * x + s1r[i], yi = s1i[i];
            s1r[i] = b1r[i] * x - (a1r[i] * yr - a1i[i] * yi) + s2r[i];
            s1i[i] = b1i[i] * x - (a1r[i] * yi + a1i[i] * yr) + s2i[i];
            s2r[i] = b2r[i] * x - (a2r[i] * yr - a2i[i] * yi);
            s2i[i] = b2i[i] * x - (a2r[i] * yi + a2i[i] * yr);
            const double m = std::sqrt (yr * yr + yi * yi + 1.0e-18), inv = 1.0 / m;
            const double d = (yr * yr - yi * yi) * inv;
            o1 += d;
            o2 += 2.0 * d * d * inv - m;
            if (follow)
            {
                halve (yr * inv, yi * inv, hr[i], hi[i]);
                halve (hr[i], hi[i], qr[i], qi[i]);
                u1 += m * hr[i];
                u2 += m * qr[i];
            }
        }
        if (follow)
        {
            subLast[0] = subNext[0];
            subLast[1] = subNext[1];
            subNext[0] = u1;
            subNext[1] = u2;
        }
        const double t = follow ? 0.5 : 1.0;
        const double a = subLast[0] + t * (subNext[0] - subLast[0]), b = subLast[1] + t * (subNext[1] - subLast[1]);
        return { (float) (gain * o1), (float) (gain * o2), (float) (gain * a), (float) (gain * b) };
    }

    double b0[kMaxBands] = {}, b1r[kMaxBands] = {}, b1i[kMaxBands] = {}, b2r[kMaxBands] = {}, b2i[kMaxBands] = {},
           a1r[kMaxBands] = {}, a1i[kMaxBands] = {}, a2r[kMaxBands] = {}, a2i[kMaxBands] = {},
           s1r[kMaxBands] = {}, s1i[kMaxBands] = {}, s2r[kMaxBands] = {}, s2i[kMaxBands] = {},
           hr[kMaxBands] = {}, hi[kMaxBands] = {}, qr[kMaxBands] = {}, qi[kMaxBands] = {};
    int bands = 0, factor = 1, count = 0;
    float gain = 1.0f, held = 0.0f;
    double subLast[2] = {}, subNext[2] = {};
    bool odd = false;
    Out last, next;
};
} // namespace ofx::octaver
