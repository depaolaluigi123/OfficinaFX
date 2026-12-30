// OfficinaFX - file state, loader thread and lock-free swap of the rig slots. GPLv3.
#include "SlotCore.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ofx::rig::detail
{
SlotCore::SlotCore (Loader l, std::function<void()> c) : loader (std::move (l)), changed (std::move (c)) {}

SlotCore::~SlotCore()
{
    collect();
    delete pending.exchange (nullptr);
    delete next;
    delete current;
}

void SlotCore::collect() noexcept
{
    for (auto& r : retired)
        delete r.exchange (nullptr);
}

void SlotCore::publish (std::unique_ptr<Node> node)
{
    latency.store (node->content != nullptr ? node->content->latency() : 0);
    delete pending.exchange (node.release()); // one that the audio thread never took
}

std::unique_ptr<SlotCore::Node> SlotCore::load (const juce::File& f, double rate, int block, SlotStatus& result) const
{
    auto node = std::make_unique<Node>();
    if (f == juce::File())
        result = SlotStatus::None;
    else if (! f.existsAsFile())
        result = SlotStatus::Missing;
    else
    {
        try
        {
            node->content = loader (f);
            if (node->content != nullptr)
                node->content->prepare (rate, block);
        }
        catch (...)
        {
            node->content.reset();
        }
        result = node->content != nullptr ? SlotStatus::Ready : SlotStatus::Invalid;
    }
    return node;
}

void SlotCore::setFile (const juce::File& f)
{
    {
        const std::lock_guard<std::mutex> guard (lock);
        file = f;
        ++wanted;
        if (f == juce::File() || ! f.existsAsFile())
        {
            status = f == juce::File() ? SlotStatus::None : SlotStatus::Missing;
            done = wanted;
            publish (std::make_unique<Node>());
        }
        else
            status = SlotStatus::Loading;
    }
    changed();
}

juce::File SlotCore::getFile() const
{
    const std::lock_guard<std::mutex> guard (lock);
    return file;
}

SlotStatus SlotCore::getStatus() const
{
    const std::lock_guard<std::mutex> guard (lock);
    return status;
}

bool SlotCore::waitUntilLoaded (int timeoutMs) const
{
    for (int waited = 0;; waited += 2)
    {
        {
            const std::lock_guard<std::mutex> guard (lock);
            if (done == wanted)
                return true;
        }
        if (waited >= timeoutMs)
            return false;
        juce::Thread::sleep (2);
    }
}

void SlotCore::service()
{
    collect();

    const std::lock_guard<std::mutex> loading (loadLock);
    juce::File f;
    std::uint64_t generation = 0;
    double rate = 0.0;
    int block = 0;
    {
        const std::lock_guard<std::mutex> guard (lock);
        if (reloadRequested.exchange (false) && done == wanted)
            ++wanted;
        if (done == wanted)
            return;
        f = file;
        generation = wanted;
        rate = hostRate;
        block = maxBlockSize;
    }

    auto result = SlotStatus::None;
    auto node = load (f, rate, block, result);
    {
        const std::lock_guard<std::mutex> guard (lock);
        if (generation != wanted)
            return; // superseded
        done = generation;
        status = result;
        publish (std::move (node));
    }
    changed();
}

void SlotCore::prepare (double rate, int block)
{
    const std::lock_guard<std::mutex> loading (loadLock);
    juce::File f;
    bool upToDate = false;
    {
        const std::lock_guard<std::mutex> guard (lock);
        hostRate = rate;
        maxBlockSize = std::max (1, block);
        f = file;
        upToDate = done == wanted && status == SlotStatus::Ready;
    }
    collect();
    if (next != nullptr)
    {
        delete current;
        current = std::exchange (next, nullptr);
    }
    if (auto* newer = pending.exchange (nullptr))
    {
        delete current;
        current = newer;
    }

    fadeLength = std::max (1, (int) std::lround (0.01 * rate));
    fadePosition = fadeLength;
    fadingOut = false;

    if (upToDate && current != nullptr && current->content != nullptr)
    {
        current->content->prepare (rate, std::max (1, block));
        latency.store (current->content->latency());
        return;
    }

    auto result = SlotStatus::None;
    auto node = load (f, rate, std::max (1, block), result);
    {
        const std::lock_guard<std::mutex> guard (lock);
        if (f != file)
            return; // changed meanwhile: the loader thread takes care of it
        done = wanted;
        status = result;
        latency.store (node->content != nullptr ? node->content->latency() : 0);
        delete current;
        current = node.release();
        delete pending.exchange (nullptr);
    }
    changed();
}

void SlotCore::reset() noexcept
{
    if (current != nullptr && current->content != nullptr)
        current->content->reset();
}

void SlotCore::process (float* left, float* right, int numSamples) noexcept
{
    for (int start = 0; start < numSamples;)
    {
        if (next == nullptr)
            next = pending.exchange (nullptr);
        std::atomic<Node*>* slot = nullptr; // where the current content goes when it is replaced
        if (next != nullptr)
            for (auto& r : retired)
                if (r.load() == nullptr)
                {
                    slot = &r;
                    break;
                }
        if (slot != nullptr)
        {
            // nothing before and nothing after: nothing to fade
            if ((current == nullptr || current->content == nullptr) && next->content == nullptr && ! fadingOut)
            {
                slot->store (current);
                current = std::exchange (next, nullptr);
                slot = nullptr;
            }
            else
                fadingOut = true;
        }

        int n = numSamples - start;
        if (fadingOut)
            n = std::min (n, std::max (1, fadePosition));

        float* l = left + start;
        float* r = right != nullptr ? right + start : nullptr;
        if (current != nullptr && current->content != nullptr)
        {
            current->content->process (l, r, n);
            if (current->content->takeFault())
                reloadRequested.store (true);
        }

        if (fadingOut || fadePosition < fadeLength)
            for (int i = 0; i < n; ++i)
            {
                fadePosition = fadingOut ? std::max (0, fadePosition - 1) : std::min (fadeLength, fadePosition + 1);
                const float gain = (float) fadePosition / (float) fadeLength;
                l[i] *= gain;
                if (r != nullptr)
                    r[i] *= gain;
            }

        if (fadingOut && fadePosition == 0 && slot != nullptr)
        {
            slot->store (current);
            current = std::exchange (next, nullptr);
            fadingOut = false;
        }
        start += n;
    }
}

SlotLoaderThread::SlotLoaderThread() : juce::Thread ("OfficinaFX rig loader") { startThread(); }

SlotLoaderThread::~SlotLoaderThread() { stopThread (20000); }

void SlotLoaderThread::add (const std::shared_ptr<SlotCore>& core)
{
    const std::lock_guard<std::mutex> guard (lock);
    cores.push_back (core);
}

void SlotLoaderThread::run()
{
    std::vector<std::weak_ptr<SlotCore>> snapshot;
    while (! threadShouldExit())
    {
        {
            const std::lock_guard<std::mutex> guard (lock);
            cores.erase (std::remove_if (cores.begin(), cores.end(), [] (const auto& c) { return c.expired(); }), cores.end());
            snapshot = cores;
        }
        for (const auto& weak : snapshot)
        {
            if (threadShouldExit())
                break;
            if (auto core = weak.lock())
                core->service();
        }
        wait (25);
    }
}
} // namespace ofx::rig::detail
