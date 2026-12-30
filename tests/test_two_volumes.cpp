#include "dsp/TwoVolumes.h"
#include "support/AllocationGuard.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cmath>
#include <complex>
#include <numbers>

using namespace openrig;

namespace {

constexpr double rate = 192000.0;

// A Super Lead's two volumes: 2.2 nF and 22 nF from the tubes, 5 nF across the first pot's upper part,
// 470k mixing resistors with 500 pF across the first, 100 pF of grid.
dsp::TwoVolumesParts superLead()
{
    return {.side = {{{38e3, 2.2e-9, 5e-9, 500e-12}, {38e3, 22e-9, 0.0, 0.0}}},
            .potOhms = 1e6,
            .mixerOhms = 470e3,
            .gridFarads = 100e-12};
}

using Complex = std::complex<double>;
Complex beside(Complex a, Complex b) { return a * b / (a + b); }

// The same network worked out another way: each side as a source behind an impedance at its wiper, then
// the two mixing arms dividing onto the grid's capacitance.
double expectedDb(const dsp::TwoVolumesParts& p, int driven, double first, double second, double hz)
{
    const Complex s(0.0, 2.0 * std::numbers::pi * hz);
    const double under[2] = {first, second};
    Complex open[2], behind[2], arm[2];
    for (int i = 0; i < 2; ++i)
    {
        const auto& side = p.side[static_cast<std::size_t>(i)];
        const double upper = std::max(p.potOhms * (1.0 - under[i]), 1.0e-3),
                     lower = std::max(p.potOhms * under[i], 1.0e-3);
        const Complex top = side.brightFarads > 0.0 ? beside(upper, 1.0 / (s * side.brightFarads)) : Complex(upper);
        const Complex feed = side.sourceOhms + 1.0 / (s * side.feedFarads) + top;
        open[i] = lower / (feed + lower);
        behind[i] = beside(feed, lower);
        arm[i] = (side.mixerFarads > 0.0 ? beside(p.mixerOhms, 1.0 / (s * side.mixerFarads)) : Complex(p.mixerOhms)) +
                 behind[i];
    }
    const int other = 1 - driven;
    const Complex load = beside(arm[other], 1.0 / (s * p.gridFarads));
    return 20.0 * std::log10(std::abs(open[driven] * load / (arm[driven] + load)));
}

// What comes out for a sine into one side, in dB against it, once the capacitors have settled.
double measuredDb(dsp::Network& volumes, int driven, double hz)
{
    volumes.reset();
    const int settle = static_cast<int>(rate * 0.5), measure = static_cast<int>(rate * 0.25);
    double sumSin = 0.0, sumCos = 0.0;
    for (int n = 0; n < settle + measure; ++n)
    {
        const double phase = 2.0 * std::numbers::pi * hz * n / rate;
        const auto in = static_cast<float>(std::sin(phase));
        const double out = driven == 0 ? volumes.process(in, 0.0f) : volumes.process(0.0f, in);
        if (n >= settle)
        {
            sumSin += out * std::sin(phase);
            sumCos += out * std::cos(phase);
        }
    }
    return 20.0 * std::log10(2.0 * std::hypot(sumSin, sumCos) / measure + 1.0e-12);
}

} // namespace

TEST_CASE("Two volumes pass each tube what their whole network does", "[dsp][volumes]")
{
    // Whole periods of each tone fit the quarter second measured.
    const double hz = GENERATE(60.0, 200.0, 1000.0, 4000.0, 12000.0);
    const double first = GENERATE(0.02, 0.1, 0.5, 0.98), second = GENERATE(0.0, 0.1, 1.0);
    const int driven = GENERATE(0, 1);
    if (driven == 1 && second == 0.0)
        return;
    CAPTURE(hz, first, second, driven);
    dsp::Network volumes;
    dsp::wire(volumes, superLead(), first, second, rate);
    const double expected = expectedDb(superLead(), driven, first, second, hz);
    // The capacitors are stepped a sample at a time, which bends the top octaves a little.
    CHECK(measuredDb(volumes, driven, hz) == Catch::Approx(expected).margin(hz > 5000.0 ? 0.5 : 0.1));
}

TEST_CASE("A volume shut passes nothing, and both ends of both pots stay finite", "[dsp][volumes]")
{
    dsp::Network volumes;
    dsp::wire(volumes, superLead(), 0.0, 0.5, rate);
    CHECK(measuredDb(volumes, 0, 1000.0) < -150.0);
    CHECK(measuredDb(volumes, 1, 1000.0) > -30.0);
    for (double first : {0.0, 1.0})
        for (double second : {0.0, 1.0})
        {
            dsp::wire(volumes, superLead(), first, second, rate);
            const double out = measuredDb(volumes, 0, 1000.0);
            CHECK(std::isfinite(out));
            CHECK(out < 0.0);
            if (first == 1.0)
                CHECK(out > -30.0); // wide open, it is there
        }
}

TEST_CASE("Two volumes without the optional capacitors are two pots and two resistors", "[dsp][volumes]")
{
    // A Bassman's: 0.02 uF from each tube, 270k mixing resistors, nothing else. Well above the capacitors'
    // corner the share is the resistors' alone.
    const dsp::TwoVolumesParts parts{
        .side = {{{38e3, 0.02e-6, 0.0, 0.0}, {38e3, 0.02e-6, 0.0, 0.0}}}, .mixerOhms = 270e3};
    dsp::Network volumes;
    dsp::wire(volumes, parts, 0.5, 0.5, rate);
    const double own = 1.0 / (1.0 / 538e3 + 1.0 / 500e3); // the pot's halves side by side, the tube behind the upper
    const double share = 500e3 / 1038e3 * (270e3 + own) / (2.0 * 270e3 + 2.0 * own);
    CHECK(measuredDb(volumes, 0, 2000.0) == Catch::Approx(20.0 * std::log10(share)).margin(0.05));
}

TEST_CASE("Two volumes set and run without touching the heap", "[dsp][volumes]")
{
    dsp::Network volumes;
    float sum = 0.0f;
    {
        test::AllocationGuard guard;
        for (int turn = 0; turn <= 10; ++turn)
        {
            dsp::wire(volumes, superLead(), turn / 10.0, 1.0 - turn / 10.0, rate);
            for (int n = 0; n < 256; ++n)
                sum += volumes.process(0.1f, -0.1f);
        }
        CHECK(guard.allocations() == 0);
    }
    CHECK(std::isfinite(sum));
}
