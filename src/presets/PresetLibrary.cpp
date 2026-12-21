#include "presets/PresetLibrary.h"

#include "gear/Registry.h"

#include <OpenRigPresetData.h>

#include <algorithm>

namespace openrig::presets {

namespace {
constexpr const char* kFactory = "factory/";
constexpr const char* kUser = "user/";

bool startsWith(const std::string& s, const char* prefix)
{
    return s.rfind(prefix, 0) == 0;
}

// Names of the gear in a rig, for searching presets by gear.
std::vector<std::string> gearNames(const nlohmann::json& rig)
{
    std::vector<std::string> out;
    if (auto zones = rig.find("zones"); zones != rig.end() && zones->is_object())
        for (const auto& [zone, list] : zones->items())
            if (list.is_array())
                for (const auto& b : list)
                    if (const auto* info = gear::Registry::instance().find(b.value("type", std::string())))
                        if (std::find(out.begin(), out.end(), info->name) == out.end())
                            out.push_back(info->name);
    return out;
}

struct Factory
{
    std::string id;
    nlohmann::json json;
};

// Parsed once: the factory set never changes while running.
const std::vector<Factory>& factoryPresets()
{
    static const std::vector<Factory> all = [] {
        std::vector<Factory> out;
        for (int i = 0; i < OpenRigPresetData::namedResourceListSize; ++i)
        {
            int size = 0;
            const char* data = OpenRigPresetData::getNamedResource(OpenRigPresetData::namedResourceList[i], size);
            if (data == nullptr || size <= 0)
                continue;
            auto json = nlohmann::json::parse(data, data + size, nullptr, false);
            if (json.is_discarded())
                continue;
            const juce::String file(OpenRigPresetData::getNamedResourceOriginalFilename(
                OpenRigPresetData::namedResourceList[i]));
            out.push_back({kFactory + file.upToLastOccurrenceOf(".", false, false).toStdString(), std::move(json)});
        }
        return out;
    }();
    return all;
}

nlohmann::json readJsonFile(const juce::File& file, std::string& error)
{
    if (!file.existsAsFile())
    {
        error = "The preset file is missing";
        return {};
    }
    auto json = nlohmann::json::parse(file.loadFileAsString().toStdString(), nullptr, false);
    if (json.is_discarded())
    {
        error = "The preset file is damaged (not valid JSON)";
        return {};
    }
    return json;
}

bool byName(const PresetEntry& a, const PresetEntry& b)
{
    return juce::String(a.info.name).compareNatural(juce::String(b.info.name)) < 0;
}
} // namespace

PresetLibrary::PresetLibrary(juce::File userFolder) : folder(std::move(userFolder)) {}

juce::File PresetLibrary::defaultUserDir()
{
    const auto overrideDir = juce::SystemStats::getEnvironmentVariable("OPENRIG_PRESETS_DIR", {});
    if (overrideDir.isNotEmpty())
        return juce::File(overrideDir);
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("OpenRig/Presets");
}

std::vector<PresetEntry> PresetLibrary::list()
{
    std::vector<PresetEntry> factory, user;
    for (const auto& f : factoryPresets())
    {
        PresetEntry e;
        nlohmann::json rig;
        std::string error;
        if (!parsePreset(f.json, e.info, rig, error))
            continue;
        e.id = f.id;
        e.factory = true;
        e.gear = gearNames(rig);
        factory.push_back(std::move(e));
    }
    if (folder.isDirectory())
        for (const auto& entry :
             juce::RangedDirectoryIterator(folder, true, juce::String("*") + kExtension, juce::File::findFiles))
        {
            std::string error;
            const auto json = readJsonFile(entry.getFile(), error);
            PresetEntry e;
            nlohmann::json rig;
            if (!parsePreset(json, e.info, rig, error))
                continue;
            if (e.info.name.empty())
                e.info.name = entry.getFile().getFileNameWithoutExtension().toStdString();
            e.id = idFor(entry.getFile());
            e.gear = gearNames(rig);
            user.push_back(std::move(e));
        }
    std::sort(factory.begin(), factory.end(), byName);
    std::sort(user.begin(), user.end(), byName);
    factory.insert(factory.end(), user.begin(), user.end());
    return factory;
}

bool PresetLibrary::read(const std::string& id, PresetInfo& info, nlohmann::json& rig, std::string& error)
{
    error.clear();
    if (startsWith(id, kFactory))
    {
        for (const auto& f : factoryPresets())
            if (f.id == id)
                return parsePreset(f.json, info, rig, error);
        error = "No such factory preset";
        return false;
    }
    const auto file = fileFor(id);
    if (file == juce::File())
    {
        error = "No such preset";
        return false;
    }
    const auto json = readJsonFile(file, error);
    if (!error.empty() || !parsePreset(json, info, rig, error))
        return false;
    if (info.name.empty())
        info.name = file.getFileNameWithoutExtension().toStdString();
    return true;
}

std::string PresetLibrary::save(const PresetInfo& infoIn, const nlohmann::json& rig, const std::string& overwriteId,
                                std::string& error)
{
    error.clear();
    auto info = infoIn;
    info.name = juce::String(info.name).trim().toStdString();
    if (info.name.empty())
    {
        error = "Give the preset a name";
        return {};
    }
    if (!folder.createDirectory())
    {
        error = "Couldn't create the presets folder";
        return {};
    }
    const auto legal = juce::File::createLegalFileName(juce::String(info.name)).trim();
    const auto existing = startsWith(overwriteId, kUser) ? fileFor(overwriteId) : juce::File();
    const auto dir = existing != juce::File() ? existing.getParentDirectory() : folder;
    auto target = dir.getChildFile(legal + kExtension);
    if (target != existing && target.exists())
    {
        // Don't silently replace a different preset with the same name.
        for (int n = 2; target.exists(); ++n)
            target = dir.getChildFile(legal + " " + juce::String(n) + kExtension);
    }
    juce::TemporaryFile temp(target);
    if (!temp.getFile().replaceWithText(juce::String(makePreset(info, rig).dump(2)), false, false, "\n") ||
        !temp.overwriteTargetFileWithTemporary())
    {
        error = "Couldn't write the preset file";
        return {};
    }
    if (existing != juce::File() && existing != target)
        existing.deleteFile(); // renamed
    return idFor(target);
}

bool PresetLibrary::remove(const std::string& id, std::string& error)
{
    error.clear();
    if (!startsWith(id, kUser))
    {
        error = "Factory presets can't be deleted";
        return false;
    }
    const auto file = fileFor(id);
    if (!file.existsAsFile())
    {
        error = "No such preset";
        return false;
    }
    // The UI asks for confirmation first, as the reference app does.
    if (!file.deleteFile())
    {
        error = "Couldn't delete the preset";
        return false;
    }
    return true;
}

std::string PresetLibrary::importFile(const juce::File& file, std::string& error, ImportReport* report)
{
    error.clear();
    // Another program's preset: rebuilt from OpenRig's gear, with a report.
    const bool ngrr = file.hasFileExtension("ngrr");
    if (ngrr || file.hasFileExtension("at5p"))
    {
        ImportedPreset imported;
        if (!(ngrr ? importNgrr(file, importedIrDir(), imported, error) : importAt5p(file, imported, error)))
            return {};
        const auto id = save(imported.info, imported.rig, {}, error);
        if (!id.empty() && report != nullptr)
            *report = std::move(imported.report);
        return id;
    }
    const auto json = readJsonFile(file, error);
    PresetInfo info;
    nlohmann::json rig;
    if (!error.empty() || !parsePreset(json, info, rig, error))
        return {};
    if (info.name.empty())
        info.name = file.getFileNameWithoutExtension().toStdString();
    return save(info, rig, {}, error);
}

bool PresetLibrary::exportTo(const std::string& id, const juce::File& file, std::string& error)
{
    error.clear();
    PresetInfo info;
    nlohmann::json rig;
    if (!read(id, info, rig, error))
        return false;
    if (!file.replaceWithText(juce::String(makePreset(info, rig).dump(2)), false, false, "\n"))
    {
        error = "Couldn't write the file";
        return false;
    }
    return true;
}

juce::File PresetLibrary::fileFor(const std::string& id) const
{
    if (!startsWith(id, kUser))
        return {};
    const auto relative = juce::String(id.substr(std::char_traits<char>::length(kUser)));
    // Refuse anything that would escape the presets folder.
    if (relative.isEmpty() || relative.contains("..") || juce::File::isAbsolutePath(relative))
        return {};
    return folder.getChildFile(relative + kExtension);
}

std::string PresetLibrary::idFor(const juce::File& file) const
{
    auto relative = file.getRelativePathFrom(folder).replaceCharacter('\\', '/');
    relative = relative.dropLastCharacters(static_cast<int>(std::char_traits<char>::length(kExtension)));
    return kUser + relative.toStdString();
}

} // namespace openrig::presets
