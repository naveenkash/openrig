#pragma once

// A cab room and its IRs.

#include <catch2/catch_approx.hpp>

#include <nlohmann/json.hpp>

namespace openrig::test {

inline double energy(const juce::AudioBuffer<float>& b, int ch, int from = 0, int to = -1)
{
    if (to < 0)
        to = b.getNumSamples();
    double e = 0.0;
    for (int i = from; i < to; ++i)
        e += static_cast<double>(b.getSample(ch, i)) * b.getSample(ch, i);
    return e;
}

} // namespace openrig::test
