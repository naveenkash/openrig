#pragma once

#include "engine/Automation.h"
#include "engine/Block.h"
#include "engine/Midi.h"
#include "engine/Mixer.h"
#include "engine/Schedule.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace openrig::engine {

// Reference-style chain types (features doc §3.1, decision D2).
enum class ChainType
{
    Single,
    Split2,
    Split3,
    Parallel
};

const char* chainTypeName(ChainType t) noexcept;
ChainType chainTypeFromName(const std::string& name) noexcept;

// What a zone accepts. A gear's category decides where it may go.
enum class ZoneRole
{
    Stomps, // stomps, racks and pedal captures
    Amp,    // one amp or amp capture
    Cab,    // one cabinet
    Inserts // racks and stomps on a bus (FX loop, cab bus, DI, master)
};

// Where a zone sits in the chain, for drawing it.
enum class ZoneStage
{
    Pre,    // before the split (Parallel: one lane per input side)
    Split,  // the stereo effects right after the splitter
    Branch, // one amp branch
    Di,     // the DI path
    Master  // after the branches meet
};

struct ZoneSpec
{
    std::string id;     // "pre", "b0.amp", "b0.loop", "master"...
    std::string label;  // shown in the UI
    ZoneRole role = ZoneRole::Stomps;
    int capacity = 1;
    int branch = -1;    // the amp branch (0..2), or -1 for a shared zone
    ZoneStage stage = ZoneStage::Pre;
    int lane = 0;       // Pre in Parallel: 0 = left, 1 = right; Branch: the branch
};

const char* zoneStageName(ZoneStage s) noexcept;

// The rig document, edited on the message thread. compile() turns it into
// the schedule the audio thread runs.
class Rig
{
public:
    Rig();

    ChainType chainType() const noexcept { return type; }
    // Amp branches: 1 for Single, 2 for Split2 and Parallel, 3 for Split3.
    int branchCount() const noexcept { return branchesOf(type); }
    static int branchesOf(ChainType t) noexcept;
    void setChainType(ChainType t);

    // Zones of the current chain type, in signal order.
    const std::vector<ZoneSpec>& zoneSpecs() const noexcept { return specs; }
    const ZoneSpec* zoneSpec(const std::string& zone) const noexcept;
    static std::vector<ZoneSpec> zonesFor(ChainType t);

    const std::vector<std::shared_ptr<Block>>& zone(const std::string& id) const;
    // Every block, in signal order.
    std::vector<std::shared_ptr<Block>> allBlocks() const;

    // The mixer where the branches meet. Always present, outside the zones.
    const std::shared_ptr<MixerBlock>& mixer() const noexcept { return mixerBlock; }
    void setMixer(std::shared_ptr<MixerBlock> m);

    // A block by node id, the mixer included.
    std::shared_ptr<Block> find(int nodeId) const;
    // Zone and index of a block, or {"", -1}.
    std::pair<std::string, int> locate(int nodeId) const;

    // Inserts at index (clamped). Fails if the zone is full or unknown.
    bool insert(const std::string& zone, int index, std::shared_ptr<Block> block);
    // Replaces the block at index (gear swap). Keeps the slot position.
    bool replace(const std::string& zone, int index, std::shared_ptr<Block> block);
    std::shared_ptr<Block> remove(int nodeId);
    bool move(int nodeId, const std::string& zone, int index);
    void clear();

    std::shared_ptr<Schedule> compile() const;

    // The preset's own MIDI bindings (F24), saved with the rig. Bindings to
    // a block follow it by node id.
    const std::vector<MidiBinding>& midiBindings() const noexcept { return midi; }
    void setMidiBindings(std::vector<MidiBinding> b) { midi = std::move(b); }

    // What the sixteen host automation parameters drive, saved with the rig.
    const std::vector<HostBinding>& hostBindings() const noexcept { return automation; }
    void setHostBindings(std::vector<HostBinding> b) { automation = std::move(b); }

    // Bumped on every structural change; the UI re-reads the rig when it
    // changes.
    int revision() const noexcept { return rev; }
    void touch() noexcept;

private:
    void adopt(Block& block);

    ChainType type = ChainType::Single;
    std::vector<ZoneSpec> specs = zonesFor(ChainType::Single);
    std::map<std::string, std::vector<std::shared_ptr<Block>>> zones;
    std::shared_ptr<MixerBlock> mixerBlock;
    std::vector<MidiBinding> midi;
    std::vector<HostBinding> automation;
    int nextId = 1;
    int rev = 0;
};

} // namespace openrig::engine
