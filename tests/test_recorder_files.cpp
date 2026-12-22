// The recorder from outside: files, the UI and footswitches.
#include "app/UiController.h"
#include "plugin/PluginProcessor.h"
#include "recorder/AudioFiles.h"
#include "recorder/Project.h"
#include "recorder/Session.h"
#include "support/RecorderFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using namespace openrig;
using recorder::Clip;
using Op = recorder::Recorder::Op;
using namespace openrig::test;

TEST_CASE("Projects save and open with their audio; files import; the mix bounces", "[recorder][files]")
{
    const auto dir = juce::File::createTempFile("openrig-project");
    dir.createDirectory();
    {
        Studio s;
        s.doc().tracks[2].arm = true;
        s.doc().tracks[2].input = recorder::Input::Stereo;
        s.session->changed();
        s.command(Op::Record);
        s.run(20, ramp);
        s.command(Op::Stop);
        s.silence(1);

        // A 44.1 kHz stereo file into the 48 kHz project.
        juce::AudioBuffer<float> backing(2, 44100);
        for (int i = 0; i < 44100; ++i)
        {
            backing.setSample(0, i, 0.1f);
            backing.setSample(1, i, -0.1f);
        }
        std::string error;
        const auto wav = dir.getChildFile("backing.wav");
        REQUIRE(writeAudioFile(wav, backing, 44100.0, 24, error));
        REQUIRE(s.session->import(wav, 5, 1000, error));
        const auto& t5 = s.doc().tracks[5];
        REQUIRE(t5.clips.size() == 1);
        CHECK(t5.rigBypass);
        CHECK(t5.name == "backing");
        CHECK(std::abs(t5.clips[0].length - 48000) <= 2);
        CHECK_FALSE(s.session->import(dir.getChildFile("missing.wav"), 5, 0, error));

        // Bounce: the stereo take and the backing, as the tracks play them.
        s.doc().tracks[5].volumeDb = -6.0f;
        s.session->changed();
        auto mix = s.session->bounce(error);
        INFO(error);
        REQUIRE(mix.getNumSamples() == 49000);
        CHECK(mix.getSample(0, 30000) == Catch::Approx(0.1f * 0.5012f).margin(1e-3));
        CHECK(mix.getSample(1, 30000) == Catch::Approx(-0.1f * 0.5012f).margin(1e-3));
        CHECK(mix.getSample(0, 2000) == Catch::Approx(ramp(2000 + 4 * Studio::block) + 0.1f * 0.5012f).margin(1e-3));

        REQUIRE(s.session->save(dir.getChildFile("Song"), error));
        CHECK_FALSE(s.session->modified());
        CHECK(dir.getChildFile("Song/project.json").existsAsFile());
    }
    {
        Studio s;
        std::string error;
        REQUIRE(s.session->open(dir.getChildFile("Song/project.json"), error));
        CHECK(s.doc().name == "Song");
        REQUIRE(s.doc().tracks[2].clips.size() == 1);
        const auto c = s.doc().tracks[2].clips[0];
        CHECK(s.doc().source(c.source)->audio->getNumChannels() == 2);
        CHECK(s.sourceAt(c, 100) == Catch::Approx(ramp(100 + 4 * Studio::block)));
        CHECK(s.doc().tracks[5].name == "backing");
        CHECK(s.session->takeMessage().empty());
        // With a file missing, its clips are left out and the user told.
        dir.getChildFile("Song/" + s.doc().source(c.source)->file).deleteFile();
        REQUIRE(s.session->open(dir.getChildFile("Song/project.json"), error));
        CHECK(s.doc().tracks[2].clips.empty());
        CHECK_FALSE(s.session->takeMessage().empty());
    }
    dir.deleteRecursively();
}

TEST_CASE("MIDI footswitches run the recorder's transport", "[recorder][midi]")
{
    Studio s;
    auto setup = s.proc.core().midi().setup();
    engine::MidiBinding play;
    play.target = engine::MidiTarget::Command;
    play.id = "recorder.playStop";
    play.cc = 70;
    auto rec = play;
    rec.id = "recorder.record";
    rec.cc = 71;
    auto rewind = play;
    rewind.id = "recorder.rewind";
    rewind.cc = 72;
    setup.global = {play, rec, rewind};
    s.proc.core().midi().setSetup(setup);
    s.silence(1);
    const auto press = [&](int cc) {
        s.host.midi.addEvent(juce::MidiMessage::controllerEvent(1, cc, 127), 0);
        s.silence(1);
        s.host.midi.clear();
    };
    s.doc().tracks[0].arm = true;
    s.session->changed();
    press(71);
    CHECK(s.status().recording);
    s.silence(10);
    press(70); // stop
    CHECK(s.status().transport == recorder::Recorder::Transport::Stopped);
    CHECK(s.doc().tracks[0].clips.size() == 1);
    press(72);
    CHECK(s.status().position == 0);
    press(70);
    CHECK(s.status().transport == recorder::Recorder::Transport::Playing);
    CHECK(s.allocs == 0);
}

TEST_CASE("The UI drives the recorder through the bridge", "[recorder][ui]")
{
    Studio s;
    UiController ui(s.proc.core());
    ui.handle("getState", nlohmann::json::object());
    const auto project = [&] {
        nlohmann::json p;
        for (auto& e : ui.poll())
            if (e.name == "recorder")
                p = e.payload;
        return p;
    };
    REQUIRE(ui.handle("recorderEnable", nlohmann::json::object())["ok"] == true);
    REQUIRE(ui.handle("recorderTrack", {{"track", 3}, {"arm", true}, {"name", "  Lead  "}, {"eq", {2, 0, -2}}})["ok"] ==
            true);
    auto p = project();
    REQUIRE(p.is_object());
    CHECK(p["tracks"][3]["name"] == "Lead");
    CHECK(p["tracks"][3]["arm"] == true);
    CHECK(p["rateOk"] == true);

    REQUIRE(ui.handle("recorder", {{"op", "record"}})["ok"] == true);
    s.run(30, ramp);
    ui.handle("recorder", {{"op", "stop"}});
    s.silence(1);
    p = project();
    REQUIRE(p["tracks"][3]["clips"].size() == 1);
    const auto clipId = p["tracks"][3]["clips"][0]["id"].get<std::uint32_t>();
    const auto source = p["tracks"][3]["clips"][0]["source"].get<std::string>();
    CHECK(p["sources"][source]["length"] == 30 * Studio::block);

    // The meters event carries the transport.
    nlohmann::json status;
    for (auto& e : ui.poll())
        if (e.name == "meters")
            status = e.payload["recorder"];
    CHECK(status["transport"] == "stopped");
    CHECK(status["frozen"][3] == 1.0);

    // Waveform overview: one byte per 256 samples.
    const auto peaks = ui.handle("recorderPeaks", {{"source", source}});
    REQUIRE(peaks["ok"] == true);
    juce::MemoryOutputStream decoded;
    REQUIRE(juce::Base64::convertFromBase64(decoded, juce::String(peaks["peaks"].get<std::string>())));
    CHECK(decoded.getDataSize() == 30);

    // Edits, undo, and an edit that can't happen leaving no undo step.
    REQUIRE(ui.handle("recorderEdit", {{"op", "split"}, {"clip", clipId}, {"at", 1000}})["ok"] == true);
    p = project();
    CHECK(p["tracks"][3]["clips"].size() == 2);
    CHECK(p["undoLabel"] == "Split Clip");
    CHECK(ui.handle("recorderEdit", {{"op", "split"}, {"clip", 999}, {"at", 1}})["ok"] == false);
    CHECK(project().is_null()); // nothing changed
    REQUIRE(ui.handle("recorderUndo", nlohmann::json::object())["ok"] == true);
    CHECK(project()["tracks"][3]["clips"].size() == 1);
    REQUIRE(ui.handle("recorderEdit", {{"op", "copy"}, {"clips", {clipId}}})["ok"] == true);
    const auto pasted = ui.handle("recorderEdit", {{"op", "paste"}, {"track", 6}, {"at", 48000}});
    REQUIRE(pasted["ok"] == true);
    CHECK(project()["tracks"][6]["clips"][0]["start"] == 48000);

    REQUIRE(ui.handle("recorderSet", {{"loop", {{"start", 100}, {"end", 5000}, {"on", true}}}, {"speed", 9.0}})["ok"] ==
            true);
    p = project();
    CHECK(p["loop"]["on"] == true);
    CHECK(p["settings"]["speed"] == 2.0);
    CHECK(p["modified"] == true);

    // A dropped file arrives in pieces and lands on the track.
    juce::AudioBuffer<float> audio(1, 4800);
    audio.clear();
    const auto temp = juce::File::createTempFile(".wav");
    std::string error;
    REQUIRE(writeAudioFile(temp, audio, 48000.0, 16, error));
    juce::MemoryBlock bytes;
    temp.loadFileAsData(bytes);
    const auto token = ui.handle("recorderUploadBegin", {{"name", "drums.wav"}})["token"].get<std::string>();
    const auto half = bytes.getSize() / 2;
    REQUIRE(ui.handle("recorderUploadChunk",
                      {{"token", token},
                       {"data", juce::Base64::toBase64(bytes.getData(), half).toStdString()}})["ok"] == true);
    REQUIRE(ui.handle("recorderUploadChunk",
                      {{"token", token},
                       {"data",
                        juce::Base64::toBase64(static_cast<const char*>(bytes.getData()) + half, bytes.getSize() - half)
                            .toStdString()}})["ok"] == true);
    REQUIRE(ui.handle("recorderUploadEnd", {{"token", token}, {"track", 7}, {"at", 0}})["ok"] == true);
    p = project();
    CHECK(p["tracks"][7]["name"] == "1-drums");
    CHECK(p["tracks"][7]["rigBypass"] == true);
    temp.deleteFile();

    // Bounce through the save dialog.
    ui.handle("recorderSet", {{"loop", {{"on", false}}}});
    const auto out = juce::File::createTempFile(".wav");
    ui.setFileChooser([&](const std::string&, const std::string&, const std::string&, auto done) {
        done(out.getFullPathName().toStdString());
    });
    REQUIRE(ui.handle("recorderBounce", {{"format", "wav"}, {"bits", 24}})["ok"] == true);
    const auto mix = readAudioFile(out, 48000.0, error);
    CHECK(mix.getNumSamples() == 48000 + 30 * Studio::block);
    out.deleteFile();
}
