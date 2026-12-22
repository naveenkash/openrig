#include "app/commands/ModelCommands.h"

#include "app/AppCore.h"
#include "presets/RigState.h"

namespace openrig {

using nlohmann::json;

namespace {

constexpr const char* extension = ".openrigmodel";

// The settings without what belongs to the slot: its id and on/off.
json settingsOf(const engine::Block& block)
{
    auto j = presets::saveBlock(block);
    j.erase("id");
    j.erase("bypass");
    return j;
}

} // namespace

ModelCommands::ModelCommands(CommandContext& context, CommandTable& table) : ctx(context), core(context.core)
{
    table.add("modelPresets", this, &ModelCommands::list);
    table.add("modelPresetDelete", this, &ModelCommands::remove);
    table.add("copyNode", this, &ModelCommands::copy);
    table.add("pasteNode", this, &ModelCommands::paste);
    table.add("modelPresetSave", this, &ModelCommands::save);
    table.add("modelPresetLoad", this, &ModelCommands::load);
}

json ModelCommands::list(const json& args) { return ok({{"presets", presetNames(stringArg(args, "type"))}}); }

json ModelCommands::remove(const json& args)
{
    const auto name = juce::File::createLegalFileName(juce::String(stringArg(args, "name")));
    const auto type = stringArg(args, "type");
    if (name.isEmpty() || !presetDir(type).getChildFile(name + extension).deleteFile())
        return fail("Can't delete that preset");
    return ok({{"presets", presetNames(type)}});
}

json ModelCommands::copy(const json& args)
{
    auto block = core.session().rig().find(intArg(args, "node"));
    if (block == nullptr || block == core.session().rig().mixer())
        return fail("No such block");
    const auto type = block->typeId();
    clipboard = settingsOf(*block);
    return ok({{"type", type}});
}

json ModelCommands::paste(const json& args)
{
    auto block = core.session().rig().find(intArg(args, "node"));
    if (block == nullptr || block == core.session().rig().mixer())
        return fail("No such block");
    const auto type = block->typeId();
    if (!clipboard.is_object() || clipboard.value("type", std::string()) != type)
        return fail("Settings can only be pasted onto the same model");
    core.session().beginEdit({}, "Paste Settings");
    presets::applyBlock(*block, clipboard);
    return ok();
}

json ModelCommands::save(const json& args)
{
    auto block = core.session().rig().find(intArg(args, "node"));
    if (block == nullptr || block == core.session().rig().mixer())
        return fail("No such block");
    const auto type = block->typeId();
    const auto name = juce::File::createLegalFileName(juce::String(stringArg(args, "name")).trim()).substring(0, 60);
    if (name.isEmpty())
        return fail("Give the preset a name");
    const auto dir = presetDir(type);
    if (!dir.createDirectory() ||
        !dir.getChildFile(name + extension).replaceWithText(juce::String(settingsOf(*block).dump(2))))
        return fail("Can't write to " + dir.getFullPathName().toStdString());
    return ok({{"presets", presetNames(type)}});
}

json ModelCommands::load(const json& args)
{
    auto block = core.session().rig().find(intArg(args, "node"));
    if (block == nullptr || block == core.session().rig().mixer())
        return fail("No such block");
    const auto type = block->typeId();
    const auto file = presetDir(type).getChildFile(
        juce::File::createLegalFileName(juce::String(stringArg(args, "name"))) + extension);
    auto saved = json::parse(file.loadFileAsString().toStdString(), nullptr, false);
    if (!saved.is_object() || saved.value("type", std::string()) != type)
        return fail("That preset can't be read");
    saved.erase("bypass");
    core.session().beginEdit({}, "Load Model Preset");
    presets::applyBlock(*block, saved);
    return ok();
}

juce::File ModelCommands::presetDir(const std::string& type) const
{
    return core.session().presetLibrary().userDir().getChildFile("Models").getChildFile(
        juce::File::createLegalFileName(juce::String(type)));
}

json ModelCommands::presetNames(const std::string& type) const
{
    juce::StringArray found;
    for (const auto& f : presetDir(type).findChildFiles(juce::File::findFiles, false, juce::String("*") + extension))
        found.add(f.getFileNameWithoutExtension());
    found.sortNatural();
    auto list = json::array();
    for (const auto& n : found)
        list.push_back(n.toStdString());
    return list;
}

} // namespace openrig
