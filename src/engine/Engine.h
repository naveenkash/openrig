#pragma once

#include "engine/Block.h"
#include "engine/LockFree.h"
#include "engine/Schedule.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <memory>
#include <vector>

namespace openrig::engine {

// Runs the current Schedule on the audio thread. The message thread builds
// schedules and hands them over with setSchedule(); the swap ducks the
// output for one short ramp so topology changes never click.
class Engine
{
public:
    explicit Engine(Services services);
    ~Engine();

    // Message thread, audio stopped. Prepares every block of the current and
    // pending schedule.
    void prepare(const PrepareSpec& spec);
    void reset() noexcept;
    const PrepareSpec& spec() const noexcept { return currentSpec; }
    bool isPrepared() const noexcept { return prepared; }

    // Message thread, audio running. Blocks new to the engine are prepared
    // here if it is already prepared; those already playing are left alone.
    void setSchedule(std::shared_ptr<Schedule> schedule);
    std::shared_ptr<Schedule> latestSchedule() const { return latest; }

    // Audio thread. buffer holds numInputChannels of input (1 or 2) and is
    // overwritten with up to two channels of output.
    void process(juce::AudioBuffer<float>& buffer, int numInputChannels, const ProcessContext& context) noexcept;

    // Message thread: frees retired objects and lets blocks finish deferred
    // work.
    void serviceMessageThread();

    int latencySamples() const;
    // Message thread: the latest schedule was compiled for other block
    // latencies (or another DI tap). Compile the rig again to re-align it.
    bool alignmentStale() const;
    double tailSeconds() const;

    // True once the audio thread runs the latest schedule.
    bool isScheduleSettled() const noexcept { return !mailbox.hasPending() && !swapping.load(); }

private:
    struct Holder
    {
        std::shared_ptr<Schedule> schedule;
    };

    void runChunk(Schedule& s, float* const* io, int numChannels, bool& stereo, int n) noexcept;
    void runOps(Schedule& s, int n) noexcept;
    void runBlockOp(Schedule& s, const Op& op, int n) noexcept;
    void runMixOp(Schedule& s, const Op& op, int n) noexcept;
    void runDiDelayOp(Schedule& s, const Op& op, int n) noexcept;

    Services services;
    PrepareSpec currentSpec;
    bool prepared = false;
    std::shared_ptr<Schedule> latest;
    Mailbox<Holder> mailbox;

    // Audio-thread state.
    Holder* active = nullptr;
    Holder* retiring = nullptr;
    std::atomic<bool> swapping{false};
    int duckState = 0; // 0 none, 1 ducking out, 2 fading in
    ProcessContext context;
};

} // namespace openrig::engine
