#include "app/RigView.h"

#include "gear/Registry.h"
#include "plugin/PluginProcessor.h"
#include "presets/Preset.h"

namespace openrig {

using nlohmann::json;

namespace {

const char* roleName(engine::ZoneRole r)
{
    switch (r)
    {
    case engine::ZoneRole::Stomps:
        return "stomps";
    case engine::ZoneRole::Amp:
        return "amp";
    case engine::ZoneRole::Cab:
        return "cab";
    case engine::ZoneRole::Inserts:
        return "inserts";
    }
    return "stomps";
}

const char* kindName(engine::ParamKind k)
{
    switch (k)
    {
    case engine::ParamKind::Continuous:
        return "continuous";
    case engine::ParamKind::Toggle:
        return "toggle";
    case engine::ParamKind::Choice:
        return "choice";
    }
    return "continuous";
}

json describeGear(const gear::GearInfo& g, engine::Services services)
{
    {
        json params = json::array();
        // Fixed facts about the model (a cab's cone count...), from a fresh
        // block's status, so the browser can draw it before it's added.
        json traits = json::object();
        auto block = g.make(services);
        if (block)
        {
            block->describe(traits);
            for (const auto& s : block->params().allSpecs())
            {
                json p{{"id", s.id},
                       {"name", s.name},
                       {"min", s.min},
                       {"max", s.max},
                       {"default", s.defaultValue},
                       {"unit", s.unit},
                       {"kind", kindName(s.kind)},
                       {"skew", s.skewCentre}};
                if (!s.choices.empty())
                    p["choices"] = s.choices;
                params.push_back(std::move(p));
            }
        }
        return {{"type", g.type},
                {"name", g.name},
                {"category", gear::categoryName(g.category)},
                {"group", g.group},
                {"description", g.description},
                {"params", std::move(params)},
                {"traits", std::move(traits)}};
    }
}

// Fills `out` with what `after` has that `before` doesn't.
void diff(const json& before, const json& after, json& out)
{
    for (const auto& [key, value] : after.items())
    {
        auto it = before.find(key);
        if (it == before.end())
            out[key] = value;
        else if (value.is_object() && it->is_object())
        {
            json sub = json::object();
            diff(*it, value, sub);
            if (!sub.empty())
                out[key] = std::move(sub);
        }
        else if (*it != value)
            out[key] = value;
    }
}

} // namespace

json RigView::gearCatalog()
{
    static const json cached = [] {
        json list = json::array();
        // Throwaway instances report the parameter specs. Constructors must
        // not use the loader or retire bin, so none are supplied.
        juce::dsp::ConvolutionMessageQueue queue;
        engine::Services none;
        none.convolutionQueue = &queue;
        for (const auto& g : gear::Registry::instance().all())
            list.push_back(describeGear(g, none));
        return list;
    }();
    return cached;
}

json RigView::node(int nodeId) const
{
    auto block = processor.rig().find(nodeId);
    if (block == nullptr)
        return nullptr;
    const auto* info = gear::Registry::instance().find(block->typeId());
    json j;
    j["id"] = nodeId;
    j["type"] = block->typeId();
    const bool mixer = block == processor.rig().mixer();
    j["name"] = info != nullptr ? info->name : mixer ? "Mixer" : block->typeId();
    j["category"] = info != nullptr ? gear::categoryName(info->category) : mixer ? "utility" : "stomp";
    j["group"] = info != nullptr ? info->group : mixer ? "System" : "";
    j["bypass"] = block->isBypassed();
    auto& params = j["params"] = json::array();
    const auto& set = block->params();
    for (int i = 0; i < set.size(); ++i)
    {
        const auto& s = set.spec(i);
        json p{{"id", s.id},
               {"name", s.name},
               {"min", s.min},
               {"max", s.max},
               {"default", s.defaultValue},
               {"value", set.get(i)},
               {"unit", s.unit},
               {"kind", kindName(s.kind)},
               {"skew", s.skewCentre}};
        if (!s.choices.empty())
            p["choices"] = s.choices;
        params.push_back(std::move(p));
    }
    json status = json::object();
    block->describe(status);
    j["status"] = std::move(status);
    return j;
}

json RigView::snapshot() const
{
    const auto& rig = processor.rig();
    json j;
    j["revision"] = rig.revision();
    j["chainType"] = engine::chainTypeName(rig.chainType());
    auto& zones = j["zones"] = json::array();
    auto& nodes = j["nodes"] = json::object();
    for (const auto& spec : rig.zoneSpecs())
    {
        json ids = json::array();
        for (const auto& b : rig.zone(spec.id))
        {
            ids.push_back(b->nodeId);
            nodes[std::to_string(b->nodeId)] = node(b->nodeId);
        }
        zones.push_back(
            {{"id", spec.id},
             {"label", spec.label},
             {"role", roleName(spec.role)},
             {"capacity", spec.capacity},
             {"branch", spec.branch},
             {"stage", engine::zoneStageName(spec.stage)},
             {"lane", spec.lane},
             {"nodes", ids}});
    }
    const int mixerId = rig.mixer()->nodeId;
    nodes[std::to_string(mixerId)] = node(mixerId);
    j["mixer"] = {{"id", mixerId}, {"type", rig.mixer()->typeId()}};
    auto& globals = j["globals"] = json::array();
    for (auto* p : processor.getParameters().processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
        {
            const auto& range = ranged->getNormalisableRange();
            globals.push_back(
                {{"id", ranged->getParameterID().toStdString()},
                 {"name", ranged->getName(64).toStdString()},
                 {"min", range.start},
                 {"max", range.end},
                 {"default", range.convertFrom0to1(ranged->getDefaultValue())},
                 {"value", ranged->convertFrom0to1(ranged->getValue())},
                 {"unit", ranged->getLabel().toStdString()}});
        }
    j["latency"] = processor.getLatencySamples();
    j["tempo"] = processor.appTempo();
    j["sampleRate"] = processor.getSampleRate();
    j["isStandalone"] = processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    j["session"] = session();
    return j;
}

json RigView::values() const
{
    json j;
    auto& nodes = j["nodes"] = json::object();
    auto blocks = processor.rig().allBlocks();
    blocks.push_back(processor.rig().mixer());
    for (const auto& b : blocks)
    {
        json n;
        n["bypass"] = b->isBypassed();
        auto& params = n["params"] = json::object();
        const auto& set = b->params();
        for (int i = 0; i < set.size(); ++i)
            params[set.spec(i).id] = set.get(i);
        json status = json::object();
        b->describe(status);
        n["status"] = std::move(status);
        nodes[std::to_string(b->nodeId)] = std::move(n);
    }
    auto& globals = j["globals"] = json::object();
    for (auto* p : processor.getParameters().processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
            globals[ranged->getParameterID().toStdString()] = ranged->convertFrom0to1(ranged->getValue());
    j["latency"] = processor.getLatencySamples();
    j["tempo"] = processor.appTempo();
    j["session"] = session();
    return j;
}

json RigView::session() const
{
    const auto& p = processor.currentPreset();
    const auto& h = processor.history();
    return {{"preset",
             {{"id", p.id}, {"name", p.info.name}, {"modified", p.modified}, {"info", presets::infoToJson(p.info)}}},
            {"ab", processor.activeAbSlot()},
            {"undo", {{"can", h.canUndo()}, {"label", h.undoLabel()}}},
            {"redo", {{"can", h.canRedo()}, {"label", h.redoLabel()}}},
            {"error", ctx.pendingError},
            // What a translated import (.ngrr, .at5p) became: sent once, like an error.
            {"imported", ctx.pendingImport.toJson()}};
}

void RigView::markSent()
{
    sentRevision = processor.rig().revision();
    lastValues = values();
}

std::optional<json> RigView::changedStructure()
{
    if (processor.rig().revision() == sentRevision)
        return std::nullopt;
    auto now = snapshot();
    markSent();
    return now;
}

json RigView::changedValues()
{
    auto now = values();
    json changes = json::object();
    diff(lastValues, now, changes);
    lastValues = std::move(now);
    return changes;
}

void RigView::alreadyShown(int nodeId, const std::string& param, float value)
{
    const auto nodes = lastValues.find("nodes");
    if (nodes == lastValues.end())
        return;
    if (auto it = nodes->find(std::to_string(nodeId)); it != nodes->end() && it->contains("params"))
        (*it)["params"][param] = value;
}

} // namespace openrig
