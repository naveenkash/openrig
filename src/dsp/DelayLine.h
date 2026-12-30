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

// Weights for reading a delay line between samples, by Lagrange
// interpolation over up to eight samples centred on the point read. Linear
// interpolation half way between two samples loses 2.4 dB at 10 kHz (at
// 44.1 kHz) and the cubic above 0.7 dB; eight points lose under 0.1 dB.
// A whole number of samples is one tap of weight 1: the sample itself.
// The delay is exact: nothing is read that is newer than the line holds, so
// under three samples of delay fewer points fit (two under one sample).
struct LagrangeTaps
{
    static constexpr int most = 8;

    float weight[most]{1.0f};
    int count = 1;  // how many samples are read
    int newest = 0; // the delay of the first, in samples; each one after is a sample older

    void set(float delaySamples) noexcept
    {
        const int whole = static_cast<int>(delaySamples);
        const float frac = delaySamples - static_cast<float>(whole);
        if (frac == 0.0f)
        {
            weight[0] = 1.0f;
            count = 1;
            newest = whole;
            return;
        }
        const int half = std::min(most / 2, whole + 1);
        count = 2 * half;
        newest = whole - (half - 1);
        const float x = static_cast<float>(half - 1) + frac; // the point read, counted from the newest sample
        for (int k = 0; k < count; ++k)
        {
            float above = 1.0f, below = 1.0f;
            for (int m = 0; m < count; ++m)
                if (m != k)
                {
                    above *= x - static_cast<float>(m);
                    below *= static_cast<float>(k - m);
                }
            weight[k] = above / below;
        }
    }
};

} // namespace openrig::dsp
