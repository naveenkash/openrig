#pragma once

#include "app/LooperControl.h"
#include "app/MidiControl.h"
#include "engine/Live.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace openrig {

// Live Mode (F23), standalone app. Message thread. The profile is the MIDI
// setup's `live`; the bank of 4 presets is a row of the program change table,
// which is the set list.
class LiveControl
{
public:
    LiveControl(RigSession& s, MidiControl& m, LooperControl& l, juce::AudioProcessorValueTreeState& p)
        : session(s), midi(m), looper(l), parameters(p)
    {}

    void setActive(bool on);
    bool active() const noexcept { return liveOn; }
    engine::LiveController& controller() noexcept { return live; }
    int bank() const noexcept { return liveBankIndex; }
    int banks() const noexcept; // banks up to the last one with a preset
    // The stomps on switches 1-4: the first four blocks of the stomp zones.
    std::vector<std::shared_ptr<engine::Block>> stomps() const;
    // The program numbers in set-list order that hold a preset.
    std::vector<int> setList() const;

    void apply(const std::vector<engine::LiveAction>& actions);
    void setMode(engine::LiveMode m) { apply(live.setMode(m)); }

    // The expression pedal's last raw CC value, or -1 before it moves.
    int expression() const noexcept { return liveExpressionValue; }
    // Learn a switch (0-3) or the expression pedal (4) from the next
    // message; -1 cancels.
    void startLearn(int what);
    int learning() const noexcept { return liveLearnTarget; }
    // Calibration: sweep the pedal heel to toe, then finish to keep the
    // travel seen (or cancel).
    void startCalibration();
    void finishCalibration(bool keep);
    bool calibrating() const noexcept { return liveCalibration.has_value(); }

    // True if the message was for Live Mode.
    bool handle(const engine::MidiEvent& event);
    void service();

private:
    void configure() { live.configure(midi.setup().live.gestures(), midi.setup().live.holdMs); }
    void switchMessage(int sw, int value, double timeMs);
    bool programSwitch(const engine::MidiEvent& event);
    void learned(engine::LiveProfile::Kind kind, int number);
    void stepSetList(int delta);
    void modeChanged(engine::LiveMode m);
    void syncBank();
    const std::string& program(int number) const { return midi.setup().programs[static_cast<std::size_t>(number)]; }

    RigSession& session;
    MidiControl& midi;
    LooperControl& looper;
    juce::AudioProcessorValueTreeState& parameters;

    engine::LiveController live;
    bool liveOn = false;
    int liveBankIndex = 0;
    int liveExpressionValue = -1;
    int liveLearnTarget = -1;
    std::optional<std::pair<int, int>> liveCalibration; // min and max seen
    std::string liveSyncedPreset;
};

} // namespace openrig
