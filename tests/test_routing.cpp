// M7: chain types, splits, the mixer, the DI path and latency alignment
// (F1, F3, F3b; features doc §3.1 and §3.3).
#include "app/UiController.h"
#include "plugin/PluginProcessor.h"
#include "presets/RigState.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <set>

using namespace openrig;
using engine::ChainType;

namespace {

// Multiplies the signal: tells the branches apart in a mix.
struct GainBlock final : engine::Block
{
    explicit GainBlock(float g) : Block("test.gain", {}), gain(g) {}
    void prepare(const engine::PrepareSpec&) override {}
    void reset() noexcept override {}
    void process(float* const* io, int chans, int n) noexcept override
    {
        for (int ch = 0; ch < chans; ++ch)
            juce::FloatVectorOperations::multiply(io[ch], gain, n);
    }
    float gain;
};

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

// Delays the signal and reports it as latency, like an oversampled or
// resampled block. The delay can change while running.
struct LatencyBlock final : engine::Block
{
    explicit LatencyBlock(int samples) : Block("test.latency", {}), delay(samples) {}
    void prepare(const engine::PrepareSpec&) override
    {
        for (auto& l : line)
            l.assign(mask + 1, 0.0f);
        write = 0;
    }
    void reset() noexcept override {}
    int latencySamples() const noexcept override { return delay.load(); }
    void process(float* const* io, int chans, int n) noexcept override
    {
        const int d = delay.load();
        for (int ch = 0; ch < chans; ++ch)
        {
            auto w = write;
            for (int i = 0; i < n; ++i, ++w)
            {
                line[ch][w & mask] = io[ch][i];
                io[ch][i] = line[ch][(w - static_cast<std::size_t>(d)) & mask];
            }
        }
        write += static_cast<std::size_t>(n);
    }
    static constexpr std::size_t mask = 8191;
    std::atomic<int> delay;
    std::vector<float> line[2];
    std::size_t write = 0;
};

// A processor at 48 kHz with an empty rig of the given chain type.
struct Rigged
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host{proc};
    std::size_t allocs = 0;

    explicit Rigged(ChainType type, int block = 256)
    {
        proc.setChain({});
        host.prepare(48000.0, block);
        if (type != ChainType::Single)
            REQUIRE(proc.setChainType(type));
        settle();
    }

    engine::MixerBlock& mixer() { return *proc.rig().mixer(); }

    void place(const std::string& zone, std::shared_ptr<engine::Block> block)
    {
        REQUIRE(proc.rig().insert(zone, -1, std::move(block)));
    }

    // Compiles the rig and waits until it plays, with every delay flushed.
    void compile()
    {
        proc.rigChanged();
        settle();
    }

    void settle()
    {
        for (int i = 0; i < 400; ++i)
        {
            proc.serviceMessageThread();
            silence(host.maxBlock);
            if (proc.isRigSettled() && !proc.getEngine().alignmentStale())
                break;
        }
        silence(16384);
    }

    void silence(int samples)
    {
        std::vector<float> zeros(static_cast<std::size_t>(samples), 0.0f);
        play(zeros, zeros);
    }

    // Plays left and right inputs through, returning both outputs.
    std::array<std::vector<float>, 2> play(const std::vector<float>& l, const std::vector<float>& r)
    {
        const int total = static_cast<int>(l.size());
        std::array<std::vector<float>, 2> out{std::vector<float>(l.size()), std::vector<float>(l.size())};
        for (int pos = 0; pos < total; pos += host.maxBlock)
        {
            const int n = std::min(host.maxBlock, total - pos);
            for (int i = 0; i < n; ++i)
            {
                host.buffer.setSample(0, i, l[static_cast<std::size_t>(pos + i)]);
                host.buffer.setSample(1, i, r[static_cast<std::size_t>(pos + i)]);
            }
            juce::AudioBuffer<float> view(host.buffer.getArrayOfWritePointers(), 2, n);
            {
                test::AllocationGuard guard;
                test::processRealtime(proc, view, host.midi);
                allocs += guard.allocations();
            }
            for (int ch = 0; ch < 2; ++ch)
                std::copy_n(host.buffer.getReadPointer(ch), n, out[static_cast<std::size_t>(ch)].begin() + pos);
        }
        return out;
    }

    std::array<std::vector<float>, 2> playMono(const std::vector<float>& x) { return play(x, x); }

    // The impulse response, after silence has flushed every delay.
    std::array<std::vector<float>, 2> impulse(int length = 4096)
    {
        silence(8192);
        std::vector<float> x(static_cast<std::size_t>(length), 0.0f);
        x[0] = 0.5f;
        return playMono(x);
    }
};

std::vector<float> sine(double hz, int n, float amp = 0.25f)
{
    std::vector<float> x(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        x[static_cast<std::size_t>(i)] = amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * i / 48000.0));
    return x;
}

// out / in, measured as RMS over the second half (after any ramp).
float ratio(const std::vector<float>& out, const std::vector<float>& in)
{
    const auto half = static_cast<int>(in.size() / 2);
    return test::rms(out.data() + half, half) / test::rms(in.data() + half, half);
}

// Where the impulse response's samples are non-zero.
std::vector<int> taps(const std::vector<float>& y)
{
    std::vector<int> at;
    for (std::size_t i = 0; i < y.size(); ++i)
        if (std::abs(y[i]) > 1.0e-6f)
            at.push_back(static_cast<int>(i));
    return at;
}

void setMixer(Rigged& r, const char* id, float value) { REQUIRE(r.mixer().params().set(id, value)); }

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

TEST_CASE("Mixer levels, pans and mutes shape a single chain", "[routing]")
{
    Rigged r(ChainType::Single);
    const auto x = sine(220.0, 4800);

    // At its defaults the mixer passes the chain through bit for bit.
    auto y = r.playMono(x);
    CHECK(y[0] == x);
    CHECK(y[1] == x);

    setMixer(r, "a.level", -6.0f);
    r.playMono(x); // the ramp
    y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(0.501f).margin(0.002));

    setMixer(r, "a.level", 0.0f);
    setMixer(r, "a.pan", -100.0f);
    r.playMono(x);
    y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(1.0f).margin(1e-4));
    CHECK(test::peak(y[1].data(), 4800) == 0.0f);

    setMixer(r, "a.mute", 1.0f);
    r.playMono(x);
    y = r.playMono(x);
    CHECK(test::peak(y[0].data(), 4800) == 0.0f);
    CHECK(r.allocs == 0);
}

TEST_CASE("Mixer level changes ramp instead of stepping", "[routing]")
{
    Rigged r(ChainType::Single);
    std::vector<float> dc(2048, 0.5f);
    r.playMono(dc);
    setMixer(r, "a.level", -60.0f); // off
    auto y = r.playMono(dc);
    float worst = 0.0f;
    for (std::size_t i = 1; i < y[0].size(); ++i)
        worst = std::max(worst, std::abs(y[0][i] - y[0][i - 1]));
    CHECK(worst < 0.01f); // 0.5 over a 256-sample block is 0.002 a sample
    CHECK(y[0].back() == 0.0f);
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

TEST_CASE("Branches with different latencies meet in time", "[routing][latency]")
{
    SECTION("two-way split")
    {
        Rigged r(ChainType::Split2);
        r.place("b0.amp", std::make_shared<LatencyBlock>(37));
        r.compile();
        CHECK(r.proc.getLatencySamples() == 37);
        const auto y = r.impulse();
        // One impulse, A and B together, 37 samples late.
        CHECK(taps(y[0]) == std::vector<int>{37});
        CHECK(y[0][37] == Catch::Approx(1.0f));
    }
    SECTION("three-way split with latency on the stereo effects and one branch")
    {
        Rigged r(ChainType::Split3);
        r.place("split", std::make_shared<LatencyBlock>(10)); // A and C, not the dry B
        r.place("b2.post", std::make_shared<LatencyBlock>(25));
        r.compile();
        CHECK(r.proc.getLatencySamples() == 35);
        const auto y = r.impulse();
        CHECK(taps(y[0]) == std::vector<int>{35});
        CHECK(y[0][35] == Catch::Approx(1.5f));
    }
    SECTION("parallel, latency on one input side")
    {
        Rigged r(ChainType::Parallel);
        r.place("inL", std::make_shared<LatencyBlock>(64));
        r.place("split", std::make_shared<LatencyBlock>(3));
        r.compile();
        CHECK(r.proc.getLatencySamples() == 67);
        const auto y = r.impulse();
        CHECK(taps(y[0]) == std::vector<int>{67});
        CHECK(taps(y[1]) == std::vector<int>{67});
    }
}

TEST_CASE("Alignment follows a block whose latency changes", "[routing][latency]")
{
    Rigged r(ChainType::Split2);
    auto lat = std::make_shared<LatencyBlock>(20);
    r.place("b1.cab", lat);
    r.compile();
    CHECK(taps(r.impulse()[0]) == std::vector<int>{20});

    lat->delay = 90; // a capture reloaded at another rate, say
    r.settle();      // the processor notices and compiles again
    CHECK(r.proc.getLatencySamples() == 90);
    CHECK(taps(r.impulse()[0]) == std::vector<int>{90});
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
    CHECK(taps(ir[0]) == std::vector<int>{16 + 24, 16 + 25});
    CHECK(ir[0][40] == Catch::Approx(0.5f * 0.52f).margin(1e-3));
    CHECK(ir[0][41] == Catch::Approx(0.5f * 0.48f).margin(1e-3));
    CHECK(r.allocs == 0);
}

TEST_CASE("Changing chain type keeps the main path and copies it", "[routing][chaintype]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    proc.setChain({});
    auto& rig = proc.rig();
    const char* stompTypes[] = {"gate", "compressor", "overdrive", "eq5", "chorus", "delay", "reverb", "volume"};
    std::vector<std::shared_ptr<engine::Block>> stomps;
    for (const char* t : stompTypes)
    {
        stomps.push_back(proc.createBlock(t));
        REQUIRE(rig.insert("pre", -1, stomps.back()));
    }
    auto amp = proc.createBlock("amp.redline");
    auto cab = proc.createBlock("cab.vintage412");
    REQUIRE(rig.insert("b0.amp", -1, amp));
    REQUIRE(rig.insert("b0.cab", -1, cab));
    std::vector<std::shared_ptr<engine::Block>> racks;
    for (const char* t : {"reverb", "delay", "chorus"})
    {
        racks.push_back(proc.createBlock(t));
        REQUIRE(rig.insert("b0.post", -1, racks.back()));
    }
    amp->params().set("gain", 7.5f);
    proc.rigChanged();
    const auto single = proc.captureRig();

    REQUIRE(proc.setChainType(ChainType::Split2));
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
    REQUIRE(proc.undo());
    CHECK(rig.chainType() == ChainType::Single);
    CHECK(rig.zone("pre").size() == 8);
    CHECK(rig.zone("pre")[7] == stomps[7]);
    CHECK(rig.zone("b0.post").size() == 3);
    CHECK(rig.zone("b0.amp")[0] == amp);
    CHECK(presets::sameStructure(single, rig));

    // To parallel: the left side keeps the stomps, the right gets copies,
    // and the two amps are panned apart.
    REQUIRE(proc.setChainType(ChainType::Parallel));
    CHECK(rig.zone("inL").size() == 6);
    REQUIRE(rig.zone("inR").size() == 6);
    CHECK(rig.zone("inR")[0]->typeId() == "gate");
    CHECK(rig.zone("inR")[0] != stomps[0]);
    CHECK(rig.mixer()->panOf(0) == -1.0f);
    CHECK(rig.mixer()->panOf(1) == 1.0f);

    // To a three-way split: A and B stay, C is a copy of A, pans centre.
    auto ampB = rig.zone("b1.amp")[0];
    REQUIRE(proc.setChainType(ChainType::Split3));
    CHECK(rig.zone("b0.amp")[0] == amp);
    CHECK(rig.zone("b1.amp")[0] == ampB);
    CHECK(rig.zone("b2.amp")[0]->typeId() == "amp.redline");
    CHECK(rig.zone("pre").size() == 6);
    CHECK(rig.mixer()->panOf(0) == 0.0f);

    // Back to single: everything before the amp joins one zone, in order.
    REQUIRE(proc.setChainType(ChainType::Single));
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
    proc.setChain({proc.createBlock("overdrive"), proc.createBlock("amp.clearwater"), proc.createBlock("cab.open112")});
    REQUIRE(proc.setChainType(ChainType::Split3));
    proc.rig().mixer()->params().set("b.level", -4.5f);
    proc.rig().mixer()->params().set("c.pan", 35.0f);
    proc.rig().insert("split", -1, proc.createBlock("chorus"));
    proc.rigChanged();
    const auto saved = proc.captureRig();
    CHECK(saved["mixer"]["params"]["b.level"] == -4.5f);

    juce::MemoryBlock state;
    proc.getStateInformation(state);
    OpenRigProcessor other;
    other.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    CHECK(other.rig().chainType() == ChainType::Split3);
    CHECK(other.captureRig() == saved);
    CHECK(other.rig().mixer()->params().get(engine::MixerBlock::levelIndex(1)) == -4.5f);

    // A rig saved without a mixer (every preset before 0.6) gets a mixer at
    // its defaults, whatever the last rig had.
    other.rig().mixer()->params().set("di.mute", 0.0f);
    std::string error;
    REQUIRE(other.loadPreset("factory/amber-crunch", error));
    CHECK(other.rig().chainType() == ChainType::Single);
    CHECK(other.rig().mixer()->params().getBool(engine::MixerBlock::muteIndex(engine::MixerBlock::diChannel)));
    CHECK(other.rig().mixer()->params().get(engine::MixerBlock::levelIndex(1)) == 0.0f);
}

TEST_CASE("The UI changes chain type and sees the new zones", "[routing][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    UiController ui(proc);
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
    CHECK(proc.currentPreset().modified);
    CHECK(ui.handle("setChainType", {{"type", "triangle"}})["ok"] == false);

    // Mixer controls go through setParam like any block's.
    const int mixer = rig["mixer"]["id"];
    REQUIRE(ui.handle("setParam", {{"node", mixer}, {"param", "c.level"}, {"value", -3.0}})["ok"] == true);
    CHECK(proc.rig().mixer()->params().get(engine::MixerBlock::levelIndex(2)) == -3.0f);
    CHECK(ui.handle("setBypass", {{"node", mixer}, {"bypass", true}})["ok"] == false);
    CHECK(ui.handle("removeGear", {{"node", mixer}})["ok"] == false);
}

TEST_CASE("A full three-way split rig of 57 models runs", "[routing][realtime]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.setChain({});
    REQUIRE(proc.setChainType(ChainType::Split3));
    auto& rig = proc.rig();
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
            REQUIRE(rig.insert(spec.id, -1, proc.createBlock(type)));
        }
    REQUIRE(rig.allBlocks().size() == 57);
    proc.rigChanged();

    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    for (int i = 0; i < 20; ++i)
    {
        proc.waitForLoads();
        proc.serviceMessageThread();
        CHECK(host.runNoise(256, 1) == 0);
    }
    REQUIRE(proc.isRigSettled());
    REQUIRE(proc.getEngine().latestSchedule()->blocks.size() == 58); // and the mixer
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

TEST_CASE("Solo and polarity on the mixer's strips", "[routing][mixer]")
{
    Rigged r(ChainType::Split2);
    r.place("b1.post", std::make_shared<GainBlock>(2.0f));
    r.compile();
    const auto x = sine(220.0, 4800);

    // Soloing B leaves only B; soloing A as well brings A back.
    setMixer(r, "b.solo", 1.0f);
    r.playMono(x);
    auto y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(2.0f).margin(1e-4));
    setMixer(r, "a.solo", 1.0f);
    r.playMono(x);
    y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(3.0f).margin(1e-4));

    // A soloed DI that the chain type has no DI for can't mute the rest.
    setMixer(r, "a.solo", 0.0f);
    setMixer(r, "b.solo", 0.0f);
    setMixer(r, "c.solo", 1.0f); // Split2 has no branch C
    r.playMono(x);
    y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(3.0f).margin(1e-4));
    setMixer(r, "c.solo", 0.0f);

    // Polarity: B inverted against A leaves B - A = x.
    setMixer(r, "b.invert", 1.0f);
    r.playMono(x);
    y = r.playMono(x);
    CHECK(ratio(y[0], x) == Catch::Approx(1.0f).margin(1e-4));
    const auto half = y[0].size() / 2;
    CHECK(y[0][half + 30] == Catch::Approx(-x[half + 30]).margin(1e-5));

    // Mute beats solo.
    setMixer(r, "b.invert", 0.0f);
    setMixer(r, "b.solo", 1.0f);
    setMixer(r, "b.mute", 1.0f);
    r.playMono(x);
    y = r.playMono(x);
    CHECK(test::peak(y[0].data(), 4800) == 0.0f);
    CHECK(r.allocs == 0);
}

TEST_CASE("The mixer meters each strip after its fader", "[routing][mixer]")
{
    Rigged r(ChainType::Single);
    auto& m = r.mixer();
    for (int ch = 0; ch <= engine::MixerBlock::maxBranches; ++ch)
        m.takePeak(ch);
    const auto x = sine(220.0, 4800, 0.5f);
    setMixer(r, "a.level", -6.0f);
    r.playMono(x);
    m.takePeak(0);
    r.playMono(x);
    CHECK(m.takePeak(0) == Catch::Approx(0.5f * 0.501f).margin(0.002));
    CHECK(m.takePeak(0) == 0.0f);                             // reading clears it
    CHECK(m.takePeak(engine::MixerBlock::diChannel) == 0.0f); // the DI is muted

    setMixer(r, "di.mute", 0.0f);
    r.playMono(x);
    m.takePeak(engine::MixerBlock::diChannel);
    r.playMono(x);
    CHECK(m.takePeak(engine::MixerBlock::diChannel) == Catch::Approx(0.5f).margin(0.002));
}

// A block that takes `late` samples to answer, like an oversampled amp.
struct LateBlock final : engine::Block
{
    explicit LateBlock(int samples)
        : Block("test.late", {}), late(samples), line(static_cast<std::size_t>(samples), 0.0f)
    {}
    void prepare(const engine::PrepareSpec&) override {}
    void reset() noexcept override { std::fill(line.begin(), line.end(), 0.0f); }
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Mono; }
    int latencySamples() const noexcept override { return late; }
    void process(float* const* io, int, int n) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            const float y = line[at];
            line[at] = io[0][i] * 2.0f;
            io[0][i] = y;
            at = (at + 1) % line.size();
        }
    }
    int late;
    std::vector<float> line;
    std::size_t at = 0;
};

TEST_CASE("A bypassed block keeps its latency, so the paths beside it stay lined up", "[routing]")
{
    Rigged r(ChainType::Single);
    auto amp = std::make_shared<LateBlock>(7);
    r.place("b0.amp", amp);
    r.compile();
    setMixer(r, "di.mute", 0.0f);
    r.settle();
    const auto where = [&] {
        r.silence(2048);
        return taps(r.impulse()[0]);
    };
    // On: the amp (x2) and the DI land on the same sample.
    const auto on = where();
    REQUIRE(on.size() == 1);
    CHECK(r.proc.getLatencySamples() == 7);
    // Bypassed: still one sample, the same one. Before, the amp path came
    // 7 samples early and the two smeared into a comb filter.
    amp->setBypassed(true);
    CHECK(where() == on);
    // And back on, with no allocation on the way.
    amp->setBypassed(false);
    CHECK(where() == on);
    CHECK(r.allocs == 0);
}

TEST_CASE("The single chain's second cab runs beside the first", "[routing]")
{
    Rigged r(ChainType::Single);
    auto first = std::make_shared<GainBlock>(2.0f), second = std::make_shared<GainBlock>(3.0f);
    r.place("b0.cab", first);
    r.place("b0.cab", second);
    // A third doesn't fit, and the other chain types keep one cab a branch.
    CHECK_FALSE(r.proc.rig().insert("b0.cab", -1, std::make_shared<GainBlock>(1.0f)));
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
    CHECK(split.proc.rig().zoneSpec("b0.cab")->capacity == 1);
}
