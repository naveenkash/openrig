#pragma once

#include <array>
#include <atomic>
#include <cstddef>

namespace openrig {

// The input and output meters: the audio thread notes peaks (a running
// maximum), the UI takes them.
class PeakMeters
{
public:
    enum Channel : std::size_t { InL, InR, OutL, OutR };

    void note(Channel channel, float value) noexcept
    {
        if (value > peaks[channel].load(std::memory_order_relaxed))
            peaks[channel].store(value, std::memory_order_relaxed);
    }

    struct Values
    {
        float inL = 0, inR = 0, outL = 0, outR = 0;
    };
    // The peaks since the last call.
    Values take() noexcept
    {
        return {peaks[InL].exchange(0.0f), peaks[InR].exchange(0.0f), peaks[OutL].exchange(0.0f),
                peaks[OutR].exchange(0.0f)};
    }

private:
    std::array<std::atomic<float>, 4> peaks{};
};

} // namespace openrig
