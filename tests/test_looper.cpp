// Looper (F21, M11): record, overdub, play in both modes; undo and redo;
// the second track quantised to the first loop; loops snapped to the
// metronome; count-in; stop modes; export; MIDI buttons; and no allocation
// on the audio thread.
#include "app/UiController.h"
#include "engine/Looper.h"
#include "plugin/PluginProcessor.h"
#include "recorder/AudioFiles.h"
#include "support/Env.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <thread>
#include <vector>

using namespace openrig;
using engine::Looper;
using Op = Looper::Op;
using State = Looper::State;

namespace {

constexpr double rate = 8000.0;
constexpr int block = 64;

// A looper fed by a signal function of absolute sample time; records what
// comes out.
struct Rig
{
    engine::RetireBin bin;
    Looper looper{bin};
    std::int64_t t = 0;
    std::vector<float> outL, outR;
    std::size_t allocs = 0;

    Rig()
    {
        looper.install(Looper::makeStorage(rate, 10.0));
        run(block, [](std::int64_t) { return 0.0f; }); // take the storage
        outL.clear();
        outR.clear();
    }

    template <typename Signal> void run(std::int64_t samples, Signal signal, double bpm = 120.0)
    {
        std::vector<float> l(block), r(block);
        while (samples > 0)
        {
            const int n = static_cast<int>(std::min<std::int64_t>(samples, block));
            for (int i = 0; i < n; ++i)
            {
                l[static_cast<std::size_t>(i)] = signal(t + i);
                r[static_cast<std::size_t>(i)] = -signal(t + i);
            }
            float* channels[] = {l.data(), r.data()};
            {
                test::AllocationGuard guard;
                looper.process(channels, 2, n, bpm);
                allocs += guard.allocations();
            }
            outL.insert(outL.end(), l.begin(), l.begin() + n);
            outR.insert(outR.end(), r.begin(), r.begin() + n);
            t += n;
            samples -= n;
        }
        bin.collect();
    }
    void silence(std::int64_t samples)
    {
        run(samples, [](std::int64_t) { return 0.0f; });
    }
    // Posts a command; it applies at the start of the next block.
    void command(Op op, int track = 0) { REQUIRE(looper.post({op, static_cast<std::int8_t>(track)})); }
    Looper::TrackStatus track(int k) const { return looper.status().tracks[static_cast<std::size_t>(k)]; }
    void setMode(int k, Looper::Mode m)
    {
        looper.settings().mode[static_cast<std::size_t>(k)] = static_cast<std::uint8_t>(m);
    }
};

float ramp(std::int64_t t) { return static_cast<float>((t % 97) + 1) * 0.001f; }
float tone(std::int64_t t) { return 0.01f * static_cast<float>(std::sin(static_cast<double>(t) * 0.05)); }

// The track's loop as rendered for export (left channel).
std::vector<float> loopOf(Rig& r, int k)
{
    const auto buffer = r.looper.render(k);
    return {buffer.getReadPointer(0), buffer.getReadPointer(0) + buffer.getNumSamples()};
}

} // namespace

TEST_CASE("The looper records a loop and plays it back in time", "[looper]")
{
    Rig r;
    r.setMode(0, Looper::Mode::RecPlayOd);
    r.command(Op::Press);
    const auto start = r.t;
    r.run(1000, ramp);
    CHECK(r.track(0).state == State::Recording);
    r.command(Op::Press); // close: REC→PLAY
    r.silence(block);
    auto s = r.track(0);
    REQUIRE(s.state == State::Playing);
    REQUIRE(s.length == 1000);
    CHECK(r.looper.status().cycle == 1000);

    // The loop is exactly what was played, and it comes back every 1000
    // samples with the input silent (after the 4 ms fade-in).
    const auto loop = loopOf(r, 0);
    REQUIRE(loop.size() == 1000);
    for (int i = 0; i < 1000; ++i)
        REQUIRE(loop[static_cast<std::size_t>(i)] == ramp(start + i));
    r.outL.clear();
    r.outR.clear();
    const auto from = r.t;
    r.silence(3000);
    for (std::int64_t i = 200; i < 3000; ++i)
    {
        const auto at = (from + i - start) % 1000;
        REQUIRE(r.outL[static_cast<std::size_t>(i)] == Catch::Approx(ramp(start + at)).margin(1e-6));
        REQUIRE(r.outR[static_cast<std::size_t>(i)] == Catch::Approx(-ramp(start + at)).margin(1e-6));
    }
    CHECK(r.allocs == 0);
}

TEST_CASE("Overdubs layer up, and undo and redo the latest layer", "[looper]")
{
    Rig r; // REC→OD→PLAY
    r.command(Op::Press);
    const auto start = r.t;
    r.run(800, ramp);
    r.command(Op::Press); // close: straight into overdub
    r.run(800, tone);     // one full pass
    CHECK(r.track(0).state == State::Overdubbing);
    r.command(Op::Press); // OD→PLAY
    r.silence(block);
    CHECK(r.track(0).state == State::Playing);
    auto loop = loopOf(r, 0);
    REQUIRE(loop.size() == 800);
    // Position i of the loop got the ramp from the first pass and the tone
    // from the overdub, 800 samples later.
    for (int i = 0; i < 800; ++i)
        REQUIRE(loop[static_cast<std::size_t>(i)] ==
                Catch::Approx(ramp(start + i) + tone(start + 800 + i)).margin(1e-6));

    REQUIRE(r.track(0).canUndo);
    r.command(Op::Undo);
    r.silence(block);
    loop = loopOf(r, 0);
    for (int i = 0; i < 800; ++i)
        REQUIRE(loop[static_cast<std::size_t>(i)] == ramp(start + i));
    CHECK(r.track(0).canRedo);
    r.command(Op::Redo);
    r.silence(block);
    loop = loopOf(r, 0);
    for (int i = 0; i < 800; ++i)
        REQUIRE(loop[static_cast<std::size_t>(i)] ==
                Catch::Approx(ramp(start + i) + tone(start + 800 + i)).margin(1e-6));

    // A short second overdub (a quarter of the loop), undone: only that
    // layer goes, the first overdub stays.
    const auto before = loopOf(r, 0);
    r.command(Op::Press); // PLAY→OD
    r.run(200, [](std::int64_t) { return 0.5f; });
    r.command(Op::Press); // OD→PLAY
    r.silence(block);
    auto after = loopOf(r, 0);
    int changed = 0;
    for (std::size_t i = 0; i < 800; ++i)
        changed += std::abs(after[i] - before[i]) > 0.4f;
    CHECK(changed == 200);
    r.command(Op::Undo);
    r.silence(block);
    CHECK(loopOf(r, 0) == before);
    CHECK(r.allocs == 0);
}

TEST_CASE("Undoing the first recording empties the track, and redo brings it back", "[looper]")
{
    Rig r;
    r.setMode(0, Looper::Mode::RecPlayOd);
    r.command(Op::Press);
    r.run(500, ramp);
    r.command(Op::Press);
    r.silence(block);
    const auto loop = loopOf(r, 0);
    r.command(Op::Undo);
    r.silence(block);
    CHECK(r.track(0).state == State::Empty);
    CHECK(r.looper.status().cycle == 0);
    CHECK(r.track(0).canRedo);
    r.command(Op::Redo);
    r.silence(block);
    CHECK(r.track(0).state == State::Playing);
    CHECK(loopOf(r, 0) == loop);

    // Undo while recording abandons the take.
    r.command(Op::Press, 1);
    r.run(300, ramp);
    r.command(Op::Undo, 1);
    r.silence(block);
    CHECK(r.track(1).state == State::Empty);
}

TEST_CASE("The second track is a whole number of cycles", "[looper]")
{
    Rig r;
    r.setMode(0, Looper::Mode::RecPlayOd);
    r.setMode(1, Looper::Mode::RecPlayOd);
    r.command(Op::Press);
    r.run(1000, ramp);
    r.command(Op::Press);
    r.silence(300);

    // Pressed at 1.6 cycles: it records on to 2 cycles, then plays.
    r.command(Op::Press, 1);
    const auto start = r.t;
    r.run(1600, tone);
    r.command(Op::Press, 1);
    r.silence(block);
    CHECK(r.track(1).state == State::Recording);
    r.silence(500);
    REQUIRE(r.track(1).state == State::Playing);
    CHECK(r.track(1).length == 2000);
    auto loop = loopOf(r, 1);
    for (int i = 0; i < 1600; ++i)
        REQUIRE(loop[static_cast<std::size_t>(i)] == Catch::Approx(tone(start + i)));
    for (int i = 1600; i < 2000; ++i)
        REQUIRE(loop[static_cast<std::size_t>(i)] == 0.0f);

    // A late press, just past one cycle: the extra folds back onto the start.
    r.command(Op::Clear, 1);
    r.command(Op::Press, 1);
    const auto start2 = r.t; // commands apply at the start of the next block
    r.run(1060, tone);
    r.command(Op::Press, 1);
    r.silence(block);
    REQUIRE(r.track(1).state == State::Playing);
    CHECK(r.track(1).length == 1000);
    loop = loopOf(r, 1);
    CHECK(loop[10] == Catch::Approx(tone(start2 + 10) + tone(start2 + 1010)).margin(1e-6));
    CHECK(loop[100] == Catch::Approx(tone(start2 + 100)).margin(1e-6));

    // The mix for export: both loops until they come round together.
    CHECK(r.looper.renderMix().getNumSamples() == 1000);
    CHECK(r.allocs == 0);
}

TEST_CASE("With the metronome, loops are whole beats after a count-in", "[looper]")
{
    Rig r;
    r.setMode(0, Looper::Mode::RecPlayOd);
    auto& cfg = r.looper.settings();
    cfg.metronome = true;
    cfg.countInBars = 1;
    cfg.beatsPerBar = 4;
    cfg.metronomeVolume = 1.0f;
    // 120 BPM at 8 kHz: a beat is 4000 samples.
    r.command(Op::Press);
    r.silence(block);
    CHECK(r.track(0).state == State::CountIn);
    CHECK(r.looper.status().countInBeats == 4);
    r.silence(16000 - block);
    CHECK(r.track(0).state == State::CountIn);
    r.silence(block); // recording starts on the downbeat after the count-in
    CHECK(r.track(0).state == State::Recording);

    // Clicks during the count-in were heard, but they're not in the loop.
    float clicks = 0.0f;
    for (const float v : r.outL)
        clicks = std::max(clicks, std::abs(v));
    CHECK(clicks > 0.1f);

    // Stopped 1000 samples past 2 beats: snapped back to 2 beats.
    r.silence(9000 - block);
    r.command(Op::Press);
    r.silence(block);
    CHECK(r.track(0).state == State::Playing);
    CHECK(r.track(0).length == 8000);
    // ...and 3000 past: on to 3 beats.
    r.command(Op::Clear);
    r.looper.settings().metronome = false;
    r.silence(block);
    r.looper.settings().metronome = true;
    r.looper.settings().countInBars = 0;
    r.command(Op::Press);
    r.silence(11000);
    r.command(Op::Press);
    r.silence(block);
    CHECK(r.track(0).state == State::Recording);
    r.silence(1000);
    CHECK(r.track(0).state == State::Playing);
    CHECK(r.track(0).length == 12000);
    for (const float v : loopOf(r, 0))
        REQUIRE(v == 0.0f);
    CHECK(r.looper.status().tempoLocked);
    CHECK(r.allocs == 0);
}

TEST_CASE("Stop at end waits for the loop's end, sudden stop doesn't", "[looper]")
{
    Rig r;
    r.setMode(0, Looper::Mode::RecPlayOd);
    r.command(Op::Press);
    r.run(1000, ramp);
    r.command(Op::Press);
    r.silence(300);
    r.command(Op::Stop); // at end (the default)
    r.silence(block);
    CHECK(r.track(0).state == State::Playing);
    CHECK(r.track(0).stopPending);
    r.silence(1000);
    CHECK(r.track(0).state == State::Stopped);

    // Play from the top.
    r.command(Op::PlayAll);
    r.silence(block);
    CHECK(r.track(0).state == State::Playing);
    CHECK(r.track(0).position == block);

    r.looper.settings().stopMode = static_cast<std::uint8_t>(Looper::StopMode::Sudden);
    r.command(Op::PlayStop);
    r.silence(block);
    CHECK(r.track(0).state == State::Stopped);
    // It fades rather than cutting off: silent after a few ms.
    r.outL.clear();
    r.outR.clear();
    r.silence(200);
    CHECK(std::abs(r.outL.back()) < 1e-6f);
}

TEST_CASE("The processor runs the looper and MIDI footswitches drive it", "[looper][processor][midi]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.setChain({});
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    proc.setLooperMaxSeconds(20.0);
    proc.enableLooper();

    auto setup = proc.midiSetup();
    engine::MidiBinding track1;
    track1.target = engine::MidiTarget::Command;
    track1.id = "looper.track1";
    track1.cc = 60;
    engine::MidiBinding playStop = track1;
    playStop.id = "looper.playStop";
    playStop.cc = 61;
    setup.global = {track1, playStop};
    proc.setMidiSetup(setup);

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
            proc.serviceMessageThread();
        }
        host.midi.clear();
    };
    play(2, 0.0f);
    play(40, 0.25f, 60); // footswitch: record 40 blocks
    play(1, 0.0f, 60);   // footswitch: close, then overdub (REC→OD→PLAY)
    auto status = proc.looperEngine().status();
    CHECK(status.tracks[0].state == State::Overdubbing);
    CHECK(status.cycle == 40 * 256);
    play(1, 0.0f, 60); // footswitch: play
    play(20, 0.0f);
    // Silence in, the loop out.
    CHECK(host.buffer.getSample(0, 100) == Catch::Approx(0.25f).margin(1e-4));
    play(1, 0.0f, 61); // stop all, at the loop's end
    play(45, 0.0f);
    CHECK(proc.looperEngine().status().tracks[0].state == State::Stopped);
    CHECK(host.buffer.getMagnitude(0, 0, 256) < 1e-6f);
    CHECK(allocs == 0);
}

TEST_CASE("Tap tempo follows four or more taps", "[tempo]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    CHECK(proc.appTempo() == 120.0);
    proc.tapTempo(1000.0);
    proc.tapTempo(1500.0);
    proc.tapTempo(2000.0);
    CHECK(proc.appTempo() == 120.0); // three taps aren't enough
    proc.tapTempo(2500.0);
    CHECK(proc.appTempo() == Catch::Approx(120.0));
    proc.tapTempo(2900.0); // speeding up
    CHECK(proc.appTempo() > 120.0);
    proc.tapTempo(9000.0); // a long gap starts again
    CHECK(proc.appTempo() > 120.0);
    proc.setAppTempo(1000.0);
    CHECK(proc.appTempo() == 300.0);

    juce::MemoryBlock state;
    proc.setAppTempo(96.0);
    proc.getStateInformation(state);
    OpenRigProcessor other;
    other.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(other.appTempo() == 96.0);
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
        proc.setChain({});
        test::TestHost host(proc);
        host.prepare(48000.0, 256);
        UiController ui(proc);
        ui.handle("getState", nlohmann::json::object());

        CHECK(ui.handle("setTempo", {{"bpm", 90.5}})["tempo"] == 90.5);
        CHECK(proc.appTempo() == 90.5);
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

TEST_CASE("A loop's meter reads the loop as it is heard", "[looper][meters]")
{
    Rig r;
    r.setMode(0, Looper::Mode::RecPlayOd);
    r.command(Op::Press);
    r.run(1000, ramp);
    r.command(Op::Press); // close: REC→PLAY
    r.silence(1000);
    REQUIRE(r.track(0).state == State::Playing);

    // With nothing coming in, the output is the loop alone: one whole pass of it peaks where the meter says.
    r.looper.takePeak(0);
    r.outL.clear();
    r.silence(1000);
    float heard = 0.0f;
    for (const float v : r.outL)
        heard = std::max(heard, std::abs(v));
    CHECK(heard > 0.05f); // the ramp's top is 0.097
    CHECK(r.looper.takePeak(0) == Catch::Approx(heard).margin(1e-5));
    CHECK(r.looper.takePeak(0) == 0.0f); // reading clears it
    CHECK(r.looper.takePeak(1) == 0.0f); // an empty track reads nothing
    CHECK(r.allocs == 0);
}
