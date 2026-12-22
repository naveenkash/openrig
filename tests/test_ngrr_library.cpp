// Imported .ngrr racks in the library, and real files.
#include "app/UiController.h"
#include "gear/IrCabBlock.h"
#include "plugin/PluginProcessor.h"
#include "presets/NgrrImport.h"
#include "presets/PresetLibrary.h"
#include "support/Env.h"
#include "support/NgrrFixtures.h"
#include "support/TestHost.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <thread>

using namespace openrig;
using json = nlohmann::json;
using namespace openrig::test;

TEST_CASE("An imported rack is saved to the library, loads and plays", "[presets][ngrr]")
{
    test::ScopedJuce juce;
    Scratch scratch;
    test::setEnv("OPENRIG_PRESETS_DIR", scratch.dir.getChildFile("Presets").getFullPathName().toRawUTF8());
    {
        const auto amp = component("Ultrasonic", {{"On/Off", 1}, {"Gain", 0.6}, {"Master", 0.4}});
        const auto source = scratch.dir.getChildFile("My Rack.ngrr");
        const auto bytes = container(
            rack(component("Skreamer", {{"On/Off", 1}, {"Drive", 0.1}}) + component("Split", {}) + amp +
                 convolution(decayingIr(600), 0.0) + component("Split B", {}) + amp +
                 convolution(decayingIr(600), 0.0) + component("Split Mix", {{"Pan A", 0.0}, {"Pan B", 1.0}})));
        REQUIRE(source.replaceWithData(bytes.getData(), bytes.getSize()));

        OpenRigProcessor proc;
        auto& session = proc.core().session();
        test::TestHost host(proc);
        host.prepare(48000.0, 256);
        presets::ImportReport report;
        std::string error;
        const auto id = session.presetLibrary().importFile(source, error, &report);
        INFO(error);
        REQUIRE(id == "user/My Rack");
        CHECK(report.name == "My Rack"); // the file's name, not the one inside it
        CHECK(report.toJson()["lines"].size() == report.lines.size());
        CHECK(session.presetLibrary().importedIrDir().getNumberOfChildFiles(juce::File::findFiles) == 1);

        REQUIRE(session.loadPreset(id, error));
        CHECK(session.rig().chainType() == engine::ChainType::Split2);
        const auto cab = std::dynamic_pointer_cast<gear::IrCabBlock>(session.rig().zone("b1.cab").front());
        REQUIRE(cab != nullptr);
        // Silence until the IR is the one playing (it loads on another thread), bounded by time.
        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        const auto ready = [&] {
            if (!session.isRigSettled())
                return false;
            for (const auto& block : session.rig().allBlocks())
                if (!block->isSettled())
                    return false;
            return true;
        };
        bool settled = false;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        for (int i = 0; !settled && std::chrono::steady_clock::now() < deadline; ++i)
        {
            session.waitForLoads();
            buffer.clear();
            proc.processBlock(buffer, midi);
            proc.core().service();
            settled = i >= 4 && ready();
            if (!settled)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(settled);
        CHECK(cab->irFile().getParentDirectory() == session.presetLibrary().importedIrDir());

        // A plucked note comes out of both sides, finite and audible.
        double peak[2] = {0.0, 0.0};
        for (int block = 0; block < 200; ++block)
        {
            for (int i = 0; i < 256; ++i)
            {
                const int n = block * 256 + i;
                const float s = 0.2f * std::sin(n * 2.0f * juce::MathConstants<float>::pi * 196.0f / 48000.0f);
                buffer.setSample(0, i, s);
                buffer.setSample(1, i, s);
            }
            proc.processBlock(buffer, midi);
            for (int ch = 0; ch < 2; ++ch)
            {
                REQUIRE(std::isfinite(buffer.getMagnitude(ch, 0, 256)));
                if (block > 100)
                    peak[ch] = std::max(peak[ch], static_cast<double>(buffer.getMagnitude(ch, 0, 256)));
            }
        }
        CHECK(peak[0] > 0.01);
        CHECK(peak[1] > 0.01);

        // The Import button: the file dialog offers .ngrr, the preset loads, and the window is told once what became
        // what.
        UiController ui(proc.core());
        ui.poll();
        std::string patterns;
        ui.setFileChooser([&](const std::string&, const std::string& p, const std::string&, auto done) {
            patterns = p;
            done(source.getFullPathName().toStdString());
        });
        REQUIRE(ui.handle("importPreset", {})["ok"] == true);
        CHECK(patterns.find("*.ngrr") != std::string::npos);
        CHECK(session.currentPreset().id == "user/My Rack 2");
        json told;
        for (const auto& e : ui.poll())
            if (e.name == "rig")
                told = e.payload["session"]["imported"];
        REQUIRE(told.is_object());
        CHECK(told["name"] == "My Rack");
        CHECK(told["lines"].size() == report.lines.size());
        CHECK(told["lines"][0]["kind"] == "substituted");
        CHECK(told["lines"][0]["source"] == "Skreamer");
        for (const auto& e : ui.poll())
            if (e.name == "values" && e.payload.contains("session") && e.payload["session"].contains("imported"))
                CHECK(e.payload["session"]["imported"]["name"] == "");
        CHECK(ui.snapshot()["session"]["imported"]["name"] == "");

        // A file that isn't one is an error in the top bar, and nothing is loaded.
        const auto junk = scratch.dir.getChildFile("junk.ngrr");
        junk.replaceWithText("not a rack");
        ui.setFileChooser([&](const std::string&, const std::string&, const std::string&, auto done) {
            done(junk.getFullPathName().toStdString());
        });
        REQUIRE(ui.handle("importPreset", {})["ok"] == true);
        CHECK(session.currentPreset().id == "user/My Rack 2");
        CHECK(ui.snapshot()["session"]["error"].get<std::string>().find("Guitar Rig") != std::string::npos);
    }
    test::unsetEnv("OPENRIG_PRESETS_DIR");
}

// For checking real files by hand: OPENRIG_NGRR_DIR=<folder> openrig_tests "[.ngrr-files]"
TEST_CASE("Real .ngrr files import", "[.ngrr-files]")
{
    test::ScopedJuce juce;
    Scratch scratch;
    const juce::File dir{juce::SystemStats::getEnvironmentVariable("OPENRIG_NGRR_DIR", {})};
    REQUIRE(dir.isDirectory());
    for (const auto& entry : juce::RangedDirectoryIterator(dir, true, "*.ngrr", juce::File::findFiles))
    {
        presets::ImportedPreset out;
        std::string error;
        const bool ok = presets::importNgrr(entry.getFile(), scratch.dir, out, error);
        if (ok)
            checkParts(out.report);
        // OPENRIG_NGRR_OUT=<folder>: also save each as a preset there, as the Import button does.
        if (const auto saveTo = juce::SystemStats::getEnvironmentVariable("OPENRIG_NGRR_OUT", {}); saveTo.isNotEmpty())
            CHECK_FALSE(presets::PresetLibrary(juce::File(saveTo).getChildFile("Presets"))
                            .importFile(entry.getFile(), error)
                            .empty());
        std::cout << "\n== " << entry.getFile().getFileName() << (ok ? "" : ": " + error) << "\n";
        CHECK(ok);
        for (const auto& l : out.report.lines)
            std::cout << "  [" << static_cast<int>(l.kind) << "] " << l.source << (l.source.empty() ? "" : ": ")
                      << l.text << "\n";
        std::cout << out.rig.dump(1) << "\n";
    }
}
