// Presets and preferences through the UI's commands.
#include "app/UiController.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/Registry.h"
#include "plugin/PluginProcessor.h"
#include "presets/History.h"
#include "presets/Preset.h"
#include "presets/PresetLibrary.h"
#include "support/PresetFixtures.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdlib>

using namespace openrig;
using nlohmann::json;
using namespace openrig::test;

TEST_CASE("The UI lists, loads and saves presets and sees the session state", "[presets][ui]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    ScopedDir settingsDir("OPENRIG_SETTINGS_DIR");
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    UiController ui(proc.core());
    auto state = ui.handle("getState", json::object());
    CHECK(state["rig"]["session"]["preset"]["name"] == "Default Rig");
    CHECK(state["rig"]["session"]["undo"]["can"] == false);

    const auto list = ui.handle("listPresets", json::object());
    REQUIRE(list["ok"] == true);
    CHECK(list["presets"].size() >= 10);
    CHECK(list["vocabulary"]["style"].size() >= 5);
    const auto& first = list["presets"][0];
    CHECK(first["factory"] == true);
    CHECK(first.contains("gear"));
    CHECK(first["tags"].contains("style"));

    REQUIRE(ui.handle("loadPreset", {{"id", "factory/glass-clean"}})["ok"] == true);
    CHECK(ui.handle("loadPreset", {{"id", "factory/nope"}})["ok"] == false);
    auto events = ui.poll();
    REQUIRE_FALSE(events.empty());
    CHECK(events[0].name == "rig");
    CHECK(events[0].payload["session"]["preset"]["name"] == "Glass Clean");
    CHECK(events[0].payload["session"]["preset"]["modified"] == false);

    // An edit marks the preset as modified, through a values update.
    const int amp = session.rig().zone("b0.amp").front()->nodeId;
    ui.handle("setParam", {{"node", amp}, {"param", "gain"}, {"value", 4.0}});
    events = ui.poll();
    REQUIRE(events[0].name == "values");
    CHECK(events[0].payload["session"]["preset"]["modified"] == true);
    CHECK(events[0].payload["session"]["undo"]["label"] == "Gain");

    // Saving a factory preset makes a user copy.
    json info = presets::infoToJson(session.currentPreset().info);
    info["name"] = "My Glass";
    const auto saved = ui.handle("savePreset", {{"info", info}, {"overwrite", true}});
    REQUIRE(saved["ok"] == true);
    CHECK(saved["id"] == "user/My Glass");
    CHECK(session.currentPreset().id == "user/My Glass");
    CHECK(ui.handle("deletePreset", {{"id", "factory/glass-clean"}})["ok"] == false);
    CHECK(ui.handle("deletePreset", {{"id", "user/My Glass"}})["ok"] == true);
    CHECK(session.currentPreset().modified); // loaded but no longer saved

    REQUIRE(ui.handle("selectAb", {{"slot", 1}})["ok"] == true);
    events = ui.poll();
    CHECK(events[0].payload["session"]["ab"] == 1);
}

TEST_CASE("A model's settings can be copied, pasted and saved as its own presets", "[presets][ui]")
{
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    UiController ui(proc.core());
    ui.handle("getState", nlohmann::json::object());
    const auto add = [&](const char* type) {
        return ui.handle("addGear", {{"zone", "pre"}, {"type", type}})["node"].get<int>();
    };
    const int a = add("overdrive"), b = add("overdrive"), c = add("chorus");
    const auto drive = [&](int node) {
        auto& p = session.rig().find(node)->params();
        return p.get(p.indexOf("drive"));
    };
    ui.handle("setParam", {{"node", a}, {"param", "drive"}, {"value", 8.5}});
    ui.handle("setBypass", {{"node", a}, {"bypass", true}});
    const float before = drive(b);
    REQUIRE(before != Catch::Approx(8.5f));

    // Copy, paste onto the same model only; on/off stays the slot's own.
    REQUIRE(ui.handle("copyNode", {{"node", a}})["type"] == "overdrive");
    CHECK(ui.handle("pasteNode", {{"node", c}})["ok"] == false);
    REQUIRE(ui.handle("pasteNode", {{"node", b}})["ok"] == true);
    CHECK(drive(b) == Catch::Approx(8.5f));
    CHECK_FALSE(session.rig().find(b)->isBypassed());
    // It's one undo step.
    std::string error;
    REQUIRE(session.undo());
    CHECK(drive(b) == Catch::Approx(before));

    // Presets for one model.
    CHECK(ui.handle("modelPresetSave", {{"node", a}, {"name", "  "}})["ok"] == false);
    auto saved = ui.handle("modelPresetSave", {{"node", a}, {"name", "Hot/Lead"}});
    REQUIRE(saved["ok"] == true);
    REQUIRE(saved["presets"].size() == 1);
    const auto name = saved["presets"][0].get<std::string>();
    CHECK(ui.handle("modelPresets", {{"type", "overdrive"}})["presets"] == saved["presets"]);
    CHECK(ui.handle("modelPresets", {{"type", "chorus"}})["presets"].empty());
    REQUIRE(ui.handle("modelPresetLoad", {{"node", b}, {"name", name}})["ok"] == true);
    CHECK(drive(b) == Catch::Approx(8.5f));
    CHECK(ui.handle("modelPresetLoad", {{"node", c}, {"name", name}})["ok"] == false);
    // They don't show up as rig presets.
    for (const auto& e : session.presetLibrary().list())
        CHECK(e.factory);
    CHECK(ui.handle("modelPresetDelete", {{"type", "overdrive"}, {"name", name}})["presets"].empty());
}

TEST_CASE("Preferences: cab link, the global cab bypass and the preset tempo source", "[presets][ui][prefs]")
{
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    ScopedDir settingsDir("OPENRIG_SETTINGS_DIR");
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc.core());
    ui.handle("getState", nlohmann::json::object());
    const auto ampId = [&] { return session.rig().zone("b0.amp").front()->nodeId; };
    const auto cabType = [&] { return session.rig().zone("b0.cab").front()->typeId(); };
    const auto set = [&](const char* key, nlohmann::json value) {
        REQUIRE(ui.handle("setSetting", {{"key", key}, {"value", value}})["ok"] == true);
    };

    SECTION("changing the amp brings its cab along")
    {
        REQUIRE(cabType() == "cab.vintage412");
        session.rig().zone("b0.cab").front()->setBypassed(true);
        REQUIRE(ui.handle("replaceGear", {{"node", ampId()}, {"type", "amp.clearwater"}})["ok"] == true);
        CHECK(cabType() == "cab.open112");
        CHECK(session.rig().zone("b0.cab").front()->isBypassed()); // the slot's on/off stays
        // One undo step takes both back.
        REQUIRE(session.undo());
        CHECK(session.rig().zone("b0.amp").front()->typeId() == "amp.amberline");
        CHECK(cabType() == "cab.vintage412");
        // A capture has no cab of its own to bring.
        REQUIRE(ui.handle("replaceGear", {{"node", ampId()}, {"type", "nam"}})["ok"] == true);
        CHECK(cabType() == "cab.vintage412");
        // A loaded IR is left alone.
        REQUIRE(ui.handle("replaceGear",
                          {{"node", session.rig().zone("b0.cab").front()->nodeId}, {"type", "ircab"}})["ok"] == true);
        REQUIRE(ui.handle("replaceGear", {{"node", ampId()}, {"type", "amp.ironclad"}})["ok"] == true);
        CHECK(cabType() == "ircab");
        // An empty cab slot gets the amp's cab.
        REQUIRE(ui.handle("removeGear", {{"node", session.rig().zone("b0.cab").front()->nodeId}})["ok"] == true);
        REQUIRE(ui.handle("replaceGear", {{"node", ampId()}, {"type", "amp.deepwell"}})["ok"] == true);
        CHECK(cabType() == "cab.bass410");
        // Link off: the cab stays.
        set("cabLink", false);
        REQUIRE(ui.handle("replaceGear", {{"node", ampId()}, {"type", "amp.redline"}})["ok"] == true);
        CHECK(cabType() == "cab.bass410");
    }

    SECTION("the global cab bypass holds every cab off, in every preset")
    {
        const auto level = [&] {
            host.runNoise(256, 60);
            double sum = 0.0;
            for (int b = 0; b < 20; ++b)
            {
                host.runNoise(256, 1);
                sum += test::rms(host.buffer.getReadPointer(0), 256);
            }
            return sum;
        };
        // The same rig with its cab switched off by hand is the reference.
        auto& cab = *session.rig().zone("b0.cab").front();
        const double withCab = level();
        cab.setBypassed(true);
        const double without = level();
        cab.setBypassed(false);
        REQUIRE(std::abs(withCab - without) > 0.05 * withCab);

        set("cabBypass", true);
        CHECK(session.cabsBypassed());
        CHECK(level() == Catch::Approx(without).epsilon(0.05));
        CHECK_FALSE(cab.isBypassed()); // the preset's own state is untouched
        // Still off after loading another preset and after swapping the cab.
        std::string error;
        REQUIRE(session.loadPreset(session.presetLibrary().list().front().id, error));
        for (const auto& c : session.rig().zone("b0.cab"))
            CHECK(c->isSilenced());
        if (!session.rig().zone("b0.cab").empty())
        {
            REQUIRE(ui.handle("replaceGear", {{"node", session.rig().zone("b0.cab").front()->nodeId},
                                              {"type", "cab.studio212"}})["ok"] == true);
            CHECK(session.rig().zone("b0.cab").front()->isSilenced());
            CHECK_FALSE(session.rig().zone("b0.cab").front()->isBypassed());
        }
        set("cabBypass", false);
        for (const auto& c : session.rig().zone("b0.cab"))
            CHECK(c->isSilenced() == c->isBypassed());
        CHECK(host.runNoise(256, 10) == 0);
    }

    SECTION("with the preset tempo source, presets carry and set the tempo")
    {
        session.setTempo(96.0);
        // Global source: nothing stored, nothing applied.
        auto saved = ui.handle("savePreset", {{"info", {{"name", "No Tempo"}}}});
        REQUIRE(saved["ok"] == true);
        CHECK(session.currentPreset().info.tempo == 0.0);

        set("tempoSource", "preset");
        saved = ui.handle("savePreset", {{"info", {{"name", "Slow One"}}}});
        REQUIRE(saved["ok"] == true);
        const auto slow = saved["id"].get<std::string>();
        CHECK(session.currentPreset().info.tempo == Catch::Approx(96.0));
        session.setTempo(150.0);
        std::string error;
        REQUIRE(session.loadPreset(slow, error));
        CHECK(session.tempo() == Catch::Approx(96.0));

        set("tempoSource", "global");
        session.setTempo(150.0);
        REQUIRE(session.loadPreset(slow, error));
        CHECK(session.tempo() == Catch::Approx(150.0));
    }
}
