#pragma once

#include <juce_core/juce_core.h>
#include <nlohmann/json.hpp>

namespace openrig {

// User preferences shared by every OpenRig instance (favourite gear, browser
// sort order, last tab...), stored as JSON in the user's application data
// folder. Message thread only. OPENRIG_SETTINGS_DIR overrides the folder
// (tests).
class Settings
{
public:
    Settings() : Settings(defaultFile()) {}
    explicit Settings(juce::File file);

    static juce::File defaultFile();

    // Re-reads the file, so changes from other instances are seen.
    nlohmann::json all();
    void set(const std::string& key, nlohmann::json value);

private:
    juce::File file;
    nlohmann::json data = nlohmann::json::object();
};

} // namespace openrig
