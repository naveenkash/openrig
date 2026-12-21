#pragma once

// Renders recorded audio through a track's rig, offline, on a worker thread
// (decision D5: tracks play frozen, so eight rigs don't run at once).
//
// It runs its own processor. The message thread loads the rig into it, then
// the worker plays the source through it as fast as it can, as an audio
// thread would; the processor's own timer keeps servicing it on the message
// thread meanwhile, as in a host.

#include "recorder/Project.h"

#include <juce_core/juce_core.h>
#include <nlohmann/json.hpp>

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

namespace openrig {
class OpenRigProcessor;
}

namespace openrig::recorder {

class Freezer final : private juce::Thread
{
public:
    struct Job
    {
        std::string source;
        std::size_t rig = 0; // the rig's hash
        Audio dry;
        Input input = Input::Left; // which input the take came in on
    };
    struct Result
    {
        std::string source;
        std::size_t rig = 0;
        Audio wet; // empty if it failed or was cancelled
    };

    // inputs: how many input channels the live rig runs with, so the frozen
    // rig hears a take exactly as the live one did.
    Freezer(double sampleRate, int inputs);
    ~Freezer() override;

    double sampleRate() const noexcept { return rate; }
    bool busy() const noexcept { return working.load(); }
    // Message thread, when not busy: loads the rig (unless it's loaded) and
    // starts rendering.
    bool start(const nlohmann::json& rig, Job job);
    std::optional<Result> take();
    // 0 to 1 through the current job.
    float progress() const noexcept { return done.load(); }
    const std::string& currentSource() const noexcept { return job.source; }
    std::size_t currentRig() const noexcept { return job.rig; }
    void cancel() noexcept { cancelled = true; }

private:
    void run() override;

    double rate;
    int inputChannels;
    std::unique_ptr<OpenRigProcessor> processor;
    std::size_t loadedRig = 0;
    Job job;
    std::atomic<bool> working{false}, cancelled{false};
    std::atomic<float> done{0.0f};
    std::mutex resultLock;
    std::optional<Result> result;
    juce::WaitableEvent wake;
};

} // namespace openrig::recorder
