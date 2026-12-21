#include "app/Settings.h"

namespace openrig {

Settings::Settings(juce::File f) : file(std::move(f)) {}

juce::File Settings::defaultFile()
{
    const auto overrideDir = juce::SystemStats::getEnvironmentVariable("OPENRIG_SETTINGS_DIR", {});
    const auto dir = overrideDir.isNotEmpty()
                         ? juce::File(overrideDir)
                         : juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("OpenRig");
    return dir.getChildFile("settings.json");
}

nlohmann::json Settings::all()
{
    if (file.existsAsFile())
    {
        auto parsed = nlohmann::json::parse(file.loadFileAsString().toStdString(), nullptr, false);
        if (parsed.is_object())
            data = std::move(parsed);
    }
    return data;
}

void Settings::set(const std::string& key, nlohmann::json value)
{
    all();
    data[key] = std::move(value);
    file.getParentDirectory().createDirectory();
    // Write to a temporary file and swap it in, so a crash never leaves a
    // half-written settings file.
    juce::TemporaryFile temp(file);
    if (temp.getFile().replaceWithText(juce::String(data.dump(2)), false, false, "\n"))
        temp.overwriteTargetFileWithTemporary();
}

} // namespace openrig
