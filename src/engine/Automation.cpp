#include "engine/Automation.h"

#include "engine/Mixer.h"
#include "engine/Rig.h"

#include <cmath>

namespace openrig::engine {

using nlohmann::json;

json toJson(const std::vector<HostBinding>& list)
{
    json out = json::array();
    for (const auto& b : list)
    {
        json j{{"slot", b.slot}, {"node", b.node}};
        if (b.bypass)
            j["bypass"] = true;
        else
            j["id"] = b.id;
        out.push_back(std::move(j));
    }
    return out;
}

std::vector<HostBinding> hostBindingsFromJson(const json& j)
{
    std::vector<HostBinding> out;
    if (!j.is_array())
        return out;
    std::array<bool, HostAutomation::numSlots> used{};
    for (const auto& item : j)
    {
        if (!item.is_object())
            continue;
        HostBinding b;
        b.slot = item.value("slot", -1);
        b.node = item.value("node", 0);
        b.bypass = item.value("bypass", false);
        b.id = b.bypass ? std::string() : item.value("id", std::string());
        if (b.slot < 0 || b.slot >= HostAutomation::numSlots || used[static_cast<std::size_t>(b.slot)] ||
            (!b.bypass && b.id.empty()))
            continue;
        used[static_cast<std::size_t>(b.slot)] = true;
        out.push_back(std::move(b));
    }
    return out;
}

HostAutomation::HostAutomation(RetireBin& bin) : retireBin(bin)
{
    for (auto& a : lastApplied)
        a.store(-1.0f, std::memory_order_relaxed);
}

HostAutomation::~HostAutomation()
{
    delete active;
    delete retiring;
}

std::unique_ptr<HostAutomation::Map> HostAutomation::compile(const Rig& rig, const std::vector<HostBinding>& bindings)
{
    auto map = std::make_unique<Map>();
    for (const auto& b : bindings)
    {
        if (b.slot < 0 || b.slot >= numSlots)
            continue;
        auto& t = map->slots[static_cast<std::size_t>(b.slot)];
        if (t.assigned())
            continue;
        auto block = rig.find(b.node);
        if (block == nullptr)
            continue;
        if (b.bypass)
        {
            if (block->nodeId == MixerBlock::fixedNodeId)
                continue; // the mixer has no on/off
            t.block = block.get();
        }
        else
        {
            const int index = block->params().indexOf(b.id);
            if (index < 0)
                continue;
            t.params = &block->params();
            t.index = index;
        }
        map->keep.push_back(std::move(block));
    }
    return map;
}

void HostAutomation::publish(std::unique_ptr<Map> map)
{
    // A map the audio thread never took can be freed here.
    delete pending.publish(map.release());
}

float HostAutomation::valueOf(const Target& t) noexcept
{
    if (t.params != nullptr)
        return t.params->spec(t.index).toNormalised(t.params->get(t.index));
    if (t.block != nullptr)
        return t.block->isBypassed() ? 0.0f : 1.0f;
    return 0.0f;
}

bool HostAutomation::matches(const Target& t, float hostValue) noexcept
{
    if (t.params != nullptr)
    {
        const auto& spec = t.params->spec(t.index);
        const float want = spec.fromNormalised(hostValue);
        return std::abs(want - t.params->get(t.index)) <= 1.0e-4f * std::max(1.0f, spec.max - spec.min);
    }
    if (t.block != nullptr)
        return t.block->isBypassed() == (hostValue < 0.5f);
    return true;
}

void HostAutomation::process(const float* values) noexcept
{
    if (retiring != nullptr && retireBin.retire(retiring))
        retiring = nullptr;
    if (retiring == nullptr && pending.hasPending())
        if (auto* next = pending.take())
        {
            if (!retireBin.retire(active))
                retiring = active;
            active = next;
            // A slot assigned or loaded since the last map starts from the
            // value its parameter had then. If the host is already holding
            // it somewhere else (a curve's first point), that is a change,
            // and it is applied in this same block.
            for (std::size_t k = 0; k < static_cast<std::size_t>(numSlots); ++k)
                if (next->epoch[k] != seenEpoch[k])
                {
                    seenEpoch[k] = next->epoch[k];
                    seen[k] = next->baseline[k];
                }
        }
    for (int i = 0; i < numSlots; ++i)
    {
        const auto k = static_cast<std::size_t>(i);
        const float v = values[i];
        if (v == seen[k])
            continue;
        seen[k] = v;
        if (active == nullptr)
            continue;
        const auto& t = active->slots[k];
        // The control first, then the note of it: the message thread reads
        // them the other way round, so it never sees a note without its move.
        if (t.params != nullptr)
            t.params->set(t.index, t.params->spec(t.index).fromNormalised(v));
        else if (t.block != nullptr)
            t.block->setBypassed(v < 0.5f);
        else
            continue;
        lastApplied[k].store(v, std::memory_order_release);
    }
}

} // namespace openrig::engine
