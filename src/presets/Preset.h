#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace openrig::presets {

// The preset file format (F11), version 1:
//
//   {
//     "format": "openrig-preset", "schemaVersion": 1,
//     "name": "...", "author": "...", "description": "...",
//     "tags": { "instrument": "Guitar", "style": [...], "character": [...], "other": [...] },
//     "tempo": 120,              // optional, BPM for tempo-synced effects
//     "rig": { "chainType": ..., "zones": { zoneId: [block...] } }
//   }
//
// Blocks are saved by presets::saveBlock: gear type, node id, bypass,
// parameter values by stable ID, and file references (path + SHA-256).
inline constexpr const char* kPresetFormat = "openrig-preset";
inline constexpr int kSchemaVersion = 1;

struct PresetInfo
{
    std::string name;
    std::string author;
    std::string description;
    std::string instrument;              // "Guitar", "Bass" or empty
    std::vector<std::string> styles;     // genres: Rock, Blues, Metal...
    std::vector<std::string> characters; // Clean, Crunch, High Gain, Ambient...
    std::vector<std::string> tags;       // anything else
    double tempo = 0.0;                  // 0: not stored

    bool operator==(const PresetInfo&) const = default;
};

// The tag vocabulary offered by the UI. Files may use other values.
const std::vector<std::string>& instrumentTags();
const std::vector<std::string>& styleTags();
const std::vector<std::string>& characterTags();

nlohmann::json infoToJson(const PresetInfo& info);
PresetInfo infoFromJson(const nlohmann::json& preset);

// A complete preset document.
nlohmann::json makePreset(const PresetInfo& info, nlohmann::json rig);

// Reads a preset document, upgrading older schema versions. A bare rig
// document ({"chainType", "zones"}) is accepted too, as an untitled preset.
// Returns false with a reason for anything else, including presets from a
// newer OpenRig.
bool parsePreset(const nlohmann::json& json, PresetInfo& info, nlohmann::json& rig, std::string& error);

} // namespace openrig::presets
