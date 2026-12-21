#pragma once

#include "app/AudioSetup.h"
#include "engine/BackgroundLoader.h"
#include "engine/Engine.h"
#include "engine/Looper.h"
#include "engine/Midi.h"
#include "engine/Rig.h"
#include "engine/RetireBin.h"
#include "engine/Tuner.h"
#include "presets/History.h"
#include "presets/Preset.h"
#include "presets/PresetLibrary.h"
#include "recorder/Recorder.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <optional>

namespace openrig {

namespace recorder {
class Session;
}

class OpenRigProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    OpenRigProcessor();
    ~OpenRigProcessor() override;

    void prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override; // defined in PluginEntry.cpp
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "OpenRig"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return engine.tailSeconds(); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }

    // Message thread. The rig document; call rigChanged() after editing it.
    engine::Rig& rig() noexcept { return rigDoc; }
    void rigChanged();
    // Replaces the rig with these blocks, each placed in the zone its
    // category belongs to (amps in the amp slot, cabs in the cab slot...).
    void setChain(std::vector<std::shared_ptr<engine::Block>> blocks);
    std::vector<std::shared_ptr<engine::Block>> chain() const { return rigDoc.allBlocks(); }
    std::shared_ptr<engine::Block> createBlock(const std::string& type);
    // True once the audio thread runs the latest compiled rig.
    bool isRigSettled() const noexcept { return engine.isScheduleSettled(); }
    engine::Services services() noexcept { return {&loader, &retireBin, &convolutionQueue}; }
    engine::Engine& getEngine() noexcept { return engine; }

    // Message thread: frees retired objects, finishes deferred block work
    // and reports latency changes. Runs on a timer; tests call it directly.
    void serviceMessageThread();

    // Editor window size, saved with the plugin state.
    juce::Point<int> editorSize() const noexcept { return uiSize; }
    void setEditorSize(juce::Point<int> size) noexcept { uiSize = size; }

    // Peak levels since the last call (message thread).
    struct MeterValues
    {
        float inL = 0, inR = 0, outL = 0, outR = 0;
    };
    MeterValues takeMeters() noexcept;

    // The tuner (F20): on/off and mute are the global.tuner and
    // global.tunerMute parameters.
    engine::Tuner& tuner() noexcept { return tunerEngine; }
    bool tunerOn() const noexcept { return tunerOnParam->load(std::memory_order_relaxed) > 0.5f; }
    bool tunerMuted() const noexcept { return tunerMuteParam->load(std::memory_order_relaxed) > 0.5f; }

    // Tuner settings (F20 Advanced): reference A4, transposition,
    // temperament and its root. Saved with the plugin state and as a user
    // preference.
    void setTunerSettings(const engine::TunerSettings& s);

    // Blocks until background loads have finished (tests, offline renders).
    void waitForLoads() { loader.waitUntilIdle(); }

    // ---- MIDI (F24). Message thread.

    // The global bindings and program-change table: shared by every
    // preset, saved with the plugin state and as a user preference.
    const engine::MidiSetup& midiSetup() const noexcept { return midi; }
    void setMidiSetup(engine::MidiSetup setup);
    // The preset's own bindings live in the rig (rig().midiBindings()); this
    // replaces them as an undoable edit.
    void setPresetMidi(std::vector<engine::MidiBinding> bindings, const std::string& label);
    // MIDI learn: the next CC to arrive is bound to this target, in the
    // global map or the preset's. An existing binding to the same target is
    // moved to the new CC.
    void startMidiLearn(bool global, engine::MidiBinding target);
    void cancelMidiLearn();
    bool midiLearning() const noexcept { return learn.has_value(); }
    // Bumped whenever bindings change (learned, edited, a preset loaded).
    int midiRevision() const noexcept { return midiRev; }

    // ---- Host automation. Message thread.
    // What the sixteen host parameters drive lives in the rig
    // (rig().hostBindings()); this replaces it, as one undo step.
    void setHostBindings(std::vector<engine::HostBinding> bindings, const std::string& label);
    // Counts every incoming MIDI message: the activity light.
    std::uint32_t midiActivity() const noexcept { return midiRouter.activity(); }
    // Steps through the preset library (factory, then user), wrapping.
    bool stepPreset(int delta, std::string& error);

    // ---- Tempo: the host's when it has one, else the app's own (the
    // Bottom Bar's BPM and tap tempo), which is saved with the state.
    double appTempo() const noexcept { return tempoBpm.load(std::memory_order_relaxed); }
    // The tempo source preference: with "preset", loading a preset that
    // stores a tempo sets the app's tempo to it.
    bool tempoFromPreset() const noexcept { return presetTempo; }
    void setTempoFromPreset(bool on) noexcept { presetTempo = on; }

    // Message thread. Measures how far the amp path lags the DI path
    // (amp, cab and effects delay the sound a little even with latency
    // compensated) by playing a noise burst through a private copy of the
    // rig, and returns the DI delay in ms that lines the two up. Negative
    // if it can't tell. Takes a moment: captures and IRs are loaded again.
    double measureDiAlignment();

    // ---- Global preferences (settings.json, not saved in presets).
    // Every cab in every preset is held off, for playing through a real
    // cabinet. The cabs' own on/off states are untouched.
    bool cabsBypassed() const noexcept { return cabsOff; }
    void setCabsBypassed(bool off);
    // Changing the amp also loads the cab that goes with it.
    bool cabLink() const noexcept { return cabLinkOn; }
    void setCabLink(bool on) noexcept { cabLinkOn = on; }
    void setAppTempo(double bpm) noexcept;
    // A tap at this time (ms); from the fourth tap in a row the tempo
    // follows the taps.
    void tapTempo(double timeMs);

    // ---- Live Mode (F23), standalone app. Message thread. The profile is
    // midiSetup().live; the bank of 4 presets is a row of the program
    // change table, which is the set list.
    void setLiveActive(bool on);
    bool liveActive() const noexcept { return liveOn; }
    engine::LiveController& liveController() noexcept { return live; }
    int liveBank() const noexcept { return liveBankIndex; }
    int liveBanks() const noexcept; // banks up to the last one with a preset
    // The stomps on switches 1-4: the first four blocks of the stomp zones.
    std::vector<std::shared_ptr<engine::Block>> liveStomps() const;
    void liveApply(const std::vector<engine::LiveAction>& actions);
    void setLiveMode(engine::LiveMode m) { liveApply(live.setMode(m)); }
    // The program numbers in set-list order that hold a preset.
    std::vector<int> liveSetList() const;
    // Bumped when the mode or bank changes.
    int liveRevision() const noexcept { return liveRev; }
    // The expression pedal's last raw CC value, or -1 before it moves.
    int liveExpression() const noexcept { return liveExpressionValue; }
    // Learn a switch (0-3) or the expression pedal (4) from the next
    // message; -1 cancels.
    void startLiveLearn(int what);
    int liveLearning() const noexcept { return liveLearnTarget; }
    // Calibration: sweep the pedal heel to toe, then finish to keep the
    // travel seen (or cancel).
    void startLiveCalibration();
    void finishLiveCalibration(bool keep);
    bool liveCalibrating() const noexcept { return liveCalibration.has_value(); }

    // ---- Looper (F21). Its buffers are allocated the first time it's
    // enabled (Looper mode in the standalone).
    engine::Looper& looperEngine() noexcept { return looper; }
    void enableLooper();
    double looperMaxSeconds() const noexcept { return loopSeconds; }
    void setLooperMaxSeconds(double seconds); // clears the loops

    // Something the plugin wrapper needs kept alive as long as the
    // processor (the standalone's MIDI input watcher).
    // ---- The recorder (F22), standalone app. Message thread.
    recorder::Recorder& recorderEngine() noexcept { return recorderAudio; }
    // Starts the recorder (a new project, or the last one) on first use.
    recorder::Session& enableRecorder();
    recorder::Session* recorderSession() noexcept { return session.get(); }
    // The rig with its preset's name, as a recorder track keeps it.
    nlohmann::json captureTrackRig() const;
    bool restoreTrackRig(const nlohmann::json& trackRig);

    void attachWrapperHelper(std::unique_ptr<juce::Timer> helper) { wrapperHelper = std::move(helper); }
    // The standalone app's audio and MIDI settings; null in a plugin, whose
    // host owns them.
    void attachAudioSetup(std::unique_ptr<AudioSetup> setup) { audioSetupOwned = std::move(setup); }
    AudioSetup* audioSetup() const noexcept { return audioSetupOwned.get(); }

    // ---- Presets, A/B and undo (F11-F13). Message thread.

    // The rig as saved in presets and the plugin state.
    nlohmann::json captureRig() const;
    // Puts a saved rig back: in place if the blocks are the same, otherwise
    // by rebuilding. Returns false if json isn't a rig.
    bool restoreRig(const nlohmann::json& rig);
    // Changes the chain type the way the reference app does: the main path stays
    // (its blocks keep running), new branches start as copies of it. An
    // undoable edit.
    bool setChainType(engine::ChainType type);

    // Call before every user edit of the rig. Records an undo step (edits
    // with the same key in quick succession merge) and marks the preset as
    // modified. Steps hold the rig and the A/B slots, so undoing an A/B
    // switch switches back.
    void beginEdit(const std::string& mergeKey, const std::string& label);
    // The same, for an edit already made: `before` is captureRig() from
    // before it. For changes that may fail, so failures leave no step.
    void recordEdit(nlohmann::json before, const std::string& mergeKey, const std::string& label);
    bool undo();
    bool redo();
    const presets::History& history() const noexcept { return undoHistory; }

    struct CurrentPreset
    {
        std::string id; // library id, or empty for an unsaved rig
        presets::PresetInfo info;
        bool modified = false;
    };
    const CurrentPreset& currentPreset() const noexcept { return preset; }
    // The file behind the loaded preset was deleted: the rig stays loaded
    // but is now unsaved (saving writes the file again).
    void presetRemoved(const std::string& id)
    {
        if (id == preset.id)
            preset.modified = true;
    }
    presets::PresetLibrary& presetLibrary() noexcept { return library; }

    bool loadPreset(const std::string& id, std::string& error);
    // Saves the rig as a user preset. With overwrite set and a user preset
    // loaded, replaces it; otherwise saves a new one. Returns the id.
    std::string savePreset(const presets::PresetInfo& info, bool overwrite, std::string& error);
    // Loads a preset document that isn't in the library (a dropped file).
    bool loadPresetJson(const nlohmann::json& json, std::string& error);

    // A/B compare: two versions of the rig to flip between. Loading a
    // preset puts it in both slots.
    int activeAbSlot() const noexcept { return abActive; }
    void selectAb(int slot);
    // Copies the active slot over the other one.
    void copyAb();

private:
    void timerCallback() override { serviceMessageThread(); }
    void handleMidiEvents();
    void refreshMidiMap();
    void refreshHostAutomation();
    void syncHostAutomation();
    // User preferences are only read and written by a real plugin or app,
    // never by tests that build a processor directly.
    bool usesUserPreferences() const noexcept { return wrapperType != wrapperType_Undefined; }
    void applyCabBypass();
    bool cabsOff = false, cabLinkOn = true, presetTempo = false;

    // Declared first so they are destroyed last: blocks use them.
    engine::BackgroundLoader loader;
    engine::RetireBin retireBin;
    juce::dsp::ConvolutionMessageQueue convolutionQueue;

    juce::AudioProcessorValueTreeState parameters;
    std::atomic<float>* inputTrimDb = nullptr;
    std::atomic<float>* outputLevelDb = nullptr;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inputGain{1.0f};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGain{1.0f};
    std::atomic<float>* tunerOnParam = nullptr;
    std::atomic<float>* tunerMuteParam = nullptr;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tunerMuteGain{1.0f}; // 5 ms, as on a stage tuner
    engine::Tuner tunerEngine;

    engine::Engine engine;
    engine::Rig rigDoc;

    engine::Looper looper{retireBin};
    recorder::Recorder recorderAudio{retireBin};
    engine::MidiRouter midiRouter{retireBin, looper, recorderAudio};
    engine::HostAutomation hostAutomation{retireBin};
    // The sixteen host parameters, and the message thread's own copy of
    // what they drive: it keeps each parameter showing its control's value.
    struct HostSlot
    {
        juce::RangedAudioParameter* param = nullptr;
        std::atomic<float>* raw = nullptr;
        float lastHost = 0.0f;   // the parameter's value at the last look
        float lastPushed = 0.0f; // the value last written to it from here
        float baseline = 0.0f;   // its value when the slot was last assigned or loaded
        std::uint32_t epoch = 0; // counts those moments, for the audio thread
    };
    std::array<HostSlot, engine::HostAutomation::numSlots> hostSlots;
    std::unique_ptr<engine::HostAutomation::Map> hostTargets;
    std::vector<engine::HostBinding> compiledHostBindings;
    int compiledHostRevision = -1;
    std::unique_ptr<recorder::Session> session; // before the processor's members it uses are gone
    std::atomic<double> tempoBpm{120.0};
    std::vector<double> taps;
    double loopSeconds = 180.0;
    double preparedRate = 0.0;
    std::unique_ptr<AudioSetup> audioSetupOwned;
    std::unique_ptr<juce::Timer> wrapperHelper;
    engine::MidiSetup midi;
    struct Learn
    {
        bool global = false;
        engine::MidiBinding target;
    };
    std::optional<Learn> learn;
    int midiRev = 0;
    int compiledRigRevision = -1;
    std::vector<engine::MidiBinding> compiledPresetMidi, compiledGlobalMidi;
    std::optional<engine::LiveProfile> compiledLive;

    engine::LiveController live;
    bool liveOn = false;
    int liveBankIndex = 0;
    int liveRev = 0;
    int liveExpressionValue = -1;
    int liveLearnTarget = -1;
    std::optional<std::pair<int, int>> liveCalibration; // min and max seen
    std::string liveSyncedPreset;
    void liveSwitchMessage(int sw, int value, double timeMs);
    void syncLiveBank();

    presets::PresetLibrary library;
    presets::History undoHistory;
    CurrentPreset preset;
    std::array<nlohmann::json, 2> abSlots; // the inactive slot's rig; the active one is live
    int abActive = 0;

    // The rig plus A/B state: what an undo step restores.
    nlohmann::json captureSession() const;
    void restoreSession(const nlohmann::json& session);

    juce::Point<int> uiSize{1280, 800};

    // Written by the audio thread (running maximum), reset by the UI.
    std::array<std::atomic<float>, 4> peaks{};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OpenRigProcessor)
};

} // namespace openrig
