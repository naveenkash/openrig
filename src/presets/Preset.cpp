#include "presets/Preset.h"

namespace openrig::presets {

namespace {
std::vector<std::string> strings(const nlohmann::json& j)
{
    std::vector<std::string> out;
    if (j.is_array())
        for (const auto& v : j)
            if (v.is_string() && !v.get<std::string>().empty())
                out.push_back(v.get<std::string>());
    return out;
}
} // namespace

const std::vector<std::string>& instrumentTags()
{
    static const std::vector<std::string> tags{"Guitar", "Bass"};
    return tags;
}

const std::vector<std::string>& styleTags()
{
    static const std::vector<std::string> tags{"Rock", "Blues", "Metal", "Pop", "Funk", "Country",
                                               "Jazz", "Indie", "Ambient", "Punk", "Fusion"};
    return tags;
}

const std::vector<std::string>& characterTags()
{
    static const std::vector<std::string> tags{"Clean", "Crunch", "Overdrive", "High Gain", "Lead",
                                               "Rhythm", "Ambient", "Modulated", "Vintage", "Modern"};
    return tags;
}

nlohmann::json infoToJson(const PresetInfo& info)
{
    nlohmann::json j;
    j["name"] = info.name;
    j["author"] = info.author;
    j["description"] = info.description;
    j["tags"] = {{"instrument", info.instrument},
                 {"style", info.styles},
                 {"character", info.characters},
                 {"other", info.tags}};
    if (info.tempo > 0.0)
        j["tempo"] = info.tempo;
    return j;
}

PresetInfo infoFromJson(const nlohmann::json& j)
{
    PresetInfo info;
    if (!j.is_object())
        return info;
    info.name = j.value("name", std::string());
    info.author = j.value("author", std::string());
    info.description = j.value("description", std::string());
    if (auto t = j.find("tags"); t != j.end() && t->is_object())
    {
        info.instrument = t->value("instrument", std::string());
        info.styles = strings(t->value("style", nlohmann::json::array()));
        info.characters = strings(t->value("character", nlohmann::json::array()));
        info.tags = strings(t->value("other", nlohmann::json::array()));
    }
    if (auto t = j.find("tempo"); t != j.end() && t->is_number() && t->get<double>() > 0.0)
        info.tempo = t->get<double>();
    return info;
}

nlohmann::json makePreset(const PresetInfo& info, nlohmann::json rig)
{
    nlohmann::json j;
    j["format"] = kPresetFormat;
    j["schemaVersion"] = kSchemaVersion;
    j.update(infoToJson(info));
    j["rig"] = std::move(rig);
    return j;
}

bool parsePreset(const nlohmann::json& j, PresetInfo& info, nlohmann::json& rig, std::string& error)
{
    if (!j.is_object())
    {
        error = "Not an OpenRig preset";
        return false;
    }
    // A bare rig document (an exported plugin state, or a hand-written file).
    if (!j.contains("format") && j.contains("zones"))
    {
        info = PresetInfo{};
        rig = j;
        return true;
    }
    if (j.value("format", std::string()) != kPresetFormat)
    {
        error = "Not an OpenRig preset";
        return false;
    }
    const int version = j.value("schemaVersion", 0);
    if (version < 1)
    {
        error = "This preset has no schema version";
        return false;
    }
    if (version > kSchemaVersion)
    {
        error = "This preset was saved by a newer version of OpenRig";
        return false;
    }
    // Migrations from older schema versions go here, one step at a time.
    auto r = j.find("rig");
    if (r == j.end() || !r->is_object() || !r->contains("zones"))
    {
        error = "The preset has no rig";
        return false;
    }
    info = infoFromJson(j);
    rig = *r;
    return true;
}

} // namespace openrig::presets
