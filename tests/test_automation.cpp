// Host automation: sixteen fixed host parameters, each pointed at a control
// in the rig. What the user would notice: drawing automation on "Param 3"
// moves the knob it's assigned to; turning that knob in the window shows up
// on "Param 3" so the host can record it; and neither pulls the other back.
#include "app/Parameters.h"
#include "app/UiController.h"
#include "engine/Automation.h"
#include "plugin/PluginProcessor.h"
#include "presets/RigState.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace openrig;
using nlohmann::json;

namespace {

struct Session
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host{proc};
    std::size_t allocs = 0;

    Session() { host.prepare(48000.0, 256); }

    void block()
    {
        host.midi.clear();
        host.buffer.clear();
        test::AllocationGuard guard;
        test::processRealtime(proc, host.buffer, host.midi);
        allocs += guard.allocations();
    }
    // One audio block, then the message thread's turn.
    void turn()
    {
        block();
        proc.core().service();
    }

    juce::RangedAudioParameter* hostParam(int slot)
    {
        return proc.getParameters().getParameter(params::automationId(slot));
    }
    // What a plugin wrapper does when the host plays automation.
    void hostSets(int slot, float value)
    {
        auto* p = hostParam(slot);
        REQUIRE(p != nullptr);
        p->setValue(value);
        p->sendValueChangedMessageToListeners(value);
    }

    std::shared_ptr<engine::Block> amp()
    {
        const auto& z = proc.core().session().rig().zone("b0.amp");
        return z.empty() ? nullptr : z.front();
    }
};

float normalised(engine::Block& b, const char* id)
{
    const int i = b.params().indexOf(id);
    REQUIRE(i >= 0);
    return b.params().spec(i).toNormalised(b.params().get(i));
}

engine::HostBinding control(int slot, int node, const char* id) { return {slot, false, node, id}; }
engine::HostBinding onOff(int slot, int node) { return {slot, true, node, {}}; }

// Counts what the host is told, as a host recording automation would see it.
struct Recorder : juce::AudioProcessorParameter::Listener
{
    int changes = 0, gestures = 0;
    float last = -1.0f;
    void parameterValueChanged(int, float v) override
    {
        ++changes;
        last = v;
    }
    void parameterGestureChanged(int, bool starting) override { gestures += starting ? 1 : 0; }
};

} // namespace

TEST_CASE("The host sees sixteen fixed automation parameters", "[automation]")
{
    Session s;
    for (int i = 0; i < engine::HostAutomation::numSlots; ++i)
    {
        auto* p = s.hostParam(i);
        REQUIRE(p != nullptr);
        CHECK(p->getName(32) == "Param " + juce::String(i + 1));
        CHECK(p->getValue() == 0.0f);
    }
    CHECK(s.hostParam(16) == nullptr);
}

TEST_CASE("Host automation moves the control its parameter is assigned to", "[automation][processor]")
{
    Session s;
    auto amp = s.amp();
    REQUIRE(amp != nullptr);
    s.turn();

    s.proc.core().hostParameters().setBindings({control(2, amp->nodeId, "gain"), onOff(5, amp->nodeId)}, "test");
    s.turn();
    s.turn();

    // Assigning moved nothing: the amp is still on, and the gain is where it was.
    const float before = normalised(*amp, "gain");
    CHECK_FALSE(amp->isBypassed());

    s.hostSets(2, 0.8f);
    s.block();
    CHECK(normalised(*amp, "gain") == Catch::Approx(0.8f).margin(1.0e-4));
    s.hostSets(2, 0.1f);
    s.block();
    CHECK(normalised(*amp, "gain") == Catch::Approx(0.1f).margin(1.0e-4));
    CHECK(before != Catch::Approx(0.1f));

    // On/off: below half is off.
    s.hostSets(5, 0.0f);
    s.block();
    CHECK(amp->isBypassed());
    s.hostSets(5, 1.0f);
    s.block();
    CHECK_FALSE(amp->isBypassed());

    // A parameter nothing is assigned to does nothing.
    const float gain = normalised(*amp, "gain");
    s.hostSets(9, 0.9f);
    s.turn();
    s.turn();
    CHECK(normalised(*amp, "gain") == gain);
    CHECK_FALSE(amp->isBypassed());
    CHECK(s.allocs == 0);
}

TEST_CASE("A control moved in the window shows on its host parameter and isn't pulled back", "[automation][processor]")
{
    Session s;
    auto amp = s.amp();
    REQUIRE(amp != nullptr);
    s.turn();
    const float start = normalised(*amp, "gain");
    REQUIRE(start > 0.05f);

    s.proc.core().hostParameters().setBindings({control(0, amp->nodeId, "gain")}, "test");
    s.turn();
    s.turn();
    // On assignment the parameter takes the control's value, not the other way round.
    CHECK(normalised(*amp, "gain") == start);
    CHECK(s.hostParam(0)->getValue() == Catch::Approx(start).margin(1.0e-4));

    Recorder rec;
    s.hostParam(0)->addListener(&rec);
    const int gain = amp->params().indexOf("gain");
    const auto& spec = amp->params().spec(gain);
    amp->params().set(gain, spec.fromNormalised(0.9f)); // the user turns the knob
    s.turn();
    s.turn();
    CHECK(s.hostParam(0)->getValue() == Catch::Approx(0.9f).margin(1.0e-4));
    CHECK(rec.changes == 1);
    CHECK(rec.gestures == 1);
    CHECK(rec.last == Catch::Approx(0.9f).margin(1.0e-4));

    // Nothing more happens while both sit still: no echo back and forth.
    for (int i = 0; i < 20; ++i)
        s.turn();
    CHECK(rec.changes == 1);
    CHECK(normalised(*amp, "gain") == Catch::Approx(0.9f).margin(1.0e-4));

    // While the host plays automation, it isn't answered back.
    for (int i = 0; i < 20; ++i)
    {
        s.hostSets(0, 0.2f + 0.01f * static_cast<float>(i));
        s.turn();
    }
    // (The host's own moves reach the listener too; a move made from here
    // comes with a gesture, and there has been only the one.)
    CHECK(rec.gestures == 1);
    CHECK(normalised(*amp, "gain") == Catch::Approx(0.39f).margin(1.0e-4));

    // On/off works the same way.
    s.proc.core().hostParameters().setBindings({onOff(0, amp->nodeId)}, "test");
    s.turn();
    s.turn();
    CHECK_FALSE(amp->isBypassed());
    CHECK(s.hostParam(0)->getValue() == 1.0f);
    amp->setBypassed(true);
    s.turn();
    s.turn();
    CHECK(s.hostParam(0)->getValue() == 0.0f);
    s.hostParam(0)->removeListener(&rec);
    CHECK(s.allocs == 0);
}

TEST_CASE("A host value set while no audio runs still reaches its control", "[automation][processor]")
{
    Session s;
    auto amp = s.amp();
    REQUIRE(amp != nullptr);
    s.turn();
    s.proc.core().hostParameters().setBindings({control(7, amp->nodeId, "gain")}, "test");
    s.turn();
    s.turn();

    s.hostSets(7, 0.33f);
    for (int i = 0; i < 3; ++i)
        s.proc.core().service(); // the message thread only
    CHECK(normalised(*amp, "gain") == Catch::Approx(0.33f).margin(1.0e-4));
    CHECK(s.hostParam(7)->getValue() == Catch::Approx(0.33f));
}

// Found by rendering a project in a DAW: the curve said "amp off" from bar
// one, the saved rig said on, and the amp stayed on until some later moment.
TEST_CASE("A curve that starts away from the saved rig is applied from its first block", "[automation][processor]")
{
    juce::MemoryBlock state;
    int node = 0;
    {
        Session s;
        node = s.amp()->nodeId;
        s.proc.core().hostParameters().setBindings({control(1, node, "gain"), onOff(2, node)}, "test");
        s.turn();
        s.turn();
        REQUIRE_FALSE(s.amp()->isBypassed());
        s.proc.getStateInformation(state);
    }

    SECTION("the host sets its values once the session has loaded")
    {
        Session s;
        s.proc.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        s.proc.core().service();
        auto amp = s.amp();
        REQUIRE(amp != nullptr);
        REQUIRE_FALSE(amp->isBypassed());
        s.hostSets(1, 0.15f);
        s.hostSets(2, 0.0f);
        s.block(); // the first block there is
        CHECK(amp->isBypassed());
        CHECK(normalised(*amp, "gain") == Catch::Approx(0.15f).margin(1.0e-4));
        // And it stays there: nothing answers the host back.
        for (int i = 0; i < 10; ++i)
            s.turn();
        CHECK(amp->isBypassed());
        CHECK(normalised(*amp, "gain") == Catch::Approx(0.15f).margin(1.0e-4));
        CHECK(s.hostParam(2)->getValue() == 0.0f);
        CHECK(s.allocs == 0);
    }

    SECTION("the host sets its values before the plugin has had a turn, and holds them")
    {
        Session s;
        s.proc.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        s.hostSets(1, 0.15f);
        s.hostSets(2, 0.0f);
        s.proc.core().service();
        // A host playing a curve sends its value with every block.
        s.hostSets(1, 0.15f);
        s.hostSets(2, 0.0f);
        s.block();
        auto amp = s.amp();
        REQUIRE(amp != nullptr);
        CHECK(amp->isBypassed());
        CHECK(normalised(*amp, "gain") == Catch::Approx(0.15f).margin(1.0e-4));
        for (int i = 0; i < 10; ++i)
        {
            s.hostSets(1, 0.15f);
            s.hostSets(2, 0.0f);
            s.turn();
        }
        CHECK(amp->isBypassed());
        CHECK(normalised(*amp, "gain") == Catch::Approx(0.15f).margin(1.0e-4));
        CHECK(s.allocs == 0);
    }

    SECTION("a host that isn't automating leaves the saved rig alone")
    {
        Session s;
        s.proc.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        auto amp = s.amp();
        const float gain = normalised(*amp, "gain");
        for (int i = 0; i < 10; ++i)
            s.turn();
        CHECK_FALSE(amp->isBypassed());
        CHECK(normalised(*amp, "gain") == gain);
        CHECK(s.hostParam(2)->getValue() == 1.0f);
    }
}

TEST_CASE("Automation assignments are saved with the session, presets and undo", "[automation][processor]")
{
    // JSON: bad slots and repeats are dropped.
    const auto parsed = engine::hostBindingsFromJson(json::array(
        {{{"slot", 3}, {"node", 9}, {"id", "gain"}},
         {{"slot", 3}, {"node", 9}, {"id", "bass"}},
         {{"slot", 16}, {"node", 9}, {"id", "gain"}},
         {{"slot", 4}, {"node", 9}, {"bypass", true}},
         {{"slot", 5}, {"node", 9}}}));
    REQUIRE(parsed.size() == 2);
    CHECK(parsed[0] == control(3, 9, "gain"));
    CHECK(parsed[1] == onOff(4, 9));
    CHECK(engine::hostBindingsFromJson(engine::toJson(parsed)) == parsed);

    juce::MemoryBlock state;
    int node = 0;
    {
        Session s;
        auto amp = s.amp();
        node = amp->nodeId;
        s.proc.core().hostParameters().setBindings({control(1, node, "gain"), onOff(2, node)}, "test");
        s.turn();
        s.turn();
        s.hostSets(1, 0.6f);
        s.turn();
        s.proc.getStateInformation(state);

        // Undo takes the assignment away again; redo brings it back.
        std::string error;
        REQUIRE(s.proc.core().session().loadPreset("factory/amber-crunch", error));
        CHECK(s.proc.core().session().rig().hostBindings().empty());
        s.proc.core().session().undo();
        CHECK(s.proc.core().session().rig().hostBindings().size() == 2);
    }
    Session s;
    s.proc.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    s.turn();
    s.turn();
    REQUIRE(s.proc.core().session().rig().hostBindings().size() == 2);
    CHECK(s.proc.core().session().rig().hostBindings()[0] == control(1, node, "gain"));
    auto amp = s.amp();
    REQUIRE(amp != nullptr);
    CHECK(normalised(*amp, "gain") == Catch::Approx(0.6f).margin(1.0e-4));
    CHECK(s.hostParam(1)->getValue() == Catch::Approx(0.6f).margin(1.0e-4));
    // And it still drives the control.
    s.hostSets(1, 0.25f);
    s.block();
    CHECK(normalised(*amp, "gain") == Catch::Approx(0.25f).margin(1.0e-4));

    // An assignment to gear that's gone isn't saved.
    auto rigJson = presets::saveRig(s.proc.core().session().rig());
    REQUIRE(rigJson.contains("automation"));
    s.proc.core().hostParameters().setBindings({control(1, 99999, "gain")}, "test");
    CHECK_FALSE(presets::saveRig(s.proc.core().session().rig()).contains("automation"));
}

TEST_CASE("The window edits automation assignments", "[automation][ui]")
{
    Session s;
    UiController ui(s.proc.core());
    auto amp = s.amp();
    REQUIRE(amp != nullptr);
    const auto set =
        ui.handle("setMidi", {{"automation", json::array({{{"slot", 0}, {"node", amp->nodeId}, {"id", "gain"}}})}});
    REQUIRE(set.value("ok", false));
    REQUIRE(set["midi"]["automation"].size() == 1);
    CHECK(set["midi"]["automation"][0]["id"] == "gain");
    CHECK(s.proc.core().session().rig().hostBindings().size() == 1);
    const auto got = ui.handle("getMidi", json::object());
    CHECK(got["midi"]["automation"][0]["slot"] == 0);
}
