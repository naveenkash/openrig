#pragma once

// Host automation: sixteen fixed host parameters ("Param 1" to "Param 16")
// that the user points at any control in the rig. A rig has far more
// controls than a host can list, and they change with the gear, so the host
// sees these sixteen and the rig keeps the table of what each one drives.

#include "engine/Block.h"
#include "engine/LockFree.h"
#include "engine/RetireBin.h"

#include <nlohmann/json.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace openrig::engine {

class Rig;

// One host parameter's assignment: a block's control, or its on/off.
struct HostBinding
{
    int slot = 0; // 0-15
    bool bypass = false;
    int node = 0;
    std::string id; // the parameter, unless this is the on/off

    bool operator==(const HostBinding&) const = default;
};

nlohmann::json toJson(const std::vector<HostBinding>& list);
// Out-of-range slots are dropped; a slot named twice keeps its first entry.
std::vector<HostBinding> hostBindingsFromJson(const nlohmann::json& j);

// Applies the host's values on the audio thread, in the block they arrive
// in. A value is applied only when the host changes it, so a knob moved in
// the window isn't pulled back by a parameter the host isn't moving.
class HostAutomation
{
public:
    static constexpr int numSlots = 16;

    struct Target
    {
        ParamSet* params = nullptr; // with index: a control
        int index = -1;
        Block* block = nullptr; // otherwise: this block's on/off
        bool assigned() const noexcept { return params != nullptr || block != nullptr; }
    };
    struct Map
    {
        std::array<Target, numSlots> slots;
        // Where each host parameter stood when its slot was last assigned or
        // loaded, and a count that goes up each time that happens. A host
        // value that differs from this is the host's own, and is applied.
        std::array<float, numSlots> baseline{};
        std::array<std::uint32_t, numSlots> epoch{};
        std::vector<std::shared_ptr<Block>> keep; // the targets stay alive while the map is in use
    };

    explicit HostAutomation(RetireBin& bin);
    ~HostAutomation();

    // Message thread.
    static std::unique_ptr<Map> compile(const Rig& rig, const std::vector<HostBinding>& bindings);
    void publish(std::unique_ptr<Map> map);

    // Audio thread, once per block: the sixteen host values, each 0..1.
    void process(const float* values) noexcept;

    // Message thread: the value the audio thread last applied to a slot
    // from the host, or a negative number if it never has. Tells a change
    // the host made apart from one made in the window.
    float applied(int slot) const noexcept
    {
        return lastApplied[static_cast<std::size_t>(slot)].load(std::memory_order_relaxed);
    }

    // The value a host parameter shows for a target: 0..1.
    static float valueOf(const Target& t) noexcept;
    // Whether a target already sits where this host value would put it.
    static bool matches(const Target& t, float hostValue) noexcept;

private:
    RetireBin& retireBin;
    Mailbox<Map> pending;
    Map* active = nullptr;
    Map* retiring = nullptr;
    std::array<float, numSlots> seen{};
    std::array<std::uint32_t, numSlots> seenEpoch{};
    std::array<std::atomic<float>, numSlots> lastApplied;
};

} // namespace openrig::engine
