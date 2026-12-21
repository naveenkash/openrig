#pragma once

#include "presets/Preset.h"

#include <juce_core/juce_core.h>
#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace openrig::presets {

// Reads a Guitar Rig rack preset (.ngrr) and rebuilds it from OpenRig's own
// gear. This is a translation, not the same sound: the other program's amps
// and effects don't exist here, so each one becomes the nearest kind of gear
// OpenRig has, in the same order. Two things do come across as they are:
// which components are on, and an impulse response stored inside the file,
// which is written out as a .wav and loaded in the IR Loader.
//
// Two layouts are read: the "-in-" container of version 5 and earlier, with
// the rack as zlib-compressed XML, and the nested "hsin" container of
// versions 6 and 7, with the same XML stored as it is. Nothing here comes
// from that program's code or documentation, and no preset of theirs ships
// with OpenRig: users convert their own files.

struct ImportLine
{
    enum class Kind
    {
        Carried,     // taken from the file as it is (an embedded IR)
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

    nlohmann::json toJson() const;
};

struct ImportedPreset
{
    PresetInfo info;
    nlohmann::json rig;
    ImportReport report;
};

// The rack's XML out of a .ngrr file's bytes. False with a reason if the
// file isn't in the layout described above.
bool ngrrRackXml(const juce::MemoryBlock& file, juce::String& xml, std::string& error);

// The rack as an OpenRig rig. Impulse responses found in the file are
// written to irFolder (created if needed). Message thread: it reads the gear
// registry for parameter ranges.
bool ngrrToRig(const juce::String& xml, const juce::File& irFolder, ImportedPreset& out, std::string& error);

bool importNgrr(const juce::File& file, const juce::File& irFolder, ImportedPreset& out, std::string& error);

} // namespace openrig::presets
