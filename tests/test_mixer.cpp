// The mixer at the end of the chain.
#include "app/UiController.h"
#include "dsp/Biquad.h"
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
    CHECK(worst < 0.01f); // 0.5 over the 5 ms fade (240 samples) is 0.002 a sample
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

namespace {

std::vector<float> tone(double hz, double sampleRate, int n, float amp)
{
    std::vector<float> x(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        x[static_cast<std::size_t>(i)] =
            amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * i / sampleRate));
    return x;
}

// Keeps the right channel only: a stereo signal with nothing on the left.
struct RightOnly final : engine::Block
{
    RightOnly() : Block("test.rightOnly", {}) {}
    void prepare(const engine::PrepareSpec&) override {}
    void reset() noexcept override {}
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    void process(float* const* io, int, int n) noexcept override { juce::FloatVectorOperations::clear(io[0], n); }
};

float loudest(const std::array<std::vector<float>, 2>& y)
{
    return std::max(test::peak(y[0].data(), static_cast<int>(y[0].size())),
                    test::peak(y[1].data(), static_cast<int>(y[1].size())));
}

// How long a mute takes, in ms: from the first sample of a steady input
// that comes out changed to the first that comes out silent.
double muteFadeMs(double sampleRate, int block)
{
    Rigged r(ChainType::Single, block, sampleRate);
    const std::vector<float> dc(static_cast<std::size_t>(sampleRate / 10.0), 0.5f);
    r.playMono(dc);
    setMixer(r, "a.mute", 1.0f);
    const auto y = r.playMono(dc)[0];
    const auto moved = std::find_if(y.begin(), y.end(), [](float v) { return v != 0.5f; });
    const auto silent = std::find(y.begin(), y.end(), 0.0f);
    REQUIRE(moved != y.end());
    REQUIRE(silent != y.end());
    return static_cast<double>(silent - moved + 1) * 1000.0 / sampleRate;
}

// The loudest a mute gets above 4 kHz, in dBFS, on a 100 Hz sine at 0.5:
// the click. The mute lands at eight points around the cycle and the worst
// one counts.
double muteClickDb(double sampleRate, int block)
{
    float worst = 0.0f;
    for (int phase = 0; phase < 8; ++phase)
    {
        Rigged r(ChainType::Single, block, sampleRate);
        const int lead = static_cast<int>(sampleRate / 10.0 + phase * sampleRate / 800.0);
        const auto x = tone(100.0, sampleRate, lead + static_cast<int>(sampleRate / 5.0), 0.5f);
        std::vector<float> y = r.playMono({x.begin(), x.begin() + lead})[0];
        setMixer(r, "a.mute", 1.0f);
        const auto rest = r.playMono({x.begin() + lead, x.end()})[0];
        y.insert(y.end(), rest.begin(), rest.end());
        dsp::Biquad high[2];
        for (auto& h : high)
            h.set(dsp::Biquad::Type::HighPass, sampleRate, 4000.0, 0.707);
        for (std::size_t i = 0; i < y.size(); ++i)
        {
            const float v = high[1].process(high[0].process(y[i]));
            // The filter's own start is not the mute.
            if (static_cast<int>(i) > lead / 2)
                worst = std::max(worst, std::abs(v));
        }
    }
    return 20.0 * std::log10(static_cast<double>(worst) + 1.0e-12);
}

} // namespace

TEST_CASE("A mute fades over the same time at every buffer size and sample rate", "[routing][mixer]")
{
    for (const double sampleRate : {44100.0, 48000.0, 96000.0})
        for (const int block : {16, 256, 2048})
        {
            INFO(sampleRate << " Hz, buffer " << block);
            // 5 ms, give or take a sample at 44.1 kHz (0.023 ms): about what
            // the old once-a-buffer ramp took at 256 samples and 48 kHz.
            const double ms = muteFadeMs(sampleRate, block);
            CAPTURE(ms);
            CHECK(ms == Catch::Approx(5.0).margin(0.03));
        }
}

TEST_CASE("A mute doesn't click, whatever the buffer size", "[routing][mixer]")
{
    for (const double sampleRate : {44100.0, 48000.0, 96000.0})
        for (const int block : {16, 256, 2048})
        {
            INFO(sampleRate << " Hz, buffer " << block);
            const double db = muteClickDb(sampleRate, block);
            CAPTURE(db);
            // Measured: -59.9 dBFS at 44.1 kHz, -60.1 at 48, -60.8 at 96, the
            // same at every buffer size. A fade one 16-sample buffer long
            // measured -36.6 at 48 kHz.
            CHECK(db < -58.0);
        }
}

// With one strip open and nothing after the mixer, the strip's meter and
// the output's peak are the same measurement.
TEST_CASE("A strip's meter reads what the strip puts out", "[routing][mixer]")
{
    SECTION("signal on the right only, panned hard left, is silence")
    {
        Rigged r(ChainType::Single);
        r.place("b0.post", std::make_shared<RightOnly>());
        r.compile();
        const auto x = sine(220.0, 4800, 0.5f);
        r.playMono(x);
        r.mixer().takePeak(0);
        auto y = r.playMono(x);
        CHECK(test::peak(y[0].data(), 4800) == 0.0f);
        CHECK(test::peak(y[1].data(), 4800) == Catch::Approx(0.5f).margin(1e-4));
        CHECK(r.mixer().takePeak(0) == Catch::Approx(0.5f).margin(1e-4));

        setMixer(r, "a.pan", -100.0f);
        r.playMono(x); // the fade
        r.mixer().takePeak(0);
        y = r.playMono(x);
        CHECK(loudest(y) == 0.0f);
        CHECK(r.mixer().takePeak(0) == 0.0f);
        CHECK(r.allocs == 0);
    }

    SECTION("part way up a fade it reads where the fade has got to")
    {
        Rigged r(ChainType::Single, 16);
        const std::vector<float> dc(16, 0.5f);
        setMixer(r, "a.mute", 1.0f);
        r.playMono(std::vector<float>(4800, 0.5f));
        r.mixer().takePeak(0);
        setMixer(r, "a.mute", 0.0f);
        const auto y = r.playMono(dc); // 16 samples of a 240-sample fade
        const float out = loudest(y);
        CHECK(out == Catch::Approx(0.5f * 16.0f / 240.0f).margin(1e-5));
        CHECK(r.mixer().takePeak(0) == Catch::Approx(out).margin(1e-6));
        CHECK(r.allocs == 0);
    }
}
