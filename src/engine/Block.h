#pragma once

#include "engine/Param.h"

#include <nlohmann/json_fwd.hpp>

#include <atomic>
#include <optional>
#include <string>

namespace juce::dsp {
class ConvolutionMessageQueue;
}

namespace openrig::engine {

class BackgroundLoader;
class RetireBin;

// Shared services a block may use. Owned by the processor; they outlive every
// block.
struct Services
{
    BackgroundLoader* loader = nullptr;
    RetireBin* retireBin = nullptr;
    juce::dsp::ConvolutionMessageQueue* convolutionQueue = nullptr;
};

struct PrepareSpec
{
    double sampleRate = 48000.0;
    int maxBlockSize = 512;

    bool operator==(const PrepareSpec&) const = default;
};

// How a block treats the channel count of the signal running through it.
enum class ChannelMode
{
    Mono,         // processes one channel; a stereo input is summed to mono first
    MonoToStereo, // takes one channel and writes two (stereo IR, ping-pong delay...)
    Stereo,       // needs two channels; a mono input is copied to both first
    Any           // processes whatever it gets, channel by channel
};

// The audio thread's transport/tempo view for one block of samples.
struct ProcessContext
{
    double bpm = 120.0;
    double ppqPosition = 0.0;
    bool playing = false;
};

// One piece of gear in the rig. prepare() runs on the message thread, while
// the audio thread is not running the block (audio stopped, or the block not
// yet in a schedule), and may allocate; process() runs on the audio thread and must not
// allocate, lock or block.
class Block
{
public:
    Block(std::string typeIdentifier, std::vector<ParamSpec> specs)
        : type(std::move(typeIdentifier)), parameters(std::move(specs))
    {
    }
    virtual ~Block() = default;

    Block(const Block&) = delete;
    Block& operator=(const Block&) = delete;

    virtual void prepare(const PrepareSpec& spec) = 0;
    virtual void reset() noexcept = 0;

    // io has numChannels (1 or 2) channels of numSamples (<= maxBlockSize)
    // samples. MonoToStereo blocks always get two channels with the input in
    // channel 0.
    virtual void process(float* const* io, int numChannels, int numSamples) noexcept = 0;

    virtual ChannelMode channelMode() const noexcept { return ChannelMode::Any; }
    virtual int latencySamples() const noexcept { return 0; }

    // Audio thread: how much of the output is the block's own work rather
    // than its input passed through, 0..1, apart from bypass (a cab's own
    // on/off switch fades this). Two cabs side by side use it to know how
    // much of the unprocessed signal each one let through.
    virtual float activeAmount() const noexcept { return 1.0f; }

    // Whether everything the block was asked to load is playing (a
    // capture, an impulse response). Offline work waits for this.
    virtual bool isSettled() const noexcept { return true; }

    // Seconds of output after the input stops (reverb and delay tails).
    virtual double tailSeconds() const noexcept { return 0.0; }

    // Message thread: called ~30 times a second to finish deferred work
    // (reloads after a size change, status updates...).
    virtual void serviceMessageThread() {}

    // Called once per audio block before process() with the host tempo.
    virtual void setContext(const ProcessContext&) noexcept {}

    // Message thread: state beyond the parameter values (file paths...),
    // stored in presets.
    virtual void saveExtra(nlohmann::json&) const {}
    virtual void loadExtra(const nlohmann::json&) {}

    // Message thread: rename saved parameter ids from older versions, before
    // the values are applied. params is the saved "params" object.
    virtual void migrateParams(nlohmann::json&) const {}

    // Message thread: live status for the UI (loaded file, errors...).
    virtual void describe(nlohmann::json&) const {}

    const std::string& typeId() const noexcept { return type; }

    ParamSet& params() noexcept { return parameters; }
    const ParamSet& params() const noexcept { return parameters; }

    bool isBypassed() const noexcept { return bypassed.load(std::memory_order_relaxed); }
    void setBypassed(bool b) noexcept { bypassed.store(b, std::memory_order_relaxed); }

    // Held off from outside the rig (the global cab bypass) without
    // changing the block's own on/off, which presets save.
    std::atomic<bool> forcedOff{false};
    bool isSilenced() const noexcept { return isBypassed() || forcedOff.load(std::memory_order_relaxed); }

    // Audio-thread-only state of the bypass crossfade, 0 = bypassed, 1 = active.
    float bypassMix = 1.0f;

    // Message thread, set by the engine: what the block was last prepared
    // for. A block that stays in the rig through a change is still playing,
    // so it must not be prepared again.
    std::optional<PrepareSpec> preparedFor;

    // Identifies the block inside its rig (UI, MIDI learn, macros). Assigned
    // by the rig; 0 until then.
    int nodeId = 0;

protected:
    std::string type;
    ParamSet parameters;
    std::atomic<bool> bypassed{false};
};

} // namespace openrig::engine
