// OfficinaFX - Audio to MIDI: the notes of the last take, written by the audio thread and read by the editor. GPLv3.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace ofx::a2m
{
/** A MIDI message on the input time line (samples). */
struct TakeEvent
{
    std::int64_t time = 0;
    std::uint8_t status = 0, data1 = 0, data2 = 0;
};

/** Fixed ring, one writer (audio), any number of readers, no lock. */
class Take
{
public:
    static constexpr std::uint64_t kSize = 1u << 17;

    Take() : slots (new Slot[kSize]) {}

    void add (const TakeEvent& e) noexcept
    {
        const auto n = written.load (std::memory_order_relaxed);
        auto& s = slots[n % kSize];
        s.time.store (e.time, std::memory_order_relaxed);
        s.message.store ((std::uint32_t) e.status | ((std::uint32_t) e.data1 << 8) | ((std::uint32_t) e.data2 << 16),
                         std::memory_order_relaxed);
        written.store (n + 1, std::memory_order_release);
    }

    /** Forgets everything written so far; `start` is where the new take begins. */
    void clear (std::int64_t start) noexcept
    {
        startTime.store (start, std::memory_order_relaxed);
        first.store (written.load (std::memory_order_relaxed), std::memory_order_release);
    }

    std::int64_t start() const noexcept { return startTime.load (std::memory_order_relaxed); }
    std::uint64_t count() const noexcept { return written.load (std::memory_order_acquire); }

    /** The events of the take, oldest first; those before `notBefore` are left out. Allocates. */
    std::vector<TakeEvent> read (std::int64_t notBefore = INT64_MIN) const
    {
        std::vector<TakeEvent> out;
        const auto end = written.load (std::memory_order_acquire);
        auto begin = first.load (std::memory_order_acquire);
        if (end - begin > kSize - 64)
            begin = end - (kSize - 64);
        std::uint64_t i = end;
        while (i > begin && slots[(i - 1) % kSize].time.load (std::memory_order_relaxed) >= notBefore)
            --i;
        out.reserve ((size_t) (end - i));
        for (; i < end; ++i)
        {
            const auto& s = slots[i % kSize];
            const auto m = s.message.load (std::memory_order_relaxed);
            out.push_back ({ s.time.load (std::memory_order_relaxed), (std::uint8_t) (m & 255), (std::uint8_t) ((m >> 8) & 255),
                             (std::uint8_t) ((m >> 16) & 255) });
        }
        return out;
    }

private:
    struct Slot
    {
        std::atomic<std::int64_t> time { 0 };
        std::atomic<std::uint32_t> message { 0 };
    };

    std::unique_ptr<Slot[]> slots;
    std::atomic<std::uint64_t> written { 0 }, first { 0 };
    std::atomic<std::int64_t> startTime { 0 };
};
} // namespace ofx::a2m
