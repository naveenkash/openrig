// Undo, redo and the A/B slots.
#include "app/UiController.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/Registry.h"
#include "plugin/PluginProcessor.h"
#include "presets/History.h"
#include "presets/PresetLibrary.h"
#include "support/PresetFixtures.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdlib>

using namespace openrig;
using nlohmann::json;
using namespace openrig::test;

TEST_CASE("Undo history merges gestures and caps its size", "[presets][undo]")
{
    presets::History h(3);
    CHECK_FALSE(h.canUndo());
    h.record(json{{"v", 0}}, "knob", "Gain", 0.0);
    h.record(json{{"v", 1}}, "knob", "Gain", 500.0);  // same drag: merged
    h.record(json{{"v", 2}}, "knob", "Gain", 2500.0); // later: a new step
    h.record(json{{"v", 3}}, {}, "Bypass", 2600.0);
    h.record(json{{"v", 4}}, {}, "Bypass", 2700.0); // never merged without a key

    // The limit drops the oldest step.
    CHECK(h.undoLabel() == "Bypass");
    auto r = h.undo(json{{"v", 5}});
    CHECK((*r)["v"] == 4);
    r = h.undo(json{{"v", 4}});
    CHECK((*r)["v"] == 3);
    r = h.undo(json{{"v", 3}});
    CHECK((*r)["v"] == 2);
    CHECK_FALSE(h.canUndo());
    CHECK(h.redoLabel() == "Gain");
    r = h.redo(json{{"v", 2}});
    CHECK((*r)["v"] == 3);
    // A new edit clears the redo stack.
    h.record(json{{"v", 9}}, {}, "Edit", 9000.0);
    CHECK_FALSE(h.canRedo());
}

TEST_CASE("Undo and redo restore the rig, in place when the blocks are the same", "[presets][undo]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    prepare(proc);
    UiController ui(proc.core());
    ui.handle("getState", json::object());

    const int amp = firstNode(proc, "b0.amp");
    const auto ampBlock = session.rig().find(amp);
    const auto original = session.captureRig();
    CHECK_FALSE(session.history().canUndo());

    // A knob drag: many values, one undo step.
    for (float v : {5.5f, 6.0f, 6.5f, 7.0f})
        REQUIRE(ui.handle("setParam", {{"node", amp}, {"param", "gain"}, {"value", v}})["ok"] == true);
    CHECK(session.history().undoLabel() == "Loudness 1");
    CHECK(session.currentPreset().modified);

    REQUIRE(ui.handle("undo", json::object())["ok"] == true);
    CHECK(session.captureRig() == original);
    CHECK(session.rig().find(amp) == ampBlock); // same block: nothing rebuilt
    CHECK_FALSE(session.history().canUndo());
    CHECK(ui.handle("undo", json::object())["ok"] == false);

    REQUIRE(ui.handle("redo", json::object())["ok"] == true);
    const auto& params = session.rig().find(amp)->params();
    CHECK(params.get(params.indexOf("gain")) == 7.0f);

    // Structural edits undo too.
    const auto beforeAdd = session.captureRig();
    const auto added = ui.handle("addGear", {{"zone", "pre"}, {"type", "overdrive"}});
    REQUIRE(added["ok"] == true);
    REQUIRE(ui.handle("removeGear", {{"node", amp}})["ok"] == true);
    CHECK(session.rig().zone("b0.amp").empty());
    REQUIRE(ui.handle("undo", json::object())["ok"] == true);
    CHECK(session.rig().zone("b0.amp").size() == 1);
    CHECK(session.rig().zone("b0.amp").front()->nodeId == amp); // ids survive
    REQUIRE(ui.handle("undo", json::object())["ok"] == true);
    CHECK(session.captureRig() == beforeAdd);

    // A failed edit leaves no step behind.
    const auto steps = session.history().undoLabel();
    CHECK(ui.handle("addGear", {{"zone", "b0.amp"}, {"type", "overdrive"}})["ok"] == false);
    CHECK(session.history().undoLabel() == steps);
}

TEST_CASE("A/B keeps two versions of the rig to compare", "[presets][ab]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    std::string error;
    REQUIRE(session.loadPreset("factory/amber-crunch", error));
    const int amp = firstNode(proc, "b0.amp");
    const auto a = session.captureRig();

    session.selectAb(1); // B starts as a copy of A
    CHECK(session.activeAbSlot() == 1);
    CHECK(session.captureRig() == a);
    session.rig().find(amp)->params().set("gain", 9.0f);
    const auto b = session.captureRig();

    session.selectAb(0);
    CHECK(session.captureRig() == a);
    session.selectAb(1);
    CHECK(session.captureRig() == b);

    // Copy B over A.
    session.copyAb();
    session.selectAb(0);
    CHECK(session.captureRig() == b);

    // Undoing a switch switches back, slot and all.
    REQUIRE(session.undo());
    CHECK(session.activeAbSlot() == 1);
    CHECK(session.captureRig() == b);
    session.selectAb(0);
    CHECK(session.captureRig() == b); // A still holds the copy

    // Loading a preset resets A/B.
    REQUIRE(session.loadPreset("factory/jazz-box", error));
    CHECK(session.activeAbSlot() == 0);
}
