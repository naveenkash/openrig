#pragma once

// Playing one rack at a time, and measuring it.

#include "engine/Mixer.h"
#include "gear/cabs/BuiltInCab.h"
#include "gear/racks/Racks.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_test_macros.hpp>

#include <numbers>
#include <random>

namespace openrig::test {

using namespace openrig::gear::racks;

inline float dbOf(double g) { return g > 0.0 ? 20.0f * static_cast<float>(std::log10(g)) : -200.0f; }

// Runs a block the way the engine does: two channels, chunks no larger than
// the prepared block size, denormals flushed.
struct Runner
{
    explicit Runner(engine::Block& b, double sr = 48000.0, int blockSize = 256) : block(b), maxBlock(blockSize)
    {
        b.prepare({sr, blockSize});
    }

    // Returns the number of heap allocations made by process().
    std::size_t run(juce::AudioBuffer<float>& buffer)
    {
        juce::ScopedNoDenormals noDenormals;
        std::size_t allocs = 0;
        for (int offset = 0; offset < buffer.getNumSamples(); offset += maxBlock)
        {
            const int n = std::min(maxBlock, buffer.getNumSamples() - offset);
            std::array<float*, 2> io{buffer.getWritePointer(0, offset), buffer.getWritePointer(1, offset)};
            test::AllocationGuard guard;
            block.process(io.data(), 2, n);
            allocs += guard.allocations();
        }
        return allocs;
    }

    engine::Block& block;
    int maxBlock;
};

inline juce::AudioBuffer<float> sine(double freq, float amp, double seconds, double sr = 48000.0)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(seconds * sr));
    double phase = 0.0;
    test::fillSine(b, b.getNumSamples(), freq, sr, amp, phase);
    return b;
}

inline juce::AudioBuffer<float> noise(double seconds, float level, unsigned seed = 1, double sr = 48000.0)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(seconds * sr));
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> dist(-level, level);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float v = dist(rng);
        b.setSample(0, i, v);
        b.setSample(1, i, v);
    }
    return b;
}

inline float rmsDb(const juce::AudioBuffer<float>& b, int ch, double from, double to, double sr = 48000.0)
{
    const int start = static_cast<int>(from * sr), end = static_cast<int>(to * sr);
    return dbOf(test::rms(b.getReadPointer(ch, start), end - start));
}

inline void set(engine::Block& b, const char* id, float v) { REQUIRE(b.params().set(id, v)); }

inline float maxAbsDiff(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int offset = 0)
{
    float worst = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = offset; i < a.getNumSamples(); ++i)
            worst = std::max(worst, std::abs(a.getSample(ch, i) - b.getSample(ch, i - offset)));
    return worst;
}

inline float sideDb(const juce::AudioBuffer<float>& b, double from, double to)
{
    juce::AudioBuffer<float> side(1, b.getNumSamples());
    for (int i = 0; i < b.getNumSamples(); ++i)
        side.setSample(0, i, 0.5f * (b.getSample(0, i) - b.getSample(1, i)));
    return rmsDb(side, 0, from, to);
}

// Level of one frequency between two times (Goertzel, Hann window), as the amplitude of a sine.
inline double toneBetween(const juce::AudioBuffer<float>& b, int ch, double freq, double from, double to,
                          double sr = 48000.0)
{
    const int start = static_cast<int>(from * sr), n = static_cast<int>((to - from) * sr);
    const float* d = b.getReadPointer(ch, start);
    const double w = 2.0 * std::numbers::pi * freq / sr, coeff = 2.0 * std::cos(w);
    double s1 = 0.0, s2 = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / (n - 1));
        const double v = d[i] * win + coeff * s1 - s2;
        s2 = s1;
        s1 = v;
    }
    return 2.0 * std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2)) / (n * 0.5);
}

// A note: 0.2 s of silence, then a 220 Hz tone that starts from zero (its first peak is 1.1 ms in) and dies away.
inline juce::AudioBuffer<float> note(float level, double sr = 48000.0)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(1.6 * sr));
    b.clear();
    const int start = static_cast<int>(0.2 * sr);
    for (int i = start; i < b.getNumSamples(); ++i)
    {
        const double t = (i - start) / sr;
        const auto v = static_cast<float>(level * std::exp(-t / 0.4) * std::sin(2.0 * std::numbers::pi * 220.0 * t));
        b.setSample(0, i, v);
        b.setSample(1, i, v);
    }
    return b;
}

} // namespace openrig::test
