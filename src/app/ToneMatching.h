#pragma once

#include "presets/ToneMatch.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <optional>
#include <string>
#include <thread>

namespace openrig {

// Runs one tone match (presets/ToneMatch.h) on a thread of its own: reads the
// recording, tries the amps, and holds the result until it is taken. Message
// thread.
class ToneMatching
{
public:
    enum class State { Idle, Working, Done, Failed };

    ToneMatching() = default;
    ~ToneMatching() { cancel(); }
    ToneMatching(const ToneMatching&) = delete;
    ToneMatching& operator=(const ToneMatching&) = delete;

    // playedPart: the part in the recording as the player played it, dry, at
    // the match's rate. Empty: OpenRig's own recordings of playing are used.
    void start(const juce::File& recording, std::vector<float> playedPart);
    void cancel();

    State state() const noexcept { return now.load(std::memory_order_acquire); }
    float progress() const noexcept { return done.load(std::memory_order_relaxed); }
    // Once it isn't working any more.
    const std::string& error() const noexcept { return problem; }
    const std::optional<presets::ToneMatch>& result() const noexcept { return found; }

private:
    void run(const juce::File& recording);

    std::thread worker;
    std::atomic<State> now{State::Idle};
    std::atomic<float> done{0.0f};
    std::atomic<bool> cancelled{false};
    // The worker's until it has set the state.
    presets::ToneMatchJob job;
    std::optional<presets::ToneMatch> found;
    std::string problem;
};

} // namespace openrig
