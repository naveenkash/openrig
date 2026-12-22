// Paths of different latency meet in time.
#include "support/RoutingFixtures.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace openrig;
using engine::ChainType;
using namespace openrig::test;

namespace {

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

} // namespace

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
