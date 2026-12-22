#pragma once

#include "gear/Registry.h"
#include "presets/Preset.h"

#include <nlohmann/json.hpp>

#include <string>
#include <utility>
#include <vector>

namespace openrig::presets {

// What an import from another program's preset file did, line by line, and
// the preset it made. Shared by the importers (NgrrImport, At5pImport) and
// shown once by the UI after the import.

struct ImportLine
{
    enum class Kind {
        Carried,     // taken from the file as it is (an embedded IR, mixer levels)
        Substituted, // replaced by OpenRig's nearest gear
        Skipped,     // OpenRig has nothing like it, or no room for it
        Note
    };
    Kind kind = Kind::Note;
    std::string source; // the component's name in the file ("" for a note)
    std::string text;   // the whole line as one sentence

    // The same line in parts, so the window can set the file's side beside
    // OpenRig's. Any of them may be empty.
    std::string target;               // the OpenRig gear it became ("" if it was left out)
    std::string where;                // which path it is on ("Path A"), when there is more than one
    std::string detail;               // why it was left out, or what kind of match it is
    std::vector<std::string> carried; // settings taken from the file
    std::vector<std::string> missed;  // settings that have no place here
    bool off = false;                 // switched off in the file, and so here

    ImportLine() = default;
    ImportLine(Kind k, std::string from, std::string sentence)
        : kind(k), source(std::move(from)), text(std::move(sentence))
    {}

    ImportLine& to(std::string gear, std::string note = {})
    {
        target = std::move(gear);
        detail = std::move(note);
        return *this;
    }
    ImportLine& settings(std::vector<std::string> taken, std::vector<std::string> left = {})
    {
        carried = std::move(taken);
        missed = std::move(left);
        return *this;
    }
    // "Path A: " as the sentences have it.
    ImportLine& on(const std::string& label, bool isOff = false)
    {
        where = label.size() > 2 ? label.substr(0, label.size() - 2) : std::string();
        off = isOff;
        return *this;
    }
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
            const char* kind =
                l.kind == ImportLine::Kind::Carried       ? "carried"
                : l.kind == ImportLine::Kind::Substituted ? "substituted"
                : l.kind == ImportLine::Kind::Skipped
                    ? "skipped"
                    : "note";
            j["lines"].push_back(
                {{"kind", kind},
                 {"source", l.source},
                 {"text", l.text},
                 {"target", l.target},
                 {"where", l.where},
                 {"detail", l.detail},
                 {"carried", l.carried},
                 {"missed", l.missed},
                 {"off", l.off}});
        }
        return j;
    }
};

// Words the reports share: a gear's name from its type, and a list of names.
inline std::string gearName(const std::string& type)
{
    const auto* info = gear::Registry::instance().find(type);
    return info == nullptr ? type : info->name;
}

inline std::string joined(const std::vector<std::string>& names)
{
    std::string out;
    for (std::size_t i = 0; i < names.size(); ++i)
        out += (i == 0 ? "" : ", ") + names[i];
    return out;
}

struct ImportedPreset
{
    PresetInfo info;
    nlohmann::json rig;
    ImportReport report;
};

} // namespace openrig::presets
