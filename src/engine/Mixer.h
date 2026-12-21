#pragma once

#include "engine/Block.h"

#include <array>
#include <atomic>

namespace openrig::engine {

// Where the branches of a rig meet (the reference app's mixer, F3, F3b and F18):
// level, pan, mute, solo and polarity for each amp branch and for the DI
// channel, the DI's alignment delay, and where the DI is tapped. A system
// block: every rig has exactly one, outside the zones, so it can't be
// dragged or removed, and it saves with the rig like any other block.
class MixerBlock final : public Block
{
public:
    static constexpr const char* typeName = "sys.mixer";
    // A fixed node id, outside the range the rig hands out.
    static constexpr int fixedNodeId = 1000000;
    static constexpr int maxBranches = 3;
    static constexpr int diChannel = maxBranches; // channels 0..2 are branches A..C
    static constexpr float minLevelDb = -60.0f;   // at the bottom: off
    static constexpr float maxDiDelayMs = 20.0f;

    enum class DiTap
    {
        BeforeEffects, // straight from the input (after the tuner)
        AfterEffects   // after the stomps before the amp or split
    };

    MixerBlock();

    void prepare(const PrepareSpec&) override {}
    void reset() noexcept override {}
    void process(float* const*, int, int) noexcept override {}

    // Parameter indices for a channel (0..2 = branch A..C, 3 = DI).
    static constexpr int perChannel = 5;
    static int levelIndex(int channel) noexcept { return channel * perChannel; }
    static int panIndex(int channel) noexcept { return channel * perChannel + 1; }
    static int muteIndex(int channel) noexcept { return channel * perChannel + 2; }
    static int soloIndex(int channel) noexcept { return channel * perChannel + 3; }
    static int invertIndex(int channel) noexcept { return channel * perChannel + 4; }
    static int diDelayIndex() noexcept { return (maxBranches + 1) * perChannel; }
    static int diTapIndex() noexcept { return diDelayIndex() + 1; }

    // Message thread (Rig::compile): which channels the rig has, as a bit
    // mask. Solo only looks at these, so a solo left on a branch that a
    // chain-type change removed can't mute the rest.
    void setPresentChannels(unsigned mask) noexcept { present.store(mask, std::memory_order_relaxed); }

    // Audio thread: the linear gain (negative when inverted) and pan
    // (-1..1) a channel mixes in at, after mute and solo.
    float gainOf(int channel) const noexcept;
    float panOf(int channel) const noexcept { return params().get(panIndex(channel)) / 100.0f; }
    DiTap diTap() const noexcept;
    float diDelayMs() const noexcept { return params().get(diDelayIndex()); }

    // The id prefix of a channel's parameters: "a", "b", "c" or "di".
    static const char* channelKey(int channel) noexcept;

    // Post-fader peak meters. The audio thread raises them; the UI reads
    // and clears them (takePeak).
    void notePeak(int channel, float peak) noexcept;
    float takePeak(int channel) noexcept;

private:
    std::atomic<unsigned> present{0b1001}; // branch A and the DI
    std::array<std::atomic<float>, maxBranches + 1> peaks{};
};

} // namespace openrig::engine
