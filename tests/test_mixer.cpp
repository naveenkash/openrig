// The mixer at the end of the chain.
#include "app/UiController.h"
#include "support/RoutingFixtures.h"
#include "support/Signals.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace openrig;
using engine::ChainType;
using namespace openrig::test;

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
