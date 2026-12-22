// Lining the DI up with the amp path.
#include "app/DiAlignment.h"
#include "app/UiController.h"
#include "dsp/NamModel.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "plugin/PluginProcessor.h"
#include "support/RigFixtures.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace openrig;
using namespace openrig::test;

TEST_CASE("DI auto-align measures how far the amp path lags", "[di][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc.core());
    ui.handle("getState", nlohmann::json::object());

    // An amp path that is nothing but a known delay: no amp and a cab IR
    // that is one sample, 96 samples (2 ms) late.
    REQUIRE(ui.handle("removeGear", {{"node", session.rig().zone("b0.amp").front()->nodeId}})["ok"] == true);
    const int cabId = session.rig().zone("b0.cab").front()->nodeId;
    const int irId = ui.handle("replaceGear", {{"node", cabId}, {"type", "ircab"}})["node"].get<int>();
    auto cab = std::dynamic_pointer_cast<gear::IrCabBlock>(session.rig().find(irId));
    REQUIRE(cab != nullptr);
    cab->loadIr(test::writeWav("late96.wav", deltaIr(512, 96), 48000.0));
    settle(proc, host, [&] { return cab->activeIrLength() == 512; });

    auto& mixer = session.rig().mixer()->params();
    REQUIRE(mixer.get(mixer.indexOf("di.delay")) == 0.0f);
    const auto result = ui.handle("diAutoAlign", nlohmann::json::object());
    REQUIRE(result["ok"] == true);
    CHECK(result["delay"].get<double>() == Catch::Approx(2.0).margin(0.02));
    CHECK(mixer.get(mixer.indexOf("di.delay")) == Catch::Approx(2.0f).margin(0.02f));
    // The player's own mixer settings are as they were, and it's one undo.
    CHECK(mixer.get(mixer.indexOf("di.mute")) == 1.0f);
    REQUIRE(session.undo());
    CHECK(session.rig().mixer()->params().get(mixer.indexOf("di.delay")) == 0.0f);

    // With the real amp and cab models there's still an answer in range.
    REQUIRE(ui.handle("addGear", {{"zone", "b0.amp"}, {"type", "amp.amberline"}})["ok"] == true);
    REQUIRE(session.rig().zone("b0.cab").front()->typeId() == "ircab"); // cab link leaves the IR
    REQUIRE(ui.handle("replaceGear", {{"node", irId}, {"type", "cab.vintage412"}})["ok"] == true);
    const double ms = measureDiAlignment(session, proc.getSampleRate());
    CHECK(ms >= 0.0);
    CHECK(ms < 5.0);
}

TEST_CASE("DI auto-align answers at every sample rate, and promptly", "[di]")
{
    // It waits for the cab's response to be playing, which the convolver
    // resamples: the wait must end at rates other than the one it was made at.
    for (const double rate : {44100.0, 48000.0, 96000.0})
    {
        test::ScopedJuce juce;
        OpenRigProcessor proc;
        test::TestHost host(proc);
        host.prepare(rate, 256);
        const auto started = juce::Time::getMillisecondCounter();
        const double ms = measureDiAlignment(proc.core().session(), proc.getSampleRate());
        INFO(rate);
        CHECK(ms >= 0.0);
        CHECK(ms < 5.0);
        CHECK(juce::Time::getMillisecondCounter() - started < 4000);
    }
}

TEST_CASE("A block whose latency changes later gets a bypass line to match", "[routing]")
{
    // A capture reports its latency once it has loaded, after the rig was
    // compiled; the engine must notice even on a chain with no parallel paths.
    struct Growing final : engine::Block
    {
        Growing() : Block("test.growing", {}) {}
        void prepare(const engine::PrepareSpec&) override {}
        void reset() noexcept override {}
        engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Mono; }
        int latencySamples() const noexcept override { return late; }
        void process(float* const*, int, int) noexcept override {}
        int late = 0;
    };
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    auto block = std::make_shared<Growing>();
    session.setChain({block});
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    host.runNoise(256, 4);
    CHECK_FALSE(session.engine().alignmentStale());
    block->late = 5;
    CHECK(session.engine().alignmentStale());
}

TEST_CASE("DI auto-align answers with the cab switched off", "[di][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    // A block that's off isn't played, so its convolver never takes its response.
    SECTION("on its own panel") { session.rig().zone("b0.cab").front()->params().set("on", 0.0f); }
    SECTION("in the rig") { session.rig().zone("b0.cab").front()->setBypassed(true); }
    SECTION("in every preset") { session.setCabsBypassed(true); }
    CHECK(measureDiAlignment(session, proc.getSampleRate()) >= 0.0);
}
