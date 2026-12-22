#pragma once

#include "app/commands/Command.h"

#include <juce_core/juce_core.h>

namespace openrig {

// One model's settings: copy and paste [the reference app manual 3.10], and its
// presets, kept in Presets/Models/<gear type>/<name>.openrigmodel. The
// extension keeps them out of the rig preset library.
class ModelCommands
{
public:
    ModelCommands(CommandContext& context, CommandTable& table);
    ModelCommands(const ModelCommands&) = delete;
    ModelCommands& operator=(const ModelCommands&) = delete;

private:
    nlohmann::json list(const nlohmann::json& args);
    nlohmann::json remove(const nlohmann::json& args);
    nlohmann::json copy(const nlohmann::json& args);
    nlohmann::json paste(const nlohmann::json& args);
    nlohmann::json save(const nlohmann::json& args);
    nlohmann::json load(const nlohmann::json& args);
    juce::File presetDir(const std::string& type) const;
    nlohmann::json presetNames(const std::string& type) const;

    CommandContext& ctx;
    OpenRigProcessor& processor;
    nlohmann::json clipboard;
};

} // namespace openrig
