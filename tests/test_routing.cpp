// M7: chain types, splits, the mixer, the DI path and latency alignment
// (F1, F3, F3b; features doc §3.1 and §3.3).
#include "app/UiController.h"
#include "plugin/PluginProcessor.h"
#include "presets/RigState.h"
#include "support/RoutingFixtures.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <set>

using namespace openrig;
using engine::ChainType;
using namespace openrig::test;

namespace {

// Mono in, stereo out: left = x * l, right = x * r. A stand-in for a stereo
// effect in the split zone.
struct SpreadBlock final : engine::Block
{
    SpreadBlock(float l, float r) : Block("test.spread", {}), left(l), right(r) {}
    void prepare(const engine::PrepareSpec&) override {}
    void reset() noexcept override {}
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::MonoToStereo; }
    void process(float* const* io, int, int n) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            io[1][i] = io[0][i] * right;
            io[0][i] *= left;
        }
    }
    float left, right;
};

} // namespace

TEST_CASE("Every chain type has the reference app's zones and capacities", "[routing]")
{
    // [M 3.7]: 31, 45, 57 and 49 models.
    const std::pair<ChainType, int> expected[] = {
        {ChainType::Single, 31}, {ChainType::Split2, 45}, {ChainType::Split3, 57}, {ChainType::Parallel, 49}};
    for (const auto& [type, total] : expected)
    {
        int sum = 0;
        std::set<std::string> ids;
        int amps = 0, dis = 0;
        for (const auto& z : engine::Rig::zonesFor(type))
        {
            sum += z.capacity;
            CHECK(ids.insert(z.id).second);
            amps += z.role == engine::ZoneRole::Amp ? 1 : 0;
            dis += z.stage == engine::ZoneStage::Di ? 1 : 0;
        }
        INFO(engine::chainTypeName(type));
        CHECK(sum == total);
        CHECK(amps == engine::Rig::branchesOf(type));
        // The DI path exists in Single and the two-way split [M 3.7].
        CHECK(dis == (type == ChainType::Single || type == ChainType::Split2 ? 1 : 0));
    }
}

TEST_CASE("A two-way split runs two branches into the mixer", "[routing]")
{
    Rigged r(ChainType::Split2);
    r.place("b1.post", std::make_shared<GainBlock>(2.0f));
    r.compile();
    const auto x = sine(220.0, 4800);

    auto y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(3.0f).margin(1e-4)); // A (x) + B (2x)

    setMixer(r, "a.mute", 1.0f);
    r.playMono(x);
    y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(2.0f).margin(1e-4));

    // Panning the branches apart gives each its own side.
    setMixer(r, "a.mute", 0.0f);
    setMixer(r, "a.pan", -100.0f);
    setMixer(r, "b.pan", 100.0f);
    r.playMono(x);
    y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(1.0f).margin(1e-4));
    CHECK(ratio(y[1], x) == Catch::Approx(2.0f).margin(1e-4));
    CHECK(r.allocs == 0);
}

TEST_CASE("Stereo effects after the split feed left to A and right to B", "[routing]")
{
    Rigged r(ChainType::Split2);
    r.place("split", std::make_shared<SpreadBlock>(2.0f, 5.0f));
    r.compile();
    const auto x = sine(220.0, 4800);

    setMixer(r, "b.mute", 1.0f);
    r.playMono(x);
    auto y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(2.0f).margin(1e-4));

    setMixer(r, "b.mute", 0.0f);
    setMixer(r, "a.mute", 1.0f);
    r.playMono(x);
    y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(5.0f).margin(1e-4));
}

TEST_CASE("A three-way split is wet/dry/wet", "[routing]")
{
    Rigged r(ChainType::Split3);
    r.place("split", std::make_shared<SpreadBlock>(2.0f, 5.0f));
    r.compile();
    const auto x = sine(220.0, 4800);

    // Each branch alone: A gets the left of the effects, B the dry signal
    // from before them, C the right.
    const std::pair<const char*, float> solo[] = {{"a", 2.0f}, {"b", 1.0f}, {"c", 5.0f}};
    for (const auto& [keep, expected] : solo)
    {
        for (const char* ch : {"a", "b", "c"})
            setMixer(r, (std::string(ch) + ".mute").c_str(), std::string(ch) == keep ? 0.0f : 1.0f);
        r.playMono(x);
        const auto y = r.playMono(x);
        INFO(keep);
        CHECK(ratio(y[0], x) == Catch::Approx(expected).margin(1e-4));
    }
    CHECK(r.allocs == 0);
}

TEST_CASE("Parallel keeps the two input sides apart", "[routing]")
{
    Rigged r(ChainType::Parallel);
    CHECK(r.mixer().panOf(0) == -1.0f); // hard left and right
    CHECK(r.mixer().panOf(1) == 1.0f);
    const auto left = sine(220.0, 4800), right = sine(330.0, 4800, 0.1f);

    // Empty, it passes stereo through bit for bit.
    auto y = r.play(left, right);
    CHECK(y[0] == left);
    CHECK(y[1] == right);

    // Gear on one side only affects that side.
    r.place("inR", std::make_shared<GainBlock>(0.5f));
    r.place("b0.post", std::make_shared<GainBlock>(3.0f));
    r.compile();
    y = r.play(left, right);
    CHECK(ratio(y[0], left) == Catch::Approx(3.0f).margin(1e-4));
    CHECK(ratio(y[1], right) == Catch::Approx(0.5f).margin(1e-4));
    CHECK(r.allocs == 0);
}

TEST_CASE("The DI path taps the input and is muted until asked for", "[routing][di]")
{
    Rigged r(ChainType::Single);
    r.place("pre", std::make_shared<GainBlock>(2.0f));
    r.place("b0.amp", std::make_shared<LatencyBlock>(16));
    r.compile();
    const auto x = sine(220.0, 4800);

    // Muted by default: the rig sounds as it did.
    auto y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(2.0f).margin(1e-3));

    // Unmuted, tapped before the effects: the dry input joins in, aligned
    // with the amp path's latency.
    setMixer(r, "di.mute", 0.0f);
    r.playMono(x);
    auto ir = r.impulse();
    CHECK(taps(ir[0]) == std::vector<int>{16});
    CHECK(ir[0][16] == Catch::Approx(1.5f)); // 0.5 * 2 + 0.5

    // Tapped after the effects, it carries the stomp's gain too.
    setMixer(r, "di.tap", 1.0f);
    r.settle();
    ir = r.impulse();
    CHECK(taps(ir[0]) == std::vector<int>{16});
    CHECK(ir[0][16] == Catch::Approx(2.0f));

    // Its own inserts, level and delay.
    setMixer(r, "a.mute", 1.0f);
    r.place("di", std::make_shared<GainBlock>(0.5f));
    r.compile();
    setMixer(r, "di.delay", 1.0f); // 48 samples at 48 kHz
    r.silence(2048);
    ir = r.impulse();
    CHECK(taps(ir[0]) == std::vector<int>{16 + 48});
    CHECK(ir[0][64] == Catch::Approx(0.5f));

    setMixer(r, "di.delay", 0.51f); // 24.48 samples: between two
    r.silence(2048);
    ir = r.impulse();
    // Read from the eight samples around that point (so the DI keeps its
    // top end): all of the impulse is there, centred on the fraction.
    const auto at = taps(ir[0]);
    REQUIRE(at.size() == 8);
    CHECK(at.front() == 16 + 21);
    CHECK(at.back() == 16 + 28);
    double sum = 0.0, moment = 0.0;
    for (const int i : at)
    {
        sum += ir[0][static_cast<std::size_t>(i)];
        moment += i * static_cast<double>(ir[0][static_cast<std::size_t>(i)]);
    }
    CHECK(sum == Catch::Approx(0.5).margin(1e-5));
    CHECK(moment / sum == Catch::Approx(16 + 24.48).margin(1e-3));
    CHECK(r.allocs == 0);
}

TEST_CASE("Changing chain type keeps the main path and copies it", "[routing][chaintype]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    session.setChain({});
    auto& rig = session.rig();
    const char* stompTypes[] = {"gate", "compressor", "overdrive", "eq5", "chorus", "delay", "reverb", "volume"};
    std::vector<std::shared_ptr<engine::Block>> stomps;
    for (const char* t : stompTypes)
    {
        stomps.push_back(session.createBlock(t));
        REQUIRE(rig.insert("pre", -1, stomps.back()));
    }
    auto amp = session.createBlock("amp.redline");
    auto cab = session.createBlock("cab.vintage412");
    REQUIRE(rig.insert("b0.amp", -1, amp));
    REQUIRE(rig.insert("b0.cab", -1, cab));
    std::vector<std::shared_ptr<engine::Block>> racks;
    for (const char* t : {"reverb", "delay", "chorus"})
    {
        racks.push_back(session.createBlock(t));
        REQUIRE(rig.insert("b0.post", -1, racks.back()));
    }
    amp->params().set("gain", 7.5f);
    session.rigChanged();
    const auto single = session.captureRig();

    REQUIRE(session.setChainType(ChainType::Split2));
    CHECK(rig.chainType() == ChainType::Split2);
    // The main path is the same blocks, still running.
    REQUIRE(rig.zone("pre").size() == 6);
    for (int i = 0; i < 6; ++i)
        CHECK(rig.zone("pre")[static_cast<std::size_t>(i)] == stomps[static_cast<std::size_t>(i)]);
    // Stomps beyond the six shared slots move to the start of each branch.
    REQUIRE(rig.zone("b0.pre").size() == 2);
    CHECK(rig.zone("b0.pre")[0] == stomps[6]);
    CHECK(rig.zone("b0.amp")[0] == amp);
    CHECK(rig.zone("b0.cab")[0] == cab);
    // Branch B is a copy: new blocks, the same gear and settings.
    REQUIRE(rig.zone("b1.pre").size() == 2);
    CHECK(rig.zone("b1.pre")[0] != stomps[6]);
    CHECK(rig.zone("b1.pre")[0]->typeId() == "reverb");
    REQUIRE(rig.zone("b1.amp").size() == 1);
    CHECK(rig.zone("b1.amp")[0] != amp);
    CHECK(rig.zone("b1.amp")[0]->typeId() == "amp.redline");
    CHECK(rig.zone("b1.amp")[0]->params().get(rig.zone("b1.amp")[0]->params().indexOf("gain")) == 7.5f);
    CHECK(rig.zone("b1.cab")[0]->typeId() == "cab.vintage412");
    // The branch racks hold two; the third moves to the master bus.
    CHECK(rig.zone("b0.post").size() == 2);
    REQUIRE(rig.zone("master").size() == 1);
    CHECK(rig.zone("master")[0] == racks[2]);
    std::set<int> ids;
    for (const auto& b : rig.allBlocks())
        CHECK(ids.insert(b->nodeId).second);

    // Undo puts the single chain back, with the original blocks.
    REQUIRE(session.undo());
    CHECK(rig.chainType() == ChainType::Single);
    CHECK(rig.zone("pre").size() == 8);
    CHECK(rig.zone("pre")[7] == stomps[7]);
    CHECK(rig.zone("b0.post").size() == 3);
    CHECK(rig.zone("b0.amp")[0] == amp);
    CHECK(presets::sameStructure(single, rig));

    // To parallel: the left side keeps the stomps, the right gets copies,
    // and the two amps are panned apart.
    REQUIRE(session.setChainType(ChainType::Parallel));
    CHECK(rig.zone("inL").size() == 6);
    REQUIRE(rig.zone("inR").size() == 6);
    CHECK(rig.zone("inR")[0]->typeId() == "gate");
    CHECK(rig.zone("inR")[0] != stomps[0]);
    CHECK(rig.mixer()->panOf(0) == -1.0f);
    CHECK(rig.mixer()->panOf(1) == 1.0f);

    // To a three-way split: A and B stay, C is a copy of A, pans centre.
    auto ampB = rig.zone("b1.amp")[0];
    REQUIRE(session.setChainType(ChainType::Split3));
    CHECK(rig.zone("b0.amp")[0] == amp);
    CHECK(rig.zone("b1.amp")[0] == ampB);
    CHECK(rig.zone("b2.amp")[0]->typeId() == "amp.redline");
    CHECK(rig.zone("pre").size() == 6);
    CHECK(rig.mixer()->panOf(0) == 0.0f);

    // Back to single: everything before the amp joins one zone, in order.
    REQUIRE(session.setChainType(ChainType::Single));
    REQUIRE(rig.zone("pre").size() == 8);
    for (int i = 0; i < 8; ++i)
        CHECK(rig.zone("pre")[static_cast<std::size_t>(i)] == stomps[static_cast<std::size_t>(i)]);
    CHECK(rig.zone("b0.amp")[0] == amp);
    CHECK(host.runNoise(256, 20) == 0);
}

TEST_CASE("Split rigs and the mixer survive presets and the plugin state", "[routing][presets]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    session.setChain(
        {session.createBlock("overdrive"), session.createBlock("amp.clearwater"), session.createBlock("cab.open112")});
    REQUIRE(session.setChainType(ChainType::Split3));
    session.rig().mixer()->params().set("b.level", -4.5f);
    session.rig().mixer()->params().set("c.pan", 35.0f);
    session.rig().insert("split", -1, session.createBlock("chorus"));
    session.rigChanged();
    const auto saved = session.captureRig();
    CHECK(saved["mixer"]["params"]["b.level"] == -4.5f);

    juce::MemoryBlock state;
    proc.getStateInformation(state);
    OpenRigProcessor other;
    auto& otherSession = other.core().session();
    other.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(otherSession.rig().chainType() == ChainType::Split3);
    CHECK(otherSession.captureRig() == saved);
    CHECK(otherSession.rig().mixer()->params().get(engine::MixerBlock::levelIndex(1)) == -4.5f);

    // A rig saved without a mixer (every preset before 0.6) gets a mixer at
    // its defaults, whatever the last rig had.
    otherSession.rig().mixer()->params().set("di.mute", 0.0f);
    std::string error;
    REQUIRE(otherSession.loadPreset("factory/amber-crunch", error));
    CHECK(otherSession.rig().chainType() == ChainType::Single);
    CHECK(otherSession.rig().mixer()->params().getBool(engine::MixerBlock::muteIndex(engine::MixerBlock::diChannel)));
    CHECK(otherSession.rig().mixer()->params().get(engine::MixerBlock::levelIndex(1)) == 0.0f);
}

TEST_CASE("The UI changes chain type and sees the new zones", "[routing][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    UiController ui(proc.core());
    ui.handle("getState", nlohmann::json::object());
    ui.poll();

    REQUIRE(ui.handle("setChainType", {{"type", "split3"}})["ok"] == true);
    nlohmann::json rig;
    for (auto& e : ui.poll())
        if (e.name == "rig")
            rig = e.payload;
    REQUIRE(rig.is_object());
    CHECK(rig["chainType"] == "split3");
    int branches = 0;
    for (const auto& z : rig["zones"])
        branches = std::max(branches, z["branch"].get<int>() + 1);
    CHECK(branches == 3);
    // The default amp and cab were copied to every branch.
    for (const char* zone : {"b0.amp", "b1.amp", "b2.amp", "b2.cab"})
    {
        bool found = false;
        for (const auto& z : rig["zones"])
            if (z["id"] == zone)
                found = z["nodes"].size() == 1;
        INFO(zone);
        CHECK(found);
    }
    CHECK(proc.core().session().currentPreset().modified);
    CHECK(ui.handle("setChainType", {{"type", "triangle"}})["ok"] == false);

    // Mixer controls go through setParam like any block's.
    const int mixer = rig["mixer"]["id"];
    REQUIRE(ui.handle("setParam", {{"node", mixer}, {"param", "c.level"}, {"value", -3.0}})["ok"] == true);
    CHECK(proc.core().session().rig().mixer()->params().get(engine::MixerBlock::levelIndex(2)) == -3.0f);
    CHECK(ui.handle("setBypass", {{"node", mixer}, {"bypass", true}})["ok"] == false);
    CHECK(ui.handle("removeGear", {{"node", mixer}})["ok"] == false);
}

TEST_CASE("A full three-way split rig of 57 models runs", "[routing][realtime]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    session.setChain({});
    REQUIRE(session.setChainType(ChainType::Split3));
    auto& rig = session.rig();
    const char* stompTypes[] = {"gate", "compressor", "overdrive", "eq5", "chorus", "delay", "reverb", "volume", "wah"};
    const char* ampTypes[] = {"amp.amberline", "amp.redline", "amp.ironclad"};
    const char* cabTypes[] = {"cab.vintage412", "cab.modern412", "cab.studio212"};
    int next = 0;
    for (const auto& spec : rig.zoneSpecs())
        for (int i = 0; i < spec.capacity; ++i)
        {
            std::string type = stompTypes[next++ % 9];
            if (spec.role == engine::ZoneRole::Amp)
                type = ampTypes[spec.branch];
            else if (spec.role == engine::ZoneRole::Cab)
                type = cabTypes[spec.branch];
            REQUIRE(rig.insert(spec.id, -1, session.createBlock(type)));
        }
    REQUIRE(rig.allBlocks().size() == 57);
    session.rigChanged();

    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    for (int i = 0; i < 20; ++i)
    {
        session.waitForLoads();
        proc.core().service();
        CHECK(host.runNoise(256, 1) == 0);
    }
    REQUIRE(session.isRigSettled());
    REQUIRE(session.engine().latestSchedule()->blocks.size() == 58); // and the mixer
    CHECK(host.runNoise(256, 60) == 0);
    float level = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* y = host.buffer.getReadPointer(ch);
        for (int i = 0; i < 256; ++i)
            REQUIRE(std::isfinite(y[i]));
        level = std::max(level, test::rms(y, 256));
    }
    CHECK(level > 1.0e-4f); // it plays
}

TEST_CASE("The single chain's second cab runs beside the first", "[routing]")
{
    Rigged r(ChainType::Single);
    auto first = std::make_shared<GainBlock>(2.0f), second = std::make_shared<GainBlock>(3.0f);
    r.place("b0.cab", first);
    r.place("b0.cab", second);
    // A third doesn't fit, and the other chain types keep one cab a branch.
    CHECK_FALSE(r.proc.core().session().rig().insert("b0.cab", -1, std::make_shared<GainBlock>(1.0f)));
    r.compile();
    const auto x = sine(220.0, 4800);
    const auto gainOf = [&] {
        r.playMono(x); // any bypass fade
        const auto y = r.playMono(x);
        float peak = 0.0f;
        for (const float v : y[0])
            peak = std::max(peak, std::abs(v));
        return peak;
    };
    const float unit = [&] {
        float peak = 0.0f;
        for (const float v : x)
            peak = std::max(peak, std::abs(v));
        return peak;
    }();

    // Both hear the amp and are summed: 2x + 3x.
    CHECK(gainOf() == Catch::Approx(5.0f * unit).epsilon(1e-4));
    // One off leaves just the other, not the other plus the dry signal.
    second->setBypassed(true);
    CHECK(gainOf() == Catch::Approx(2.0f * unit).epsilon(1e-4));
    second->setBypassed(false);
    first->setBypassed(true);
    CHECK(gainOf() == Catch::Approx(3.0f * unit).epsilon(1e-4));
    // Both off: the amp alone, once (playing through a real cabinet).
    second->setBypassed(true);
    CHECK(gainOf() == Catch::Approx(unit).epsilon(1e-4));

    first->setBypassed(false);
    second->setBypassed(false);
    CHECK(gainOf() == Catch::Approx(5.0f * unit).epsilon(1e-4));

    // Going to a split keeps the first cab on each branch.
    Rigged split(ChainType::Split2);
    CHECK(split.proc.core().session().rig().zoneSpec("b0.cab")->capacity == 1);
}
