#pragma once

#include "presets/Preset.h"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace openrig::presets {

// What an import from another program's preset file did, line by line, and
// the preset it made. Shared by the importers (NgrrImport, At5pImport) and
// shown once by the UI after the import.

struct ImportLine
{
    enum class Kind
    {
        Carried,     // taken from the file as it is (an embedded IR, mixer levels)
        Substituted, // replaced by OpenRig's nearest gear
        Skipped,     // OpenRig has nothing like it, or no room for it
        Note
    };
    Kind kind = Kind::Note;
    std::string source; // the component's name in the file ("" for a note)
    std::string text;
};

struct ImportReport
{
    std::string name; // the preset's name ("" means there is no report)
    std::vector<ImportLine> lines;

    nlohmann::json toJson() const
    {
        nlohmann::json j{{"name", name}, {"lines", nlohmann::json::array()}};
        for (const auto& l : lines)
        {
            const char* kind = l.kind == ImportLine::Kind::Carried       ? "carried"
                               : l.kind == ImportLine::Kind::Substituted ? "substituted"
                               : l.kind == ImportLine::Kind::Skipped     ? "skipped"
                                                                         : "note";
            j["lines"].push_back({{"kind", kind}, {"source", l.source}, {"text", l.text}});
        }
        return j;
    }
};

struct ImportedPreset
{
    PresetInfo info;
    nlohmann::json rig;
    ImportReport report;
};

} // namespace openrig::presets
