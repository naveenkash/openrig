// The capture amp's own processing (F25): gate, compressor, tone EQ, reverb
// and mix around the NAM model, and the cab switching off for captures that
// already include one.
#include "app/UiController.h"
#include "gear/NamAmpBlock.h"
#include "plugin/PluginProcessor.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <thread>
#include <vector>

using namespace openrig;

namespace {
constexpr double rate = 48000.0;
constexpr int block = 256;

// A capture amp with no model (the model stage passes through), run on its
// own so each section can be measured.
struct Strip
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    std::shared_ptr<engine::Block> amp = proc.core().session().createBlock("nam");

    Strip() { amp->prepare({rate, block}); }

    void set(const char* id, float v) { REQUIRE(amp->params().set(id, v)); }

    std::vector<float> run(std::vector<float> x)
    {
        for (std::size_t at = 0; at < x.size(); at += block)
        {
            float* io[1] = {x.data() + at};
            amp->process(io, 1, static_cast<int>(std::min<std::size_t>(block, x.size() - at)));
        }
        return x;
    }
};

std::vector<float> sine(double hz, float amplitude, double seconds)
{
    std::vector<float> x(static_cast<std::size_t>(seconds * rate));
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] = amplitude * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / rate));
    return x;
}

double rmsDb(const std::vector<float>& x, double fromSeconds, double toSeconds)
{
    const auto a = static_cast<std::size_t>(fromSeconds * rate),
               b = std::min(x.size(), static_cast<std::size_t>(toSeconds * rate));
    double sum = 0.0;
    for (std::size_t i = a; i < b; ++i)
        sum += static_cast<double>(x[i]) * x[i];
    return 10.0 * std::log10(sum / static_cast<double>(b - a) + 1.0e-30);
}
} // namespace

TEST_CASE("A capture amp at its defaults leaves the signal alone", "[nam][capture]")
{
    Strip s;
    const auto in = sine(220.0, 0.3f, 0.2);
    CHECK(s.run(in) == in);
    CHECK(s.amp->tailSeconds() == 0.0);
}

TEST_CASE("The capture amp's gate closes below its threshold", "[nam][capture]")
{
    Strip s;
    s.set("gate", 1.0f);
    s.set("gateThreshold", -50.0f);
    s.set("gateDepth", -80.0f);
    s.set("gateRelease", 20.0f);
    const auto quiet = sine(220.0, 0.0003f, 1.0); // -70 dBFS
    CHECK(rmsDb(s.run(quiet), 0.5, 1.0) < rmsDb(quiet, 0.5, 1.0) - 70.0);
    const auto loud = sine(220.0, 0.3f, 0.5);
    CHECK(rmsDb(s.run(loud), 0.25, 0.5) == Catch::Approx(rmsDb(loud, 0.25, 0.5)).margin(0.2));
    // A shallower depth lets more through.
    s.set("gateDepth", -20.0f);
    CHECK(rmsDb(s.run(quiet), 0.5, 1.0) == Catch::Approx(rmsDb(quiet, 0.5, 1.0) - 20.0).margin(1.0));
}

TEST_CASE("The capture amp's compressor reduces what's over the threshold", "[nam][capture]")
{
    Strip s;
    s.set("comp", 1.0f);
    s.set("compThreshold", -30.0f);
    const auto in = sine(220.0, 0.5f, 1.0); // peaks at -6 dBFS: 24 dB over, 4:1
    const double level = rmsDb(in, 0.5, 1.0);
    CHECK(rmsDb(s.run(in), 0.5, 1.0) == Catch::Approx(level - 18.0).margin(1.5));
    s.set("compGain", 6.0f);
    CHECK(rmsDb(s.run(in), 0.5, 1.0) == Catch::Approx(level - 12.0).margin(1.5));
    // Under the threshold nothing happens, before or after the model.
    s.set("compGain", 0.0f);
    s.set("compPost", 1.0f);
    const auto quiet = sine(220.0, 0.005f, 2.0); // long enough for the release from the loud run
    CHECK(rmsDb(s.run(quiet), 1.5, 2.0) == Catch::Approx(rmsDb(quiet, 1.5, 2.0)).margin(0.2));
}

TEST_CASE("The capture amp's tone EQ moves its own bands", "[nam][capture]")
{
    const auto gainAt = [](const char* id, float db, double hz, bool after) {
        Strip s;
        s.set("eqPost", after ? 1.0f : 0.0f);
        s.set(id, db);
        const auto in = sine(hz, 0.1f, 0.5);
        return rmsDb(s.run(in), 0.25, 0.5) - rmsDb(in, 0.25, 0.5);
    };
    for (const bool after : {false, true})
    {
        CHECK(gainAt("bass", 12.0f, 40.0, after) > 10.0);
        CHECK(std::abs(gainAt("bass", 12.0f, 6000.0, after)) < 0.5);
        CHECK(gainAt("mid", -12.0f, 800.0, after) == Catch::Approx(-12.0).margin(0.5));
        CHECK(gainAt("treble", 12.0f, 12000.0, after) > 10.0);
        CHECK(gainAt("presence", 6.0f, 4200.0, after) == Catch::Approx(6.0).margin(0.5));
        CHECK(gainAt("depth", 6.0f, 95.0, after) == Catch::Approx(6.0).margin(0.5));
    }
    // The mid band follows its frequency.
    Strip s;
    s.set("mid", 12.0f);
    s.set("midFreq", 3000.0f);
    const auto in = sine(3000.0, 0.1f, 0.5);
    CHECK(rmsDb(s.run(in), 0.25, 0.5) - rmsDb(in, 0.25, 0.5) == Catch::Approx(12.0).margin(0.5));
}

TEST_CASE("The capture amp's reverbs ring and die away in about their time", "[nam][capture]")
{
    for (int type = 1; type <= 5; ++type)
    {
        CAPTURE(type);
        Strip s;
        s.set("reverbType", static_cast<float>(type));
        s.set("reverbTime", 1.0f);
        s.set("reverbMix", 100.0f);
        CHECK(s.amp->tailSeconds() > 1.0);
        std::vector<float> in(static_cast<std::size_t>(3.0 * rate), 0.0f);
        for (std::size_t i = 0; i < 480; ++i) // a 10 ms burst
            in[i] = 0.5f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 700.0 * static_cast<double>(i) / rate));
        const auto out = s.run(in);
        for (const float v : out)
            REQUIRE(std::isfinite(v));
        const double early = rmsDb(out, 0.05, 0.3), mid = rmsDb(out, 0.45, 0.7), late = rmsDb(out, 2.0, 2.25);
        CHECK(early > -70.0);       // there is a tail
        CHECK(mid < early - 8.0);   // it decays
        CHECK(mid > early - 45.0);  // but not at once
        CHECK(late < early - 55.0); // and is gone well after its time
    }
    // Off again: nothing is added.
    Strip s;
    s.set("reverbType", 2.0f);
    s.run(sine(220.0, 0.3f, 0.2));
    s.set("reverbType", 0.0f);
    const auto in = sine(220.0, 0.3f, 0.2);
    CHECK(s.run(in) == in);
}

TEST_CASE("The capture amp's mix blends the untouched signal back in", "[nam][capture]")
{
    Strip s;
    s.set("bass", 12.0f);
    s.set("mix", 0.0f);
    const auto in = sine(60.0, 0.1f, 0.5);
    s.run(in); // let the mix ramp finish
    const auto dry = s.run(in);
    CHECK(rmsDb(dry, 0.25, 0.5) == Catch::Approx(rmsDb(in, 0.25, 0.5)).margin(0.05));
    s.set("mix", 100.0f);
    s.run(in);
    CHECK(rmsDb(s.run(in), 0.25, 0.5) > rmsDb(in, 0.25, 0.5) + 9.0);
}

TEST_CASE("A capture amp with everything on runs without allocating", "[nam][capture][realtime]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(rate, 128);
    auto amp = std::dynamic_pointer_cast<gear::NamAmpBlock>(session.createBlock("nam"));
    session.setChain({amp});
    amp->loadModel(test::exampleModel("wavenet.nam"));
    for (int i = 0; i < 400 && !amp->isSettled(); ++i)
    {
        session.waitForLoads();
        host.runNoise(128, 30);
        proc.core().service();
    }
    REQUIRE(amp->status() == gear::LoadStatus::Ready);
    for (const char* id : {"gate", "comp"})
        amp->params().set(id, 1.0f);
    amp->params().set("bass", 4.0f);
    amp->params().set("presence", -3.0f);
    amp->params().set("mix", 60.0f);
    for (int type = 1; type <= 5; ++type)
    {
        amp->params().set("reverbType", static_cast<float>(type));
        amp->params().set("compPost", type % 2 == 0 ? 1.0f : 0.0f);
        amp->params().set("eqPost", type % 2 == 0 ? 0.0f : 1.0f);
        CHECK(host.runNoise(128, 60) == 0);
    }
    for (int ch = 0; ch < host.buffer.getNumChannels(); ++ch)
        for (int i = 0; i < 128; ++i)
            REQUIRE(std::isfinite(host.buffer.getSample(ch, i)));
}

TEST_CASE("Loading a capture that includes a cabinet turns the branch's cab off", "[nam][capture][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(rate, 128);
    UiController ui(proc.core());
    ui.handle("getState", nlohmann::json::object());

    // The example capture, relabelled the way trainers mark amp + cab.
    auto text = nlohmann::json::parse(test::exampleModel("wavenet.nam").loadFileAsString().toStdString());
    text["metadata"]["gear_type"] = "amp_cab";
    const auto dir = juce::File::createTempFile("openrig-capture");
    REQUIRE(dir.createDirectory());
    const auto withCab = dir.getChildFile("with-cab.nam");
    REQUIRE(withCab.replaceWithText(juce::String(text.dump())));

    const auto& ampZone = session.rig().zone("b0.amp");
    REQUIRE(ampZone.size() == 1);
    const int ampId = ui.handle("replaceGear", {{"node", ampZone[0]->nodeId}, {"type", "nam"}})["node"].get<int>();
    const auto& cabs = session.rig().zone("b0.cab");
    REQUIRE_FALSE(cabs.empty());
    const auto load = [&](const juce::File& file) {
        REQUIRE(ui.handle("loadFile", {{"node", ampId}, {"path", file.getFullPathName().toStdString()}})["ok"] == true);
        auto* amp = dynamic_cast<gear::NamAmpBlock*>(session.rig().find(ampId).get());
        for (int i = 0; i < 400 && amp->status() == gear::LoadStatus::Loading; ++i)
        {
            session.waitForLoads();
            host.runNoise(128, 4);
            proc.core().service();
        }
        REQUIRE(amp->status() == gear::LoadStatus::Ready);
        ui.poll();
    };

    // An amp-only capture leaves the cab alone.
    load(test::exampleModel("wavenet.nam"));
    CHECK_FALSE(cabs[0]->isBypassed());
    load(withCab);
    CHECK(cabs[0]->isBypassed());
    // The player can turn it back on, and it stays on.
    REQUIRE(ui.handle("setBypass", {{"node", cabs[0]->nodeId}, {"bypass", false}})["ok"] == true);
    ui.poll();
    ui.poll();
    CHECK_FALSE(cabs[0]->isBypassed());
    dir.deleteRecursively();
}
