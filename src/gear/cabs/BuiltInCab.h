#pragma once

#include "dsp/CabSynth.h"
#include "gear/IrCabBlock.h"

#include <array>
#include <atomic>
#include <mutex>

namespace openrig::gear {

struct CabInfo
{
    const char* type;
    const char* name;
    const char* group;
    const char* description;
    dsp::CabDesign design;
};

// OpenRig's own cabinets, in browser order.
const std::vector<CabInfo>& builtInCabs();

// Everything that shapes a built-in cab's IR: what the loader job needs,
// copied so the job never touches the block.
struct CabRoomSetup
{
    struct MicChannel
    {
        dsp::MicPlacement placement;
        float levelDb = 0.0f, pan = 0.0f; // pan -1..1
        bool muted = false, inverted = false, soloed = false;
    };
    dsp::CabDesign cab;
    std::vector<int> speakers; // one per cone
    std::array<MicChannel, 2> mics;
    int room = 0;
    float roomLevelDb = -12.0f, roomWidth = 1.0f, roomPredelayMs = 0.0f;
    bool roomMuted = true, roomSoloed = false;
};

// The cab room's stereo IR at 48 kHz: each close mic normalised to unity
// gain over the guitar band, then set by its level, pan and polarity, plus
// the room (also normalised) with its width, pre-delay and level. Solo
// works within the cab: if a mic or the room is soloed, only soloed
// channels sound.
// roomCache keeps the last room, which is slow to build and changes rarely.
struct RoomCache
{
    std::mutex mutex;
    int room = -1;
    std::vector<int> speakers;
    juce::AudioBuffer<float> ir; // normalised
};
juce::AudioBuffer<float> buildCabRoom(const CabRoomSetup& setup, RoomCache& roomCache);

// The same, channel by channel, so each can also be measured on its own.
// mix() is the cab room's IR.
struct CabRoomParts
{
    struct Mic
    {
        juce::AudioBuffer<float> ir;     // mono, as synthesised
        float left = 0.0f, right = 0.0f; // its level, polarity and pan
        bool on = false;
    };
    std::array<Mic, 2> mics;
    juce::AudioBuffer<float> room; // stereo, with its level, width and pre-delay; empty when off
    int length = 0;

    int channelsOn() const noexcept
    {
        return (mics[0].on ? 1 : 0) + (mics[1].on ? 1 : 0) + (room.getNumSamples() > 0 ? 1 : 0);
    }
    juce::AudioBuffer<float> mix() const;
};
CabRoomParts buildCabRoomParts(const CabRoomSetup& setup, RoomCache& roomCache);

// One of OpenRig's own cabinets as a cab room (F8, F8a, F8b): a speaker per
// cone, two close mics placed anywhere over a cone (with bleed from the
// others), and an overhead pair in one of the rooms. The IR is synthesised
// from these on the loader thread and crossfades in on every change, so
// dragging a mic sweeps smoothly. Everything else (filters, size, volume)
// is the IR cab's.
class BuiltInCabBlock final : public IrCabBlock
{
public:
    BuiltInCabBlock(engine::Services services, std::string type, dsp::CabDesign design);
    ~BuiltInCabBlock() override;

    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    double tailSeconds() const noexcept override;
    void serviceMessageThread() override;
    void saveExtra(nlohmann::json&) const override {}
    void loadExtra(const nlohmann::json&) override {}
    void migrateParams(nlohmann::json& params) const override;
    void describe(nlohmann::json& j) const override;

    CabRoomSetup setup() const;

    // Message thread: the peak of mic 1, mic 2 and the room since the last
    // call, each measured on its own signal as it goes into the cab's
    // output (after its fader and pan and the cab's filters and volume).
    // The cab plays one impulse response, the three mixed. With one channel
    // on, that channel is the cab's output. With more, each is also
    // convolved with the cab's input by itself, only to be measured, and
    // only while something keeps asking (an open editor): a plugin with
    // its window shut doesn't pay for meters nobody sees.
    std::array<float, 3> takeChannelPeaks() noexcept;
    // Message thread. Settled: every change to the mics and room has been
    // built and is what the cab now plays. metersSettled: the channels
    // being measured are those too (only while something keeps asking for
    // the peaks; otherwise they rest, and stay as they were).
    bool isSettled() const noexcept override;
    bool metersSettled() const noexcept;
    const dsp::CabDesign& design() const noexcept { return cab; }

    // A built-in cab with a room has a longer IR.
    static constexpr double maxTailSeconds = 3.2;

private:
    void regenerateIfChanged();

    struct Taps;
    void raise(std::size_t channel, float peak) noexcept;

    dsp::CabDesign cab;
    std::array<std::atomic<float>, 3> channelPeak{};
    std::shared_ptr<Taps> taps;
    float tapSize = 100.0f;
    // Audio thread.
    std::vector<float> tapInput, tapWork;
    std::array<Tone, 4> tapTone; // mic 1, mic 2, room left, room right
    bool tapsRunning = false;
    int tapWarmUp = 0, tapWarmUpSamples = 4800;
    double meterRate = 48000.0;
    std::atomic<int> watchSamples{0}; // how much longer to keep measuring
    int firstParam = 0;               // index of mic1.model
    std::shared_ptr<RoomCache> roomCache;
    std::vector<float> built;
    double lastBuildMs = 0.0;
};

} // namespace openrig::gear
