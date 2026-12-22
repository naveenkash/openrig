// Presets, A/B and undo (M5, F10-F13): the file format, the library, exact
// round trips through presets and the plugin state, and file relocation.
#include "app/UiController.h"
#include "engine/FileRef.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/Registry.h"
#include "plugin/PluginProcessor.h"
#include "presets/History.h"
#include "presets/Preset.h"
#include "presets/PresetLibrary.h"
#include "presets/RigState.h"
#include "support/Env.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <thread>

using namespace openrig;
using nlohmann::json;

namespace {

// Points an environment variable at a fresh folder for one test.
struct ScopedDir
{
    const char* variable;
    juce::File dir = juce::File::createTempFile("openrig-presets");

    explicit ScopedDir(const char* var) : variable(var)
    {
        dir.createDirectory();
        set(dir.getFullPathName());
    }

    ~ScopedDir()
    {
        set({});
        dir.deleteRecursively();
    }

    void set(const juce::String& value)
    {
#if JUCE_WINDOWS
        _putenv_s(variable, value.toRawUTF8());
#else
        if (value.isEmpty())
            test::unsetEnv(variable);
        else
            test::setEnv(variable, value.toRawUTF8());
#endif
    }
};

// Plays a signal through the processor, servicing the message thread the
// way the real editor timer would.
juce::AudioBuffer<float> play(OpenRigProcessor& proc, juce::AudioBuffer<float> input)
{
    constexpr int blockSize = 256;
    juce::MidiBuffer midi;
    for (int offset = 0; offset < input.getNumSamples(); offset += blockSize)
    {
        const int n = std::min(blockSize, input.getNumSamples() - offset);
        juce::AudioBuffer<float> view(input.getArrayOfWritePointers(), 2, offset, n);
        proc.processBlock(view, midi);
        proc.serviceMessageThread();
    }
    return input;
}

void prepare(OpenRigProcessor& proc)
{
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    proc.waitForLoads();
    proc.serviceMessageThread();
}

// Runs silence until the rig plays what was just loaded (cab responses are
// built and swapped in on other threads), then half a second more for the
// new response's fade-in. One block and a wait for the loader isn't that:
// on a slow machine the note was played into a cab still arriving.
bool settle(OpenRigProcessor& proc)
{
    constexpr int blockSize = 256;
    juce::AudioBuffer<float> silence(2, blockSize);
    juce::MidiBuffer midi;
    const auto run = [&] {
        silence.clear();
        proc.processBlock(silence, midi);
        proc.serviceMessageThread();
    };
    const auto ready = [&] {
        if (!proc.isRigSettled())
            return false;
        for (const auto& b : proc.rig().allBlocks())
            if (!b->isSettled())
                return false;
        return true;
    };
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    bool ok = false;
    for (int i = 0; !ok && std::chrono::steady_clock::now() < deadline; ++i)
    {
        proc.waitForLoads();
        run();
        ok = i >= 4 && ready();
        if (!ok)
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    for (int i = 0; i < 48000 / 2 / blockSize; ++i)
        run();
    return ok;
}

float levelDb(const juce::AudioBuffer<float>& b, int from = 0)
{
    return juce::Decibels::gainToDecibels(test::rms(b.getReadPointer(0, from), b.getNumSamples() - from), -200.0f);
}

int firstNode(OpenRigProcessor& proc, const std::string& zone)
{
    const auto& blocks = proc.rig().zone(zone);
    return blocks.empty() ? 0 : blocks.front()->nodeId;
}

} // namespace

TEST_CASE("Preset documents parse, reject bad input and keep their tags", "[presets]")
{
    presets::PresetInfo info;
    info.name = "Test";
    info.author = "Me";
    info.instrument = "Guitar";
    info.styles = {"Rock", "Blues"};
    info.characters = {"Crunch"};
    info.tags = {"live"};
    info.tempo = 96.0;
    const json rig{{"chainType", "single"},
                   {"zones", {{"b0.amp", {{{"type", "amp.amberline"}, {"params", json::object()}}}}}}};

    const auto doc = presets::makePreset(info, rig);
    CHECK(doc["format"] == presets::kPresetFormat);
    CHECK(doc["schemaVersion"] == presets::kSchemaVersion);

    presets::PresetInfo read;
    json readRig;
    std::string error;
    REQUIRE(presets::parsePreset(doc, read, readRig, error));
    CHECK(read == info);
    CHECK(readRig == rig);

    // A bare rig (an exported plugin state) loads as an untitled preset.
    CHECK(presets::parsePreset(rig, read, readRig, error));
    CHECK(read.name.empty());

    auto newer = doc;
    newer["schemaVersion"] = presets::kSchemaVersion + 1;
    CHECK_FALSE(presets::parsePreset(newer, read, readRig, error));
    CHECK(error.find("newer") != std::string::npos);
    CHECK_FALSE(presets::parsePreset(json{{"format", "something-else"}}, read, readRig, error));
    CHECK_FALSE(presets::parsePreset(json::array(), read, readRig, error));
    auto noRig = doc;
    noRig.erase("rig");
    CHECK_FALSE(presets::parsePreset(noRig, read, readRig, error));
}

TEST_CASE("Factory presets load, use only known gear and play at sane levels", "[presets][factory]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    OpenRigProcessor proc;
    prepare(proc);

    const auto all = proc.presetLibrary().list();
    std::vector<presets::PresetEntry> factory;
    for (const auto& e : all)
        if (e.factory)
            factory.push_back(e);
    REQUIRE(factory.size() >= 10); // F12

    bool guitar = false, bass = false;
    for (const auto& e : factory)
    {
        INFO(e.id);
        CHECK(e.id.rfind("factory/", 0) == 0);
        CHECK_FALSE(e.info.name.empty());
        CHECK_FALSE(e.info.styles.empty());
        CHECK_FALSE(e.info.characters.empty());
        guitar |= e.info.instrument == "Guitar";
        bass |= e.info.instrument == "Bass";

        presets::PresetInfo info;
        json rig;
        std::string error;
        REQUIRE(proc.presetLibrary().read(e.id, info, rig, error));
        for (const auto& [zone, list] : rig["zones"].items())
            for (const auto& b : list)
            {
                INFO(b["type"]);
                const auto* gear = gear::Registry::instance().find(b["type"].get<std::string>());
                REQUIRE(gear != nullptr);
                // Every saved parameter exists on the block.
                auto block = proc.createBlock(b["type"].get<std::string>());
                for (const auto& [id, value] : b["params"].items())
                {
                    INFO(id);
                    CHECK(block->params().indexOf(id) >= 0);
                }
            }

        REQUIRE(proc.loadPreset(e.id, error));
        CHECK(proc.currentPreset().id == e.id);
        CHECK_FALSE(proc.currentPreset().modified);
        REQUIRE(settle(proc));
        const auto out = play(proc, test::pluckedString(48000.0, 2.0));
        const float level = levelDb(out, 24000);
        INFO(level << " dBFS");
        // Presets are level-matched (about -16 dBFS RMS on a -18 dBFS DI,
        // a little lower for dynamic clean sounds) with headroom to spare.
        CHECK(std::isfinite(level));
        CHECK(level > -21.0f);
        CHECK(level < -14.0f);
        CHECK(test::peak(out.getReadPointer(0), out.getNumSamples()) < juce::Decibels::decibelsToGain(-2.0f));
    }
    CHECK(guitar);
    CHECK(bass);
}

TEST_CASE("Presets round-trip exactly through save, load and the plugin state", "[presets][roundtrip]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    std::string error;

    OpenRigProcessor a;
    REQUIRE(a.loadPreset("factory/arena-lead", error));
    // Make it ours: odd values that would expose rounding.
    const int amp = firstNode(a, "b0.amp");
    a.rig().find(amp)->params().set("gain", 7.123456f);
    a.rig().find(amp)->setBypassed(false);
    a.rig().zone("pre").front()->setBypassed(true);
    const auto rig = a.captureRig();

    presets::PresetInfo info;
    info.name = "Round Trip";
    info.styles = {"Rock"};
    const auto id = a.savePreset(info, false, error);
    REQUIRE_FALSE(id.empty());
    CHECK(a.currentPreset().id == id);
    CHECK_FALSE(a.currentPreset().modified);

    // Load into a fresh processor: identical rig, value for value.
    OpenRigProcessor b;
    REQUIRE(b.loadPreset(id, error));
    CHECK(b.captureRig() == rig);
    CHECK(b.currentPreset().info.name == "Round Trip");

    // Saving it again writes the same file.
    const auto file = userDir.dir.getChildFile("Round Trip.openrig");
    REQUIRE(file.existsAsFile());
    const auto firstSave = file.loadFileAsString();
    REQUIRE_FALSE(b.savePreset(b.currentPreset().info, true, error).empty());
    CHECK(file.loadFileAsString() == firstSave);

    // A DAW session reload: the plugin state carries the rig, the preset
    // name, the modified flag and the other A/B slot.
    b.selectAb(1);
    b.rig().find(firstNode(b, "b0.amp"))->params().set("treble", 2.5f);
    b.beginEdit({}, "test");
    juce::MemoryBlock state;
    b.getStateInformation(state);

    OpenRigProcessor c;
    c.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(c.captureRig() == b.captureRig());
    CHECK(c.currentPreset().id == b.currentPreset().id);
    CHECK(c.currentPreset().info == b.currentPreset().info);
    CHECK(c.currentPreset().modified);
    CHECK(c.activeAbSlot() == 1);
    c.selectAb(0);
    CHECK(c.captureRig() == rig);
}

TEST_CASE("The user library saves, renames, avoids clobbering and deletes", "[presets][library]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    presets::PresetLibrary lib;
    CHECK(lib.userDir() == userDir.dir);
    const json rig{{"chainType", "single"}, {"zones", json::object()}};
    std::string error;

    presets::PresetInfo info;
    info.name = "  My Tone  ";
    const auto id = lib.save(info, rig, {}, error);
    CHECK(id == "user/My Tone");

    // Same name, not overwriting: a second file, not a replaced one.
    const auto second = lib.save(info, rig, {}, error);
    CHECK(second == "user/My Tone 2");

    // Overwrite with a new name renames the file.
    info.name = "Renamed";
    CHECK(lib.save(info, rig, id, error) == "user/Renamed");
    CHECK_FALSE(userDir.dir.getChildFile("My Tone.openrig").exists());

    // Presets in subfolders are listed too.
    userDir.dir.getChildFile("Live").createDirectory();
    presets::PresetInfo opener;
    opener.name = "Set Opener";
    userDir.dir.getChildFile("Live/Set Opener.openrig")
        .replaceWithText(juce::String(presets::makePreset(opener, rig).dump()));
    // Junk is skipped.
    userDir.dir.getChildFile("broken.openrig").replaceWithText("{ nope");

    std::vector<std::string> userIds;
    for (const auto& e : lib.list())
        if (!e.factory)
            userIds.push_back(e.id);
    CHECK(userIds == std::vector<std::string>{"user/My Tone 2", "user/Renamed", "user/Live/Set Opener"});

    // Names can't escape the folder, and factory presets can't be removed.
    presets::PresetInfo readInfo;
    json readRig;
    CHECK_FALSE(lib.read("user/../outside", readInfo, readRig, error));
    CHECK_FALSE(lib.remove("factory/amber-crunch", error));
    CHECK(lib.remove("user/Renamed", error));
    CHECK_FALSE(lib.read("user/Renamed", readInfo, readRig, error));

    info.name = "";
    CHECK(lib.save(info, rig, {}, error).empty());

    // Import copies a file in; export writes any preset out.
    const auto outside = juce::File::createTempFile(".openrig");
    REQUIRE(lib.exportTo("factory/jazz-box", outside, error));
    const auto imported = lib.importFile(outside, error);
    CHECK(imported == "user/Jazz Box");
    REQUIRE(lib.read(imported, readInfo, readRig, error));
    CHECK(readInfo.name == "Jazz Box");
    outside.deleteFile();
}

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
    prepare(proc);
    UiController ui(proc);
    ui.handle("getState", json::object());

    const int amp = firstNode(proc, "b0.amp");
    const auto ampBlock = proc.rig().find(amp);
    const auto original = proc.captureRig();
    CHECK_FALSE(proc.history().canUndo());

    // A knob drag: many values, one undo step.
    for (float v : {5.5f, 6.0f, 6.5f, 7.0f})
        REQUIRE(ui.handle("setParam", {{"node", amp}, {"param", "gain"}, {"value", v}})["ok"] == true);
    CHECK(proc.history().undoLabel() == "Gain");
    CHECK(proc.currentPreset().modified);

    REQUIRE(ui.handle("undo", json::object())["ok"] == true);
    CHECK(proc.captureRig() == original);
    CHECK(proc.rig().find(amp) == ampBlock); // same block: nothing rebuilt
    CHECK_FALSE(proc.history().canUndo());
    CHECK(ui.handle("undo", json::object())["ok"] == false);

    REQUIRE(ui.handle("redo", json::object())["ok"] == true);
    const auto& params = proc.rig().find(amp)->params();
    CHECK(params.get(params.indexOf("gain")) == 7.0f);

    // Structural edits undo too.
    const auto beforeAdd = proc.captureRig();
    const auto added = ui.handle("addGear", {{"zone", "pre"}, {"type", "overdrive"}});
    REQUIRE(added["ok"] == true);
    REQUIRE(ui.handle("removeGear", {{"node", amp}})["ok"] == true);
    CHECK(proc.rig().zone("b0.amp").empty());
    REQUIRE(ui.handle("undo", json::object())["ok"] == true);
    CHECK(proc.rig().zone("b0.amp").size() == 1);
    CHECK(proc.rig().zone("b0.amp").front()->nodeId == amp); // ids survive
    REQUIRE(ui.handle("undo", json::object())["ok"] == true);
    CHECK(proc.captureRig() == beforeAdd);

    // A failed edit leaves no step behind.
    const auto steps = proc.history().undoLabel();
    CHECK(ui.handle("addGear", {{"zone", "b0.amp"}, {"type", "overdrive"}})["ok"] == false);
    CHECK(proc.history().undoLabel() == steps);
}

TEST_CASE("A/B keeps two versions of the rig to compare", "[presets][ab]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    OpenRigProcessor proc;
    std::string error;
    REQUIRE(proc.loadPreset("factory/amber-crunch", error));
    const int amp = firstNode(proc, "b0.amp");
    const auto a = proc.captureRig();

    proc.selectAb(1); // B starts as a copy of A
    CHECK(proc.activeAbSlot() == 1);
    CHECK(proc.captureRig() == a);
    proc.rig().find(amp)->params().set("gain", 9.0f);
    const auto b = proc.captureRig();

    proc.selectAb(0);
    CHECK(proc.captureRig() == a);
    proc.selectAb(1);
    CHECK(proc.captureRig() == b);

    // Copy B over A.
    proc.copyAb();
    proc.selectAb(0);
    CHECK(proc.captureRig() == b);

    // Undoing a switch switches back, slot and all.
    REQUIRE(proc.undo());
    CHECK(proc.activeAbSlot() == 1);
    CHECK(proc.captureRig() == b);
    proc.selectAb(0);
    CHECK(proc.captureRig() == b); // A still holds the copy

    // Loading a preset resets A/B.
    REQUIRE(proc.loadPreset("factory/jazz-box", error));
    CHECK(proc.activeAbSlot() == 0);
}

TEST_CASE("Moved captures and IRs are found again by name and hash", "[presets][files]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    const auto scratch = juce::File::createTempFile("openrig-files");
    scratch.createDirectory();
    const auto saved = engine::fileSearchRoots();
    engine::setFileSearchRoots({scratch.getChildFile("library")});

    // Known answer: SHA-256("abc").
    const auto abc = scratch.getChildFile("abc.txt");
    abc.replaceWithText("abc");
    CHECK(engine::sha256Of(abc) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(engine::sha256Of(scratch.getChildFile("missing")).empty());

    // A capture and an IR, referenced by a saved rig.
    const auto original = scratch.getChildFile("original");
    original.createDirectory();
    const auto model = original.getChildFile("my capture.nam");
    REQUIRE(test::exampleModel("wavenet.nam").copyFileTo(model));
    juce::AudioBuffer<float> ir(1, 2400);
    ir.clear();
    ir.setSample(0, 0, 1.0f);
    ir.setSample(0, 100, 0.5f);
    const auto irFile = test::writeWav("relocate-ir.wav", ir, 48000.0);
    const auto irCopy = original.getChildFile("my cab.wav");
    REQUIRE(irFile.copyFileTo(irCopy));

    OpenRigProcessor proc;
    proc.setChain({proc.createBlock("nam"), proc.createBlock("ircab")});
    auto* nam = dynamic_cast<gear::NamAmpBlock*>(proc.rig().zone("b0.amp").front().get());
    auto* cab = dynamic_cast<gear::IrCabBlock*>(proc.rig().zone("b0.cab").front().get());
    REQUIRE(nam != nullptr);
    REQUIRE(cab != nullptr);
    nam->loadModel(model);
    cab->loadIr(irCopy);
    proc.waitForLoads();
    const auto rig = proc.captureRig();
    const auto& namJson = rig["zones"]["b0.amp"][0];
    CHECK(namJson["model"] == model.getFullPathName().toStdString());
    CHECK(namJson["modelSha256"] == engine::sha256Of(model));
    CHECK(rig["zones"]["b0.cab"][0]["irSha256"] == engine::sha256Of(irCopy));

    // Move both into the library folder, the capture under a new name.
    const auto library = scratch.getChildFile("library/sub");
    library.createDirectory();
    REQUIRE(model.moveFileTo(library.getChildFile("renamed capture.nam")));
    REQUIRE(irCopy.moveFileTo(library.getChildFile("my cab.wav")));

    OpenRigProcessor other;
    REQUIRE(other.restoreRig(rig));
    other.waitForLoads();
    auto* nam2 = dynamic_cast<gear::NamAmpBlock*>(other.rig().zone("b0.amp").front().get());
    auto* cab2 = dynamic_cast<gear::IrCabBlock*>(other.rig().zone("b0.cab").front().get());
    CHECK(nam2->modelFile() == library.getChildFile("renamed capture.nam")); // by hash
    CHECK(nam2->status() == gear::LoadStatus::Ready);
    CHECK(cab2->irFile() == library.getChildFile("my cab.wav")); // by name
    CHECK(cab2->status() == gear::LoadStatus::Ready);

    // Nothing to find: the saved path is kept, and loading fails visibly.
    library.getChildFile("renamed capture.nam").deleteFile();
    OpenRigProcessor third;
    REQUIRE(third.restoreRig(rig));
    third.waitForLoads();
    auto* nam3 = dynamic_cast<gear::NamAmpBlock*>(third.rig().zone("b0.amp").front().get());
    CHECK(nam3->status() == gear::LoadStatus::Failed);
    CHECK(third.captureRig()["zones"]["b0.amp"][0]["model"] == model.getFullPathName().toStdString());

    engine::setFileSearchRoots(saved);
    irFile.deleteFile();
    scratch.deleteRecursively();
}

TEST_CASE("The UI lists, loads and saves presets and sees the session state", "[presets][ui]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    ScopedDir settingsDir("OPENRIG_SETTINGS_DIR");
    OpenRigProcessor proc;
    UiController ui(proc);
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
    const int amp = proc.rig().zone("b0.amp").front()->nodeId;
    ui.handle("setParam", {{"node", amp}, {"param", "gain"}, {"value", 4.0}});
    events = ui.poll();
    REQUIRE(events[0].name == "values");
    CHECK(events[0].payload["session"]["preset"]["modified"] == true);
    CHECK(events[0].payload["session"]["undo"]["label"] == "Gain");

    // Saving a factory preset makes a user copy.
    json info = presets::infoToJson(proc.currentPreset().info);
    info["name"] = "My Glass";
    const auto saved = ui.handle("savePreset", {{"info", info}, {"overwrite", true}});
    REQUIRE(saved["ok"] == true);
    CHECK(saved["id"] == "user/My Glass");
    CHECK(proc.currentPreset().id == "user/My Glass");
    CHECK(ui.handle("deletePreset", {{"id", "factory/glass-clean"}})["ok"] == false);
    CHECK(ui.handle("deletePreset", {{"id", "user/My Glass"}})["ok"] == true);
    CHECK(proc.currentPreset().modified); // loaded but no longer saved

    REQUIRE(ui.handle("selectAb", {{"slot", 1}})["ok"] == true);
    events = ui.poll();
    CHECK(events[0].payload["session"]["ab"] == 1);
}

// Prints each factory preset's output level and peak (run with
// "[.calibrate]" when adjusting presets or amp trims).
TEST_CASE("Factory preset levels", "[.calibrate]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    OpenRigProcessor proc;
    prepare(proc);
    {
        const auto out = play(proc, test::pluckedString(48000.0, 2.0));
        std::printf("%-28s %7.2f dBFS RMS  peak %6.2f dBFS\n", "(default rig)", levelDb(out, 24000),
                    juce::Decibels::gainToDecibels(test::peak(out.getReadPointer(0), out.getNumSamples())));
    }
    for (const auto& e : proc.presetLibrary().list())
    {
        std::string error;
        if (!e.factory || !proc.loadPreset(e.id, error))
            continue;
        proc.waitForLoads();
        proc.serviceMessageThread();
        const auto out = play(proc, test::pluckedString(48000.0, 2.0));
        std::printf("%-28s %7.2f dBFS RMS  peak %6.2f dBFS\n", e.id.c_str(), levelDb(out, 24000),
                    juce::Decibels::gainToDecibels(test::peak(out.getReadPointer(0), out.getNumSamples())));
    }
}

TEST_CASE("A model's settings can be copied, pasted and saved as its own presets", "[presets][ui]")
{
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    UiController ui(proc);
    ui.handle("getState", nlohmann::json::object());
    const auto add = [&](const char* type) {
        return ui.handle("addGear", {{"zone", "pre"}, {"type", type}})["node"].get<int>();
    };
    const int a = add("overdrive"), b = add("overdrive"), c = add("chorus");
    const auto drive = [&](int node) {
        auto& p = proc.rig().find(node)->params();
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
    CHECK_FALSE(proc.rig().find(b)->isBypassed());
    // It's one undo step.
    std::string error;
    REQUIRE(proc.undo());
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
    for (const auto& e : proc.presetLibrary().list())
        CHECK(e.factory);
    CHECK(ui.handle("modelPresetDelete", {{"type", "overdrive"}, {"name", name}})["presets"].empty());
}

TEST_CASE("Preferences: cab link, the global cab bypass and the preset tempo source", "[presets][ui][prefs]")
{
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    ScopedDir settingsDir("OPENRIG_SETTINGS_DIR");
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc);
    ui.handle("getState", nlohmann::json::object());
    const auto ampId = [&] { return proc.rig().zone("b0.amp").front()->nodeId; };
    const auto cabType = [&] { return proc.rig().zone("b0.cab").front()->typeId(); };
    const auto set = [&](const char* key, nlohmann::json value) {
        REQUIRE(ui.handle("setSetting", {{"key", key}, {"value", value}})["ok"] == true);
    };

    SECTION("changing the amp brings its cab along")
    {
        REQUIRE(cabType() == "cab.vintage412");
        proc.rig().zone("b0.cab").front()->setBypassed(true);
        REQUIRE(ui.handle("replaceGear", {{"node", ampId()}, {"type", "amp.clearwater"}})["ok"] == true);
        CHECK(cabType() == "cab.open112");
        CHECK(proc.rig().zone("b0.cab").front()->isBypassed()); // the slot's on/off stays
        // One undo step takes both back.
        REQUIRE(proc.undo());
        CHECK(proc.rig().zone("b0.amp").front()->typeId() == "amp.amberline");
        CHECK(cabType() == "cab.vintage412");
        // A capture has no cab of its own to bring.
        REQUIRE(ui.handle("replaceGear", {{"node", ampId()}, {"type", "nam"}})["ok"] == true);
        CHECK(cabType() == "cab.vintage412");
        // A loaded IR is left alone.
        REQUIRE(ui.handle("replaceGear",
                          {{"node", proc.rig().zone("b0.cab").front()->nodeId}, {"type", "ircab"}})["ok"] == true);
        REQUIRE(ui.handle("replaceGear", {{"node", ampId()}, {"type", "amp.ironclad"}})["ok"] == true);
        CHECK(cabType() == "ircab");
        // An empty cab slot gets the amp's cab.
        REQUIRE(ui.handle("removeGear", {{"node", proc.rig().zone("b0.cab").front()->nodeId}})["ok"] == true);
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
        auto& cab = *proc.rig().zone("b0.cab").front();
        const double withCab = level();
        cab.setBypassed(true);
        const double without = level();
        cab.setBypassed(false);
        REQUIRE(std::abs(withCab - without) > 0.05 * withCab);

        set("cabBypass", true);
        CHECK(proc.cabsBypassed());
        CHECK(level() == Catch::Approx(without).epsilon(0.05));
        CHECK_FALSE(cab.isBypassed()); // the preset's own state is untouched
        // Still off after loading another preset and after swapping the cab.
        std::string error;
        REQUIRE(proc.loadPreset(proc.presetLibrary().list().front().id, error));
        for (const auto& c : proc.rig().zone("b0.cab"))
            CHECK(c->isSilenced());
        if (!proc.rig().zone("b0.cab").empty())
        {
            REQUIRE(ui.handle("replaceGear", {{"node", proc.rig().zone("b0.cab").front()->nodeId},
                                              {"type", "cab.studio212"}})["ok"] == true);
            CHECK(proc.rig().zone("b0.cab").front()->isSilenced());
            CHECK_FALSE(proc.rig().zone("b0.cab").front()->isBypassed());
        }
        set("cabBypass", false);
        for (const auto& c : proc.rig().zone("b0.cab"))
            CHECK(c->isSilenced() == c->isBypassed());
        CHECK(host.runNoise(256, 10) == 0);
    }

    SECTION("with the preset tempo source, presets carry and set the tempo")
    {
        proc.setAppTempo(96.0);
        // Global source: nothing stored, nothing applied.
        auto saved = ui.handle("savePreset", {{"info", {{"name", "No Tempo"}}}});
        REQUIRE(saved["ok"] == true);
        CHECK(proc.currentPreset().info.tempo == 0.0);

        set("tempoSource", "preset");
        saved = ui.handle("savePreset", {{"info", {{"name", "Slow One"}}}});
        REQUIRE(saved["ok"] == true);
        const auto slow = saved["id"].get<std::string>();
        CHECK(proc.currentPreset().info.tempo == Catch::Approx(96.0));
        proc.setAppTempo(150.0);
        std::string error;
        REQUIRE(proc.loadPreset(slow, error));
        CHECK(proc.appTempo() == Catch::Approx(96.0));

        set("tempoSource", "global");
        proc.setAppTempo(150.0);
        REQUIRE(proc.loadPreset(slow, error));
        CHECK(proc.appTempo() == Catch::Approx(150.0));
    }
}
