#include "app/commands/LiveCommands.h"

#include "gear/Registry.h"
#include "plugin/PluginProcessor.h"

#include <map>

namespace openrig {

using nlohmann::json;

LiveCommands::LiveCommands(CommandContext& context, CommandTable& table) : ctx(context), processor(context.processor)
{
    table.add("setFullScreen", this, &LiveCommands::setFullScreen);
    table.add("liveView", this, &LiveCommands::setView);
    table.add("live", this, &LiveCommands::act);
}

json LiveCommands::setFullScreen(const json& args)
{
    if (!ctx.fullScreen)
        return fail("Full screen isn't available here");
    ctx.fullScreen(args.value("on", false));
    return ok();
}

json LiveCommands::setView(const json& args)
{
    processor.setLiveActive(args.value("open", false));
    sent = processor.liveActive() ? state() : json();
    return ok({{"live", sent}});
}

json LiveCommands::act(const json& args)
{
    if (!processor.liveActive())
        return fail("Live Mode isn't open");
    const auto op = stringArg(args, "op");
    using K = engine::LiveAction::Kind;
    const auto index = [&](const char* key, int hi) { return std::clamp(args.value(key, 0), 0, hi); };
    if (op == "slot")
        processor.liveApply({{K::LoadSlot, index("slot", engine::liveSwitches - 1)}});
    else if (op == "stomp")
        processor.liveApply({{K::Stomp, index("stomp", engine::liveSwitches - 1)}});
    else if (op == "bank")
        processor.liveApply({{K::Bank, args.value("step", 1) < 0 ? -1 : 1}});
    else if (op == "preset")
        processor.liveApply({{K::Preset, args.value("step", 1) < 0 ? -1 : 1}});
    else if (op == "tap")
        processor.liveApply({{K::TapTempo, 0}});
    else if (op == "looper")
    {
        const auto what = stringArg(args, "what");
        const auto track = index("track", 1);
        if (what == "track")
            processor.liveApply({{K::LooperTrack, track}});
        else if (what == "undo")
            processor.liveApply({{K::LooperUndo, track}});
        else if (what == "playStop")
            processor.liveApply({{K::LooperPlayStop, 0}});
        else
            return fail("Unknown looper button");
    }
    else if (op == "mode")
    {
        engine::LiveMode m;
        if (!engine::liveModeFromName(stringArg(args, "mode"), m))
            return fail("Unknown mode");
        processor.setLiveMode(m);
    }
    else if (op == "assign")
        return assign(args);
    else if (op == "fill")
        fillSetList();
    else if (op == "learn")
        processor.startLiveLearn(std::clamp(args.value("what", -1), -1, engine::liveSwitches));
    else if (op == "calibrate")
    {
        if (args.value("on", false))
            processor.startLiveCalibration();
        else
            processor.finishLiveCalibration(args.value("keep", true));
    }
    else
        return fail("Unknown Live command");
    return ok();
}

json LiveCommands::assign(const json& args)
{
    const int program = std::clamp(args.value("program", 0), 0, 127);
    auto id = stringArg(args, "preset");
    if (id == "current")
        id = processor.currentPreset().id;
    const auto list = processor.presetLibrary().list();
    if (!id.empty() && std::none_of(list.begin(), list.end(), [&](const auto& e) { return e.id == id; }))
        return fail("Save the preset first: only saved presets can go in the set list");
    auto setup = processor.midiSetup();
    setup.programs[static_cast<std::size_t>(program)] = id;
    processor.setMidiSetup(std::move(setup));
    return ok();
}

void LiveCommands::fillSetList()
{
    auto setup = processor.midiSetup();
    setup.programs = {};
    const auto list = processor.presetLibrary().list();
    for (std::size_t i = 0; i < std::min<std::size_t>(128, list.size()); ++i)
        setup.programs[i] = list[i].id;
    processor.setMidiSetup(std::move(setup));
}

json LiveCommands::state() const
{
    std::map<std::string, std::string> names;
    for (const auto& e : processor.presetLibrary().list())
        names[e.id] = e.info.name;
    const auto& programs = processor.midiSetup().programs;
    const auto& current = processor.currentPreset();
    const int bank = processor.liveBank();
    auto slots = json::array();
    for (int i = 0; i < engine::liveSwitches; ++i)
    {
        const int program = bank * engine::liveSwitches + i;
        const auto& id = programs[static_cast<std::size_t>(program)];
        const auto name = names.find(id);
        slots.push_back({{"program", program},
                         {"id", id},
                         {"name", id.empty()            ? ""
                                  : name != names.end() ? name->second
                                                        : "(missing preset)"},
                         {"missing", !id.empty() && name == names.end()},
                         {"current", !id.empty() && id == current.id}});
    }
    const auto nameOf = [](const engine::Block& b) {
        const auto* info = gear::Registry::instance().find(b.typeId());
        return info != nullptr ? info->name : b.typeId();
    };
    auto stomps = json::array();
    for (const auto& b : processor.liveStomps())
        stomps.push_back({{"node", b->nodeId}, {"name", nameOf(*b)}, {"type", b->typeId()}, {"on", !b->isBypassed()}});
    // The chain at a glance: every block in order, on or off.
    auto chain = json::array();
    for (const auto& b : processor.rig().allBlocks())
    {
        const auto* info = gear::Registry::instance().find(b->typeId());
        chain.push_back({{"node", b->nodeId},
                         {"name", nameOf(*b)},
                         {"category", info != nullptr ? gear::categoryName(info->category) : "stomp"},
                         {"on", !b->isBypassed()}});
    }
    const auto& profile = processor.midiSetup().live;
    json expression = nullptr;
    if (const auto block = engine::MidiRouter::expressionBlock(processor.rig(), profile))
    {
        const auto& params = block->params();
        const auto index = params.indexOf(block->typeId() == "wah" ? "pedal" : "position");
        expression = {{"node", block->nodeId},
                      {"name", nameOf(*block)},
                      {"value", index >= 0 ? params.spec(index).toNormalised(params.get(index)) : 0.0f}};
    }
    auto& c = processor.liveController();
    return {{"mode", engine::liveModeName(c.mode())},
            {"baseMode", engine::liveModeName(c.baseMode())},
            {"gestures", c.gestures()},
            {"bank", bank},
            {"banks", processor.liveBanks()},
            {"setList", processor.liveSetList().size()},
            {"slots", std::move(slots)},
            {"stomps", std::move(stomps)},
            {"chain", std::move(chain)},
            {"expression", std::move(expression)},
            {"presetName", current.info.name},
            {"modified", current.modified},
            {"learning", processor.liveLearning()},
            {"calibrating", processor.liveCalibrating()},
            {"tempo", processor.appTempo()}};
}

std::optional<json> LiveCommands::changed()
{
    auto now = state();
    if (now == sent)
        return std::nullopt;
    sent = now;
    return now;
}

json LiveCommands::meters() const
{
    auto& c = processor.liveController();
    return {{"down", {c.isDown(0), c.isDown(1), c.isDown(2), c.isDown(3)}}, {"expression", processor.liveExpression()}};
}

} // namespace openrig
