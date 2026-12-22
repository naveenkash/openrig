#pragma once

#include "app/RigView.h"
#include "app/commands/Command.h"

namespace openrig {

// Building and playing the rig: gear, parameters, files, the chain type.
class RigCommands
{
public:
    RigCommands(CommandContext& context, CommandTable& table, RigView& rigView);
    RigCommands(const RigCommands&) = delete;
    RigCommands& operator=(const RigCommands&) = delete;

    // Call at every poll: a capture the user just loaded that includes a
    // cabinet turns its branch's cab off, once it has been read
    // [the reference app guide p.291].
    void checkCaptureCab();

private:
    nlohmann::json setParam(const nlohmann::json& args);
    nlohmann::json setBypass(const nlohmann::json& args);
    nlohmann::json resetNode(const nlohmann::json& args);
    nlohmann::json setGlobal(const std::string& command, const nlohmann::json& args);
    nlohmann::json loadFile(const std::string& command, const nlohmann::json& args);
    nlohmann::json clearFile(const nlohmann::json& args);
    nlohmann::json setChainType(const nlohmann::json& args);
    nlohmann::json addGear(const nlohmann::json& args);
    nlohmann::json replaceGear(const nlohmann::json& args);
    nlohmann::json removeGear(const nlohmann::json& args);
    nlohmann::json moveGear(const nlohmann::json& args);
    nlohmann::json alignDi(const nlohmann::json& args);
    // Cab link: the cab that goes with an amp just put in `zone`.
    void linkCab(const std::string& zone, const std::string& ampType);

    CommandContext& ctx;
    OpenRigProcessor& processor;
    RigView& view;
    int cabCheckNode = -1;
};

} // namespace openrig
