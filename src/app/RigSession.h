#pragma once

#include "engine/BackgroundLoader.h"
#include "engine/Engine.h"
#include "engine/RetireBin.h"
#include "engine/Rig.h"
#include "presets/History.h"
#include "presets/Preset.h"
#include "presets/PresetLibrary.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace openrig {

// The rig being played and everything done to it: the engine that runs it,
// presets, undo, A/B and the tempo. Message thread, except engine().process()
// and tempo(). It needs no plug-in around it, so a second one can play a rig
// on its own (app/OfflineRig).
class RigSession
{
public:
    RigSession();
    ~RigSession();

    void prepare(double sampleRate, int maximumBlockSize);

    // The rig document; call rigChanged() after editing it.
    engine::Rig& rig() noexcept { return rigDoc; }
    const engine::Rig& rig() const noexcept { return rigDoc; }
    void rigChanged();
    // Called after the rig changed, in place of this session's own service().
    std::function<void()> onRigChanged;
    // Replaces the rig with these blocks, each placed in the zone its
    // category belongs to (amps in the amp slot, cabs in the cab slot...).
    void setChain(std::vector<std::shared_ptr<engine::Block>> blocks);
    std::vector<std::shared_ptr<engine::Block>> chain() const { return rigDoc.allBlocks(); }
    std::shared_ptr<engine::Block> createBlock(const std::string& type);

    engine::Services services() noexcept { return {&loader, &retireBin, &convolutionQueue}; }
    engine::RetireBin& retired() noexcept { return retireBin; }
    engine::Engine& engine() noexcept { return rigEngine; }
    const engine::Engine& engine() const noexcept { return rigEngine; }
    // True once the audio thread runs the latest compiled rig.
    bool isRigSettled() const noexcept { return rigEngine.isScheduleSettled(); }
    // True once every block that plays has what it was asked to load. One that
    // is off isn't run, so it may never take a new response. Message thread.
    bool areBlocksSettled() const;
    // Blocks until background loads have finished (tests, offline renders).
    void waitForLoads() { loader.waitUntilIdle(); }
    // Frees retired objects, finishes deferred block work and keeps the
    // branches aligned. Call regularly.
    void service();

    // The rig as saved in presets and the plugin state.
    nlohmann::json captureRig() const;
    // Puts a saved rig back: in place if the blocks are the same, otherwise
    // by rebuilding. Returns false if json isn't a rig.
    bool restoreRig(const nlohmann::json& rig);
    // The rig with its preset's name, as a recorder track keeps it.
    nlohmann::json captureTrackRig() const;
    bool restoreTrackRig(const nlohmann::json& trackRig);
    // Changes the chain type the way the reference app does: the main path stays
    // (its blocks keep running), new branches start as copies of it. An
    // undoable edit.
    bool setChainType(engine::ChainType type);

    // ---- Undo. Call beginEdit before every user edit of the rig: it records
    // an undo step (edits with the same key in quick succession merge) and
    // marks the preset as modified. Steps hold the rig and the A/B slots, so
    // undoing an A/B switch switches back.
    void beginEdit(const std::string& mergeKey, const std::string& label);
    // The same, for an edit already made: `before` is captureRig() from
    // before it. For changes that may fail, so failures leave no step.
    void recordEdit(nlohmann::json before, const std::string& mergeKey, const std::string& label);
    bool undo();
    bool redo();
    const presets::History& history() const noexcept { return undoHistory; }

    // ---- Presets.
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
    // Steps through the preset library (factory, then user), wrapping.
    bool stepPreset(int delta, std::string& error);

    // ---- A/B compare: two versions of the rig to flip between. Loading a
    // preset puts it in both slots.
    int activeAbSlot() const noexcept { return abActive; }
    void selectAb(int slot);
    // Copies the active slot over the other one.
    void copyAb();

    // The preset's name, its modified flag and the A/B slots, saved with the
    // plugin state beside the rig. Undo starts afresh.
    nlohmann::json savePresetState() const;
    void restoreState(const nlohmann::json& rig, const nlohmann::json& presetState);

    // ---- Tempo: the app's own (the Bottom Bar's BPM and tap tempo), used
    // when the host has none.
    double tempo() const noexcept { return tempoBpm.load(std::memory_order_relaxed); }
    void setTempo(double bpm) noexcept;
    // A tap at this time (ms); from the fourth tap in a row the tempo
    // follows the taps.
    void tapTempo(double timeMs);
    // The tempo source preference: with "preset", loading a preset that
    // stores a tempo sets the app's tempo to it.
    bool tempoFromPreset() const noexcept { return presetTempo; }
    void setTempoFromPreset(bool on) noexcept { presetTempo = on; }

    // ---- Global preferences (settings.json, not saved in presets).
    // Every cab in every preset is held off, for playing through a real
    // cabinet. The cabs' own on/off states are untouched.
    bool cabsBypassed() const noexcept { return cabsOff; }
    void setCabsBypassed(bool off);
    // Changing the amp also loads the cab that goes with it.
    bool cabLink() const noexcept { return cabLinkOn; }
    void setCabLink(bool on) noexcept { cabLinkOn = on; }

private:
    void applyCabBypass();
    void presetLoaded(CurrentPreset loaded, nlohmann::json before);
    // The rig plus A/B state: what an undo step restores.
    nlohmann::json captureStep() const;
    void restoreStep(const nlohmann::json& step);

    // Declared first so they are destroyed last: blocks use them.
    engine::BackgroundLoader loader;
    engine::RetireBin retireBin;
    juce::dsp::ConvolutionMessageQueue convolutionQueue;

    engine::Engine rigEngine;
    engine::Rig rigDoc;

    presets::PresetLibrary library;
    presets::History undoHistory;
    CurrentPreset preset;
    std::array<nlohmann::json, 2> abSlots; // the inactive slot's rig; the active one is live
    int abActive = 0;

    std::atomic<double> tempoBpm{120.0};
    std::vector<double> taps;
    bool cabsOff = false, cabLinkOn = true, presetTempo = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RigSession)
};

} // namespace openrig
