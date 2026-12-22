#pragma once

#include "app/commands/Command.h"

#include <optional>

namespace openrig {

// Live Mode (F23).
class LiveCommands
{
public:
    LiveCommands(CommandContext& context, CommandTable& table);
    LiveCommands(const LiveCommands&) = delete;
    LiveCommands& operator=(const LiveCommands&) = delete;

    // The "live" event, if anything in it changed since it was last sent.
    std::optional<nlohmann::json> changed();
    nlohmann::json meters() const;

private:
    nlohmann::json setFullScreen(const nlohmann::json& args);
    nlohmann::json setView(const nlohmann::json& args);
    nlohmann::json act(const nlohmann::json& args);
    // The set list is the MIDI program change table.
    nlohmann::json assign(const nlohmann::json& args);
    void fillSetList();
    nlohmann::json state() const;

    CommandContext& ctx;
    OpenRigProcessor& processor;
    nlohmann::json sent;
};

} // namespace openrig
