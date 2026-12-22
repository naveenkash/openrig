#include "engine/Mixer.h"

#include <cmath>

namespace openrig::engine {

namespace {

std::vector<ParamSpec> mixerParams()
{
    std::vector<ParamSpec> specs;
    for (int ch = 0; ch <= MixerBlock::maxBranches; ++ch)
    {
        const bool di = ch == MixerBlock::diChannel;
        const std::string key = MixerBlock::channelKey(ch);
        const std::string name = di ? "DI" : "Amp " + std::string(1, static_cast<char>('A' + ch));
        specs.push_back(continuous(key + ".level", name + " Level", MixerBlock::minLevelDb, 12.0f, 0.0f, "dB", -12.0f));
        specs.push_back(continuous(key + ".pan", name + " Pan", -100.0f, 100.0f, 0.0f, "%"));
        // The DI channel starts muted: a DI only sounds once it's asked for
        // [M 3.7], so adding the path never changes a rig's sound.
        specs.push_back(toggle(key + ".mute", name + " Mute", di));
        specs.push_back(toggle(key + ".solo", name + " Solo", false));
        specs.push_back(toggle(key + ".invert", name + " Invert", false));
    }
    specs.push_back(continuous("di.delay", "DI Delay", 0.0f, MixerBlock::maxDiDelayMs, 0.0f, "ms"));
    specs.push_back(choice("di.tap", "DI Tap", {"Before effects", "After effects"}, 0));
    return specs;
}

} // namespace

MixerBlock::MixerBlock() : Block(typeName, mixerParams()) { nodeId = fixedNodeId; }

const char* MixerBlock::channelKey(int channel) noexcept
{
    switch (channel)
    {
    case 0:
        return "a";
    case 1:
        return "b";
    case 2:
        return "c";
    default:
        return "di";
    }
}

float MixerBlock::gainOf(int channel) const noexcept
{
    if (params().getBool(muteIndex(channel)))
        return 0.0f;
    // Solo in place: when any channel the rig has is soloed, the others are silent.
    const unsigned mask = present.load(std::memory_order_relaxed);
    if (!params().getBool(soloIndex(channel)))
        for (int ch = 0; ch <= maxBranches; ++ch)
            if ((mask & (1u << ch)) != 0 && params().getBool(soloIndex(ch)))
                return 0.0f;
    const float sign = params().getBool(invertIndex(channel)) ? -1.0f : 1.0f;
    const float db = params().get(levelIndex(channel));
    if (db <= minLevelDb)
        return 0.0f;
    // 0 dB must be exactly unity: a rig with one branch at its defaults is
    // bit-exact with no mixer at all.
    if (std::abs(db) < 1.0e-4f)
        return sign;
    return sign * std::pow(10.0f, db / 20.0f);
}

void MixerBlock::notePeak(int channel, float peak) noexcept
{
    auto& p = peaks[static_cast<std::size_t>(channel)];
    float old = p.load(std::memory_order_relaxed);
    while (peak > old && !p.compare_exchange_weak(old, peak, std::memory_order_relaxed))
    {
    }
}

float MixerBlock::takePeak(int channel) noexcept
{
    return peaks[static_cast<std::size_t>(channel)].exchange(0.0f, std::memory_order_relaxed);
}

MixerBlock::DiTap MixerBlock::diTap() const noexcept
{
    return params().getInt(diTapIndex()) == 1 ? DiTap::AfterEffects : DiTap::BeforeEffects;
}

} // namespace openrig::engine
