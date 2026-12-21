#pragma once

// Live Mode (F23): a footswitch controller with four switches and an
// expression pedal, for playing a set hands-free.
//
// The switches work in modes, as on the reference app's own controller:
//   Preset  tap 1-4 loads the bank's presets, hold 1/2 changes bank
//   Stomp   tap 1-4 turns the first four stomps on or off, hold 1/2 steps
//           through the presets
//   Tuner   any tap goes back
//   Tap     any tap taps the tempo, any hold goes back
//   Looper  1 and 2 are the tracks, 3 play/stop, 4 undoes the last track
//           pressed; hold 1/2 undoes that track
// From Preset, Stomp or Looper: hold 3 for the tuner, hold 4 for tap tempo,
// 3+4 switches between Preset and Stomp, 1+2 goes to or leaves the looper.
//
// Holds need switches that send a press and a release. Without them (or
// with holds off) every press is a tap, at once, and modes are changed
// from the screen.

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace openrig::engine {

constexpr int liveSwitches = 4;

// How the controller talks: the "Live controller" profile.
struct LiveProfile
{
    enum class Kind : std::uint8_t
    {
        Cc,     // a control change; 64 and up is a press, below a release
        Program // a program change: a press with no release
    };
    struct Switch
    {
        Kind kind = Kind::Cc;
        int number = 0; // 0-127
        bool operator==(const Switch&) const = default;
    };
    std::array<Switch, liveSwitches> switches{{{Kind::Cc, 80}, {Kind::Cc, 81}, {Kind::Cc, 82}, {Kind::Cc, 83}}};
    int channel = 0;        // 0 = any, else 1-16
    bool momentary = true;  // CC switches send a release; off for latching switches
    bool holds = true;      // hold and two-switch gestures
    int holdMs = 600;
    int expressionCc = 11;  // -1 for none
    int expressionMin = 0;  // the pedal's travel, as calibrated
    int expressionMax = 127;
    std::string expressionTarget = "auto"; // "auto" (the first wah or volume pedal), "wah", "volume" or "off"

    bool gestures() const noexcept { return momentary && holds; }
    nlohmann::json toJson() const;
    static LiveProfile fromJson(const nlohmann::json& j);
    bool operator==(const LiveProfile&) const = default;
};

enum class LiveMode : std::uint8_t
{
    Preset,
    Stomp,
    Tuner,
    Tap,
    Looper
};
const char* liveModeName(LiveMode m) noexcept;
bool liveModeFromName(const std::string& name, LiveMode& out) noexcept;

struct LiveAction
{
    enum class Kind : std::uint8_t
    {
        LoadSlot,      // arg: 0-3 in the current bank
        Bank,          // arg: -1 or +1
        Preset,        // arg: -1 or +1, through the set list
        Stomp,         // arg: 0-3
        Mode,          // arg: the new LiveMode (the controller has switched)
        TapTempo,
        LooperTrack,   // arg: track 0-1
        LooperUndo,    // arg: track 0-1
        LooperPlayStop
    };
    Kind kind = Kind::LoadSlot;
    int arg = 0;
    bool operator==(const LiveAction&) const = default;
};

// Turns presses and releases into actions. Message thread; times in ms.
class LiveController
{
public:
    void configure(bool gestures, double holdMs) noexcept;
    bool gestures() const noexcept { return useGestures; }

    LiveMode mode() const noexcept { return current; }
    // Preset or Stomp: where the tuner, tap tempo and the looper go back to.
    LiveMode baseMode() const noexcept { return base; }
    // A mode chosen on screen. Returns the Mode action, or nothing.
    std::vector<LiveAction> setMode(LiveMode m);

    std::vector<LiveAction> press(int sw, double ms);
    std::vector<LiveAction> release(int sw, double ms);
    // A switch that only ever sends presses (a program change).
    std::vector<LiveAction> tap(int sw);
    // Call regularly: holds fire from here.
    std::vector<LiveAction> tick(double ms);

    bool isDown(int sw) const noexcept { return sw >= 0 && sw < liveSwitches && state[static_cast<std::size_t>(sw)].down; }
    void releaseAll() noexcept;

private:
    struct Switch
    {
        bool down = false;
        bool used = false;    // a hold or combo took it: the release does nothing
        bool checked = false; // held long enough, with nothing to do
        double since = 0.0;
    };
    std::vector<LiveAction> hold(int sw);
    std::vector<LiveAction> combo(int pair); // 0: 1+2, 1: 3+4
    std::vector<LiveAction> enter(LiveMode m);

    std::array<Switch, liveSwitches> state{};
    LiveMode current = LiveMode::Preset;
    LiveMode base = LiveMode::Preset;
    int lastLooperTrack = 0;
    bool useGestures = true;
    double holdTime = 600.0;
};

} // namespace openrig::engine
