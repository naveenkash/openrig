#pragma once

#include "app/commands/Command.h"

#include <juce_core/juce_core.h>

#include <map>
#include <optional>
#include <vector>

namespace openrig {

// The recorder (F22). Everything but enabling it needs it to be on.
class RecorderCommands
{
public:
    RecorderCommands(CommandContext& context, CommandTable& table);
    RecorderCommands(const RecorderCommands&) = delete;
    RecorderCommands& operator=(const RecorderCommands&) = delete;

    // The "recorder" event, if anything in it changed since it was last sent.
    std::optional<nlohmann::json> changed();
    nlohmann::json meters();

private:
    nlohmann::json enable(const nlohmann::json& args);
    // "Keep that!": what was just played, as a take. It switches the recorder on.
    nlohmann::json keep(const nlohmann::json& args);
    nlohmann::json setView(const nlohmann::json& args);
    nlohmann::json transport(const nlohmann::json& args);
    nlohmann::json set(const nlohmann::json& args);
    nlohmann::json setTrack(const nlohmann::json& args);
    nlohmann::json select(const nlohmann::json& args);
    nlohmann::json edit(const nlohmann::json& args);
    nlohmann::json peaks(const nlohmann::json& args);
    nlohmann::json newProject(const nlohmann::json& args);
    nlohmann::json open(const nlohmann::json& args);
    nlohmann::json save(const nlohmann::json& args);
    nlohmann::json importFile(const nlohmann::json& args);
    nlohmann::json uploadBegin(const nlohmann::json& args);
    nlohmann::json uploadChunk(const nlohmann::json& args);
    nlohmann::json uploadEnd(const nlohmann::json& args);
    nlohmann::json bounce(const nlohmann::json& args);
    nlohmann::json undo(const nlohmann::json& args);
    nlohmann::json redo(const nlohmann::json& args);
    // One clip edit; `extra` takes the ids of the clips it made.
    bool applyEdit(const std::string& op, const std::vector<std::uint32_t>& ids, const nlohmann::json& args,
                   nlohmann::json& extra);
    nlohmann::json project() const;
    void rememberProject();

    CommandContext& ctx;
    AppCore& core;
    int sentRevision = -1;
    // Files dropped on the UI arrive in pieces.
    std::map<std::string, juce::File> uploads;
    int uploadCount = 0;
};

} // namespace openrig
