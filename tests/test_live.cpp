// Live Mode (F23, M12): the footswitch gestures and modes, the Live
// controller profile, and the done-when check: a set played hands-free
// from a MIDI pedalboard (presets by bank, stomps, the expression pedal,
// the tuner and tap tempo), with no allocations on the audio thread.
#include "app/UiController.h"
#include "engine/Live.h"
#include "engine/Midi.h"
#include "plugin/PluginProcessor.h"
#include "support/Env.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace openrig;
using engine::LiveAction;
using engine::LiveMode;
using K = engine::LiveAction::Kind;
using Actions = std::vector<LiveAction>;

namespace {

// A tap: press then release, quicker than a hold.
Actions tapSwitch(engine::LiveController& c, int sw, double& now)
{
    auto a = c.press(sw, now);
    now += 100;
    auto b = c.release(sw, now);
    a.insert(a.end(), b.begin(), b.end());
    now += 100;
    return a;
}

// A hold: press, ticks past the hold time, release.
Actions holdSwitch(engine::LiveController& c, int sw, double& now)
{
    auto a = c.press(sw, now);
    for (int i = 0; i < 25; ++i)
    {
        now += 33;
        auto t = c.tick(now);
        a.insert(a.end(), t.begin(), t.end());
    }
    auto r = c.release(sw, now);
    a.insert(a.end(), r.begin(), r.end());
    now += 100;
    return a;
}

Actions holdPair(engine::LiveController& c, int first, double& now)
{
    Actions a = c.press(first, now);
    now += 40;
    auto b = c.press(first + 1, now);
    a.insert(a.end(), b.begin(), b.end());
    for (int i = 0; i < 25; ++i)
    {
        now += 33;
        auto t = c.tick(now);
        a.insert(a.end(), t.begin(), t.end());
    }
    for (int sw : {first, first + 1})
    {
        auto r = c.release(sw, now);
        a.insert(a.end(), r.begin(), r.end());
    }
    now += 100;
    return a;
}

Actions mode(LiveMode m) { return {{K::Mode, static_cast<int>(m)}}; }

} // namespace

TEST_CASE("Live switches: taps, holds and two-switch gestures in every mode", "[live]")
{
    engine::LiveController c;
    c.configure(true, 600.0);
    double now = 1000.0;

    // Preset mode: taps load the bank's presets on release; holds on 1 and 2
    // change bank.
    CHECK(c.press(2, now).empty()); // nothing until it's clear it's a tap
    CHECK(c.isDown(2));
    CHECK(c.release(2, now + 80) == Actions{{K::LoadSlot, 2}});
    CHECK(tapSwitch(c, 0, now) == Actions{{K::LoadSlot, 0}});
    CHECK(holdSwitch(c, 0, now) == Actions{{K::Bank, -1}});
    CHECK(holdSwitch(c, 1, now) == Actions{{K::Bank, 1}});

    // 3+4: Stomp mode. Taps toggle stomps; holds on 1 and 2 step presets.
    CHECK(holdPair(c, 2, now) == mode(LiveMode::Stomp));
    CHECK(tapSwitch(c, 3, now) == Actions{{K::Stomp, 3}});
    CHECK(holdSwitch(c, 1, now) == Actions{{K::Preset, 1}});
    CHECK(holdSwitch(c, 0, now) == Actions{{K::Preset, -1}});

    // Hold 3: the tuner. Holding 1 there does nothing, so its release taps,
    // and a tap goes back to Stomp mode.
    CHECK(holdSwitch(c, 2, now) == mode(LiveMode::Tuner));
    CHECK(holdSwitch(c, 0, now) == mode(LiveMode::Stomp));
    CHECK(c.mode() == LiveMode::Stomp);

    // Hold 4: tap tempo. Taps tap; a hold goes back.
    CHECK(holdSwitch(c, 3, now) == mode(LiveMode::Tap));
    CHECK(tapSwitch(c, 1, now) == Actions{{K::TapTempo, 0}});
    CHECK(tapSwitch(c, 2, now) == Actions{{K::TapTempo, 0}});
    CHECK(holdSwitch(c, 1, now) == mode(LiveMode::Stomp));

    // 1+2: the looper. 1 and 2 are the tracks, 3 play/stop, 4 undoes the
    // track pressed last; 1+2 goes back.
    CHECK(holdPair(c, 0, now) == mode(LiveMode::Looper));
    CHECK(tapSwitch(c, 1, now) == Actions{{K::LooperTrack, 1}});
    CHECK(tapSwitch(c, 3, now) == Actions{{K::LooperUndo, 1}});
    CHECK(tapSwitch(c, 2, now) == Actions{{K::LooperPlayStop, 0}});
    CHECK(holdSwitch(c, 0, now) == Actions{{K::LooperUndo, 0}});
    CHECK(holdPair(c, 0, now) == mode(LiveMode::Stomp));

    // 3+4 again: back to Preset mode.
    CHECK(holdPair(c, 2, now) == mode(LiveMode::Preset));

    // A quick tap on 2 while 1 is held is still a tap; 1 then holds alone.
    c.press(0, now);
    CHECK(c.press(1, now + 50).empty());
    CHECK(c.release(1, now + 150) == Actions{{K::LoadSlot, 1}});
    Actions held;
    for (int i = 1; i <= 25; ++i)
    {
        auto t = c.tick(now + 150 + i * 33);
        held.insert(held.end(), t.begin(), t.end());
    }
    CHECK(held == Actions{{K::Bank, -1}});
    CHECK(c.release(0, now + 1000).empty());
    now += 1100;

    // A repeated press with no release in between is ignored.
    c.press(1, now);
    CHECK(c.press(1, now + 10).empty());
    CHECK(c.release(1, now + 50) == Actions{{K::LoadSlot, 1}});

    // Chosen on screen.
    CHECK(c.setMode(LiveMode::Tuner) == mode(LiveMode::Tuner));
    CHECK(c.setMode(LiveMode::Tuner).empty());
    CHECK(c.baseMode() == LiveMode::Preset);
}

TEST_CASE("Live switches without gestures act on the press", "[live]")
{
    engine::LiveController c;
    c.configure(false, 600.0);
    CHECK(c.press(3, 0) == Actions{{K::LoadSlot, 3}});
    CHECK(c.release(3, 5000).empty());
    CHECK(c.tick(10000).empty());
    CHECK(c.tap(1) == Actions{{K::LoadSlot, 1}}); // a program-change switch
    c.setMode(LiveMode::Stomp);
    CHECK(c.press(0, 0) == Actions{{K::Stomp, 0}});
}

TEST_CASE("The Live controller profile round-trips and is kept in range", "[live]")
{
    engine::LiveProfile p;
    p.switches[2] = {engine::LiveProfile::Kind::Program, 9};
    p.channel = 4;
    p.momentary = false;
    p.holdMs = 900;
    p.expressionCc = 4;
    p.expressionMin = 12;
    p.expressionMax = 118;
    p.expressionTarget = "volume";
    CHECK(engine::LiveProfile::fromJson(nlohmann::json::parse(p.toJson().dump())) == p);
    CHECK_FALSE(p.gestures());

    const auto odd = engine::LiveProfile::fromJson(
        {{"holdMs", 5},
         {"channel", 40},
         {"expressionTarget", "amp"},
         {"expressionMin", 100},
         {"expressionMax", 20},
         {"switches", {{{"number", 300}}}}});
    CHECK(odd.holdMs == 250);
    CHECK(odd.channel == 16);
    CHECK(odd.expressionTarget == "auto");
    CHECK(odd.expressionMax > odd.expressionMin);
    CHECK(odd.switches[0].number == 127);

    // It's saved with the MIDI setup.
    engine::MidiSetup s;
    s.live = p;
    CHECK(engine::MidiSetup::fromJson(s.toJson()).live == p);

    // A calibrated range stretches the pedal's travel over the whole target.
    engine::MidiBinding b;
    b.inMin = 20;
    b.inMax = 100;
    CHECK(engine::mapCc(10, b) == Catch::Approx(0.0f));
    CHECK(engine::mapCc(60, b) == Catch::Approx(0.5f));
    CHECK(engine::mapCc(127, b) == Catch::Approx(1.0f));
}

namespace {

// The player's own presets must not be part of a test: the banks are counted
// from the preset list, so one preset saved in the real app changed the answer.
struct OwnPresets
{
    juce::File dir = juce::File::createTempFile("openrig-live-presets");
    OwnPresets()
    {
        dir.createDirectory();
        test::setEnv("OPENRIG_PRESETS_DIR", dir.getFullPathName().toRawUTF8());
    }
    ~OwnPresets()
    {
        test::unsetEnv("OPENRIG_PRESETS_DIR");
        dir.deleteRecursively();
    }
};

struct Stage
{
    test::ScopedJuce juce;
    OwnPresets presets; // before the processor, which reads the folder when it is made
    OpenRigProcessor proc;
    test::TestHost host{proc};
    std::size_t allocs = 0;

    Stage() { host.prepare(48000.0, 256); }

    void send(std::initializer_list<juce::MidiMessage> messages)
    {
        host.midi.clear();
        for (const auto& m : messages)
            host.midi.addEvent(m, 0);
        host.buffer.clear();
        test::AllocationGuard guard;
        test::processRealtime(proc, host.buffer, host.midi);
        allocs += guard.allocations();
        host.midi.clear();
        proc.core().service();
    }
    void settle() { send({}); }
    void cc(int number, int value) { send({juce::MidiMessage::controllerEvent(1, number, value)}); }
    void program(int number) { send({juce::MidiMessage::programChange(1, number)}); }
    void tap(int cc)
    {
        this->cc(cc, 127);
        this->cc(cc, 0);
    }
    // Held past the hold time, in real time: the hold fires from the
    // message thread's timer.
    void hold(std::initializer_list<int> ccs)
    {
        for (int c : ccs)
            cc(c, 127);
        const auto until = juce::Time::getMillisecondCounterHiRes() + 700.0;
        while (juce::Time::getMillisecondCounterHiRes() < until)
        {
            juce::Thread::sleep(20);
            settle();
        }
        for (int c : ccs)
            cc(c, 0);
    }
    std::string preset() { return proc.core().session().currentPreset().id; }
    std::shared_ptr<engine::Block> stomp(int i) { return proc.core().live().stomps().at(static_cast<std::size_t>(i)); }
};

} // namespace

TEST_CASE("A set is played hands-free from a MIDI pedalboard", "[live][processor]")
{
    Stage s;
    // The set list: two banks.
    auto setup = s.proc.core().midi().setup();
    const char* set[] = {"factory/glass-clean", "factory/funk-machine", "factory/amber-crunch",
                         "factory/arena-lead",  "factory/molten-solo",  "factory/night-swells"};
    for (int i = 0; i < 6; ++i)
        setup.programs[static_cast<std::size_t>(i)] = set[i];
    // A pedal binding on switch 1's CC, for outside Live Mode.
    engine::MidiBinding next;
    next.target = engine::MidiTarget::Command;
    next.id = "preset.next";
    next.cc = 80;
    setup.global.push_back(next);
    s.proc.core().midi().setSetup(setup);
    s.settle();

    s.proc.core().live().setActive(true);
    s.settle();
    CHECK(s.proc.core().live().banks() == 2);
    CHECK(s.proc.core().live().bank() == 0);

    // Switch 2 (CC 81): the bank's second preset. Switch 1's CC belongs to
    // Live Mode now, not to its "next preset" binding.
    s.tap(81);
    CHECK(s.preset() == "factory/funk-machine");
    s.tap(80);
    CHECK(s.preset() == "factory/glass-clean");

    // Hold 2: the next bank. Nothing loads until a switch picks a preset.
    s.hold({81});
    CHECK(s.proc.core().live().bank() == 1);
    CHECK(s.preset() == "factory/glass-clean");
    s.tap(81);
    CHECK(s.preset() == "factory/night-swells");
    // Bank 2's slots 3 and 4 are empty: nothing happens.
    s.tap(83);
    CHECK(s.preset() == "factory/night-swells");

    // 3+4: Stomp mode. Night Swells' compressor is stomp 1.
    s.hold({82, 83});
    CHECK(s.proc.core().live().controller().mode() == LiveMode::Stomp);
    auto comp = s.stomp(0);
    CHECK(comp->typeId() == "compressor");
    const bool was = comp->isBypassed();
    s.tap(80);
    CHECK(comp->isBypassed() != was);
    s.tap(80);
    CHECK(comp->isBypassed() == was);

    // Hold 1 in Stomp mode: the previous preset in the set list. The bank
    // follows it.
    s.hold({80});
    CHECK(s.preset() == "factory/molten-solo");
    CHECK(s.proc.core().live().bank() == 1);
    s.hold({80});
    CHECK(s.preset() == "factory/arena-lead");
    CHECK(s.proc.core().live().bank() == 0);

    // The expression pedal (CC 11) drives the first wah or volume pedal,
    // over the calibrated travel.
    s.proc.core().live().setMode(LiveMode::Preset);
    s.tap(81); // Funk Machine: a wah
    s.settle();
    auto wah = s.stomp(0);
    REQUIRE(wah->typeId() == "wah");
    auto& params = wah->params();
    const int pedal = params.indexOf("pedal");
    s.proc.core().live().startCalibration();
    for (int v : {40, 20, 70, 100, 90})
        s.cc(11, v);
    s.proc.core().live().finishCalibration(true);
    CHECK(s.proc.core().midi().setup().live.expressionMin == 20);
    CHECK(s.proc.core().midi().setup().live.expressionMax == 100);
    s.settle();
    s.cc(11, 60);
    CHECK(params.spec(pedal).toNormalised(params.get(pedal)) == Catch::Approx(0.5f).margin(0.01f));
    s.cc(11, 120);
    CHECK(params.spec(pedal).toNormalised(params.get(pedal)) == Catch::Approx(1.0f));
    CHECK(s.proc.core().live().expression() == 120);

    // Hold 3: the tuner comes up; a tap puts it away.
    s.hold({82});
    CHECK(s.proc.core().tunerOn());
    s.tap(80);
    CHECK_FALSE(s.proc.core().tunerOn());
    CHECK(s.proc.core().live().controller().mode() == LiveMode::Preset);

    // Hold 4: tap tempo. Four taps half a second apart: 120 BPM.
    s.hold({83});
    CHECK(s.proc.core().live().controller().mode() == LiveMode::Tap);
    for (int i = 0; i < 4; ++i)
    {
        const auto at = juce::Time::getMillisecondCounterHiRes();
        s.tap(80);
        while (juce::Time::getMillisecondCounterHiRes() < at + 500.0)
            juce::Thread::sleep(1);
    }
    CHECK(s.proc.core().session().tempo() == Catch::Approx(120.0).margin(3.0));
    s.hold({80});
    CHECK(s.proc.core().live().controller().mode() == LiveMode::Preset);

    // 1+2: the looper, which gets its buffers then and there.
    s.hold({80, 81});
    CHECK(s.proc.core().live().controller().mode() == LiveMode::Looper);
    CHECK(s.proc.core().looper().engine().hasStorage());
    s.tap(80);
    s.settle();
    CHECK(s.proc.core().looper().engine().status().tracks[0].state == engine::Looper::State::Recording);
    s.hold({80, 81});
    CHECK(s.proc.core().live().controller().mode() == LiveMode::Preset);

    // Out of Live Mode, CC 80 is "next preset" again.
    s.proc.core().live().setActive(false);
    s.settle();
    const auto before = s.preset();
    s.cc(80, 127);
    CHECK(s.preset() != before);

    CHECK(s.allocs == 0);
}

TEST_CASE("Live switches can be learned, including program-change switches", "[live][processor]")
{
    Stage s;
    auto setup = s.proc.core().midi().setup();
    setup.programs[4] = "factory/jazz-box";
    setup.programs[0] = "factory/punk-wall";
    s.proc.core().midi().setSetup(setup);
    s.proc.core().live().setActive(true);
    s.settle();

    s.proc.core().live().startLearn(2);
    s.cc(30, 127);
    CHECK(s.proc.core().midi().setup().live.switches[2] ==
          engine::LiveProfile::Switch{engine::LiveProfile::Kind::Cc, 30});
    CHECK(s.proc.core().live().learning() == -1);
    s.proc.core().live().startLearn(4);
    s.cc(7, 64);
    CHECK(s.proc.core().midi().setup().live.expressionCc == 7);

    // A switch that sends program change 4: it's switch 1 (bank slot 1),
    // not program 4 of the table.
    s.proc.core().live().startLearn(0);
    s.program(4);
    CHECK(s.proc.core().midi().setup().live.switches[0] ==
          engine::LiveProfile::Switch{engine::LiveProfile::Kind::Program, 4});
    s.settle();
    s.program(4);
    CHECK(s.preset() == "factory/punk-wall");
    // Other program changes still pick from the table.
    auto again = s.proc.core().midi().setup();
    again.programs[5] = "factory/jazz-box";
    s.proc.core().midi().setSetup(again);
    s.program(5);
    CHECK(s.preset() == "factory/jazz-box");

    // Latching switches: every message is a press, at once.
    auto latching = s.proc.core().midi().setup();
    latching.live.momentary = false;
    latching.live.switches[0] = {engine::LiveProfile::Kind::Cc, 80};
    s.proc.core().midi().setSetup(latching);
    s.settle();
    CHECK(s.proc.core().live().bank() == 1); // it followed Jazz Box
    s.proc.core().live().apply({{K::Bank, -1}});
    s.cc(80, 0);
    CHECK(s.preset() == "factory/punk-wall");
}

TEST_CASE("The UI drives Live Mode through the bridge", "[live][ui]")
{
    Stage s;
    UiController ui(s.proc.core());
    ui.handle("getState", nlohmann::json::object());
    const auto liveEvent = [&] {
        nlohmann::json live;
        for (auto& e : ui.poll())
            if (e.name == "live")
                live = e.payload;
        return live;
    };

    auto r = ui.handle("liveView", {{"open", true}});
    REQUIRE(r["ok"] == true);
    CHECK(r["live"]["mode"] == "preset");
    CHECK(ui.handle("live", {{"op", "fill"}})["ok"] == true);
    auto live = liveEvent();
    REQUIRE(live.is_object());
    CHECK(live["slots"].size() == 4);
    CHECK(live["slots"][0]["id"] == s.proc.core().session().presetLibrary().list().front().id);
    CHECK(live["banks"] == 6); // 23 factory presets

    REQUIRE(ui.handle("live", {{"op", "slot"}, {"slot", 2}})["ok"] == true);
    live = liveEvent();
    CHECK(live["slots"][2]["current"] == true);
    CHECK(live["presetName"] == live["slots"][2]["name"]);

    ui.handle("live", {{"op", "bank"}, {"step", -1}});
    CHECK(liveEvent()["bank"] == 5); // back from the first bank wraps to the last

    // Set list edits: clear a slot, and an unsaved rig can't go in.
    ui.handle("live", {{"op", "assign"}, {"program", 20}, {"preset", ""}});
    CHECK(liveEvent()["slots"][0]["id"] == "");
    CHECK(ui.handle("live", {{"op", "mode"}, {"mode", "stomp"}})["ok"] == true);
    CHECK(liveEvent()["mode"] == "stomp");
    CHECK(ui.handle("live", {{"op", "mode"}, {"mode", "dance"}})["ok"] == false);

    // The profile is part of the MIDI setup.
    REQUIRE(ui.handle("setMidi", {{"live", {{"holdMs", 800}, {"expressionCc", 4}}}})["ok"] == true);
    CHECK(s.proc.core().midi().setup().live.holdMs == 800);
    CHECK(s.proc.core().midi().setup().live.expressionCc == 4);

    // The switches' state rides on the meters.
    s.cc(81, 127);
    nlohmann::json meters;
    for (auto& e : ui.poll())
        if (e.name == "meters")
            meters = e.payload;
    CHECK(meters["live"]["down"][1] == true);
    s.cc(81, 0);

    REQUIRE(ui.handle("liveView", {{"open", false}})["ok"] == true);
    CHECK_FALSE(s.proc.core().live().active());
    CHECK(ui.handle("live", {{"op", "slot"}})["ok"] == false);
    CHECK(ui.handle("setFullScreen", {{"on", true}})["ok"] == false); // no window here
}
