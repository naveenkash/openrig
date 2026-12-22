#include "app/commands/PresetCommands.h"

#include "app/AppCore.h"
#include "presets/Preset.h"

namespace openrig {

using nlohmann::json;

PresetCommands::PresetCommands(CommandContext& context, CommandTable& table) : ctx(context), core(context.core)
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
    if (!core.session().loadPreset(stringArg(args, "id"), error))
        return fail(error);
    return ok();
}

json PresetCommands::save(const json& args)
{
    auto info = presets::infoFromJson(args.value("info", json::object()));
    // With the tempo coming from presets, they have to carry one.
    if (core.session().tempoFromPreset() && info.tempo <= 0.0)
        info.tempo = core.session().tempo();
    std::string error;
    const auto id = core.session().savePreset(info, args.value("overwrite", false), error);
    if (id.empty())
        return fail(error);
    return ok({{"id", id}});
}

json PresetCommands::remove(const json& args)
{
    const auto id = stringArg(args, "id");
    std::string error;
    if (!core.session().presetLibrary().remove(id, error))
        return fail(error);
    core.session().presetRemoved(id);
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
        const auto id = core.session().presetLibrary().importFile(juce::File(juce::String(path)), error, &report);
        if (!id.empty() && core.session().loadPreset(id, error))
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
    const auto doc = presets::makePreset(core.session().currentPreset().info, core.session().captureRig());
    const auto name = core.session().currentPreset().info.name.empty() ? std::string("OpenRig Preset")
                                                                       : core.session().currentPreset().info.name;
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

json PresetCommands::undo(const json& args) { return core.session().undo() ? ok() : fail("Nothing to undo"); }

json PresetCommands::redo(const json& args) { return core.session().redo() ? ok() : fail("Nothing to redo"); }

json PresetCommands::selectAb(const json& args)
{
    core.session().selectAb(intArg(args, "slot"));
    return ok();
}

json PresetCommands::copyAb(const json& args)
{
    core.session().copyAb();
    return ok();
}

json PresetCommands::library() const
{
    json list = json::array();
    for (const auto& e : core.session().presetLibrary().list())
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
