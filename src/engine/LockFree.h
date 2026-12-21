#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace openrig::engine {

// Wait-free single-producer / single-consumer queue for trivially copyable
// items. push() and pop() never allocate or block.
template <typename T, std::size_t Capacity>
class SpscQueue
{
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");
    static_assert(std::is_trivially_copyable_v<T>, "SpscQueue items must be trivially copyable");

public:
    bool push(const T& item) noexcept
    {
        const auto t = tail.load(std::memory_order_relaxed);
        if (t - head.load(std::memory_order_acquire) == Capacity)
            return false;
        items[t & (Capacity - 1)] = item;
        tail.store(t + 1, std::memory_order_release);
        return true;
    }

    bool pop(T& out) noexcept
    {
        const auto h = head.load(std::memory_order_relaxed);
        if (h == tail.load(std::memory_order_acquire))
            return false;
        out = items[h & (Capacity - 1)];
        head.store(h + 1, std::memory_order_release);
        return true;
    }

    bool empty() const noexcept
    {
        return head.load(std::memory_order_acquire) == tail.load(std::memory_order_acquire);
    }

private:
    std::array<T, Capacity> items{};
    alignas(64) std::atomic<std::size_t> head{0};
    alignas(64) std::atomic<std::size_t> tail{0};
};

// A single-slot handoff from a loader thread to the audio thread. The loader
// publishes a fully built object; the audio thread takes it. If the loader
// publishes again before the audio thread took the previous one, publish()
// returns the superseded object so the loader can delete it (the audio thread
// never saw it).
template <typename T>
class Mailbox
{
public:
    ~Mailbox() { delete slot.exchange(nullptr); }

    [[nodiscard]] T* publish(T* item) noexcept { return slot.exchange(item, std::memory_order_acq_rel); }
    [[nodiscard]] T* take() noexcept { return slot.exchange(nullptr, std::memory_order_acq_rel); }
    bool hasPending() const noexcept { return slot.load(std::memory_order_acquire) != nullptr; }

private:
    std::atomic<T*> slot{nullptr};
};

} // namespace openrig::engine
