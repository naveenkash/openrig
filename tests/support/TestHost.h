#pragma once

#include "support/AllocationGuard.h"
#include "support/Realtime.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <random>
#include <vector>

namespace openrig::test {

// A minimal headless host: prepares a processor, feeds it blocks and checks
// that processBlock never touches the heap.
struct TestHost
{
    explicit TestHost(juce::AudioProcessor& p) : processor(p) {}

    void prepare(double sampleRate, int blockSize, int numIn = 2, int numOut = 2)
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add(numIn == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        layout.outputBuses.add(numOut == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        processor.setBusesLayout(layout);
        processor.setRateAndBufferSizeDetails(sampleRate, blockSize);
        processor.prepareToPlay(sampleRate, blockSize);
        buffer.setSize(std::max(numIn, numOut), blockSize);
        maxBlock = blockSize;
    }

    // Processes `count` blocks of noise of size `blockSize` and returns the
    // number of heap allocations made inside processBlock.
    std::size_t runNoise(int blockSize, int count, float level = 0.25f)
    {
        std::size_t allocs = 0;
        for (int b = 0; b < count; ++b)
        {
            fillNoise(blockSize, level);
            juce::AudioBuffer<float> view(buffer.getArrayOfWritePointers(), buffer.getNumChannels(), blockSize);
            AllocationGuard guard;
            processRealtime(processor, view, midi);
            allocs += guard.allocations();
        }
        return allocs;
    }

    void fillNoise(int blockSize, float level)
    {
        std::uniform_real_distribution<float> dist(-level, level);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < blockSize; ++i)
                buffer.setSample(ch, i, dist(rng));
    }

    juce::AudioProcessor& processor;
    juce::AudioBuffer<float> buffer;
    juce::MidiBuffer midi;
    std::mt19937 rng{1234};
    int maxBlock = 0;
};

// Keeps the JUCE message manager alive for tests that need it.
struct ScopedJuce
{
    juce::ScopedJuceInitialiser_GUI init;
};

} // namespace openrig::test
