// OfficinaFX - radix-2 complex FFT (double precision), no allocation after construction. GPLv3.
#pragma once

#include <ofx/dsp/Math.h>

#include <cstdint>
#include <vector>

namespace ofx::dsp
{
struct Cpx
{
    double re = 0.0, im = 0.0;
};

inline Cpx operator* (Cpx a, Cpx b) noexcept { return { a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re }; }
inline Cpx operator+ (Cpx a, Cpx b) noexcept { return { a.re + b.re, a.im + b.im }; }
inline Cpx operator- (Cpx a, Cpx b) noexcept { return { a.re - b.re, a.im - b.im }; }
inline Cpx conj (Cpx a) noexcept { return { a.re, -a.im }; }

/** In-place iterative FFT of a power-of-two size. forward(): X[k] = sum x[n] e^{-2 pi i k n / N}.
    inverse(): includes the 1/N scale, so inverse(forward(x)) == x. */
class Fft
{
public:
    explicit Fft (int order = 10) { setOrder (order); }

    /** Allocates the tables (call outside the audio thread). */
    void setOrder (int order)
    {
        n = 1 << order;
        twiddle.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
        {
            const double a = -kTwoPi * i / n;
            twiddle[(size_t) i] = { std::cos (a), std::sin (a) };
        }
        bitrev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < order; ++b)
                if (i & (1 << b))
                    r |= 1 << (order - 1 - b);
            bitrev[(size_t) i] = r;
        }
    }

    int size() const noexcept { return n; }

    void forward (Cpx* x) const noexcept { transform (x, false); }

    void inverse (Cpx* x) const noexcept
    {
        transform (x, true);
        const double s = 1.0 / n;
        for (int i = 0; i < n; ++i)
        {
            x[i].re *= s;
            x[i].im *= s;
        }
    }

private:
    void transform (Cpx* x, bool inv) const noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const int j = bitrev[(size_t) i];
            if (j > i)
                std::swap (x[i], x[j]);
        }
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len >> 1, step = n / len;
            for (int base = 0; base < n; base += len)
                for (int k = 0; k < half; ++k)
                {
                    Cpx w = twiddle[(size_t) (k * step)];
                    if (inv)
                        w.im = -w.im;
                    const Cpx a = x[base + k];
                    const Cpx b = x[base + k + half] * w;
                    x[base + k] = a + b;
                    x[base + k + half] = a - b;
                }
        }
    }

    int n = 0;
    std::vector<Cpx> twiddle;
    std::vector<int> bitrev;
};

/** Window functions (periodic, i.e. suited to overlap-add analysis). */
inline void makeHannWindow (double* w, int n) noexcept
{
    for (int i = 0; i < n; ++i)
        w[i] = 0.5 - 0.5 * std::cos (kTwoPi * i / n);
}

/** Symmetric windows for FIR design (n taps). */
inline double blackmanHarris (int i, int n) noexcept
{
    const double x = kTwoPi * i / (n - 1);
    return 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x);
}
} // namespace ofx::dsp
