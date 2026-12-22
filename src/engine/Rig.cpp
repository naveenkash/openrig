#include "engine/Rig.h"

#include <algorithm>
#include <atomic>

namespace openrig::engine {

const char* chainTypeName(ChainType t) noexcept
{
    switch (t)
    {
    case ChainType::Single:
        return "single";
    case ChainType::Split2:
        return "split2";
    case ChainType::Split3:
        return "split3";
    case ChainType::Parallel:
        return "parallel";
    }
    return "single";
}

ChainType chainTypeFromName(const std::string& name) noexcept
{
    if (name == "split2")
        return ChainType::Split2;
    if (name == "split3")
        return ChainType::Split3;
    if (name == "parallel")
        return ChainType::Parallel;
    return ChainType::Single;
}

const char* zoneStageName(ZoneStage s) noexcept
{
    switch (s)
    {
    case ZoneStage::Pre:
        return "pre";
    case ZoneStage::Split:
        return "split";
    case ZoneStage::Branch:
        return "branch";
    case ZoneStage::Di:
        return "di";
    case ZoneStage::Master:
        return "master";
    }
    return "pre";
}

int Rig::branchesOf(ChainType t) noexcept
{
    switch (t)
    {
    case ChainType::Single:
        return 1;
    case ChainType::Split3:
        return 3;
    case ChainType::Split2:
    case ChainType::Parallel:
        return 2;
    }
    return 1;
}

// Zones and capacities from the reference app's manual [M 3.7] (features doc §3.1):
// 31, 45, 57 and 49 models.
std::vector<ZoneSpec> Rig::zonesFor(ChainType t)
{
    using R = ZoneRole;
    using St = ZoneStage;
    std::vector<ZoneSpec> z;
    const bool parallel = t == ChainType::Parallel;
    const int branches = branchesOf(t);
    const bool di = t == ChainType::Single || t == ChainType::Split2;

    if (t == ChainType::Single)
        z.push_back({"pre", "Stomps", R::Stomps, 12, -1, St::Pre, 0});
    else if (parallel)
    {
        z.push_back({"inL", "Stomps L", R::Stomps, 6, -1, St::Pre, 0});
        z.push_back({"inR", "Stomps R", R::Stomps, 6, -1, St::Pre, 1});
    }
    else
        z.push_back({"pre", "Stomps", R::Stomps, 6, -1, St::Pre, 0});
    if (di)
        z.push_back({"di", "DI", R::Inserts, 2, -1, St::Di, 0});
    if (t != ChainType::Single)
        z.push_back({"split", t == ChainType::Split3 ? "WDW FX" : "Stereo FX", R::Stomps, 3, -1, St::Split, 0});

    for (int b = 0; b < branches; ++b)
    {
        const std::string key = "b" + std::to_string(b);
        std::string name;
        if (t != ChainType::Single)
            name = parallel ? (b == 0 ? " L" : " R") : " " + std::string(1, static_cast<char>('A' + b));
        if (t != ChainType::Single)
            z.push_back({key + ".pre", "Stomps" + name, R::Stomps, 6, b, St::Branch, b});
        z.push_back({key + ".amp", "Amp" + name, R::Amp, 1, b, St::Branch, b});
        z.push_back({key + ".loop", "FX Loop" + name, R::Inserts, 4, b, St::Branch, b});
        // The single chain takes an optional second cab beside the first.
        z.push_back({key + ".cab", "Cab" + name, R::Cab, t == ChainType::Single ? 2 : 1, b, St::Branch, b});
        z.push_back({key + ".post", "Rack" + name, R::Inserts, t == ChainType::Single ? 4 : 2, b, St::Branch, b});
    }
    z.push_back({"master", "Master", R::Inserts, 6, -1, St::Master, 0});
    return z;
}

Rig::Rig() : mixerBlock(std::make_shared<MixerBlock>()) {}

void Rig::setMixer(std::shared_ptr<MixerBlock> m)
{
    if (m == nullptr)
        return;
    m->nodeId = MixerBlock::fixedNodeId;
    mixerBlock = std::move(m);
}

void Rig::touch() noexcept
{
    // Unique across all rigs, so a replaced rig never repeats a revision.
    static std::atomic<int> counter{0};
    rev = ++counter;
}

void Rig::setChainType(ChainType t)
{
    type = t;
    specs = zonesFor(t);
    // Blocks in zones the new type lacks are dropped.
    for (auto it = zones.begin(); it != zones.end();)
        it = zoneSpec(it->first) == nullptr ? zones.erase(it) : std::next(it);
    touch();
}

const ZoneSpec* Rig::zoneSpec(const std::string& zone) const noexcept
{
    for (const auto& s : specs)
        if (s.id == zone)
            return &s;
    return nullptr;
}

const std::vector<std::shared_ptr<Block>>& Rig::zone(const std::string& id) const
{
    static const std::vector<std::shared_ptr<Block>> empty;
    auto it = zones.find(id);
    return it != zones.end() ? it->second : empty;
}

std::vector<std::shared_ptr<Block>> Rig::allBlocks() const
{
    std::vector<std::shared_ptr<Block>> all;
    for (const auto& s : specs)
        for (const auto& b : zone(s.id))
            all.push_back(b);
    return all;
}

std::shared_ptr<Block> Rig::find(int nodeId) const
{
    if (nodeId == MixerBlock::fixedNodeId)
        return mixerBlock;
    for (const auto& [id, blocks] : zones)
        for (const auto& b : blocks)
            if (b->nodeId == nodeId)
                return b;
    return nullptr;
}

std::pair<std::string, int> Rig::locate(int nodeId) const
{
    for (const auto& [id, blocks] : zones)
        for (std::size_t i = 0; i < blocks.size(); ++i)
            if (blocks[i]->nodeId == nodeId)
                return {id, static_cast<int>(i)};
    return {"", -1};
}

void Rig::adopt(Block& block)
{
    if (block.nodeId == 0 || block.nodeId == MixerBlock::fixedNodeId)
        block.nodeId = nextId++;
    else
        nextId = std::max(nextId, block.nodeId + 1);
}

bool Rig::insert(const std::string& zoneId, int index, std::shared_ptr<Block> block)
{
    const auto* spec = zoneSpec(zoneId);
    if (spec == nullptr || block == nullptr)
        return false;
    auto& list = zones[zoneId];
    if (static_cast<int>(list.size()) >= spec->capacity)
        return false;
    adopt(*block);
    index = std::clamp(index < 0 ? static_cast<int>(list.size()) : index, 0, static_cast<int>(list.size()));
    list.insert(list.begin() + index, std::move(block));
    touch();
    return true;
}

bool Rig::replace(const std::string& zoneId, int index, std::shared_ptr<Block> block)
{
    auto it = zones.find(zoneId);
    if (it == zones.end() || block == nullptr || index < 0 || index >= static_cast<int>(it->second.size()))
        return false;
    adopt(*block);
    it->second[static_cast<std::size_t>(index)] = std::move(block);
    touch();
    return true;
}

std::shared_ptr<Block> Rig::remove(int nodeId)
{
    for (auto& [id, blocks] : zones)
        for (auto it = blocks.begin(); it != blocks.end(); ++it)
            if ((*it)->nodeId == nodeId)
            {
                auto b = *it;
                blocks.erase(it);
                touch();
                return b;
            }
    return nullptr;
}

bool Rig::move(int nodeId, const std::string& zoneId, int index)
{
    const auto* spec = zoneSpec(zoneId);
    if (spec == nullptr)
        return false;
    const auto [from, fromIndex] = locate(nodeId);
    if (fromIndex < 0)
        return false;
    if (from != zoneId && static_cast<int>(zone(zoneId).size()) >= spec->capacity)
        return false;
    auto block = remove(nodeId);
    if (from == zoneId && index > fromIndex)
        --index;
    auto& list = zones[zoneId];
    index = std::clamp(index < 0 ? static_cast<int>(list.size()) : index, 0, static_cast<int>(list.size()));
    list.insert(list.begin() + index, std::move(block));
    touch();
    return true;
}

void Rig::clear()
{
    zones.clear();
    midi.clear();
    automation.clear();
    touch();
}

// The schedule for the chain type (features doc §3.1):
//
//   Single:   in → pre → amp, loop, cab, rack ─┐
//                  DI (tapped before or after pre) ─ mixer → master → out
//   Split2:   in → pre → stereo FX: left → branch A, right → branch B ─ mixer
//   Split3:   the same, with the dry signal (before the FX) to branch B and
//             the right side to C: wet/dry/wet
//   Parallel: left in → stomps L ┐ join → stereo FX: left → A, right → B ─ mixer
//             right in → stomps R ┘
//
// Paths meeting at the mixer (and at the join) are padded to the slowest
// one's latency; Schedule::allocate sizes the pads.
namespace {
// Two cabs side by side on the same amp: `bus` holds the first cab's
// output, `other` the second's and `dry` what went into both. Each cab
// passes its input through while it's off, so the sum carries the input
// twice, once, or (with both on) not at all, where it should be there only
// when both are off: sum - dry * (1 - on1 * on2).
struct CabPairStep final : Schedule::CustomStep
{
    Block* first = nullptr;
    Block* second = nullptr;
    int bus = 0, other = 0, dry = 0;
    float last = 0.0f;

    void run(Schedule& s, int n) noexcept override
    {
        const auto on = [](const Block& b) { return b.bypassMix * b.activeAmount(); };
        const float now = 1.0f - on(*first) * on(*second);
        Bus& d = s.bus(bus);
        const Bus& o = s.bus(other);
        const Bus& x = s.bus(dry);
        if (!d.stereo && (o.stereo || x.stereo))
        {
            juce::FloatVectorOperations::copy(d.ch[1], d.ch[0], n);
            d.stereo = true;
        }
        const float step = (now - last) / static_cast<float>(n);
        for (int ch = 0; ch < (d.stereo ? 2 : 1); ++ch)
        {
            const float* wet = o.stereo ? o.ch[ch] : o.ch[0];
            const float* in = x.stereo ? x.ch[ch] : x.ch[0];
            float k = last;
            for (int i = 0; i < n; ++i)
            {
                k += step;
                d.ch[ch][i] += wet[i] - in[i] * k;
            }
        }
        last = now;
    }
};
} // namespace

std::shared_ptr<Schedule> Rig::compile() const
{
    auto schedule = std::make_shared<Schedule>();
    Schedule& s = *schedule;
    int buses = 1; // bus 0 is the input
    auto newBus = [&] { return buses++; };
    auto add = [&](OpKind kind, int bus, int src = 0) -> Op& {
        Op op;
        op.kind = kind;
        op.bus = bus;
        op.src = src;
        s.ops.push_back(op);
        return s.ops.back();
    };
    auto copyChannel = [&](int dst, int src, int channel) { add(OpKind::CopyChannel, dst, src).channel = channel; };
    auto runZone = [&](const std::string& id, int bus, std::vector<Block*>& path) {
        for (const auto& b : zone(id))
        {
            add(OpKind::Block, bus).block = b.get();
            path.push_back(b.get());
        }
    };
    auto pad = [&](int bus) {
        const int index = static_cast<int>(s.delayLengths.size());
        s.delayLengths.push_back(0);
        add(OpKind::Delay, bus).delayIndex = index;
        return index;
    };

    struct Feed
    {
        int bus = 0;
        std::vector<Block*> path; // from the input (or from group `after`)
        int after = -1;
    };
    const int branches = branchCount();
    std::vector<Feed> feeds(static_cast<std::size_t>(branches));
    const bool hasDi = zoneSpec("di") != nullptr;
    const auto tap = mixerBlock->diTap();
    mixerBlock->setPresentChannels(((1u << branches) - 1u) | (hasDi ? 1u << MixerBlock::diChannel : 0u));
    int diBus = -1;
    std::vector<Block*> diPath;

    if (type == ChainType::Parallel)
    {
        const int left = newBus(), right = newBus();
        copyChannel(left, 0, 0);
        copyChannel(right, 0, 1);
        Schedule::Path l, r;
        runZone("inL", left, l.blocks);
        runZone("inR", right, r.blocks);
        l.delayIndex = pad(left);
        r.delayIndex = pad(right);
        s.groups.push_back({{l, r}});
        const int joined = newBus();
        auto& join = add(OpKind::Join, joined, left);
        join.src2 = right;
        std::vector<Block*> fx;
        runZone("split", joined, fx);
        for (int b = 0; b < branches; ++b)
        {
            auto& f = feeds[static_cast<std::size_t>(b)];
            f.bus = newBus();
            copyChannel(f.bus, joined, b);
            f.path = fx;
            f.after = 0;
        }
    }
    else
    {
        if (hasDi && tap == MixerBlock::DiTap::BeforeEffects)
            add(OpKind::Copy, diBus = newBus(), 0);
        std::vector<Block*> pre;
        runZone("pre", 0, pre);
        if (hasDi && tap == MixerBlock::DiTap::AfterEffects)
        {
            add(OpKind::Copy, diBus = newBus(), 0);
            diPath = pre;
        }
        if (type == ChainType::Single)
            feeds[0].path = pre; // bus 0 runs straight on
        else
        {
            const int fxBus = newBus();
            add(OpKind::Copy, fxBus, 0);
            std::vector<Block*> fx = pre;
            runZone("split", fxBus, fx);
            for (int b = 0; b < branches; ++b)
            {
                auto& f = feeds[static_cast<std::size_t>(b)];
                f.bus = newBus();
                if (type == ChainType::Split3 && b == 1)
                {
                    add(OpKind::Copy, f.bus, 0); // the dry middle of wet/dry/wet
                    f.path = pre;
                }
                else
                {
                    copyChannel(f.bus, fxBus, b == 0 ? 0 : 1);
                    f.path = fx;
                }
            }
        }
    }

    Schedule::AlignGroup merge;
    for (int b = 0; b < branches; ++b)
    {
        auto& f = feeds[static_cast<std::size_t>(b)];
        Schedule::Path p;
        p.blocks = f.path;
        p.after = f.after;
        const std::string key = "b" + std::to_string(b);
        for (const char* part : {".pre", ".amp", ".loop", ".cab", ".post"})
        {
            if (zoneSpec(key + part) == nullptr)
                continue;
            const auto& blocks = zone(key + part);
            if (std::string(part) != ".cab" || blocks.size() < 2)
            {
                runZone(key + part, f.bus, p.blocks);
                continue;
            }
            // Two cabs: both hear the amp, and their outputs are summed.
            const int other = newBus(), dry = newBus();
            add(OpKind::Copy, other, f.bus);
            add(OpKind::Copy, dry, f.bus);
            add(OpKind::Block, f.bus).block = blocks[0].get();
            add(OpKind::Block, other).block = blocks[1].get();
            auto step = std::make_unique<CabPairStep>();
            step->first = blocks[0].get();
            step->second = blocks[1].get();
            step->bus = f.bus;
            step->other = other;
            step->dry = dry;
            add(OpKind::Custom, f.bus).customIndex = static_cast<int>(s.customSteps.size());
            s.customSteps.push_back(std::move(step));
            p.blocks.push_back(blocks[0].get());
        }
        p.delayIndex = pad(f.bus);
        merge.paths.push_back(std::move(p));
    }
    if (diBus >= 0)
    {
        Schedule::Path p;
        p.blocks = diPath;
        runZone("di", diBus, p.blocks);
        p.delayIndex = pad(diBus);
        merge.paths.push_back(std::move(p));
        add(OpKind::DiDelay, diBus).block = mixerBlock.get();
    }
    s.groups.push_back(std::move(merge));
    s.lastGroup = static_cast<int>(s.groups.size()) - 1;

    const int out = newBus();
    add(OpKind::Clear, out);
    auto mix = [&](int src, int channel) {
        auto& op = add(OpKind::Mix, out, src);
        op.block = mixerBlock.get();
        op.channel = channel;
        op.rampIndex = s.numRamps++;
    };
    for (int b = 0; b < branches; ++b)
        mix(feeds[static_cast<std::size_t>(b)].bus, b);
    if (diBus >= 0)
        mix(diBus, MixerBlock::diChannel);
    runZone("master", out, s.tail);

    s.outputBus = out;
    s.numBuses = buses;
    s.mixer = mixerBlock.get();
    s.compiledDiTap = hasDi ? static_cast<int>(tap) : -1;
    s.blocks = allBlocks();
    s.blocks.push_back(mixerBlock);
    return schedule;
}

} // namespace openrig::engine
