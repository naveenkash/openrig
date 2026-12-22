#pragma once

#include "app/commands/Command.h"

namespace openrig {

// Presets, undo, and the A/B slots.
class PresetCommands
{
public:
    PresetCommands(CommandContext& context, CommandTable& table);
    PresetCommands(const PresetCommands&) = delete;
    PresetCommands& operator=(const PresetCommands&) = delete;

private:
    nlohmann::json list(const nlohmann::json& args);
    nlohmann::json load(const nlohmann::json& args);
    nlohmann::json save(const nlohmann::json& args);
    nlohmann::json remove(const nlohmann::json& args);
    nlohmann::json importFile(const nlohmann::json& args);
    nlohmann::json exportFile(const nlohmann::json& args);
    nlohmann::json undo(const nlohmann::json& args);
    nlohmann::json redo(const nlohmann::json& args);
    nlohmann::json selectAb(const nlohmann::json& args);
    nlohmann::json copyAb(const nlohmann::json& args);
    nlohmann::json library() const;

    CommandContext& ctx;
    OpenRigProcessor& processor;
};

} // namespace openrig
