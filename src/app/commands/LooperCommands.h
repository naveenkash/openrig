#pragma once

#include "app/commands/Command.h"

namespace openrig {

// The looper (F21).
class LooperCommands
{
public:
    LooperCommands(CommandContext& context, CommandTable& table);
    LooperCommands(const LooperCommands&) = delete;
    LooperCommands& operator=(const LooperCommands&) = delete;

    nlohmann::json state();

private:
    nlohmann::json enable(const nlohmann::json& args);
    nlohmann::json transport(const nlohmann::json& args);
    nlohmann::json set(const nlohmann::json& args);
    nlohmann::json exportLoop(const nlohmann::json& args);
    void apply(const nlohmann::json& saved);

    CommandContext& ctx;
    OpenRigProcessor& processor;
};

} // namespace openrig
