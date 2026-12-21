#pragma once

#include "presets/At5pImport.h"
#include "presets/NgrrImport.h"
#include "presets/Preset.h"

#include <juce_core/juce_core.h>
#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace openrig::presets {

struct PresetEntry
{
    std::string id;                // "factory/<name>" or "user/<relative path>"
    PresetInfo info;
    bool factory = false;
    std::vector<std::string> gear; // gear names, so presets can be searched by gear
};

// Factory presets (compiled into the binary from assets/presets/factory)
// and the user's presets, which are .openrig files (JSON) in
// Documents/OpenRig/Presets, including subfolders. OPENRIG_PRESETS_DIR
// overrides the folder. Message thread.
class PresetLibrary
{
public:
    PresetLibrary() : PresetLibrary(defaultUserDir()) {}
    explicit PresetLibrary(juce::File userFolder);

    static juce::File defaultUserDir();
    static constexpr const char* kExtension = ".openrig";

    juce::File userDir() const { return folder; }

    // Factory presets first, then the user's, each sorted by name. Rescans
    // the user folder, so presets added outside OpenRig appear.
    std::vector<PresetEntry> list();

    bool read(const std::string& id, PresetInfo& info, nlohmann::json& rig, std::string& error);

    // Saves a user preset. With overwriteId naming a user preset, that file
    // is replaced (and renamed if the name changed); otherwise a new file is
    // made, with a number added if the name is taken. Returns the new id, or
    // "" with an error.
    std::string save(const PresetInfo& info, const nlohmann::json& rig, const std::string& overwriteId,
                     std::string& error);

    // Deletes a user preset file. Factory presets can't be removed.
    bool remove(const std::string& id, std::string& error);

    // Copies a preset file into the user folder. Returns its id. A .ngrr
    // or .at5p file (another program's preset) is translated to OpenRig's gear first:
    // `report` then says what became what, and any impulse response in the
    // file is saved in the IRs/Imported folder beside the presets.
    std::string importFile(const juce::File& file, std::string& error, ImportReport* report = nullptr);
    juce::File importedIrDir() const { return folder.getSiblingFile("IRs").getChildFile("Imported"); }
    // Writes a preset (any id) to a file chosen by the user.
    bool exportTo(const std::string& id, const juce::File& file, std::string& error);

private:
    juce::File fileFor(const std::string& id) const;
    std::string idFor(const juce::File& file) const;

    juce::File folder;
};

} // namespace openrig::presets
