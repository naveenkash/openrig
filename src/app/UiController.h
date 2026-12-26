#pragma once

#include "app/RigView.h"
#include "app/commands/AppCommands.h"
#include "app/commands/Command.h"
#include "app/commands/LiveCommands.h"
#include "app/commands/LooperCommands.h"
#include "app/commands/MidiCommands.h"
#include "app/commands/ModelCommands.h"
#include "app/commands/PresetCommands.h"
#include "app/commands/RecorderCommands.h"
#include "app/commands/RigCommands.h"
#include "app/commands/ToneMatchCommands.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <string>
#include <vector>

namespace openrig {

class AppCore;

// The UI protocol, independent of the web view so it can be tested
// headlessly. The editor forwards every call from JavaScript to handle()
// and sends whatever poll() returns as events. All on the message thread.
//
// Events:
//   "rig"     full snapshot (sent when the rig's structure changes)
//   "values"  changed parameter values, bypass states and block status
//   "meters"  input/output peak levels, the tuner, the scope, MIDI activity
//   "midi"    the MIDI setup (sent when bindings change or learn ends)
//   "toneMatch"  how far a tone match is, and then what it found
class UiController
{
public:
    struct Event
    {
        std::string name;
        nlohmann::json payload;
    };

    using FileChooser = CommandContext::FileChooser;

    explicit UiController(AppCore& core);
    UiController(const UiController&) = delete;
    UiController& operator=(const UiController&) = delete;
    ~UiController();

    void setFileChooser(FileChooser chooser) { context.fileChooser = std::move(chooser); }
    // Puts the app window in or out of full screen (Live Mode).
    void setFullScreenHandler(std::function<void(bool)> handler) { context.fullScreen = std::move(handler); }

    // Runs a command. Returns {"ok": true, ...} or {"ok": false, "error": "..."}.
    nlohmann::json handle(const std::string& command, const nlohmann::json& args);

    // True once the page has loaded and asked for the state; events sent
    // before that would be lost.
    bool isConnected() const noexcept { return connected; }

    // Events to send since the last call. Call at 30 Hz.
    std::vector<Event> poll();

    nlohmann::json snapshot() const { return view.snapshot(); }

private:
    nlohmann::json meters();

    CommandContext context;
    CommandTable commands;
    AppCore& core;
    RigView view{context};
    RigCommands rig{context, commands, view};
    ModelCommands models{context, commands};
    PresetCommands presets{context, commands};
    MidiCommands midi{context, commands};
    LiveCommands live{context, commands};
    LooperCommands looper{context, commands};
    RecorderCommands recorder{context, commands};
    ToneMatchCommands toneMatch{context, commands};
    AppCommands app{context, commands};
    bool connected = false;
};

} // namespace openrig
