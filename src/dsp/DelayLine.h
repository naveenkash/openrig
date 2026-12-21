#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace openrig::dsp {

// Fractional delay line. prepare() allocates; push/read never do.
class DelayLine
{
public:
    void prepare(int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + 4)
            size <<= 1;
        buffer.assign(static_cast<std::size_t>(size), 0.0f);
        mask = size - 1;
        write = 0;
    }

    void reset() noexcept { std::fill(buffer.begin(), buffer.end(), 0.0f); }

    int capacity() const noexcept { return mask - 3; }

    void push(float x) noexcept
    {
        buffer[static_cast<std::size_t>(write)] = x;
        write = (write + 1) & mask;
    }

    // Delay of 0 returns the sample just pushed. Uses cubic (Hermite)
    // interpolation for fractional delays.
    float read(float delaySamples) const noexcept
    {
        delaySamples = std::clamp(delaySamples, 0.0f, static_cast<float>(capacity()));
        const int whole = static_cast<int>(delaySamples);
        const float frac = delaySamples - static_cast<float>(whole);
        const int base = write - 1 - whole;
        if (frac == 0.0f)
            return at(base);
        const float y0 = at(base + 1), y1 = at(base), y2 = at(base - 1), y3 = at(base - 2);
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

    float readInteger(int delaySamples) const noexcept { return at(write - 1 - delaySamples); }

private:
    float at(int index) const noexcept { return buffer[static_cast<std::size_t>(index & mask)]; }

    std::vector<float> buffer{0.0f};
    int mask = 0;
    int write = 0;
};

} // namespace openrig::dsp
