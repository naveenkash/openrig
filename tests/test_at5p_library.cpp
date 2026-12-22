// Imported .at5p presets in the library, and real files.
#include "app/UiController.h"
#include "gear/Registry.h"
#include "plugin/PluginProcessor.h"
#include "presets/At5pImport.h"
#include "presets/PresetLibrary.h"
#include "support/At5pFixtures.h"
#include "support/Env.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <iostream>
#include <map>
#include <thread>

using namespace openrig;
using Catch::Approx;
using json = nlohmann::json;
using namespace openrig::test;

namespace {

const std::string kLeadAmp =
    amp('A', "8fe96936-5178-4950-9b80-d89c32534bad",
        "PreAmp_JCM800AT4=\"6.5\" Bass_JCM800AT4=\"4\" Middle_JCM800AT4=\"7\" "
        "Treble_JCM800AT4=\"5.5\" Presence_JCM800AT4=\"3\" "
        "Master_JCM800AT4=\"2.5\" Sensitivity_JCM800AT4=\"1\"");

struct Scratch
{
    juce::File dir = juce::File::createTempFile("openrig-at5p");
    Scratch() { dir.createDirectory(); }
    ~Scratch() { dir.deleteRecursively(); }
};

} // namespace

TEST_CASE("An imported .at5p is saved to the library, loads and plays", "[presets][at5p]")
{
    test::ScopedJuce juce;
    Scratch scratch;
    test::setEnv("OPENRIG_PRESETS_DIR", scratch.dir.getChildFile("Presets").getFullPathName().toRawUTF8());
    {
        const std::string studio =
            "<Studio DI_Mute=\"1\" Cab1_Bus_Level=\"0\" Cab1_Bus_Pan=\"0\" Cab1_Bus_Mute=\"0\" "
            "Cab2_Bus_Level=\"0\" Cab2_Bus_Pan=\"1\" "
            "Cab2_Bus_Mute=\"0\"/>";
        const auto source = scratch.dir.getChildFile("My Tone.at5p");
        REQUIRE(source.replaceWithText(preset(
            "Chain12", section("StompA1", {{kOverScream, "Drive=\"2\" Tone=\"5\""}}) + kLeadAmp +
                           amp('B', "e3d7fcaa-742f-421c-902e-5f04c0290b96", "Volume_AmpVoxAC30BrianMay=\"10\"") +
                           cab('A') + cab('B') + studio +
                           section("RackMaster",
                                   {{kDigitalDelay, "DelayTime=\"300\" Feedback=\"20\" Mix=\"15\" BPMSync=\"0\""}}))));

        OpenRigProcessor proc;
        auto& session = proc.core().session();
        test::TestHost host(proc);
        host.prepare(48000.0, 256);
        presets::ImportReport report;
        std::string error;
        const auto id = session.presetLibrary().importFile(source, error, &report);
        INFO(error);
        REQUIRE(id == "user/My Tone");
        CHECK(report.name == "My Tone");

        REQUIRE(session.loadPreset(id, error));
        CHECK(session.rig().chainType() == engine::ChainType::Split2);
        REQUIRE(session.rig().zone("b0.amp").size() == 1);
        REQUIRE(session.rig().zone("b1.cab").size() == 1);
        REQUIRE(session.rig().zone("master").size() == 1);
        CHECK(session.rig().zone("master").front()->params().get(0) == Approx(300.0f));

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

        // A note comes out of both sides (path A is panned left, path B right), finite and audible.
        double peak[2] = {0.0, 0.0};
        for (int block = 0; block < 200; ++block)
        {
            for (int i = 0; i < 256; ++i)
            {
                const int n = block * 256 + i;
                const float s =
                    0.2f * std::sin(static_cast<float>(n) * 2.0f * juce::MathConstants<float>::pi * 196.0f / 48000.0f);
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

        // The Import button offers .at5p, loads the preset, and tells the window once what became what.
        UiController ui(proc.core());
        ui.poll();
        std::string patterns;
        ui.setFileChooser([&](const std::string&, const std::string& p, const std::string&, auto done) {
            patterns = p;
            done(source.getFullPathName().toStdString());
        });
        REQUIRE(ui.handle("importPreset", {})["ok"] == true);
        CHECK(patterns.find("*.at5p") != std::string::npos);
        CHECK(session.currentPreset().id == "user/My Tone 2");
        json told;
        for (const auto& e : ui.poll())
            if (e.name == "rig")
                told = e.payload["session"]["imported"];
        REQUIRE(told.is_object());
        CHECK(told["name"] == "My Tone");
        CHECK(told["lines"].size() == report.lines.size());
        CHECK(told["lines"][0]["source"] == "OverScream");
        CHECK(told["lines"][0]["target"] == report.lines[0].target); // the parts reach the window too
        CHECK_FALSE(report.lines[0].target.empty());

        const auto junk = scratch.dir.getChildFile("junk.at5p");
        junk.replaceWithText("not a preset");
        ui.setFileChooser([&](const std::string&, const std::string&, const std::string&, auto done) {
            done(junk.getFullPathName().toStdString());
        });
        REQUIRE(ui.handle("importPreset", {})["ok"] == true);
        CHECK(session.currentPreset().id == "user/My Tone 2");
        CHECK(ui.snapshot()["session"]["error"].get<std::string>().find("AmpliTube") != std::string::npos);
    }
    test::unsetEnv("OPENRIG_PRESETS_DIR");
}

// For checking real files by hand: OPENRIG_AT5P_DIR=<folder> openrig_tests "[.at5p-files]"
// OPENRIG_AT5P_OUT=<folder> also saves each as a preset there, as the Import button does.
TEST_CASE("Real .at5p files import", "[.at5p-files]")
{
    test::ScopedJuce juce;
    const juce::File dir{juce::SystemStats::getEnvironmentVariable("OPENRIG_AT5P_DIR", {})};
    REQUIRE(dir.isDirectory());
    const auto saveTo = juce::SystemStats::getEnvironmentVariable("OPENRIG_AT5P_OUT", {});
    const bool quiet = juce::SystemStats::getEnvironmentVariable("OPENRIG_AT5P_QUIET", {}).isNotEmpty();
    int files = 0, read = 0;
    std::map<std::string, int> refused, kinds, leftOut;
    for (const auto& entry : juce::RangedDirectoryIterator(dir, true, "*.at5p", juce::File::findFiles))
    {
        ++files;
        presets::ImportedPreset out;
        std::string error;
        const bool ok = presets::importAt5p(entry.getFile(), out, error);
        if (ok)
            checkParts(out.report);
        if (!ok)
        {
            ++refused[error.substr(0, 60)];
            continue;
        }
        ++read;
        if (saveTo.isNotEmpty())
            CHECK_FALSE(presets::PresetLibrary(juce::File(saveTo).getChildFile("Presets"))
                            .importFile(entry.getFile(), error)
                            .empty());
        if (!quiet)
            std::cout << "\n== " << entry.getFile().getFileName() << "\n";
        for (const auto& l : out.report.lines)
        {
            ++kinds[l.kind == presets::ImportLine::Kind::Substituted ? "became"
                    : l.kind == presets::ImportLine::Kind::Skipped   ? "left out"
                                                                     : "other"];
            if (l.kind == presets::ImportLine::Kind::Skipped)
                ++leftOut[l.source + ": " +
                          l.text.substr(l.text.rfind(": ") == std::string::npos ? 0 : l.text.rfind(": ") + 2)];
            if (!quiet)
                std::cout << "  [" << static_cast<int>(l.kind) << "] " << l.source << (l.source.empty() ? "" : ": ")
                          << l.text << "\n";
        }
    }
    std::cout << "\n" << files << " files, " << read << " read\n";
    for (const auto& [why, n] : refused)
        std::cout << "  refused " << n << ": " << why << "\n";
    for (const auto& [kind, n] : kinds)
        std::cout << "  " << kind << ": " << n << "\n";
    for (const auto& [what, n] : leftOut)
        std::cout << "  left out x" << n << " " << what << "\n";
    CHECK(read > 0);
}
