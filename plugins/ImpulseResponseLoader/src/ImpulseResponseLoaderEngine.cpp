#include "ImpulseResponseLoaderEngine.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace ofx::impulseresponseloader
{
using ofx::dsp::Cpx;

namespace
{
    int log2i (int v)
    {
        int o = 0;
        while ((1 << o) < v)
            ++o;
        return o;
    }
} // namespace

// ------------------------------------------------------------------------------------------------ tier
void ConvTier::build (int partitionSize, const Kernels& kernels, int tapEnd)
{
    P = partitionSize;
    const int start = 2 * P;
    parts = std::max (0, (tapEnd - start + P - 1) / P);
    fft.setOrder (log2i (2 * P));
    work.assign ((size_t) (2 * P), Cpx {});
    for (int c = 0; c < 2; ++c)
    {
        frame[c].assign ((size_t) (2 * P), 0.0);
        outBlock[c].assign ((size_t) P, 0.0f);
        acc[c].assign ((size_t) (P + 1), Cpx {});
        fdl[c].assign ((size_t) std::max (1, parts) * (size_t) (P + 1), Cpx {});
    }
    for (int o = 0; o < 2; ++o)
        for (int i = 0; i < 2; ++i)
        {
            const auto& k = kernels[(size_t) (o * 2 + i)];
            has[o][i] = (int) k.size() > start && parts > 0;
            kern[o][i].clear();
            if (! has[o][i])
                continue;
            kern[o][i].assign ((size_t) parts * (size_t) (P + 1), Cpx {});
            for (int p = 0; p < parts; ++p)
            {
                for (int n = 0; n < 2 * P; ++n)
                {
                    const int idx = start + p * P + n;
                    work[(size_t) n] = { (n < P && idx < (int) k.size() && idx < tapEnd) ? k[(size_t) idx] : 0.0, 0.0 };
                }
                fft.forward (work.data());
                std::copy (work.begin(), work.begin() + (P + 1), kern[o][i].begin() + (std::ptrdiff_t) p * (P + 1));
            }
        }
    reset();
}

void ConvTier::reset() noexcept
{
    for (int c = 0; c < 2; ++c)
    {
        std::fill (frame[c].begin(), frame[c].end(), 0.0);
        std::fill (outBlock[c].begin(), outBlock[c].end(), 0.0f);
        std::fill (acc[c].begin(), acc[c].end(), Cpx {});
        std::fill (fdl[c].begin(), fdl[c].end(), Cpx {});
    }
    pos = 0;
    fdlPos = 0;
    accPart = parts; // nothing to accumulate until the first frame
}

void ConvTier::accumulate (int upTo) noexcept
{
    upTo = std::min (upTo, parts);
    for (; accPart < upTo; ++accPart)
    {
        const size_t slot = (size_t) ((fdlPos + accPart) % parts) * (size_t) (P + 1);
        for (int o = 0; o < 2; ++o)
            for (int i = 0; i < 2; ++i)
            {
                if (! has[o][i])
                    continue;
                const Cpx* x = &fdl[i][slot];
                const Cpx* h = &kern[o][i][(size_t) accPart * (size_t) (P + 1)];
                Cpx* a = acc[o].data();
                for (int k = 0; k <= P; ++k)
                {
                    a[k].re += x[k].re * h[k].re - x[k].im * h[k].im;
                    a[k].im += x[k].re * h[k].im + x[k].im * h[k].re;
                }
            }
    }
}

void ConvTier::boundary() noexcept
{
    accumulate (parts);
    for (int o = 0; o < 2; ++o)
    {
        bool any = has[o][0] || has[o][1];
        if (any)
        {
            for (int k = 0; k <= P; ++k)
                work[(size_t) k] = acc[o][(size_t) k];
            for (int k = 1; k < P; ++k)
                work[(size_t) (2 * P - k)] = { acc[o][(size_t) k].re, -acc[o][(size_t) k].im };
            work[0].im = 0.0;
            work[(size_t) P].im = 0.0;
            fft.inverse (work.data());
            for (int n = 0; n < P; ++n)
                outBlock[o][(size_t) n] = (float) work[(size_t) (P + n)].re;
        }
        std::fill (acc[o].begin(), acc[o].end(), Cpx {});
    }
    if (parts > 0)
        fdlPos = (fdlPos + parts - 1) % parts;
    for (int c = 0; c < 2; ++c)
    {
        if (parts > 0 && (has[0][c] || has[1][c]))
        {
            for (int n = 0; n < 2 * P; ++n)
                work[(size_t) n] = { frame[c][(size_t) n], 0.0 };
            fft.forward (work.data());
            std::copy (work.begin(), work.begin() + (P + 1), fdl[c].begin() + (std::ptrdiff_t) fdlPos * (P + 1));
        }
        std::copy (frame[c].begin() + P, frame[c].end(), frame[c].begin());
    }
    accPart = 0;
}

void ConvTier::process (const float* in0, const float* in1, float* out0, float* out1, int n) noexcept
{
    if (parts == 0)
        return;
    const float* in[2] = { in0, in1 };
    float* out[2] = { out0, out1 };
    int done = 0;
    while (done < n)
    {
        const int chunk = std::min (n - done, P - pos);
        for (int c = 0; c < 2; ++c)
        {
            double* f = frame[c].data() + P + pos;
            const float* src = in[c] + done;
            float* dst = out[c] + done;
            const float* ob = outBlock[c].data() + pos;
            for (int i = 0; i < chunk; ++i)
            {
                f[i] = (double) src[i];
                dst[i] += ob[i];
            }
        }
        pos += chunk;
        done += chunk;
        accumulate ((int) (((long long) parts * pos + P - 1) / P));
        if (pos == P)
        {
            boundary();
            pos = 0;
        }
    }
}

// ------------------------------------------------------------------------------------------------ head
void DirectHead::build (const Kernels& kernels, int numTaps)
{
    H = std::max (1, numTaps);
    for (int o = 0; o < 2; ++o)
        for (int i = 0; i < 2; ++i)
        {
            const auto& k = kernels[(size_t) (o * 2 + i)];
            has[o][i] = ! k.empty();
            h[o][i].assign ((size_t) H, 0.0);
            for (int n = 0; n < H && n < (int) k.size(); ++n)
                h[o][i][(size_t) n] = k[(size_t) n];
        }
    for (auto& v : hist)
        v.assign ((size_t) (2 * H), 0.0);
    w = 0;
}

void DirectHead::reset() noexcept
{
    for (auto& v : hist)
        std::fill (v.begin(), v.end(), 0.0);
    w = 0;
}

void DirectHead::process (const float* in0, const float* in1, float* out0, float* out1, int n) noexcept
{
    const float* in[2] = { in0, in1 };
    float* out[2] = { out0, out1 };
    for (int s = 0; s < n; ++s)
    {
        for (int c = 0; c < 2; ++c)
        {
            const double x = (double) in[c][s];
            hist[c][(size_t) w] = x;
            hist[c][(size_t) (w + H)] = x;
        }
        for (int o = 0; o < 2; ++o)
        {
            double y = 0.0;
            for (int i = 0; i < 2; ++i)
            {
                if (! has[o][i])
                    continue;
                const double* p = hist[i].data() + w + H;
                const double* hk = h[o][i].data();
                double a = 0.0;
                for (int k = 0; k < H; ++k)
                    a += hk[k] * p[-k];
                y += a;
            }
            out[o][s] = (float) y;
        }
        w = (w + 1) % H;
    }
}

// ------------------------------------------------------------------------------------------------ engine
void ConvEngine::build (const Kernels& kernels)
{
    totalLength = 0;
    for (const auto& k : kernels)
        totalLength = std::max (totalLength, (int) k.size());
    head.build (kernels, std::min (kHead, std::max (1, totalLength)));
    tiers.clear();
    struct Plan
    {
        int P, begin, end;
    };
    const Plan plan[3] = { { 64, 128, 1024 }, { 512, 1024, 8192 }, { 4096, 8192, 1 << 30 } };
    for (const auto& p : plan)
    {
        if (totalLength <= p.begin)
            break;
        auto t = std::make_unique<ConvTier>();
        // each tier sees only its own tap range: copy the slice into a kernel with zeros before the range
        t->build (p.P, kernels, std::min (p.end, totalLength));
        tiers.push_back (std::move (t));
    }
}

void ConvEngine::reset() noexcept
{
    head.reset();
    for (auto& t : tiers)
        t->reset();
}

void ConvEngine::process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
{
    head.process (inL, inR, outL, outR, n);
    for (auto& t : tiers)
        t->process (inL, inR, outL, outR, n);
}
} // namespace ofx::impulseresponseloader
