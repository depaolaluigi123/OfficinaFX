// OfficinaFX - lock-free meter values shared between audio and GUI threads. GPLv3.
#pragma once

#include <array>
#include <atomic>

namespace ofx::core
{
/** A fixed set of float slots (values in dB). Each plugin defines what the slots mean.
    The audio thread writes with set()/holdMax(); the GUI reads with get() or take(). */
class MeterSource
{
public:
    static constexpr int kNumSlots = 16;
    static constexpr float kFloor = -200.0f;

    MeterSource() noexcept
    {
        for (auto& v : values)
            v.store (kFloor, std::memory_order_relaxed);
    }

    /** Overwrite the slot with the latest value. */
    void set (int slot, float value) noexcept { values[(size_t) slot].store (value, std::memory_order_relaxed); }

    /** Keep the maximum seen since the last take(). */
    void holdMax (int slot, float value) noexcept
    {
        auto& v = values[(size_t) slot];
        float current = v.load (std::memory_order_relaxed);
        while (value > current && ! v.compare_exchange_weak (current, value, std::memory_order_relaxed))
        {
        }
    }

    float get (int slot) const noexcept { return values[(size_t) slot].load (std::memory_order_relaxed); }

    /** Read and reset to the floor (use together with holdMax). */
    float take (int slot) noexcept { return values[(size_t) slot].exchange (kFloor, std::memory_order_relaxed); }

private:
    std::array<std::atomic<float>, kNumSlots> values;
};
} // namespace ofx::core
