// OfficinaFX Rig Chain - one place of the chain. GPLv3.
#include "PedalSlot.h"

namespace ofx::rigchain
{
PedalSlot::PedalSlot (Factory f) : factory (std::move (f)) {}

PedalSlot::~PedalSlot()
{
    loader->removeTimeSliceClient (this);
    delete current;
    delete pending;
    delete ready.load();
    delete trash.load();
}

std::unique_ptr<PedalSlot::Box> PedalSlot::build (int type) const
{
    auto box = std::make_unique<Box>();
    box->type = type;
    box->pedal = factory (type);
    if (box->pedal != nullptr)
        box->pedal->prepare (fs, blockSize);
    return box;
}

void PedalSlot::prepare (double sampleRate, int maxBlock, int type, bool on, const float* knobs, const dsp::HostTempo& tempo)
{
    loader->removeTimeSliceClient (this); // waits until the helper is not using this slot
    delete current;
    delete pending;
    delete ready.exchange (nullptr);
    delete trash.exchange (nullptr);
    pending = nullptr;

    fs = sampleRate;
    blockSize = std::max (1, maxBlock);
    for (int c = 0; c < 2; ++c)
    {
        ring[c].assign ((size_t) kMaxLatency + 1, 0.0f);
        scratch[c].assign ((size_t) blockSize, 0.0f);
    }
    step = (float) (1.0 / std::max (1.0, 0.010 * fs));
    current = build (type).release();
    wanted = type;
    published = type;
    rebuild = false;
    prepared = true;
    swapGain = 1.0f;
    onGain = on ? 1.0f : 0.0f;
    reset();
    if (current->pedal != nullptr)
        current->pedal->setKnobs (knobs, tempo);
    activeType = type;
    activeLatency = current->pedal != nullptr ? juce::jlimit (0, kMaxLatency, current->pedal->latency()) : 0;
    loader->addTimeSliceClient (this);
}

void PedalSlot::reset() noexcept
{
    if (! prepared)
        return;
    for (auto& r : ring)
        std::fill (r.begin(), r.end(), 0.0f);
    ringPos = 0;
    if (current->pedal != nullptr)
        current->pedal->reset();
    asleep = false;
    warmUp = 0;
    tuner = 0.0f;
}

int PedalSlot::useTimeSlice()
{
    delete trash.exchange (nullptr);
    if (ready.load() == nullptr)
    {
        const int type = wanted.load();
        if (type != published.load() || rebuild.exchange (false))
        {
            auto box = build (type);
            published = type;
            Box* expected = nullptr;
            if (ready.compare_exchange_strong (expected, box.get()))
                box.release();
        }
    }
    return 10;
}

void PedalSlot::adopt (Box* next) noexcept
{
    current = next;
    activeType = next->type;
    activeLatency = next->pedal != nullptr ? juce::jlimit (0, kMaxLatency, next->pedal->latency()) : 0;
    asleep = false;
    warmUp = 0;
    tuner = 0.0f;
}

void PedalSlot::process (float* l, float* r, int n, int type, bool on, const float* knobs,
                         const dsp::HostTempo& tempo, bool offline) noexcept
{
    if (! prepared)
        return;
    wanted = type;

    // 32 places, most of them empty: a wire that stays empty needs no work at all
    if (type == Empty && current->type == Empty && pending == nullptr && swapGain >= 1.0f
        && ready.load (std::memory_order_relaxed) == nullptr)
    {
        onGain = on ? 1.0f : 0.0f;
        return;
    }

    if (offline && type != current->type && (pending == nullptr || pending->type != type))
    {
        // offline rendering may allocate: the new pedal is ready from this block on
        delete pending;
        pending = build (type).release();
        published = type;
    }
    else if (pending == nullptr)
        pending = ready.exchange (nullptr);

    if (pending != nullptr && pending->type != type)
    {
        Box* expected = nullptr;
        if (trash.compare_exchange_strong (expected, pending))
        {
            pending = nullptr;
            rebuild = true;
        }
    }

    for (int done = 0; done < n;)
    {
        const bool changing = pending != nullptr && pending->type != current->type;
        int length = std::min (n - done, blockSize);
        if (changing && swapGain > 0.0f)
            length = std::min (length, std::max (1, (int) std::ceil (swapGain / step)));
        processSegment (l + done, r + done, length, on, knobs, tempo);
        done += length;

        if (changing && swapGain <= 0.0f)
        {
            Box* expected = nullptr;
            const bool wasEmpty = current->type == Empty; // read before the old box is given away
            if (offline)
                delete current;
            else if (! trash.compare_exchange_strong (expected, current))
                continue; // the helper has not emptied the bin yet: stay silent and retry
            // an empty place does not feed the dry delay line: a new pedal must not read old audio from it
            if (wasEmpty)
                for (auto& line : ring)
                    std::fill (line.begin(), line.end(), 0.0f);
            adopt (pending);
            pending = nullptr;
        }
    }
}

void PedalSlot::processSegment (float* l, float* r, int n, bool on, const float* knobs, const dsp::HostTempo& tempo) noexcept
{
    constexpr int mask = kMaxLatency;
    const bool changing = pending != nullptr && pending->type != current->type;
    Pedal* pedal = current->pedal.get();
    int latency = 0;
    if (pedal != nullptr) // a model pedal changes its latency with its file
    {
        latency = juce::jlimit (0, kMaxLatency, pedal->latency());
        activeLatency.store (latency, std::memory_order_relaxed);
    }
    float* io[2] = { l, r };

    if (pedal == nullptr)
    {
        for (int c = 0; c < 2; ++c)
        {
            int w = ringPos;
            for (int i = 0; i < n; ++i, w = (w + 1) & mask)
                ring[c][(size_t) w] = io[c][i];
        }
        ringPos = (ringPos + n) & mask;
        onGain = on ? 1.0f : 0.0f; // nothing to fade: an empty place is a wire
        if (changing || swapGain < 1.0f)
            for (int i = 0; i < n; ++i)
            {
                swapGain = juce::jlimit (0.0f, 1.0f, swapGain + (changing ? -step : step));
                l[i] *= swapGain;
                r[i] *= swapGain;
            }
        return;
    }

    const bool off = ! on && onGain <= 0.0f;
    if (off)
    {
        asleep = true;
        tuner = 0.0f;
    }
    else
    {
        if (asleep)
        {
            pedal->reset();
            asleep = false;
            warmUp = (int) (0.020 * fs); // fade in only when its delay lines carry the signal again
        }
        for (int c = 0; c < 2; ++c)
            std::copy (io[c], io[c] + n, scratch[c].begin());
        pedal->setKnobs (knobs, tempo);
        pedal->process (scratch[0].data(), scratch[1].data(), n);
        bool finite = true;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
                finite = finite && std::isfinite (scratch[c][(size_t) i]);
        if (! finite)
        {
            pedal->reset();
            pedal->setKnobs (knobs, tempo);
            for (auto& s : scratch)
                std::fill (s.begin(), s.begin() + n, 0.0f);
        }
        tuner = pedal->tunerHz();
    }

    for (int i = 0; i < n; ++i)
    {
        if (warmUp > 0 && on)
            --warmUp;
        else
            onGain = juce::jlimit (0.0f, 1.0f, onGain + (on ? step : -step));
        swapGain = juce::jlimit (0.0f, 1.0f, swapGain + (changing ? -step : step));
        for (int c = 0; c < 2; ++c)
        {
            ring[c][(size_t) ringPos] = std::isfinite (io[c][i]) ? io[c][i] : 0.0f;
            const float dry = ring[c][(size_t) ((ringPos - latency) & mask)];
            const float wet = off ? dry : scratch[c][(size_t) i];
            const float y = onGain >= 1.0f ? wet : onGain <= 0.0f ? dry : dry + onGain * (wet - dry);
            io[c][i] = swapGain >= 1.0f ? y : y * swapGain;
        }
        ringPos = (ringPos + 1) & mask;
    }
}
} // namespace ofx::rigchain
