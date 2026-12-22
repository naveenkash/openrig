#include "app/commands/LiveCommands.h"

#include "app/AppCore.h"
#include "gear/Registry.h"

#include <map>

namespace openrig {

using nlohmann::json;

LiveCommands::LiveCommands(CommandContext& context, CommandTable& table) : ctx(context), core(context.core)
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
    core.live().setActive(args.value("open", false));
    sent = core.live().active() ? state() : json();
    return ok({{"live", sent}});
}

json LiveCommands::act(const json& args)
{
    if (!core.live().active())
        return fail("Live Mode isn't open");
    const auto op = stringArg(args, "op");
    using K = engine::LiveAction::Kind;
    const auto index = [&](const char* key, int hi) { return std::clamp(args.value(key, 0), 0, hi); };
    if (op == "slot")
        core.live().apply({{K::LoadSlot, index("slot", engine::liveSwitches - 1)}});
    else if (op == "stomp")
        core.live().apply({{K::Stomp, index("stomp", engine::liveSwitches - 1)}});
    else if (op == "bank")
        core.live().apply({{K::Bank, args.value("step", 1) < 0 ? -1 : 1}});
    else if (op == "preset")
        core.live().apply({{K::Preset, args.value("step", 1) < 0 ? -1 : 1}});
    else if (op == "tap")
        core.live().apply({{K::TapTempo, 0}});
    else if (op == "looper")
    {
        const auto what = stringArg(args, "what");
        const auto track = index("track", 1);
        if (what == "track")
            core.live().apply({{K::LooperTrack, track}});
        else if (what == "undo")
            core.live().apply({{K::LooperUndo, track}});
        else if (what == "playStop")
            core.live().apply({{K::LooperPlayStop, 0}});
        else
            return fail("Unknown looper button");
    }
    else if (op == "mode")
    {
        engine::LiveMode m;
        if (!engine::liveModeFromName(stringArg(args, "mode"), m))
            return fail("Unknown mode");
        core.live().setMode(m);
    }
    else if (op == "assign")
        return assign(args);
    else if (op == "fill")
        fillSetList();
    else if (op == "learn")
        core.live().startLearn(std::clamp(args.value("what", -1), -1, engine::liveSwitches));
    else if (op == "calibrate")
    {
        if (args.value("on", false))
            core.live().startCalibration();
        else
            core.live().finishCalibration(args.value("keep", true));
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
        id = core.session().currentPreset().id;
    const auto list = core.session().presetLibrary().list();
    if (!id.empty() && std::none_of(list.begin(), list.end(), [&](const auto& e) { return e.id == id; }))
        return fail("Save the preset first: only saved presets can go in the set list");
    auto setup = core.midi().setup();
    setup.programs[static_cast<std::size_t>(program)] = id;
    core.midi().setSetup(std::move(setup));
    return ok();
}

void LiveCommands::fillSetList()
{
    auto setup = core.midi().setup();
    setup.programs = {};
    const auto list = core.session().presetLibrary().list();
    for (std::size_t i = 0; i < std::min<std::size_t>(128, list.size()); ++i)
        setup.programs[i] = list[i].id;
    core.midi().setSetup(std::move(setup));
}

json LiveCommands::state() const
{
    std::map<std::string, std::string> names;
    for (const auto& e : core.session().presetLibrary().list())
        names[e.id] = e.info.name;
    const auto& programs = core.midi().setup().programs;
    const auto& current = core.session().currentPreset();
    const int bank = core.live().bank();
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
    for (const auto& b : core.live().stomps())
        stomps.push_back({{"node", b->nodeId}, {"name", nameOf(*b)}, {"type", b->typeId()}, {"on", !b->isBypassed()}});
    // The chain at a glance: every block in order, on or off.
    auto chain = json::array();
    for (const auto& b : core.session().rig().allBlocks())
    {
        const auto* info = gear::Registry::instance().find(b->typeId());
        chain.push_back({{"node", b->nodeId},
                         {"name", nameOf(*b)},
                         {"category", info != nullptr ? gear::categoryName(info->category) : "stomp"},
                         {"on", !b->isBypassed()}});
    }
    const auto& profile = core.midi().setup().live;
    json expression = nullptr;
    if (const auto block = engine::MidiRouter::expressionBlock(core.session().rig(), profile))
    {
        const auto& params = block->params();
        const auto index = params.indexOf(block->typeId() == "wah" ? "pedal" : "position");
        expression = {{"node", block->nodeId},
                      {"name", nameOf(*block)},
                      {"value", index >= 0 ? params.spec(index).toNormalised(params.get(index)) : 0.0f}};
    }
    auto& c = core.live().controller();
    return {{"mode", engine::liveModeName(c.mode())},
            {"baseMode", engine::liveModeName(c.baseMode())},
            {"gestures", c.gestures()},
            {"bank", bank},
            {"banks", core.live().banks()},
            {"setList", core.live().setList().size()},
            {"slots", std::move(slots)},
            {"stomps", std::move(stomps)},
            {"chain", std::move(chain)},
            {"expression", std::move(expression)},
            {"presetName", current.info.name},
            {"modified", current.modified},
            {"learning", core.live().learning()},
            {"calibrating", core.live().calibrating()},
            {"tempo", core.session().tempo()}};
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
    auto& c = core.live().controller();
    return {{"down", {c.isDown(0), c.isDown(1), c.isDown(2), c.isDown(3)}}, {"expression", core.live().expression()}};
}

} // namespace openrig
