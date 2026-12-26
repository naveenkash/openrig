#pragma once

#include "app/ToneMatching.h"
#include "app/commands/Command.h"

#include <optional>

namespace openrig {

// Song tone match: a rig that sounds like a recording of a guitar.
class ToneMatchCommands
{
public:
    ToneMatchCommands(CommandContext& context, CommandTable& table);
    ToneMatchCommands(const ToneMatchCommands&) = delete;
    ToneMatchCommands& operator=(const ToneMatchCommands&) = delete;

    // The "toneMatch" event while there is news of one. A finished match is
    // put on the rig here, as one undo step.
    std::optional<nlohmann::json> changed();

private:
    nlohmann::json open(const nlohmann::json& args);
    nlohmann::json start(const nlohmann::json& args);
    nlohmann::json cancel(const nlohmann::json& args);
    nlohmann::json finish();

    CommandContext& ctx;
    AppCore& core;
    ToneMatching matching;
    std::string recordingName;
};

} // namespace openrig
