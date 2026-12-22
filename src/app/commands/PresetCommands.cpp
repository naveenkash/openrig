#include "app/commands/PresetCommands.h"

#include "plugin/PluginProcessor.h"
#include "presets/Preset.h"

namespace openrig {

using nlohmann::json;

PresetCommands::PresetCommands(CommandContext& context, CommandTable& table)
    : ctx(context), processor(context.processor)
{
    table.add("listPresets", this, &PresetCommands::list);
    table.add("loadPreset", this, &PresetCommands::load);
    table.add("savePreset", this, &PresetCommands::save);
    table.add("deletePreset", this, &PresetCommands::remove);
    table.add("importPreset", this, &PresetCommands::importFile);
    table.add("exportPreset", this, &PresetCommands::exportFile);
    table.add("undo", this, &PresetCommands::undo);
    table.add("redo", this, &PresetCommands::redo);
    table.add("selectAb", this, &PresetCommands::selectAb);
    table.add("copyAb", this, &PresetCommands::copyAb);
}

json PresetCommands::list(const json& args)
{
    return ok({{"presets", library()},
               {"vocabulary",
                {{"instrument", presets::instrumentTags()},
                 {"style", presets::styleTags()},
                 {"character", presets::characterTags()}}}});
}

json PresetCommands::load(const json& args)
{
    std::string error;
    if (!processor.loadPreset(stringArg(args, "id"), error))
        return fail(error);
    return ok();
}

json PresetCommands::save(const json& args)
{
    auto info = presets::infoFromJson(args.value("info", json::object()));
    // With the tempo coming from presets, they have to carry one.
    if (processor.tempoFromPreset() && info.tempo <= 0.0)
        info.tempo = processor.appTempo();
    std::string error;
    const auto id = processor.savePreset(info, args.value("overwrite", false), error);
    if (id.empty())
        return fail(error);
    return ok({{"id", id}});
}

json PresetCommands::remove(const json& args)
{
    const auto id = stringArg(args, "id");
    std::string error;
    if (!processor.presetLibrary().remove(id, error))
        return fail(error);
    processor.presetRemoved(id);
    return ok();
}

json PresetCommands::importFile(const json& args)
{
    if (!ctx.fileChooser)
        return fail("No file chooser available");
    ctx.fileChooser("Import a preset", "*.openrig;*.json;*.ngrr;*.at5p", {}, [this](const std::string& path) {
        if (path.empty())
            return;
        std::string error;
        presets::ImportReport report;
        const auto id = processor.presetLibrary().importFile(juce::File(juce::String(path)), error, &report);
        if (!id.empty() && processor.loadPreset(id, error))
            ctx.pendingImport = std::move(report);
        ctx.pendingError = error;
    });
    return ok();
}

json PresetCommands::exportFile(const json& args)
{
    if (!ctx.fileChooser)
        return fail("No file chooser available");
    // Export what's playing, including unsaved changes.
    const auto doc = presets::makePreset(processor.currentPreset().info, processor.captureRig());
    const auto name = processor.currentPreset().info.name.empty() ? std::string("OpenRig Preset")
                                                                  : processor.currentPreset().info.name;
    ctx.fileChooser(
        "Export preset", "*.openrig", name + presets::PresetLibrary::kExtension, [this, doc](const std::string& path) {
            if (path.empty())
                return;
            auto file = juce::File(juce::String(path));
            if (!file.hasFileExtension(presets::PresetLibrary::kExtension))
                file = file.withFileExtension(presets::PresetLibrary::kExtension);
            if (!file.replaceWithText(juce::String(doc.dump(2)), false, false, "\n"))
                ctx.pendingError = "Couldn't write the file";
        });
    return ok();
}

json PresetCommands::undo(const json& args) { return processor.undo() ? ok() : fail("Nothing to undo"); }

json PresetCommands::redo(const json& args) { return processor.redo() ? ok() : fail("Nothing to redo"); }

json PresetCommands::selectAb(const json& args)
{
    processor.selectAb(intArg(args, "slot"));
    return ok();
}

json PresetCommands::copyAb(const json& args)
{
    processor.copyAb();
    return ok();
}

json PresetCommands::library() const
{
    json list = json::array();
    for (const auto& e : processor.presetLibrary().list())
    {
        auto j = presets::infoToJson(e.info);
        j["id"] = e.id;
        j["factory"] = e.factory;
        j["gear"] = e.gear;
        list.push_back(std::move(j));
    }
    return list;
}

} // namespace openrig
