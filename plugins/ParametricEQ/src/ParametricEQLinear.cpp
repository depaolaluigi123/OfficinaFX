#include "ParametricEQLinear.h"

#include <ofx/dsp/Fft.h>

#include <algorithm>
#include <cmath>

namespace ofx::parametriceq
{
namespace
{
    int rateScale (double fs) noexcept
    {
        int s = 1;
        while (fs > 60000.0 * s)
            s *= 2;
        return s;
    }

    // FFT sizes 4096 / 16384 / 32768 / 65536 at 48 kHz (kernel = FFT/2 taps), scaled with the sample rate.
    constexpr int kTapsBase[4] = { 2048, 8192, 16384, 32768 };
    constexpr int kPartitionBase[4] = { 512, 1024, 2048, 4096 };

    int partitionFor (int quality, double fs) noexcept
    {
        return kPartitionBase[std::clamp (quality, 0, 3)] * rateScale (fs);
    }
} // namespace

int LinearEngine::tapsFor (int quality, double fs) noexcept
{
    return kTapsBase[std::clamp (quality, 0, 3)] * rateScale (fs) - 1;
}

int LinearEngine::latencyFor (int quality, double fs) noexcept
{
    return partitionFor (quality, fs) + (tapsFor (quality, fs) - 1) / 2;
}

struct LinearEngine::Set
{
    int quality = 0, taps = 0, partition = 0;
    dsp::PartitionedConvolver conv[4]; // 2x2 matrix: L->L, R->L, L->R, R->R
    dsp::Fft fft;
    std::vector<dsp::Cpx> buf;
    std::vector<FreqPoint> pts;
    std::vector<double> mag[4];
    std::vector<double> kernel;
    std::atomic<uint32_t> designedGen { 0 };
    std::atomic<bool> retired { false };
};

LinearEngine::LinearEngine (const ParamAccess& a) : juce::Thread ("ParametricEQ linear-phase design"), access (a) {}

LinearEngine::~LinearEngine()
{
    stop();
}

void LinearEngine::stop()
{
    stopThread (10000);
    owned.clear();
    ready.store (nullptr);
    published.store (nullptr);
    current = nullptr;
}

void LinearEngine::prepare (double sampleRate, bool wanted, int quality)
{
    stop();
    fs = sampleRate;
    setWanted (wanted, quality);
    if (wanted)
    {
        auto s = buildSet (quality, generation.load());
        ready.store (s.get());
        owned.push_back (std::move (s));
    }
    startThread();
}

std::unique_ptr<LinearEngine::Set> LinearEngine::buildSet (int quality, uint32_t gen)
{
    auto s = std::make_unique<Set>();
    s->quality = quality;
    s->taps = tapsFor (quality, fs);
    s->partition = partitionFor (quality, fs);
    for (auto& c : s->conv)
        c.prepare (s->partition, s->taps);

    int order = 1;
    while ((1 << order) < 2 * s->taps)
        ++order;
    s->fft.setOrder (order);
    const int n = s->fft.size(), half = n / 2;
    s->buf.assign ((size_t) n, dsp::Cpx {});
    s->kernel.assign ((size_t) s->taps, 0.0);
    s->pts.resize ((size_t) half + 1);
    for (int k = 0; k <= half; ++k)
        s->pts[(size_t) k] = FreqPoint::make (fs * k / n, fs);
    for (auto& m : s->mag)
        m.assign ((size_t) half + 1, 1.0);

    designInto (*s, gen, true);
    return s;
}

bool LinearEngine::allIdle (const Set& s) const noexcept
{
    for (const auto& c : s.conv)
        if (! c.isIdle())
            return false;
    return true;
}

bool LinearEngine::designInto (Set& s, uint32_t gen, bool immediate)
{
    if (! immediate && ! allIdle (s))
        return false;

    Snapshot snap;
    access.read (snap);
    const int n = s.fft.size(), half = n / 2;
    for (auto& m : s.mag)
        std::fill (m.begin(), m.end(), 1.0);

    SectionSet set;
    for (const auto& bp : snap.b)
    {
        if (! bp.on)
            continue;
        if (snap.g.mono && bp.place != kStereo && bp.place != kMid)
            continue;
        const BandSpec spec = makeSpec (bp, snap.g.gainScale);
        if (typeHasGain (spec.type) && std::abs (spec.gainDb) < 0.003)
            continue;
        designBand (spec, fs, DesignMode::Matched, set);
        int mask = 3;
        switch (bp.place)
        {
            case kLeft: mask = 1; break;
            case kRight: mask = 2; break;
            case kMid: mask = 4; break;
            case kSide: mask = 8; break;
            default: break;
        }
        for (int k = 0; k <= half; ++k)
        {
            const double m = std::sqrt (setMagnitudeSquared (set, s.pts[(size_t) k]));
            for (int p = 0; p < 4; ++p)
                if (mask & (1 << p))
                    s.mag[p][(size_t) k] *= m;
        }
        if (! immediate && threadShouldExit())
            return false;
    }

    // Single 2x2 stage: out L = c0 * L + c1 * R, out R = c2 * L + c3 * R, with the Left/Right and
    // Mid/Side paths folded together (all responses are zero-phase and real, so they multiply).
    const int centre = (s.taps - 1) / 2;
    for (int p = 0; p < 4; ++p)
    {
        for (int k = 0; k <= half; ++k)
        {
            const double hl = s.mag[0][(size_t) k], hr = s.mag[1][(size_t) k], hm = s.mag[2][(size_t) k],
                         hs = s.mag[3][(size_t) k];
            double v = 0.0;
            switch (p)
            {
                case 0: v = hl * (hm + hs) * 0.5; break;
                case 1: v = hr * (hm - hs) * 0.5; break;
                case 2: v = hl * (hm - hs) * 0.5; break;
                default: v = hr * (hm + hs) * 0.5; break;
            }
            v = std::clamp (v, -1.0e4, 1.0e4);
            s.buf[(size_t) k] = { v, 0.0 };
            if (k > 0 && k < half)
                s.buf[(size_t) (n - k)] = { v, 0.0 };
        }
        s.fft.inverse (s.buf.data());
        for (int i = 0; i < s.taps; ++i)
            s.kernel[(size_t) i] = s.buf[(size_t) ((i - centre + n) % n)].re * dsp::blackmanHarris (i, s.taps);
        if (immediate)
            s.conv[p].setKernelImmediate (s.kernel.data(), s.taps);
        else
            s.conv[p].submitKernel (s.kernel.data(), s.taps);
    }    s.designedGen.store (gen);
    return true;
}

void LinearEngine::run()
{
    while (! threadShouldExit())
    {
        service();
        wait (6);
    }
}

void LinearEngine::sweep()
{
    Set* r = ready.load();
    Set* p = published.load();
    auto dead = [&] (const std::unique_ptr<Set>& s) { return s->retired.load() && s.get() != r && s.get() != p; };
    if (std::none_of (owned.begin(), owned.end(), dead))
        return;
    // a thread inside hasReady() / adopt() / waitUntilSettled() may still hold a pointer taken before the set was retired
    for (int i = 0; i < 2000 && readers.load() > 0; ++i)
        juce::Thread::sleep (1);
    if (readers.load() > 0)
        return;
    owned.erase (std::remove_if (owned.begin(), owned.end(), dead), owned.end());
}

void LinearEngine::service()
{
    sweep();
    const bool want = wanted_.load();
    const int q = quality_.load();
    const uint32_t gen = generation.load();

    if (want)
    {
        Set* act = published.load();
        Set* rd = ready.load();
        const bool haveActive = act != nullptr && act->quality == q;
        const bool haveFreshReady = rd != nullptr && rd->quality == q && rd->designedGen.load() == gen;
        if (! haveActive && ! haveFreshReady)
        {
            auto s = buildSet (q, gen);
            if (threadShouldExit())
                return;
            Set* raw = s.get();
            owned.push_back (std::move (s));
            Set* old = ready.exchange (raw);
            if (old != nullptr)
                old->retired.store (true); // freed by sweep() once nobody can still be looking at it
        }
    }

    if (Set* act = published.load(); act != nullptr && act->designedGen.load() != generation.load())
    {
        const uint32_t g = generation.load();
        designInto (*act, g, false);
    }
}

// ----------------------------------------------------------------------------------- audio thread
bool LinearEngine::hasReady (int quality) const noexcept
{
    readers.fetch_add (1);
    const Set* r = ready.load();
    const bool ok = r != nullptr && r->quality == quality;
    readers.fetch_sub (1);
    return ok;
}

bool LinearEngine::adopt (int quality) noexcept
{
    bool ok = false;
    readers.fetch_add (1);
    Set* r = ready.load();
    if (r != nullptr && r->quality == quality)
    {
        Set* expected = r;
        if (ready.compare_exchange_strong (expected, nullptr))
        {
            current = r;
            ok = true;
        }
    }
    readers.fetch_sub (1);
    if (ok)
    {
        for (auto& c : current->conv)
            c.reset();
        published.store (current);
    }
    return ok;
}

void LinearEngine::release() noexcept
{
    if (current == nullptr)
        return;
    published.store (nullptr);
    current->retired.store (true);
    current = nullptr;
}

int LinearEngine::activeQuality() const noexcept
{
    return current != nullptr ? current->quality : -1;
}

void LinearEngine::reset() noexcept
{
    if (current != nullptr)
        for (auto& c : current->conv)
            c.reset();
}

void LinearEngine::process (float* l, float* r, int n) noexcept
{
    if (current == nullptr)
        return;
    auto& cv = current->conv;
    float a[64], b[64], c[64], d[64];
    cv[0].process (l, a, n); // L -> L
    cv[1].process (r, b, n); // R -> L
    cv[2].process (l, c, n); // L -> R
    cv[3].process (r, d, n); // R -> R
    for (int i = 0; i < n; ++i)
    {
        l[i] = a[i] + b[i];
        r[i] = c[i] + d[i];
    }
}
bool LinearEngine::waitUntilSettled (int timeoutMs)
{
    const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    for (;;)
    {
        const bool want = wanted_.load();
        if (! want)
            return true;
        const int q = quality_.load();
        const uint32_t gen = generation.load();
        readers.fetch_add (1);
        const Set* r = ready.load();
        const Set* p = published.load();
        const bool ok = (r != nullptr && r->quality == q && r->designedGen.load() == gen)
                        || (p != nullptr && p->quality == q && p->designedGen.load() == gen);
        readers.fetch_sub (1);
        if (ok)
            return true;
        if (juce::Time::getMillisecondCounter() > end)
            return false;
        juce::Thread::sleep (2);
    }
}
} // namespace ofx::parametriceq
