// Presets, A/B and undo (M5, F10-F13): the file format, the library, exact
// round trips through presets and the plugin state, and file relocation.
#include "engine/FileRef.h"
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

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <thread>

using namespace openrig;
using nlohmann::json;
using namespace openrig::test;

namespace {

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
        proc.core().service();
    }
    return input;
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
        proc.core().service();
    };
    const auto ready = [&] {
        if (!proc.core().session().isRigSettled())
            return false;
        for (const auto& b : proc.core().session().rig().allBlocks())
            if (!b->isSettled())
                return false;
        return true;
    };
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    bool ok = false;
    for (int i = 0; !ok && std::chrono::steady_clock::now() < deadline; ++i)
    {
        proc.core().session().waitForLoads();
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
    auto& session = proc.core().session();
    prepare(proc);

    const auto all = session.presetLibrary().list();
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
        REQUIRE(session.presetLibrary().read(e.id, info, rig, error));
        for (const auto& [zone, list] : rig["zones"].items())
            for (const auto& b : list)
            {
                INFO(b["type"]);
                const auto* gear = gear::Registry::instance().find(b["type"].get<std::string>());
                REQUIRE(gear != nullptr);
                // Every saved parameter exists on the block.
                auto block = session.createBlock(b["type"].get<std::string>());
                for (const auto& [id, value] : b["params"].items())
                {
                    INFO(id);
                    CHECK(block->params().indexOf(id) >= 0);
                }
            }

        REQUIRE(session.loadPreset(e.id, error));
        CHECK(session.currentPreset().id == e.id);
        CHECK_FALSE(session.currentPreset().modified);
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

// One note can be a lucky one: a clean preset's peaks move by several dB with
// the note, the echoes it lands on and where a chorus is in its sweep.
TEST_CASE("Factory presets keep their headroom whatever note is played", "[presets][factory]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    OpenRigProcessor proc;
    prepare(proc);
    for (const auto& e : proc.core().session().presetLibrary().list())
    {
        if (!e.factory)
            continue;
        std::string error;
        REQUIRE(proc.core().session().loadPreset(e.id, error));
        for (unsigned note = 1; note <= 12; ++note)
        {
            REQUIRE(settle(proc)); // a pause: the loudest note is the first one a compressor hears
            const auto out = play(proc, test::pluckedString(48000.0, 2.0, 110.0, note));
            const float peak = juce::Decibels::gainToDecibels(test::peak(out.getReadPointer(0), out.getNumSamples()));
            INFO(e.id << ", note " << note << ": " << peak << " dBFS");
            CHECK(peak > -12.0f);
            CHECK(peak < -2.0f);
        }
    }
}

TEST_CASE("Presets round-trip exactly through save, load and the plugin state", "[presets][roundtrip]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    std::string error;

    OpenRigProcessor a;
    REQUIRE(a.core().session().loadPreset("factory/arena-lead", error));
    // Make it ours: odd values that would expose rounding.
    const int amp = firstNode(a, "b0.amp");
    a.core().session().rig().find(amp)->params().set("gain", 7.123456f);
    a.core().session().rig().find(amp)->setBypassed(false);
    a.core().session().rig().zone("pre").front()->setBypassed(true);
    const auto rig = a.core().session().captureRig();

    presets::PresetInfo info;
    info.name = "Round Trip";
    info.styles = {"Rock"};
    const auto id = a.core().session().savePreset(info, false, error);
    REQUIRE_FALSE(id.empty());
    CHECK(a.core().session().currentPreset().id == id);
    CHECK_FALSE(a.core().session().currentPreset().modified);

    // Load into a fresh processor: identical rig, value for value.
    OpenRigProcessor b;
    REQUIRE(b.core().session().loadPreset(id, error));
    CHECK(b.core().session().captureRig() == rig);
    CHECK(b.core().session().currentPreset().info.name == "Round Trip");

    // Saving it again writes the same file.
    const auto file = userDir.dir.getChildFile("Round Trip.openrig");
    REQUIRE(file.existsAsFile());
    const auto firstSave = file.loadFileAsString();
    REQUIRE_FALSE(b.core().session().savePreset(b.core().session().currentPreset().info, true, error).empty());
    CHECK(file.loadFileAsString() == firstSave);

    // A DAW session reload: the plugin state carries the rig, the preset
    // name, the modified flag and the other A/B slot.
    b.core().session().selectAb(1);
    b.core().session().rig().find(firstNode(b, "b0.amp"))->params().set("treble", 2.5f);
    b.core().session().beginEdit({}, "test");
    juce::MemoryBlock state;
    b.getStateInformation(state);

    OpenRigProcessor c;
    auto& session = c.core().session();
    c.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(session.captureRig() == b.core().session().captureRig());
    CHECK(session.currentPreset().id == b.core().session().currentPreset().id);
    CHECK(session.currentPreset().info == b.core().session().currentPreset().info);
    CHECK(session.currentPreset().modified);
    CHECK(session.activeAbSlot() == 1);
    session.selectAb(0);
    CHECK(session.captureRig() == rig);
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
    auto& session = proc.core().session();
    session.setChain({session.createBlock("nam"), session.createBlock("ircab")});
    auto* nam = dynamic_cast<gear::NamAmpBlock*>(session.rig().zone("b0.amp").front().get());
    auto* cab = dynamic_cast<gear::IrCabBlock*>(session.rig().zone("b0.cab").front().get());
    REQUIRE(nam != nullptr);
    REQUIRE(cab != nullptr);
    nam->loadModel(model);
    cab->loadIr(irCopy);
    session.waitForLoads();
    const auto rig = session.captureRig();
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
    auto& otherSession = other.core().session();
    REQUIRE(otherSession.restoreRig(rig));
    otherSession.waitForLoads();
    auto* nam2 = dynamic_cast<gear::NamAmpBlock*>(otherSession.rig().zone("b0.amp").front().get());
    auto* cab2 = dynamic_cast<gear::IrCabBlock*>(otherSession.rig().zone("b0.cab").front().get());
    CHECK(nam2->modelFile() == library.getChildFile("renamed capture.nam")); // by hash
    CHECK(nam2->status() == gear::LoadStatus::Ready);
    CHECK(cab2->irFile() == library.getChildFile("my cab.wav")); // by name
    CHECK(cab2->status() == gear::LoadStatus::Ready);

    // Nothing to find: the saved path is kept, and loading fails visibly.
    library.getChildFile("renamed capture.nam").deleteFile();
    OpenRigProcessor third;
    auto& thirdSession = third.core().session();
    REQUIRE(thirdSession.restoreRig(rig));
    thirdSession.waitForLoads();
    auto* nam3 = dynamic_cast<gear::NamAmpBlock*>(thirdSession.rig().zone("b0.amp").front().get());
    CHECK(nam3->status() == gear::LoadStatus::Failed);
    CHECK(thirdSession.captureRig()["zones"]["b0.amp"][0]["model"] == model.getFullPathName().toStdString());

    engine::setFileSearchRoots(saved);
    irFile.deleteFile();
    scratch.deleteRecursively();
}

// Prints each factory preset's output level and peak (run with
// "[.calibrate]" when adjusting presets or amp trims).
TEST_CASE("Factory preset levels", "[.calibrate]")
{
    test::ScopedJuce juce;
    ScopedDir userDir("OPENRIG_PRESETS_DIR");
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    prepare(proc);
    {
        const auto out = play(proc, test::pluckedString(48000.0, 2.0));
        std::printf("%-28s %7.2f dBFS RMS  peak %6.2f dBFS\n", "(default rig)", levelDb(out, 24000),
                    juce::Decibels::gainToDecibels(test::peak(out.getReadPointer(0), out.getNumSamples())));
    }
    for (const auto& e : session.presetLibrary().list())
    {
        std::string error;
        if (!e.factory || !session.loadPreset(e.id, error))
            continue;
        session.waitForLoads();
        proc.core().service();
        const auto out = play(proc, test::pluckedString(48000.0, 2.0));
        std::printf("%-28s %7.2f dBFS RMS  peak %6.2f dBFS\n", e.id.c_str(), levelDb(out, 24000),
                    juce::Decibels::gainToDecibels(test::peak(out.getReadPointer(0), out.getNumSamples())));
    }
}
