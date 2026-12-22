#include "presets/RigState.h"

#include "gear/Registry.h"

#include <set>

namespace openrig::presets {

nlohmann::json saveBlock(const engine::Block& block)
{
    nlohmann::json j;
    j["type"] = block.typeId();
    j["id"] = block.nodeId;
    j["bypass"] = block.isBypassed();
    auto& p = j["params"] = nlohmann::json::object();
    const auto& set = block.params();
    for (int i = 0; i < set.size(); ++i)
        p[set.spec(i).id] = set.get(i);
    block.saveExtra(j);
    return j;
}

namespace {
// Saved parameter values onto a block, after renaming any old ids.
void applyParams(engine::Block& block, const nlohmann::json& saved)
{
    auto params = saved;
    block.migrateParams(params);
    for (const auto& [id, value] : params.items())
        if (value.is_number())
            block.params().set(id, value.get<float>());
}
} // namespace

void applyBlock(engine::Block& block, const nlohmann::json& j)
{
    if (!j.is_object())
        return;
    if (auto it = j.find("bypass"); it != j.end() && it->is_boolean())
    {
        block.setBypassed(it->get<bool>());
        block.bypassMix = block.isBypassed() ? 0.0f : 1.0f;
    }
    if (auto it = j.find("params"); it != j.end() && it->is_object())
        applyParams(block, *it);
    block.loadExtra(j);
}

namespace {

// Saved values onto a block the audio thread may be running: it ramps its
// own bypass, so only the target is set.
void applyLive(engine::Block& block, const nlohmann::json& saved)
{
    if (auto it = saved.find("bypass"); it != saved.end() && it->is_boolean())
        block.setBypassed(it->get<bool>());
    if (auto it = saved.find("params"); it != saved.end() && it->is_object())
        applyParams(block, *it);
    block.loadExtra(saved); // reloads only if the file changed
}

// The mixer's saved values, or its defaults when a rig has none.
void applyMixer(engine::MixerBlock& mixer, const nlohmann::json& rig)
{
    mixer.params().resetToDefaults();
    if (auto it = rig.find("mixer"); it != rig.end() && it->is_object())
        if (auto p = it->find("params"); p != it->end() && p->is_object())
            for (const auto& [id, value] : p->items())
                if (value.is_number())
                    mixer.params().set(id, value.get<float>());
}

} // namespace

std::shared_ptr<engine::Block> loadBlock(const nlohmann::json& j, engine::Services services)
{
    if (!j.is_object())
        return nullptr;
    auto t = j.find("type");
    if (t == j.end() || !t->is_string())
        return nullptr;
    auto block = gear::Registry::instance().create(t->get<std::string>(), services);
    if (block == nullptr)
        return nullptr;
    if (auto id = j.find("id"); id != j.end() && id->is_number_integer() && id->get<int>() > 0)
        block->nodeId = id->get<int>();
    applyBlock(*block, j);
    return block;
}

nlohmann::json saveRig(const engine::Rig& rig)
{
    nlohmann::json j;
    j["chainType"] = engine::chainTypeName(rig.chainType());
    auto& zones = j["zones"] = nlohmann::json::object();
    for (const auto& spec : rig.zoneSpecs())
    {
        const auto& blocks = rig.zone(spec.id);
        if (blocks.empty())
            continue;
        auto& list = zones[spec.id] = nlohmann::json::array();
        for (const auto& b : blocks)
            list.push_back(saveBlock(*b));
    }
    j["mixer"] = saveBlock(*rig.mixer());
    // Bindings to blocks that are gone aren't saved.
    std::vector<engine::MidiBinding> midi;
    for (const auto& b : rig.midiBindings())
        if ((b.target != engine::MidiTarget::Param && b.target != engine::MidiTarget::Bypass) ||
            rig.find(b.node) != nullptr)
            midi.push_back(b);
    if (!midi.empty())
        j["midi"] = engine::toJson(midi);
    std::vector<engine::HostBinding> automation;
    for (const auto& b : rig.hostBindings())
        if (rig.find(b.node) != nullptr)
            automation.push_back(b);
    if (!automation.empty())
        j["automation"] = engine::toJson(automation);
    return j;
}

bool loadRig(const nlohmann::json& j, engine::Services services, engine::Rig& out, const engine::Rig* reuse)
{
    if (!j.is_object())
        return false;
    auto zones = j.find("zones");
    if (zones == j.end() || !zones->is_object())
        return false;

    engine::Rig rig;
    if (auto ct = j.find("chainType"); ct != j.end() && ct->is_string())
        rig.setChainType(engine::chainTypeFromName(ct->get<std::string>()));
    std::set<int> reused;
    for (const auto& spec : rig.zoneSpecs())
    {
        auto list = zones->find(spec.id);
        if (list == zones->end() || !list->is_array())
            continue;
        for (const auto& b : *list)
        {
            std::shared_ptr<engine::Block> block;
            const int id = b.is_object() ? b.value("id", 0) : 0;
            if (reuse != nullptr && id > 0 && reused.count(id) == 0)
                if (auto live = reuse->find(id);
                    live != nullptr && live != reuse->mixer() && live->typeId() == b.value("type", std::string()))
                {
                    applyLive(*live, b);
                    block = std::move(live);
                    reused.insert(id);
                }
            if (block == nullptr)
                block = loadBlock(b, services);
            if (block == nullptr)
                continue;
            if (rig.find(block->nodeId) != nullptr)
                block->nodeId = 0; // duplicate ID in a hand-edited file
            rig.insert(spec.id, -1, std::move(block));
        }
    }
    if (reuse != nullptr)
        rig.setMixer(reuse->mixer());
    applyMixer(*rig.mixer(), j);
    rig.setMidiBindings(engine::bindingsFromJson(j.value("midi", nlohmann::json::array())));
    rig.setHostBindings(engine::hostBindingsFromJson(j.value("automation", nlohmann::json::array())));
    out = std::move(rig);
    out.touch();
    return true;
}

bool sameStructure(const nlohmann::json& j, const engine::Rig& rig)
{
    if (!j.is_object() || j.value("chainType", std::string()) != engine::chainTypeName(rig.chainType()))
        return false;
    auto zones = j.find("zones");
    if (zones == j.end() || !zones->is_object())
        return false;
    std::size_t savedZones = 0;
    for (const auto& [id, list] : zones->items())
        if (list.is_array() && !list.empty())
            ++savedZones;
    std::size_t liveZones = 0;
    for (const auto& spec : rig.zoneSpecs())
    {
        const auto& blocks = rig.zone(spec.id);
        if (blocks.empty())
            continue;
        ++liveZones;
        auto list = zones->find(spec.id);
        if (list == zones->end() || !list->is_array() || list->size() != blocks.size())
            return false;
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            const auto& b = (*list)[i];
            if (!b.is_object() || b.value("type", std::string()) != blocks[i]->typeId() ||
                b.value("id", 0) != blocks[i]->nodeId)
                return false;
        }
    }
    return savedZones == liveZones;
}

bool applyRigValues(const nlohmann::json& j, engine::Rig& rig)
{
    if (!sameStructure(j, rig))
        return false;
    for (const auto& [zoneId, list] : j["zones"].items())
    {
        if (!list.is_array())
            continue;
        const auto& blocks = rig.zone(zoneId);
        for (std::size_t i = 0; i < list.size() && i < blocks.size(); ++i)
            applyLive(*blocks[i], list[i]);
    }
    applyMixer(*rig.mixer(), j);
    rig.setMidiBindings(engine::bindingsFromJson(j.value("midi", nlohmann::json::array())));
    rig.setHostBindings(engine::hostBindingsFromJson(j.value("automation", nlohmann::json::array())));
    return true;
}

nlohmann::json convertChainType(const nlohmann::json& from, engine::ChainType to)
{
    using nlohmann::json;
    const auto source = engine::chainTypeFromName(from.value("chainType", std::string("single")));
    const json empty = json::object();
    const json& zones = from.contains("zones") && from["zones"].is_object() ? from["zones"] : empty;
    auto list = [&](const std::string& id) {
        auto it = zones.find(id);
        return it != zones.end() && it->is_array() ? *it : json::array();
    };
    auto append = [](json& dst, const json& src) {
        for (const auto& b : src)
            dst.push_back(b);
    };
    // A copy of saved blocks as new blocks: no node ids.
    auto fresh = [](json blocks) {
        for (auto& b : blocks)
            b.erase("id");
        return blocks;
    };

    // The source as one shared path, the stereo effects and its branches.
    json shared = source == engine::ChainType::Parallel ? list("inL") : list("pre");
    const json fx = list("split");
    const int sourceBranches = engine::Rig::branchesOf(source);
    const char* parts[] = {".pre", ".amp", ".loop", ".cab", ".post"};
    auto branch = [&](int b) {
        json z = json::object();
        for (const char* part : parts)
            z[part] = list("b" + std::to_string(b) + part);
        return z;
    };

    json out = json::object();
    out["chainType"] = engine::chainTypeName(to);
    json& target = out["zones"] = json::object();
    const auto specs = engine::Rig::zonesFor(to);
    auto capacity = [&](const std::string& id) {
        for (const auto& s : specs)
            if (s.id == id)
                return s.capacity;
        return 0;
    };
    auto put = [&](const std::string& id, json blocks, json* overflow = nullptr) {
        const auto cap = static_cast<std::size_t>(capacity(id));
        json kept = json::array();
        for (std::size_t i = 0; i < blocks.size(); ++i)
        {
            if (i < cap)
                kept.push_back(blocks[i]);
            else if (overflow != nullptr)
                overflow->push_back(blocks[i]);
        }
        if (!kept.empty())
            target[id] = std::move(kept);
    };

    json main = branch(0);
    if (to == engine::ChainType::Single)
    {
        // Everything before the amp joins the one stomp zone, in order.
        json pre = shared;
        append(pre, fx);
        append(pre, main[".pre"]);
        put("pre", pre);
    }
    else
    {
        // Stomps beyond the new shared zone's size move to the start of
        // each branch, so the signal still passes through them.
        json spill = json::array();
        put(to == engine::ChainType::Parallel ? "inL" : "pre", shared, &spill);
        if (to == engine::ChainType::Parallel)
            put("inR", source == engine::ChainType::Parallel ? list("inR") : fresh(target.value("inL", json::array())));
        put("split", fx);
        json pre = spill;
        append(pre, main[".pre"]);
        main[".pre"] = pre;
    }

    json rackSpill = json::array();
    const int branches = engine::Rig::branchesOf(to);
    for (int b = 0; b < branches; ++b)
    {
        const std::string key = "b" + std::to_string(b);
        json z = b == 0 ? main : b < sourceBranches ? branch(b) : json::object();
        if (b > 0 && b >= sourceBranches)
            for (const char* part : parts)
                z[part] = fresh(main[part]);
        for (const char* part : parts)
            if (capacity(key + part) > 0)
                put(key + part, z[part], b == 0 && std::string(part) == ".post" ? &rackSpill : nullptr);
    }
    put("di", list("di"));
    // The racks after the cab that no longer fit go on the master bus.
    json master = list("master");
    append(master, rackSpill);
    put("master", master);

    // The mixer keeps its settings; Parallel's two sides start hard left and
    // right, and leaving Parallel centres them again.
    json mixer = from.contains("mixer") ? from["mixer"] : json{{"type", engine::MixerBlock::typeName}};
    auto& params = mixer["params"];
    if (!params.is_object())
        params = json::object();
    if (to == engine::ChainType::Parallel && source != engine::ChainType::Parallel)
    {
        params["a.pan"] = -100.0f;
        params["b.pan"] = 100.0f;
    }
    else if (to != engine::ChainType::Parallel && source == engine::ChainType::Parallel)
    {
        params["a.pan"] = 0.0f;
        params["b.pan"] = 0.0f;
    }
    out["mixer"] = std::move(mixer);
    // The main path keeps its node ids, so its bindings still apply.
    if (from.contains("midi"))
        out["midi"] = from["midi"];
    if (from.contains("automation"))
        out["automation"] = from["automation"];
    return out;
}

} // namespace openrig::presets
