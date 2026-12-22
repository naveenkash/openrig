#pragma once

// What every group of UI commands shares: the app they act on, how they
// answer, and the table UiController looks a command up in.

#include "app/Settings.h"
#include "presets/ImportReport.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <string>
#include <unordered_map>

namespace openrig {

class OpenRigProcessor;

struct CommandContext
{
    // Opens a native file chooser; calls back with the chosen path (empty if
    // cancelled). With saveAs set it's a save dialog suggesting that file
    // name; otherwise it opens a file. Supplied by the editor.
    using FileChooser = std::function<void(const std::string& title, const std::string& patterns,
                                           const std::string& saveAs, std::function<void(const std::string&)> done)>;

    explicit CommandContext(OpenRigProcessor& p) : processor(p) {}

    OpenRigProcessor& processor;
    Settings settings;
    FileChooser fileChooser;
    std::function<void(bool)> fullScreen;
    // Error from an asynchronous command (a file dialog), and what an import
    // became: each is shown by the UI once.
    std::string pendingError;
    presets::ImportReport pendingImport;
};

class CommandTable
{
public:
    using Handler = std::function<nlohmann::json(const nlohmann::json& args)>;

    void add(const std::string& name, Handler handler) { handlers.emplace(name, std::move(handler)); }
    template <typename Group>
    void add(const std::string& name, Group* group, nlohmann::json (Group::*command)(const nlohmann::json&))
    {
        add(name, [group, command](const nlohmann::json& args) { return (group->*command)(args); });
    }
    nlohmann::json run(const std::string& name, const nlohmann::json& args) const;

private:
    std::unordered_map<std::string, Handler> handlers;
};

// A command answers {"ok": true, ...} or {"ok": false, "error": "..."}.
nlohmann::json ok(nlohmann::json extra = nlohmann::json::object());
nlohmann::json fail(const std::string& message);

// Arguments come from JavaScript: a missing or mistyped one reads as the fallback.
int intArg(const nlohmann::json& args, const char* key, int fallback = 0);
std::string stringArg(const nlohmann::json& args, const char* key);

} // namespace openrig
