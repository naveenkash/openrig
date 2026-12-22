// MIDI control (F24, M10): CC bindings with curves, ranges, channels and
// latching; program change to presets; learn; and the done-when check: a
// MIDI footswitch changes presets and toggles pedals, allocation-free.
#include "app/UiController.h"
#include "engine/Midi.h"
#include "plugin/PluginProcessor.h"
#include "presets/RigState.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <thread>

using namespace openrig;
using nlohmann::json;

namespace {

struct Rig
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host{proc};
    std::size_t allocs = 0;

    Rig() { host.prepare(48000.0, 256); }

    // One block carrying these MIDI messages, then the message thread's turn.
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
    // Lets a newly compiled map reach the audio thread.
    void settle() { send({}); }

    void cc(int number, int value, int channel = 1)
    {
        send({juce::MidiMessage::controllerEvent(channel, number, value)});
    }
    void program(int number, int channel = 1) { send({juce::MidiMessage::programChange(channel, number)}); }

    std::shared_ptr<engine::Block> zoneBlock(const char* zone, int index)
    {
        const auto& z = proc.core().session().rig().zone(zone);
        return index < static_cast<int>(z.size()) ? z[static_cast<std::size_t>(index)] : nullptr;
    }
};

engine::MidiBinding binding(engine::MidiTarget target, int cc)
{
    engine::MidiBinding b;
    b.target = target;
    b.cc = cc;
    return b;
}

float param(const engine::Block& block, const char* id)
{
    const auto& p = const_cast<engine::Block&>(block).params();
    return p.get(p.indexOf(id));
}

} // namespace

TEST_CASE("CC values map through the binding's curve and range", "[midi]")
{
    engine::MidiBinding b;
    CHECK(engine::mapCc(0, b) == Catch::Approx(0.0f));
    CHECK(engine::mapCc(127, b) == Catch::Approx(1.0f));
    CHECK(engine::mapCc(64, b) == Catch::Approx(64.0f / 127.0f));

    b.min = 20.0f;
    b.max = 60.0f;
    CHECK(engine::mapCc(0, b) == Catch::Approx(0.2f));
    CHECK(engine::mapCc(127, b) == Catch::Approx(0.6f));

    // Reversed.
    b.min = 100.0f;
    b.max = 0.0f;
    CHECK(engine::mapCc(127, b) == Catch::Approx(0.0f));
    CHECK(engine::mapCc(0, b) == Catch::Approx(1.0f));

    // Curves: below 5 starts slow, above 5 starts fast; the ends stay put.
    b = {};
    b.curve = 0.0f;
    CHECK(engine::mapCc(64, b) < 0.1f);
    CHECK(engine::mapCc(127, b) == Catch::Approx(1.0f));
    b.curve = 10.0f;
    CHECK(engine::mapCc(64, b) > 0.8f);
    CHECK(engine::mapCc(0, b) == Catch::Approx(0.0f));
}

TEST_CASE("Bindings and the MIDI setup round-trip through JSON", "[midi]")
{
    engine::MidiSetup s;
    auto b = binding(engine::MidiTarget::Param, 11);
    b.node = 7;
    b.id = "gain";
    b.channel = 3;
    b.min = 10.0f;
    b.max = 90.0f;
    b.curve = 7.0f;
    s.global.push_back(b);
    auto slot = binding(engine::MidiTarget::Slot, 80);
    slot.slot = 2;
    slot.latch = true;
    s.global.push_back(slot);
    s.programs[0] = "factory/amber-crunch";
    s.programs[127] = "user/Live/Song.openrig";
    s.programChannel = 16;

    const auto back = engine::MidiSetup::fromJson(json::parse(s.toJson().dump()));
    CHECK(back.global == s.global);
    CHECK(back.programs == s.programs);
    CHECK(back.programChannel == 16);

    // Unknown targets are dropped; out-of-range values are clamped.
    const auto list = engine::bindingsFromJson(
        json::array({{{"target", "laser"}, {"cc", 1}},
                     {{"target", "command"}, {"id", "preset.next"}, {"cc", 300}, {"channel", 40}}}));
    REQUIRE(list.size() == 1);
    CHECK(list[0].cc == 127);
    CHECK(list[0].channel == 16);
}

TEST_CASE("A MIDI footswitch changes presets and toggles pedals", "[midi][processor]")
{
    Rig r;
    auto setup = r.proc.core().midi().setup();
    setup.programs[0] = "factory/amber-crunch";
    setup.programs[1] = "factory/night-swells";
    auto toggle = binding(engine::MidiTarget::Slot, 80);
    toggle.slot = 1;
    toggle.latch = true;
    setup.global.push_back(toggle);
    r.proc.core().midi().setSetup(setup);
    r.settle();

    // Program change 1: Night Swells, compressor first in its stomps.
    r.program(1);
    CHECK(r.proc.core().session().currentPreset().id == "factory/night-swells");
    r.settle();
    auto comp = r.zoneBlock("pre", 0);
    REQUIRE(comp != nullptr);
    CHECK(comp->typeId() == "compressor");
    const bool wasBypassed = comp->isBypassed();

    // The footswitch: a press flips it, the release does nothing, the next
    // press flips it back.
    r.cc(80, 127);
    CHECK(comp->isBypassed() != wasBypassed);
    r.cc(80, 0);
    CHECK(comp->isBypassed() != wasBypassed);
    r.cc(80, 127);
    CHECK(comp->isBypassed() == wasBypassed);

    // Another channel is fine for an "any channel" binding.
    r.cc(80, 127, 9);
    CHECK(comp->isBypassed() != wasBypassed);

    // Program 0: back to Amber Crunch. An unassigned program does nothing.
    r.program(0);
    CHECK(r.proc.core().session().currentPreset().id == "factory/amber-crunch");
    r.program(5);
    CHECK(r.proc.core().session().currentPreset().id == "factory/amber-crunch");

    // The footswitch now targets whatever sits in slot 1 (nothing): no crash.
    r.settle();
    r.cc(80, 127);

    // The program channel filter.
    setup = r.proc.core().midi().setup();
    setup.programChannel = 2;
    r.proc.core().midi().setSetup(setup);
    r.program(1, 1);
    CHECK(r.proc.core().session().currentPreset().id == "factory/amber-crunch");
    r.program(1, 2);
    CHECK(r.proc.core().session().currentPreset().id == "factory/night-swells");

    CHECK(r.allocs == 0);
    CHECK(r.proc.core().midi().activity() >= 10);
}

TEST_CASE("Expression pedals sweep parameters within the binding's range", "[midi][processor]")
{
    Rig r;
    std::string error;
    REQUIRE(r.proc.core().session().loadPreset("factory/night-swells", error));
    r.settle();
    auto amp = r.zoneBlock("b0.amp", 0);
    REQUIRE(amp != nullptr);
    const auto& params = amp->params();
    const int gain = params.indexOf("gain");
    REQUIRE(gain >= 0);
    const auto& spec = params.spec(gain);

    auto b = binding(engine::MidiTarget::Param, 11);
    b.node = amp->nodeId;
    b.id = "gain";
    b.channel = 2;
    b.min = 25.0f;
    b.max = 75.0f;
    r.proc.core().midi().setPresetBindings({b}, "test");
    r.settle();

    r.cc(11, 127, 2);
    CHECK(spec.toNormalised(param(*amp, "gain")) == Catch::Approx(0.75f).margin(0.01f));
    r.cc(11, 0, 2);
    CHECK(spec.toNormalised(param(*amp, "gain")) == Catch::Approx(0.25f).margin(0.01f));
    // Channel 2 only.
    r.cc(11, 127, 1);
    CHECK(spec.toNormalised(param(*amp, "gain")) == Catch::Approx(0.25f).margin(0.01f));

    // The preset's bindings are saved with it and come back on load.
    const auto saved = presets::saveRig(r.proc.core().session().rig());
    REQUIRE(saved.contains("midi"));
    CHECK(saved["midi"][0]["id"] == "gain");
    REQUIRE(r.proc.core().session().loadPreset("factory/amber-crunch", error));
    CHECK(r.proc.core().session().rig().midiBindings().empty());
    r.proc.core().session().undo(); // back to Night Swells, bindings and all
    CHECK(r.proc.core().session().rig().midiBindings().size() == 1);

    // A pedal binding finds the rig's wah without knowing its node.
    REQUIRE(r.proc.core().session().rig().insert("pre", -1, r.proc.core().session().createBlock("wah")));
    r.proc.core().session().rigChanged();
    auto wah = r.proc.core().session().rig().zone("pre").back();
    auto pedal = binding(engine::MidiTarget::Pedal, 4);
    pedal.id = "wah";
    auto setup = r.proc.core().midi().setup();
    setup.global = {pedal};
    r.proc.core().midi().setSetup(setup);
    r.settle();
    r.cc(4, 127);
    CHECK(wah->params().spec(wah->params().indexOf("pedal")).toNormalised(param(*wah, "pedal")) == Catch::Approx(1.0f));
    r.cc(4, 0);
    CHECK(wah->params().spec(wah->params().indexOf("pedal")).toNormalised(param(*wah, "pedal")) == Catch::Approx(0.0f));
    CHECK(r.allocs == 0);
}

TEST_CASE("Global controls and commands follow MIDI", "[midi][processor]")
{
    Rig r;
    auto setup = r.proc.core().midi().setup();
    auto tuner = binding(engine::MidiTarget::Global, 64);
    tuner.id = "global.tuner";
    tuner.latch = true;
    auto out = binding(engine::MidiTarget::Global, 7);
    out.id = "global.outputLevel";
    auto next = binding(engine::MidiTarget::Command, 81);
    next.id = "preset.next";
    auto prev = binding(engine::MidiTarget::Command, 82);
    prev.id = "preset.prev";
    auto ab = binding(engine::MidiTarget::Command, 83);
    ab.id = "ab.toggle";
    setup.global = {tuner, out, next, prev, ab};
    r.proc.core().midi().setSetup(setup);
    r.settle();

    CHECK_FALSE(r.proc.core().tunerOn());
    r.cc(64, 127);
    CHECK(r.proc.core().tunerOn());
    r.cc(64, 0);
    CHECK(r.proc.core().tunerOn());
    r.cc(64, 127);
    CHECK_FALSE(r.proc.core().tunerOn());

    auto* level = r.proc.getParameters().getParameter("global.outputLevel");
    r.cc(7, 0);
    CHECK(level->getValue() == Catch::Approx(0.0f));
    r.cc(7, 127);
    CHECK(level->getValue() == Catch::Approx(1.0f));

    // Next from an unsaved rig is the first preset; prev wraps to the last.
    const auto list = r.proc.core().session().presetLibrary().list();
    r.cc(81, 127);
    CHECK(r.proc.core().session().currentPreset().id == list.front().id);
    r.cc(81, 0); // the release does nothing
    CHECK(r.proc.core().session().currentPreset().id == list.front().id);
    r.cc(81, 127);
    CHECK(r.proc.core().session().currentPreset().id == list[1].id);
    r.cc(82, 127);
    r.cc(82, 127);
    CHECK(r.proc.core().session().currentPreset().id == list.back().id);

    CHECK(r.proc.core().session().activeAbSlot() == 0);
    r.cc(83, 127);
    CHECK(r.proc.core().session().activeAbSlot() == 1);
    CHECK(r.allocs == 0);
}

TEST_CASE("MIDI learn binds the next CC, from the UI", "[midi][ui]")
{
    Rig r;
    std::string error;
    REQUIRE(r.proc.core().session().loadPreset("factory/arena-lead", error));
    UiController ui(r.proc.core());
    ui.handle("getState", json::object());
    const auto midiEvent = [&] {
        for (auto& e : ui.poll())
            if (e.name == "midi")
                return e.payload;
        return json();
    };
    midiEvent();
    auto drive = r.zoneBlock("pre", 0);
    REQUIRE(drive != nullptr);

    // Learn the drive's on/off in the preset map.
    REQUIRE(ui.handle("midiLearn", {{"scope", "preset"},
                                    {"binding", {{"target", "bypass"}, {"node", drive->nodeId}}}})["ok"] == true);
    CHECK(midiEvent()["learning"] == true);
    const bool was = drive->isBypassed();
    r.cc(20, 127, 5); // learned, not applied
    CHECK(drive->isBypassed() == was);
    auto m = midiEvent();
    CHECK(m["learning"] == false);
    REQUIRE(m["preset"].size() == 1);
    CHECK(m["preset"][0]["cc"] == 20);
    CHECK(m["preset"][0]["latch"] == true);
    CHECK(r.proc.core().session().currentPreset().modified);
    r.settle();
    r.cc(20, 127);
    CHECK(drive->isBypassed() != was);

    // Learning the same target again moves it to the new CC.
    ui.handle("midiLearn", {{"scope", "preset"}, {"binding", {{"target", "bypass"}, {"node", drive->nodeId}}}});
    r.cc(21, 127);
    REQUIRE(r.proc.core().session().rig().midiBindings().size() == 1);
    CHECK(r.proc.core().session().rig().midiBindings()[0].cc == 21);
    // Undo restores the earlier binding.
    REQUIRE(r.proc.core().session().undo());
    REQUIRE(r.proc.core().session().rig().midiBindings().size() == 1);
    CHECK(r.proc.core().session().rig().midiBindings()[0].cc == 20);

    // Global learn, cancelled: nothing is bound.
    ui.handle("midiLearn", {{"scope", "global"}, {"binding", {{"target", "command"}, {"id", "preset.next"}}}});
    ui.handle("cancelMidiLearn", json::object());
    r.cc(30, 127);
    CHECK(r.proc.core().midi().setup().global.empty());
    CHECK(ui.handle("midiLearn", {{"binding", {{"target", "laser"}}}})["ok"] == false);

    // The program table from the UI.
    REQUIRE(ui.handle("setMidi", {{"programs", {{"3", "factory/jazz-box"}}}, {"programChannel", 4}})["ok"] == true);
    CHECK(r.proc.core().midi().setup().programs[3] == "factory/jazz-box");
    CHECK(r.proc.core().midi().setup().programChannel == 4);
    r.program(3, 4);
    CHECK(r.proc.core().session().currentPreset().id == "factory/jazz-box");

    // The activity counter rides on the meters event.
    for (auto& e : ui.poll())
        if (e.name == "meters")
            CHECK(e.payload["midi"].get<int>() > 0);
}

TEST_CASE("The MIDI setup and tuner settings are saved with the plugin state", "[midi][tuner][processor]")
{
    juce::MemoryBlock state;
    {
        Rig r;
        auto setup = r.proc.core().midi().setup();
        setup.programs[9] = "factory/punk-wall";
        auto next = binding(engine::MidiTarget::Command, 81);
        next.id = "preset.next";
        setup.global = {next};
        r.proc.core().midi().setSetup(setup);
        engine::TunerSettings t;
        t.reference = 432.0;
        t.transpose = -1;
        t.temperament = 3;
        t.root = 7;
        r.proc.core().setTunerSettings(t);
        r.proc.getStateInformation(state);
    }
    Rig r;
    r.proc.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(r.proc.core().midi().setup().programs[9] == "factory/punk-wall");
    REQUIRE(r.proc.core().midi().setup().global.size() == 1);
    CHECK(r.proc.core().midi().setup().global[0].id == "preset.next");
    const auto t = r.proc.core().tuner().settings();
    CHECK(t.reference == 432.0);
    CHECK(t.transpose == -1);
    CHECK(t.temperament == 3);
    CHECK(t.root == 7);
}

TEST_CASE("MIDI keeps flowing while presets and bindings change", "[midi][processor][stress]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 128);

    // A pedal sweeping CC 1-4 and a footswitch on CC 80, every block.
    juce::MidiBuffer messages;
    for (int i = 0; i < 64; ++i)
        messages.addEvent(juce::MidiMessage::controllerEvent(1, 1 + i % 4, (i * 37) % 128), i);
    messages.addEvent(juce::MidiMessage::controllerEvent(1, 80, 127), 100);

    std::atomic<bool> stop{false};
    std::atomic<int> blocks{0};
    std::thread audio([&] {
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midiCopy = messages;
        while (!stop.load())
        {
            buffer.clear();
            test::processRealtime(proc, buffer, midiCopy);
            blocks.fetch_add(1);
        }
    });

    const char* ids[] = {"factory/night-swells", "factory/arena-lead", "factory/amber-crunch"};
    for (int round = 0; round < 60; ++round)
    {
        auto setup = proc.core().midi().setup();
        setup.global.clear();
        for (int s = 1; s <= 1 + round % 4; ++s)
        {
            auto slot = binding(engine::MidiTarget::Slot, 80);
            slot.slot = s;
            slot.latch = true;
            setup.global.push_back(slot);
        }
        auto pedal = binding(engine::MidiTarget::Pedal, 1 + round % 4);
        pedal.id = round % 2 ? "wah" : "volume";
        setup.global.push_back(pedal);
        proc.core().midi().setSetup(setup);

        if (round % 3 == 0)
        {
            std::string error;
            REQUIRE(proc.core().session().loadPreset(ids[(round / 3) % 3], error));
        }
        // Bind every parameter of the amp in the preset map.
        if (auto amp = proc.core().session().rig().zone("b0.amp"); !amp.empty())
        {
            std::vector<engine::MidiBinding> list;
            for (const auto& spec : amp.front()->params().allSpecs())
            {
                auto b = binding(engine::MidiTarget::Param, 1 + static_cast<int>(list.size()) % 4);
                b.node = amp.front()->nodeId;
                b.id = spec.id;
                list.push_back(b);
            }
            proc.core().midi().setPresetBindings(list, "stress");
        }
        proc.core().service();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    stop = true;
    audio.join();
    proc.core().service();
    CHECK(blocks.load() > 60);
    CHECK(proc.core().midi().activity() > 1000);
}

TEST_CASE("An endless encoder browses presets in each relative format", "[midi][processor]")
{
    using C = engine::MidiCommand;
    // How each format reads a turn.
    CHECK(engine::midiEncoderDirection(C::PresetBrowse, 1) == 1);
    CHECK(engine::midiEncoderDirection(C::PresetBrowse, 3) == 1);
    CHECK(engine::midiEncoderDirection(C::PresetBrowse, 127) == -1);
    CHECK(engine::midiEncoderDirection(C::PresetBrowse, 0) == 0);
    CHECK(engine::midiEncoderDirection(C::PresetBrowseOffset, 65) == 1);
    CHECK(engine::midiEncoderDirection(C::PresetBrowseOffset, 63) == -1);
    CHECK(engine::midiEncoderDirection(C::PresetBrowseOffset, 64) == 0);
    CHECK(engine::midiEncoderDirection(C::PresetBrowseSign, 1) == 1);
    CHECK(engine::midiEncoderDirection(C::PresetBrowseSign, 65) == -1);
    CHECK(engine::midiEncoderDirection(C::PresetBrowseSign, 64) == 0);
    CHECK(engine::midiEncoderDirection(C::PresetNext, 127) == 0);

    Rig r;
    auto setup = r.proc.core().midi().setup();
    auto twos = binding(engine::MidiTarget::Command, 22);
    twos.id = "preset.browse";
    auto offset = binding(engine::MidiTarget::Command, 23);
    offset.id = "preset.browse.offset";
    auto sign = binding(engine::MidiTarget::Command, 24);
    sign.id = "preset.browse.sign";
    setup.global = {twos, offset, sign};
    // The ids survive the saved setup.
    setup = engine::MidiSetup::fromJson(setup.toJson());
    REQUIRE(setup.global.size() == 3);
    r.proc.core().midi().setSetup(setup);
    r.settle();

    const auto list = r.proc.core().session().presetLibrary().list();
    REQUIRE(list.size() > 3);
    const auto at = [&] { return r.proc.core().session().currentPreset().id; };
    r.cc(22, 1); // right, from an unsaved rig: the first preset
    CHECK(at() == list[0].id);
    r.cc(22, 1);
    r.cc(22, 2); // a fast turn is still one preset
    CHECK(at() == list[2].id);
    r.cc(22, 127);
    CHECK(at() == list[1].id);
    r.cc(22, 0); // no turn
    CHECK(at() == list[1].id);
    r.cc(23, 65);
    CHECK(at() == list[2].id);
    r.cc(23, 64);
    CHECK(at() == list[2].id);
    r.cc(23, 63);
    r.cc(24, 65);
    CHECK(at() == list[0].id);
    r.cc(24, 1);
    CHECK(at() == list[1].id);
    CHECK(r.allocs == 0);
}
