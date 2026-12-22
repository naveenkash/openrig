#include "app/commands/RigCommands.h"

#include "app/AppCore.h"
#include "app/DiAlignment.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/Slots.h"
#include "gear/amps/AmpBlock.h"

namespace openrig {

using nlohmann::json;

RigCommands::RigCommands(CommandContext& context, CommandTable& table, RigView& rigView)
    : ctx(context), core(context.core), view(rigView)
{
    table.add("setParam", this, &RigCommands::setParam);
    table.add("setBypass", this, &RigCommands::setBypass);
    table.add("resetNode", this, &RigCommands::resetNode);
    table.add("setGlobal", [this](const json& args) { return setGlobal("setGlobal", args); });
    table.add("beginGesture", [this](const json& args) { return setGlobal("beginGesture", args); });
    table.add("endGesture", [this](const json& args) { return setGlobal("endGesture", args); });
    table.add("loadFile", [this](const json& args) { return loadFile("loadFile", args); });
    table.add("browseFile", [this](const json& args) { return loadFile("browseFile", args); });
    table.add("clearFile", this, &RigCommands::clearFile);
    table.add("setChainType", this, &RigCommands::setChainType);
    table.add("addGear", this, &RigCommands::addGear);
    table.add("replaceGear", this, &RigCommands::replaceGear);
    table.add("removeGear", this, &RigCommands::removeGear);
    table.add("moveGear", this, &RigCommands::moveGear);
    table.add("diAutoAlign", this, &RigCommands::alignDi);
}

json RigCommands::setParam(const json& args)
{
    auto& rig = core.session().rig();
    auto block = rig.find(intArg(args, "node"));
    if (block == nullptr)
        return fail("No such block");
    auto v = args.find("value");
    const auto param = stringArg(args, "param");
    const int index = block->params().indexOf(param);
    if (v == args.end() || !v->is_number() || index < 0)
        return fail("No such parameter");
    const auto& spec = block->params().spec(index);
    core.session().beginEdit(
        "param:" + std::to_string(block->nodeId) + ":" + (spec.editGroup.empty() ? param : spec.editGroup),
        spec.editGroup.empty() ? spec.name : spec.editGroupName);
    block->params().set(param, v->get<float>());
    // The window already shows this value. Sending it back on the next poll would pull a control that is still
    // being dragged back to where it was a moment ago. A value the block changed (clamped, stepped) still goes.
    if (const float stored = block->params().get(index); stored == v->get<float>())
        view.alreadyShown(block->nodeId, param, stored);
    return ok();
}

json RigCommands::setBypass(const json& args)
{
    auto& rig = core.session().rig();
    auto block = rig.find(intArg(args, "node"));
    if (block == nullptr)
        return fail("No such block");
    if (block == rig.mixer())
        return fail("The mixer can't be bypassed");
    core.session().beginEdit({}, "Bypass");
    block->setBypassed(args.value("bypass", false));
    return ok();
}

json RigCommands::resetNode(const json& args)
{
    auto& rig = core.session().rig();
    auto block = rig.find(intArg(args, "node"));
    if (block == nullptr)
        return fail("No such block");
    core.session().beginEdit({}, "Reset");
    block->params().resetToDefaults();
    return ok();
}

json RigCommands::setGlobal(const std::string& command, const json& args)
{
    auto* p = core.parameters().getParameter(juce::String(stringArg(args, "id")));
    if (p == nullptr)
        return fail("No such parameter");
    if (command == "beginGesture")
        p->beginChangeGesture();
    else if (command == "endGesture")
        p->endChangeGesture();
    else
        p->setValueNotifyingHost(p->convertTo0to1(args.value("value", 0.0f)));
    return ok();
}

json RigCommands::loadFile(const std::string& command, const json& args)
{
    auto& rig = core.session().rig();
    const int nodeId = intArg(args, "node");
    auto block = rig.find(nodeId);
    if (block == nullptr)
        return fail("No such block");
    auto* amp = dynamic_cast<gear::NamAmpBlock*>(block.get());
    auto* cab = dynamic_cast<gear::IrCabBlock*>(block.get());
    if (amp == nullptr && cab == nullptr)
        return fail("This block does not load files");

    auto load = [this, nodeId](const std::string& path) {
        if (path.empty())
            return;
        auto b = core.session().rig().find(nodeId);
        if (b != nullptr)
            core.session().beginEdit({}, "Load file");
        if (auto* a = dynamic_cast<gear::NamAmpBlock*>(b.get()))
        {
            a->loadModel(juce::File(juce::String(path)));
            cabCheckNode = nodeId;
        }
        else if (auto* c = dynamic_cast<gear::IrCabBlock*>(b.get()))
            c->loadIr(juce::File(juce::String(path)));
    };
    if (command == "loadFile")
    {
        load(stringArg(args, "path"));
        return ok();
    }
    if (!ctx.fileChooser)
        return fail("No file chooser available");
    ctx.fileChooser(amp != nullptr ? "Load a NAM capture" : "Load a cabinet IR",
                    amp != nullptr ? "*.nam" : "*.wav;*.aif;*.aiff;*.flac", {}, load);
    return ok();
}

json RigCommands::clearFile(const json& args)
{
    auto& rig = core.session().rig();
    auto block = rig.find(intArg(args, "node"));
    if (block != nullptr)
        core.session().beginEdit({}, "Clear file");
    if (auto* a = dynamic_cast<gear::NamAmpBlock*>(block.get()))
        a->clearModel();
    else if (auto* c = dynamic_cast<gear::IrCabBlock*>(block.get()))
        c->clearIr();
    else
        return fail("This block does not load files");
    return ok();
}

json RigCommands::setChainType(const json& args)
{
    const auto name = stringArg(args, "type");
    const auto type = engine::chainTypeFromName(name);
    if (name != engine::chainTypeName(type))
        return fail("Unknown chain type");
    if (!core.session().setChainType(type))
        return fail("Couldn't change the chain type");
    return ok();
}

json RigCommands::addGear(const json& args)
{
    auto& rig = core.session().rig();
    const auto type = stringArg(args, "type");
    const auto zone = stringArg(args, "zone");
    auto block = core.session().createBlock(type);
    if (block == nullptr)
        return fail("Unknown gear");
    if (!gear::zoneAccepts(rig, zone, type))
        return fail("That slot does not take this kind of gear");
    auto before = core.session().captureRig();
    if (!rig.insert(zone, intArg(args, "index", -1), block))
        return fail("That slot is full or does not accept this gear");
    linkCab(zone, type);
    core.session().recordEdit(std::move(before), {}, "Add gear");
    core.session().rigChanged();
    return ok({{"node", block->nodeId}});
}

json RigCommands::replaceGear(const json& args)
{
    auto& rig = core.session().rig();
    const int nodeId = intArg(args, "node");
    const auto [zone, index] = rig.locate(nodeId);
    if (index < 0)
        return fail("No such block");
    const auto type = stringArg(args, "type");
    auto block = core.session().createBlock(type);
    if (block == nullptr)
        return fail("Unknown gear");
    if (!gear::zoneAccepts(rig, zone, type))
        return fail("That slot does not take this kind of gear");
    auto old = rig.find(nodeId);
    block->setBypassed(old->isBypassed());
    block->bypassMix = old->bypassMix;
    core.session().beginEdit({}, "Swap gear");
    rig.replace(zone, index, block);
    linkCab(zone, type);
    core.session().rigChanged();
    return ok({{"node", block->nodeId}});
}

json RigCommands::removeGear(const json& args)
{
    auto& rig = core.session().rig();
    auto before = core.session().captureRig();
    if (rig.remove(intArg(args, "node")) == nullptr)
        return fail("No such block");
    core.session().recordEdit(std::move(before), {}, "Remove gear");
    core.session().rigChanged();
    return ok();
}

json RigCommands::moveGear(const json& args)
{
    auto& rig = core.session().rig();
    auto block = rig.find(intArg(args, "node"));
    if (block == nullptr || !gear::zoneAccepts(rig, stringArg(args, "zone"), block->typeId()))
        return fail("That slot does not take this kind of gear");
    auto before = core.session().captureRig();
    if (!rig.move(block->nodeId, stringArg(args, "zone"), intArg(args, "index", -1)))
        return fail("Cannot move there");
    core.session().recordEdit(std::move(before), {}, "Move gear");
    core.session().rigChanged();
    return ok();
}

json RigCommands::alignDi(const json& args)
{
    auto& rig = core.session().rig();
    const double ms = measureDiAlignment(core.session(), core.sampleRate());
    if (ms <= -2.0)
        return fail("Couldn't measure: the rig is still loading. Try again in a moment");
    if (ms < 0.0)
        return fail("Couldn't measure: the DI or the amp path is silent");
    core.session().beginEdit({}, "Auto-align DI");
    rig.mixer()->params().set("di.delay", static_cast<float>(ms));
    return ok({{"delay", ms}});
}

void RigCommands::linkCab(const std::string& zone, const std::string& ampType)
{
    static const std::string suffix = ".amp";
    if (!core.session().cabLink() || zone.size() <= suffix.size() ||
        zone.compare(zone.size() - suffix.size(), suffix.size(), suffix) != 0)
        return;
    std::string wanted;
    for (const auto& amp : gear::ampModels())
        if (ampType == amp.type)
            wanted = amp.defaultCab;
    if (wanted.empty())
        return; // a capture: it may carry its own cab
    auto& rig = core.session().rig();
    const auto cabZone = zone.substr(0, zone.size() - suffix.size()) + ".cab";
    const auto& cabs = rig.zone(cabZone);
    if (cabs.empty())
    {
        if (auto cab = core.session().createBlock(wanted))
            rig.insert(cabZone, 0, cab);
        return;
    }
    // Only a built-in cab is swapped; a loaded IR is the player's choice.
    const auto& current = *cabs.front();
    if (current.typeId() == wanted || current.typeId().rfind("cab.", 0) != 0)
        return;
    if (auto cab = core.session().createBlock(wanted))
    {
        cab->setBypassed(current.isBypassed());
        cab->bypassMix = current.bypassMix;
        rig.replace(cabZone, 0, cab);
    }
}

void RigCommands::checkCaptureCab()
{
    if (cabCheckNode < 0)
        return;
    auto& rig = core.session().rig();
    auto* amp = dynamic_cast<gear::NamAmpBlock*>(rig.find(cabCheckNode).get());
    if (amp == nullptr || amp->status() == gear::LoadStatus::Failed || amp->status() == gear::LoadStatus::Empty)
    {
        cabCheckNode = -1;
        return;
    }
    if (amp->status() != gear::LoadStatus::Ready)
        return;
    const auto zone = rig.locate(cabCheckNode).first;
    cabCheckNode = -1;
    const auto info = amp->modelInfo();
    const auto suffix = std::string(".amp");
    if (!info || juce::String(info->gearType).toLowerCase().contains("cab") == false || zone.size() <= suffix.size() ||
        zone.compare(zone.size() - suffix.size(), suffix.size(), suffix) != 0)
        return;
    // No new undo step: it belongs to the load.
    for (const auto& cab : rig.zone(zone.substr(0, zone.size() - suffix.size()) + ".cab"))
        cab->setBypassed(true);
}

} // namespace openrig
