#pragma once

#include "app/commands/Command.h"

#include <optional>

namespace openrig {

// MIDI control (F24): bindings, the program table, learning.
class MidiCommands
{
public:
    MidiCommands(CommandContext& context, CommandTable& table);
    MidiCommands(const MidiCommands&) = delete;
    MidiCommands& operator=(const MidiCommands&) = delete;

    // The "midi" event, if anything in it changed since it was last sent.
    std::optional<nlohmann::json> changed();

private:
    nlohmann::json get(const nlohmann::json& args);
    nlohmann::json set(const nlohmann::json& args);
    nlohmann::json learn(const nlohmann::json& args);
    nlohmann::json cancelLearn(const nlohmann::json& args);
    nlohmann::json state() const;

    CommandContext& ctx;
    OpenRigProcessor& processor;
    int sentRevision = -1;
};

} // namespace openrig
