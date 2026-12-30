#include "dsp/PowerSection.h"
#include "support/AllocationGuard.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>

using namespace openrig;

namespace {

// Four 6550 with their screens on taps 40% of the way out along each half of the primary, 1.5k in each
// screen's lead and 47 ohms in each plate's: the shape of Sunn's Model T (SOURCES.md, Tarpit in volts).
dsp::PowerParts tapped()
{
    return {
        .inverter = &dsp::twelveAX7,
        .inverterSupplyVolts = 419.0,
        .inverterPlateOhms = 82e3,
        .inverterOtherPlateOhms = 120e3,
        .inverterCathodeOhms = 470.0,
        .tailOhms = 4.7e3,
        .inverterSourceOhms = 100e3,
        .couplingFarads = 0.25e-6,
        .leakOhms = 100e3,
        .stopperOhms = 1e3,
        .biasVolts = -55.0,
        .tube = &dsp::sixtyFiveFifty,
        .perSide = 2,
        .supplyVolts = 519.0,
        .screenOhms = 1500.0,
        .screenTap = 0.4,
        .plateLeadOhms = 47.0,
        .primaryOhms = 2200.0,
        .primaryWindingOhms = 47.1,
        .secondaryWindingOhms = 0.14,
        .loadOhms = 4.0,
        .supplyOhms = 1.0e-3,
        .reservoirFarads = 40e-6};
}

} // namespace

TEST_CASE("Screens on the transformer's taps follow their plates", "[power][taps]")
{
    // The per-sample solve against the tube's law itself. Each side's screens are fed from the supply less
    // their share of the voltage across their half of the primary, and what they take goes through that
    // share of the winding, so it counts towards the load by as much.
    const dsp::PowerParts p = tapped();
    const auto circuit = dsp::solved(p);
    const double ohms = circuit->turns * circuit->turns * (p.loadOhms + p.secondaryWindingOhms);
    const double copper = p.primaryWindingOhms / 2.0 + p.plateLeadOhms / p.perSide;
    for (const double held : {0.0, -200.0, 300.0})
        for (double grid = -110.0; grid <= 0.0; grid += 10.0)
        {
            const double other = 2.0 * p.biasVolts - grid;
            dsp::PowerSolved::Sides at{};
            for (int call = 0; call < 3; ++call)
                at = circuit->pair(static_cast<float>(grid), static_cast<float>(other), 519.0f, 519.0f,
                                   static_cast<float>(ohms), static_cast<float>(held), at);
            // One side by the law: its screens settle on their resistors from the tap, its plate has what is
            // left after the copper and the plates' own resistors.
            const auto side = [&](double g, double across, double amps) {
                const double tap = 519.0 - p.screenTap * across;
                double screen = tap;
                for (int i = 0; i < 60; ++i)
                    screen = tap - p.screenOhms * p.tube->screenAmps(screen, g);
                const double screens = p.perSide * p.tube->screenAmps(screen, g);
                const double plates = amps - p.screenTap * screens;
                return p.perSide * p.tube->amps(519.0 - across - copper * plates, screen, g).plate +
                       p.screenTap * screens;
            };
            INFO(grid << " V, holding " << held);
            CHECK(at.amps == Catch::Approx(side(grid, at.across, at.amps)).margin(1.5e-3));
            CHECK(at.otherAmps == Catch::Approx(side(other, -at.across, at.otherAmps)).margin(1.5e-3));
            CHECK((at.across - held) / ohms == Catch::Approx(at.amps - at.otherAmps).margin(1.5e-3));
        }
}

TEST_CASE("With its screens on taps a pair gives less, and more evenly, than with them on the supply", "[power][taps]")
{
    // The screens falling with the plates is feedback inside the stage: less gain at rest for the same tubes.
    dsp::PowerParts p = tapped();
    const double withTaps = dsp::solved(p)->powerGain;
    p.screenTap = 0.0;
    const double without = dsp::solved(p)->powerGain;
    CHECK(withTaps > 0.0);
    CHECK(withTaps < 0.7 * without);
}

TEST_CASE("A power section with tapped screens is silent at rest and takes no memory while it plays", "[power][taps]")
{
    dsp::PowerParts parts = tapped();
    parts.platesFarads = 270e-12;
    dsp::PowerSection power;
    power.prepare(dsp::solved(parts), 192000.0);
    CHECK(power.process(0.0f) == 0.0f);
    test::AllocationGuard guard;
    float sum = 0.0f, most = 0.0f;
    for (int i = 0; i < 4000; ++i)
    {
        const float y = power.process(static_cast<float>(40.0 * std::sin(0.03 * i)));
        sum += y;
        most = std::max(most, std::abs(y));
    }
    CHECK(guard.allocations() == 0);
    CHECK(std::isfinite(sum));
    CHECK(most > 20.0f);
    CHECK(most < 60.0f);
}

TEST_CASE("A capacitor from plate to plate takes the top off what the pair hands on", "[power][taps]")
{
    // 270 pF across an 82k and a 120k plate, each with its 100k grid leak on it: the two plates together are
    // about 78k to it, a corner near 7.5 kHz. With no feedback round it the highs fall by that; low down
    // nothing changes.
    const auto level = [](double farads, double hz) {
        dsp::PowerParts parts = tapped();
        parts.platesFarads = farads;
        dsp::PowerSection power;
        power.prepare(dsp::solved(parts), 192000.0);
        double sum = 0.0;
        for (int i = 0; i < 96000; ++i)
        {
            const double y = power.process(static_cast<float>(0.05 * std::sin(6.283185307179586 * hz * i / 192000.0)));
            if (i >= 48000)
                sum += y * y;
        }
        return 10.0 * std::log10(sum);
    };
    CHECK(level(270e-12, 200.0) == Catch::Approx(level(0.0, 200.0)).margin(0.05));
    const double lost = level(0.0, 8000.0) - level(270e-12, 8000.0);
    CHECK(lost > 2.0);
    CHECK(lost < 4.5);
}
