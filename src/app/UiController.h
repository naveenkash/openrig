#pragma once

#include "app/Settings.h"

#include "engine/Block.h"
#include "gear/Registry.h"
#include "presets/NgrrImport.h"

#include <nlohmann/json.hpp>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace openrig {

class OpenRigProcessor;

// The UI protocol, independent of the web view so it can be tested
// headlessly. The editor forwards every call from JavaScript to handle()
// and sends whatever poll() returns as events. All on the message thread.
//
// Events:
//   "rig"     full snapshot (sent when the rig's structure changes)
//   "values"  changed parameter values, bypass states and block status
//   "meters"  input/output peak levels, the tuner, MIDI activity
//   "midi"    the MIDI setup (sent when bindings change or learn ends)
class UiController
{
public:
    struct Event
    {
        std::string name;
        nlohmann::json payload;
    };

    // Opens a native file chooser; calls back with the chosen path (empty if
    // cancelled). With saveAs set it's a save dialog suggesting that file
    // name; otherwise it opens a file. Supplied by the editor.
    using FileChooser = std::function<void(const std::string& title, const std::string& patterns,
                                           const std::string& saveAs, std::function<void(const std::string&)> done)>;

    explicit UiController(OpenRigProcessor& processor);
    ~UiController();

    void setFileChooser(FileChooser chooser) { fileChooser = std::move(chooser); }
    // Puts the app window in or out of full screen (Live Mode).
    void setFullScreenHandler(std::function<void(bool)> handler) { fullScreen = std::move(handler); }

    // Runs a command. Returns {"ok": true, ...} or {"ok": false, "error": "..."}.
    nlohmann::json handle(const std::string& command, const nlohmann::json& args);

    // True once the page has loaded and asked for the state; events sent
    // before that would be lost.
    bool isConnected() const noexcept { return connected; }

    // Events to send since the last call. Call at 30 Hz.
    std::vector<Event> poll();

    nlohmann::json snapshot() const;
    // Every gear model with its parameter specs (computed once).
    static nlohmann::json gearCatalog();

private:
    static nlohmann::json describeGear(const gear::GearInfo& info, engine::Services services);
    nlohmann::json nodeJson(int nodeId) const;
    nlohmann::json valuesJson() const;
    // Preset name, A/B and undo state, sent with the rig and value updates.
    nlohmann::json sessionJson() const;
    nlohmann::json presetList();
    nlohmann::json tunerJson();
    nlohmann::json midiJson() const;
    nlohmann::json looperJson();
    nlohmann::json recorderJson();
    nlohmann::json liveJson();
    nlohmann::json handleLive(const std::string& command, const nlohmann::json& args);
    nlohmann::json sentLive;
    nlohmann::json recorderStatus();
    nlohmann::json handleRecorder(const std::string& command, const nlohmann::json& args);
    void rememberProject();
    void applyLooperSettings(const nlohmann::json& j);
    static void diff(const nlohmann::json& before, const nlohmann::json& after, nlohmann::json& out);

    OpenRigProcessor& processor;
    FileChooser fileChooser;
    // Copy/paste of one model's settings [the reference app manual 3.10].
    nlohmann::json nodeClipboard;
    // A capture the user just loaded: once it's read, a capture that
    // includes a cabinet turns its branch's cab off [the reference app guide p.291].
    int cabCheckNode = -1;
    // Cab link: the cab that goes with an amp just put in `zone`.
    void linkCab(const std::string& zone, const std::string& ampType);
    void checkCaptureCab();
    nlohmann::json handleModel(const std::string& command, const nlohmann::json& args);
    juce::File modelPresetDir(const std::string& type) const;
    std::function<void(bool)> fullScreen;
    // Error from an asynchronous command (a file dialog), shown by the UI.
    std::string pendingError;
    presets::ImportReport pendingImport;
    Settings settings;
    bool connected = false;
    int sentRevision = -1;
    int sentMidiRevision = -1;
    int sentRecorderRevision = -1;
    // Files dropped on the UI arrive in pieces.
    std::map<std::string, juce::File> uploads;
    int uploadCount = 0;
    nlohmann::json lastValues;
};

} // namespace openrig
