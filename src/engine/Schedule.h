#pragma once

#include "dsp/Smooth.h"
#include "engine/Block.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <memory>
#include <vector>

namespace openrig::engine {

class MixerBlock;

// A two-channel scratch signal inside a schedule. When stereo is false only
// channel 0 carries signal.
struct Bus
{
    float* ch[2] = {nullptr, nullptr};
    bool stereo = false;
};

enum class OpKind {
    Block,       // run block on bus
    Clear,       // silence bus (mono)
    Copy,        // bus = src
    CopyChannel, // bus = one channel of src, as mono (channel 1 of a mono src is channel 0)
    Join,        // bus = stereo from two buses: left = src, right = src2 (each as mono)
    MixInto,     // bus += src * gain, panned when bus is stereo
    Mix,         // bus += src at a mixer channel's level and pan, ramped
    Gain,        // bus *= gain
    Delay,       // delay bus by a fixed number of samples (latency compensation)
    DiDelay,     // delay bus by the mixer's DI delay (fractional, ramped)
    Custom       // call a function object owned by the schedule
};

class Schedule;

// One step of a schedule. Plain data so the audio thread can walk a vector
// of them without virtual calls or allocation.
struct Op
{
    OpKind kind = OpKind::Block;
    Block* block = nullptr; // Block: the block; Mix and DiDelay: the mixer
    int bus = 0;
    int src = 0;
    int src2 = 0;
    int channel = 0;                          // CopyChannel: source channel; Mix: mixer channel
    const std::atomic<float>* gain = nullptr; // live gain (linear), nullptr = 1
    const std::atomic<float>* pan = nullptr;  // -1..1, nullptr = centre
    int delayIndex = -1; // Delay: its line. Block: the line that delays its bypassed signal, if it has latency
    int rampIndex = -1;
    int customIndex = -1;
};

// A compiled rig: the ordered ops the audio thread runs, plus everything
// they need. Built and prepared on the message thread, then handed to the
// engine; never modified while the audio thread uses it.
class Schedule
{
public:
    struct CustomStep
    {
        virtual ~CustomStep() = default;
        virtual void prepare(const PrepareSpec&) {}
        virtual void run(Schedule& schedule, int numSamples) noexcept = 0;
    };

    // Latency compensation. Where paths meet (a split's merge, the parallel
    // chain's join), each incoming path is delayed to match the slowest.
    // A path's latency is its blocks' plus, if `after` is set, the aligned
    // latency of an earlier group it starts from.
    struct Path
    {
        std::vector<Block*> blocks;
        int after = -1;      // index of an earlier group, or -1
        int delayIndex = -1; // the Delay op that pads this path
    };
    struct AlignGroup
    {
        std::vector<Path> paths;
    };

    std::vector<std::shared_ptr<Block>> blocks; // keeps blocks alive
    std::vector<Op> ops;
    std::vector<std::unique_ptr<CustomStep>> customSteps;
    std::vector<int> delayLengths; // per Delay op, samples
    std::vector<AlignGroup> groups;
    std::vector<Block*> tail; // blocks after the last group (or all of them)
    int lastGroup = -1;       // the group the tail follows
    int numBuses = 1;
    int outputBus = 0;
    int numRamps = 0;
    MixerBlock* mixer = nullptr;
    int compiledDiTap = -1; // the mixer's DI tap this was compiled for

    // Builds a schedule that runs blocks one after another on bus 0.
    static std::shared_ptr<Schedule> serial(std::vector<std::shared_ptr<Block>> chain);

    // Allocates bus memory and delay lines, and sizes the compensation
    // delays from the blocks' latencies. Message thread, after the blocks
    // are prepared.
    void allocate(const PrepareSpec& spec);

    // The latency from input to output, from the blocks' current latencies.
    int latency() const;
    // Whether the blocks' latencies (or the DI tap) have changed since
    // allocate(): the rig needs compiling again to stay aligned.
    bool stale() const;

    Bus& bus(int index) noexcept { return buses[static_cast<std::size_t>(index)]; }
    float* dry(int ch) noexcept { return dryStorage.getWritePointer(ch); }

    // Fixed delay state (latency compensation).
    struct DelayState
    {
        std::vector<float> buffer[2];
        int write = 0;
        int length = 0;
    };
    std::vector<DelayState> delays;

    // How long a mixer channel takes to reach a new level, pan or mute.
    // Counted in time, not in buffers: a fade as long as the host's buffer
    // clicked at 16 samples and dragged at 2048. 5 ms is about what it was
    // at 256 samples and 48 kHz.
    static constexpr double mixFadeSeconds = 0.005;

    // A mixer channel's gain on each side, on its way to where the strip is set.
    struct RampState
    {
        dsp::Ramp left, right;
        bool started = false;
    };
    std::vector<RampState> ramps;

    // The DI delay line (fractional).
    struct FracDelay
    {
        std::vector<float> buffer[2];
        int write = 0;
        float current = -1.0f; // samples; -1 until the first block
        double sampleRate = 48000.0;
    };
    FracDelay diDelay;

private:
    int groupLatency(int group) const;
    int pathLatency(const Path& path) const;

    juce::AudioBuffer<float> storage;
    juce::AudioBuffer<float> dryStorage;
    std::vector<Bus> buses;
    std::vector<int> alignedLatencies; // per group path, at allocate()
    bool allocated = false;
};

} // namespace openrig::engine
