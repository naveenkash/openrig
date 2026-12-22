#pragma once

// An amp and a cab in a rig, and what they do to a signal.

#include "plugin/PluginProcessor.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <chrono>
#include <thread>

namespace openrig::test {

// Processes silence until the background work is done and every crossfade
// has finished, so a test can measure the steady state.
template <typename Ready> void settle(OpenRigProcessor& proc, test::TestHost& host, Ready&& ready)
{
    for (int attempt = 0; attempt < 400; ++attempt)
    {
        proc.core().session().waitForLoads();
        host.buffer.clear();
        proc.processBlock(host.buffer, host.midi);
        proc.core().service();
        if (ready())
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    // Run out any crossfade (50 ms) still in progress.
    const int blocks = static_cast<int>(0.2 * proc.getSampleRate() / host.maxBlock) + 1;
    for (int b = 0; b < blocks; ++b)
    {
        host.buffer.clear();
        proc.processBlock(host.buffer, host.midi);
    }
}

inline juce::AudioBuffer<float> deltaIr(int length, int at, float value = 1.0f)
{
    juce::AudioBuffer<float> ir(1, length);
    ir.clear();
    ir.setSample(0, at, value);
    return ir;
}

inline float sineGainDb(OpenRigProcessor& proc, test::TestHost& host, double freq)
{
    double phase = 0.0;
    const double sr = proc.getSampleRate();
    // Warm up for 100 ms, then measure 100 ms.
    const int blocks = static_cast<int>(0.1 * sr / host.maxBlock) + 1;
    for (int b = 0; b < blocks; ++b)
    {
        test::fillSine(host.buffer, host.maxBlock, freq, sr, 0.5f, phase);
        proc.processBlock(host.buffer, host.midi);
    }
    double sum = 0.0;
    int count = 0;
    for (int b = 0; b < blocks; ++b)
    {
        test::fillSine(host.buffer, host.maxBlock, freq, sr, 0.5f, phase);
        proc.processBlock(host.buffer, host.midi);
        for (int i = 0; i < host.maxBlock; ++i)
        {
            const double v = host.buffer.getSample(0, i);
            sum += v * v;
            ++count;
        }
    }
    const double outRms = std::sqrt(sum / count);
    return static_cast<float>(20.0 * std::log10(outRms / (0.5 / std::sqrt(2.0))));
}

} // namespace openrig::test
