// The looper and tempo from the processor, footswitches and the UI.
#include "app/UiController.h"
#include "engine/Looper.h"
#include "plugin/PluginProcessor.h"
#include "recorder/AudioFiles.h"
#include "support/Env.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdlib>

using namespace openrig;
using engine::Looper;
using State = Looper::State;

TEST_CASE("The processor runs the looper and MIDI footswitches drive it", "[looper][processor][midi]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.core().session().setChain({});
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    proc.core().looper().setMaxSeconds(20.0);
    proc.core().looper().enable();

    auto setup = proc.core().midi().setup();
    engine::MidiBinding track1;
    track1.target = engine::MidiTarget::Command;
    track1.id = "looper.track1";
    track1.cc = 60;
    engine::MidiBinding playStop = track1;
    playStop.id = "looper.playStop";
    playStop.cc = 61;
    setup.global = {track1, playStop};
    proc.core().midi().setSetup(setup);

    std::size_t allocs = 0;
    auto play = [&](int blocks, float level, int cc = -1) {
        for (int b = 0; b < blocks; ++b)
        {
            host.midi.clear();
            if (cc >= 0 && b == 0)
                host.midi.addEvent(juce::MidiMessage::controllerEvent(1, cc, 127), 0);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                    host.buffer.setSample(ch, i, level);
            test::AllocationGuard guard;
            test::processRealtime(proc, host.buffer, host.midi);
            allocs += guard.allocations();
            proc.core().service();
        }
        host.midi.clear();
    };
    play(2, 0.0f);
    play(40, 0.25f, 60); // footswitch: record 40 blocks
    play(1, 0.0f, 60);   // footswitch: close, then overdub (REC→OD→PLAY)
    auto status = proc.core().looper().engine().status();
    CHECK(status.tracks[0].state == State::Overdubbing);
    CHECK(status.cycle == 40 * 256);
    play(1, 0.0f, 60); // footswitch: play
    play(20, 0.0f);
    // Silence in, the loop out.
    CHECK(host.buffer.getSample(0, 100) == Catch::Approx(0.25f).margin(1e-4));
    play(1, 0.0f, 61); // stop all, at the loop's end
    play(45, 0.0f);
    CHECK(proc.core().looper().engine().status().tracks[0].state == State::Stopped);
    CHECK(host.buffer.getMagnitude(0, 0, 256) < 1e-6f);
    CHECK(allocs == 0);
}

TEST_CASE("Tap tempo follows four or more taps", "[tempo]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    CHECK(session.tempo() == 120.0);
    session.tapTempo(1000.0);
    session.tapTempo(1500.0);
    session.tapTempo(2000.0);
    CHECK(session.tempo() == 120.0); // three taps aren't enough
    session.tapTempo(2500.0);
    CHECK(session.tempo() == Catch::Approx(120.0));
    session.tapTempo(2900.0); // speeding up
    CHECK(session.tempo() > 120.0);
    session.tapTempo(9000.0); // a long gap starts again
    CHECK(session.tempo() > 120.0);
    session.setTempo(1000.0);
    CHECK(session.tempo() == 300.0);

    juce::MemoryBlock state;
    session.setTempo(96.0);
    proc.getStateInformation(state);
    OpenRigProcessor other;
    other.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(other.core().session().tempo() == 96.0);
}

TEST_CASE("The UI drives the looper and the tempo, and exports loops", "[looper][ui]")
{
    test::ScopedJuce juce;
    const auto dir = juce::File::createTempFile("openrig-looper");
    dir.createDirectory();
#if JUCE_WINDOWS
    _putenv_s("OPENRIG_SETTINGS_DIR", dir.getFullPathName().toRawUTF8());
#else
    test::setEnv("OPENRIG_SETTINGS_DIR", dir.getFullPathName().toRawUTF8());
#endif
    {
        OpenRigProcessor proc;
        proc.core().session().setChain({});
        test::TestHost host(proc);
        host.prepare(48000.0, 256);
        UiController ui(proc.core());
        ui.handle("getState", nlohmann::json::object());

        CHECK(ui.handle("setTempo", {{"bpm", 90.5}})["tempo"] == 90.5);
        CHECK(proc.core().session().tempo() == 90.5);
        CHECK(ui.handle("tapTempo", nlohmann::json::object())["ok"] == true);

        // Commands before the looper is on fail cleanly.
        CHECK(ui.handle("looper", {{"op", "press"}})["ok"] == false);
        // Settings made in one session apply when it's next enabled.
        CHECK(ui.handle("setLooper",
                        {{"stopMode", "sudden"}, {"modes", {"recPlayOd", "recOdPlay"}}, {"maxSeconds", 20}})["ok"] ==
              true);
        const auto on = ui.handle("looperEnable", nlohmann::json::object());
        REQUIRE(on["ok"] == true);
        CHECK(on["looper"]["stopMode"] == "sudden");
        CHECK(on["looper"]["tracks"][0]["mode"] == "recPlayOd");
        CHECK(on["looper"]["maxSeconds"] == 20.0);
        CHECK(ui.handle("looper", {{"op", "fly"}})["ok"] == false);

        const auto blocks = [&](int n, float level) {
            for (int b = 0; b < n; ++b)
            {
                host.midi.clear();
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 256; ++i)
                        host.buffer.setSample(ch, i, level);
                test::processRealtime(proc, host.buffer, host.midi);
            }
        };
        REQUIRE(ui.handle("looper", {{"op", "press"}, {"track", 0}})["ok"] == true);
        blocks(20, 0.25f);
        ui.handle("looper", {{"op", "press"}, {"track", 0}});
        blocks(2, 0.0f);

        // The meters event carries the looper's state.
        nlohmann::json status;
        for (auto& e : ui.poll())
            if (e.name == "meters" && e.payload.contains("looper"))
                status = e.payload["looper"];
        REQUIRE(status.is_object());
        CHECK(status["tracks"][0]["state"] == "playing");
        CHECK(status["cycle"] == Catch::Approx(20 * 256 / 48000.0));

        // Export: the dialog's path gets a 24-bit WAV of the loop.
        const auto wav = dir.getChildFile("loop.wav");
        std::string suggested;
        ui.setFileChooser([&](const std::string&, const std::string&, const std::string& saveAs, auto done) {
            suggested = saveAs;
            done(wav.getFullPathName().toStdString());
        });
        REQUIRE(ui.handle("exportLoop", {{"which", "1"}})["ok"] == true);
        CHECK(suggested == "Loop Track 1.wav");
        std::string error;
        const auto read = readAudioFile(wav, 48000.0, error);
        INFO(error);
        REQUIRE(read.getNumSamples() == 20 * 256);
        CHECK(read.getSample(0, 1000) == Catch::Approx(0.25f).margin(1e-4));
        CHECK(ui.handle("exportLoop", {{"which", "2"}})["ok"] == false); // empty

        // The settings were saved for next time.
        Settings settings(Settings::defaultFile());
        CHECK(settings.all()["looper"]["stopMode"] == "sudden");
    }
#if JUCE_WINDOWS
    _putenv_s("OPENRIG_SETTINGS_DIR", "");
#else
    test::unsetEnv("OPENRIG_SETTINGS_DIR");
#endif
    dir.deleteRecursively();
}
