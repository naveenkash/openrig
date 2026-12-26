#pragma once

#include "recorder/Project.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <cstdint>
#include <optional>
#include <vector>

namespace openrig::recorder {

// The last few minutes of the guitar as it came in, so something good can be
// kept after it was played. It is only ever in memory: nothing is written to
// disk until the player keeps it. The audio thread writes, the message
// thread reads.
class TakeMemory
{
public:
    static constexpr double seconds = 180.0;

    // Audio stopped. Forgets what it holds if the rate or the inputs changed.
    void prepare(double sampleRate, int numInputs);

    // Audio thread. right may be null.
    void push(const float* left, const float* right, int numSamples) noexcept;

    // Message thread, oldest first: everything it still holds, or only what
    // was played since the last take was kept.
    juce::AudioBuffer<float> recall() const { return since(0); }
    juce::AudioBuffer<float> recallNew() const { return since(keptUpTo.load(std::memory_order_relaxed)); }
    void markKept() noexcept { keptUpTo.store(written.load(std::memory_order_acquire), std::memory_order_relaxed); }

private:
    juce::AudioBuffer<float> since(std::uint64_t first) const;

    std::vector<std::vector<float>> rings; // one per input
    double rate = 0.0;
    // Samples being written and samples complete: a copy whose oldest part
    // was overtaken by the first loses that part.
    std::atomic<std::uint64_t> claimed{0}, written{0};
    std::atomic<std::uint64_t> keptUpTo{0};
};

// What to keep of it: everything from the first note to the last, and within
// that, [from, to) is what was played last, since the last long rest.
struct KeptTake
{
    juce::AudioBuffer<float> audio;
    Input input = Input::Left; // which input the guitar is in
    int from = 0, to = 0;
};
// Nothing if nothing was played.
std::optional<KeptTake> takeFrom(const juce::AudioBuffer<float>& heard, double sampleRate);

} // namespace openrig::recorder
