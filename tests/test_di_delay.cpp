// The DI's alignment delay: exactly as long as it is set, to a fraction of
// a sample, without dulling the DI.
#include "support/RoutingFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstdio>
#include <random>

using namespace openrig;
using namespace openrig::test;

namespace {

// A rig that plays only its DI, delayed by a number of samples.
struct DiOnly
{
    Rigged r;
    double sampleRate;

    DiOnly(double rate, double delaySamples) : r(ChainType::Single, 256, rate), sampleRate(rate)
    {
        setMixer(r, "a.mute", 1.0f);
        setMixer(r, "di.mute", 0.0f);
        setMixer(r, "di.delay", static_cast<float>(delaySamples * 1000.0 / rate));
        r.silence(8192); // the fades, and the delay's glide to its setting
    }

    std::vector<float> wave(double hz, double seconds, float amp = 0.25f) const
    {
        std::vector<float> x(static_cast<std::size_t>(sampleRate * seconds));
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] =
                amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / sampleRate));
        return x;
    }

    // How much of a sine comes through, in dB.
    double levelDb(double hz)
    {
        const auto x = wave(hz, 0.2);
        return 20.0 * std::log10(static_cast<double>(ratio(r.playMono(x)[0], x)));
    }
};

} // namespace

TEST_CASE("The DI's delay doesn't dull it between samples", "[di][mixer]")
{
    double worst = 0.0;
    for (const double sampleRate : {44100.0, 48000.0, 96000.0})
    {
        // Half way between two samples is where an interpolator loses most.
        // 5.5 ms at 44.1 kHz is 242.55 samples.
        for (const double samples : {3.5, 10.5, 242.5, 0.0055 * sampleRate})
        {
            INFO(sampleRate << " Hz, " << samples << " samples");
            DiOnly di(sampleRate, samples);
            const double db = di.levelDb(10000.0);
            CAPTURE(db);
            worst = std::max(worst, std::abs(db));
            // Measured: 0.098 dB down at 44.1 kHz, less at the other rates.
            // Linear interpolation measured 2.42 dB down.
            CHECK(std::abs(db) < 0.15);
            CHECK(di.r.allocs == 0);
        }
    }
    std::printf("DI delay: worst change at 10 kHz %.3f dB\n", worst);
}

TEST_CASE("The DI's delay is exact to a fraction of a sample", "[di][mixer]")
{
    for (const double sampleRate : {44100.0, 48000.0, 96000.0})
        for (const double samples : {0.5, 1.5, 2.5, 3.5, 242.55})
        {
            INFO(sampleRate << " Hz, " << samples << " samples");
            DiOnly di(sampleRate, samples);
            // Low enough that any interpolator passes it whole: what is left
            // to differ is the delay.
            constexpr double hz = 200.0;
            const auto y = di.r.playMono(di.wave(hz, 0.1))[0];
            float worst = 0.0f;
            for (std::size_t i = 600; i < y.size(); ++i)
            {
                const double t = (static_cast<double>(i) - samples) / sampleRate;
                worst = std::max(
                    worst, std::abs(y[i] - 0.25f * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * t))));
            }
            // A hundredth of a sample out would be 0.25 * 2 pi * 200 / 44100 * 0.01 = 7e-5.
            CHECK(worst < 7.0e-5f);
        }
}

TEST_CASE("A whole number of samples of DI delay is bit-exact", "[di][mixer]")
{
    for (const auto& [sampleRate, samples] : {std::pair{44100.0, 441}, std::pair{48000.0, 264}, std::pair{96000.0, 528},
                                              std::pair{48000.0, 1}, std::pair{48000.0, 2}, std::pair{48000.0, 3}})
    {
        INFO(sampleRate << " Hz, " << samples << " samples");
        DiOnly di(sampleRate, samples);
        std::mt19937 rng(11);
        std::vector<float> x(4096);
        for (auto& v : x)
            v = static_cast<float>(rng()) * 0x1p-33f - 0.25f;
        const auto y = di.r.playMono(x)[0];
        bool same = true;
        for (std::size_t i = 0; i < y.size(); ++i)
            same = same &&
                   y[i] == (i < static_cast<std::size_t>(samples) ? 0.0f : x[i - static_cast<std::size_t>(samples)]);
        CHECK(same);
        CHECK(test::peak(y.data(), 4096) > 0.2f);
    }
}
