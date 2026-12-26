#pragma once

#include "app/commands/Command.h"

namespace openrig {

// The app around the rig: preferences, the audio device, the tuner, the scope, the tempo.
class AppCommands
{
public:
    AppCommands(CommandContext& context, CommandTable& table);
    AppCommands(const AppCommands&) = delete;
    AppCommands& operator=(const AppCommands&) = delete;

    nlohmann::json tuner() const;
    nlohmann::json scope();

private:
    nlohmann::json getSettings(const nlohmann::json& args);
    nlohmann::json setSetting(const nlohmann::json& args);
    nlohmann::json audio(const std::string& command, const nlohmann::json& args);
    nlohmann::json setTunerView(const nlohmann::json& args);
    nlohmann::json getTunerSettings(const nlohmann::json& args);
    nlohmann::json setTunerSettings(const nlohmann::json& args);
    nlohmann::json setScope(const nlohmann::json& args);
    nlohmann::json setTempo(const nlohmann::json& args);
    nlohmann::json tapTempo(const nlohmann::json& args);

    CommandContext& ctx;
    AppCore& core;
    bool scopeSpectrum = false;
    double scopeMs = 25.0;
};

} // namespace openrig
