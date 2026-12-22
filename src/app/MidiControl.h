#pragma once

#include "app/RigSession.h"
#include "engine/Midi.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <optional>
#include <string>
#include <vector>

namespace openrig {

// MIDI control (F24). Message thread, except router()'s audio calls.
class MidiControl
{
public:
    // savesPreferences: false in tests, which leave the user's settings alone.
    MidiControl(RigSession& s, juce::AudioProcessorValueTreeState& p, engine::Looper& looper,
                engine::TransportControl& transport, bool savesPreferences)
        : session(s), parameters(p), midiRouter(s.retired(), looper, transport), saves(savesPreferences)
    {}

    engine::MidiRouter& router() noexcept { return midiRouter; }

    // The global bindings and program-change table: shared by every
    // preset, saved with the plugin state and as a user preference.
    const engine::MidiSetup& setup() const noexcept { return midi; }
    void setSetup(engine::MidiSetup setup);
    // A setup read back from the preferences or the plugin state.
    void restoreSetup(engine::MidiSetup setup);
    // The preset's own bindings live in the rig (rig().midiBindings()); this
    // replaces them as an undoable edit.
    void setPresetBindings(std::vector<engine::MidiBinding> bindings, const std::string& label);

    // MIDI learn: the next CC to arrive is bound to this target, in the
    // global map or the preset's. An existing binding to the same target is
    // moved to the new CC.
    void startLearn(bool global, engine::MidiBinding target);
    void cancelLearn();
    bool learning() const noexcept { return learn.has_value(); }

    // Bumped whenever bindings change (learned, edited, a preset loaded).
    int revision() const noexcept { return midiRev; }
    // Counts every incoming MIDI message: the activity light.
    std::uint32_t activity() const noexcept { return midiRouter.activity(); }

    // While Live Mode is open its switches are part of the map.
    void setLiveActive(bool on);
    // Compiles the map again if the rig's blocks, the bindings or the Live
    // profile changed.
    void refresh();
    // A message the audio thread passed on.
    void handle(const engine::MidiEvent& event);

private:
    void bindLearned(int cc);
    void runCommand(const engine::MidiEvent& event);

    RigSession& session;
    juce::AudioProcessorValueTreeState& parameters;
    engine::MidiRouter midiRouter;
    const bool saves;

    engine::MidiSetup midi;
    struct Learn
    {
        bool global = false;
        engine::MidiBinding target;
    };
    std::optional<Learn> learn;
    int midiRev = 0;
    bool liveOn = false;
    int compiledRigRevision = -1;
    std::vector<engine::MidiBinding> compiledPresetMidi, compiledGlobalMidi;
    std::optional<engine::LiveProfile> compiledLive;
};

} // namespace openrig
