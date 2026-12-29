#include "dsp/PowerSection.h"
#include "support/AllocationGuard.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <numbers>
#include <vector>

using namespace openrig;

namespace {

// The power section of the Deluxe Reverb reissue as Fender's service manual has it, with the voltages
// its test points print: the manual also prints the signal at each point, which is what this is held to.
dsp::PowerParts reissue()
{
    return {
        .inverter = &dsp::twelveAT7,
        .inverterSupplyVolts = 311.0,
        .inverterPlateOhms = 82e3,
        .inverterOtherPlateOhms = 100e3,
        .inverterCathodeOhms = 470.0,
        .tailOhms = 22e3,
        .inverterSourceOhms = 110e3,
        .couplingFarads = 0.1e-6,
        .leakOhms = 220e3,
        .stopperOhms = 1500.0,
        .biasVolts = -37.0,
        .tube = &dsp::sixV6,
        .supplyVolts = 396.0,
        .screenOhms = 470.0,
        .primaryOhms = 6600.0,
        .primaryWindingOhms = 428.0,
        .secondaryWindingOhms = 0.41,
        .loadOhms = 8.0,
        .feedback = 47.0 / 867.0,
        .supplyOhms = 1.0e-3,
        .reservoirFarads = 32e-6};
}

struct Heard
{
    double volts, distortion, supply;
};
// A 1 kHz sine of `rms` volts into the pair, once everything has settled.
Heard sine(dsp::PowerSection& power, double rms, double seconds = 0.4)
{
    constexpr double rate = 192000.0;
    const int n = static_cast<int>(rate * seconds), last = 1920;
    double sum = 0.0, inPhase = 0.0, across = 0.0, steady = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double turn = 2.0 * std::numbers::pi * 1000.0 * i / rate;
        const double y = power.process(static_cast<float>(rms * std::numbers::sqrt2 * std::sin(turn)));
        if (i >= n - last)
        {
            sum += y * y;
            steady += y;
            inPhase += y * std::sin(turn);
            across += y * std::cos(turn);
        }
    }
    // A transformer passes no steady voltage, so none counts.
    const double whole = sum / last - (steady / last) * (steady / last),
                 first = 2.0 * (inPhase * inPhase + across * across) / (static_cast<double>(last) * last);
    return {std::sqrt(whole), std::sqrt(std::max(0.0, whole - first) / first), power.supplyVolts()};
}

} // namespace

TEST_CASE("The power section rests where the service manual's test points do", "[power]")
{
    const auto circuit = dsp::solved(reissue());
    // TP33, the pair's cathodes: +68 V. The manual says its voltages may vary 20%.
    CHECK(circuit->inverterCathodeVolts == Catch::Approx(68.0).margin(4.0));
    // The later revision of the manual has each 6V6 set to 24 mA at rest.
    CHECK(circuit->idleAmps / 2.0 > 0.018);
    CHECK(circuit->idleAmps / 2.0 < 0.026);
}

TEST_CASE("The power section passes the service manual's signal", "[power]")
{
    // With 5.3 V peak to peak (1.87 V) on the pair's grid the manual prints 11 V at the speaker and 1.9 V
    // peak to peak (0.67 V) on the pair's other grid, where the feedback comes back.
    dsp::PowerSection power;
    power.prepare(dsp::solved(reissue()), 192000.0);
    const Heard h = sine(power, 1.87);
    CHECK(h.volts == Catch::Approx(11.0).epsilon(0.2));
    CHECK(h.volts * reissue().feedback == Catch::Approx(0.67).epsilon(0.1));
    CHECK(h.distortion < 0.03);
}

TEST_CASE("The power section gives the amp's rated power, and its supply sags as it does", "[power]")
{
    // The manual's output test: 22 W at least into 8 ohms at 5% distortion. The supply loses 9 V for each
    // 20 mA more, as the transformer's maker measured with this rectifier.
    auto parts = reissue();
    parts.supplyOhms = 450.0;
    dsp::PowerSection power;
    power.prepare(dsp::solved(parts), 192000.0);
    double watts = 0.0, supply = 0.0;
    for (double volts = 1.5; volts < 6.0; volts += 0.1)
    {
        power.reset();
        const Heard h = sine(power, volts);
        if (h.distortion > 0.05)
            break;
        watts = h.volts * h.volts / 8.0;
        supply = h.supply;
    }
    CHECK(watts > 20.0);
    CHECK(watts < 28.0);
    CHECK(supply < 396.0 - 15.0);
    CHECK(supply > 396.0 - 50.0);
}

TEST_CASE("Driven hard, the power tubes' grids charge their capacitors, and it takes a moment to wear off", "[power]")
{
    dsp::PowerSection power;
    power.prepare(dsp::solved(reissue()), 192000.0);
    const double quiet = sine(power, 0.05).volts;
    sine(power, 12.0, 0.3);
    const double justAfter = sine(power, 0.05, 0.01).volts;
    const double later = sine(power, 0.05, 0.5).volts;
    CHECK(quiet > 0.2);
    CHECK(justAfter < 0.7 * quiet);
    CHECK(later == Catch::Approx(quiet).epsilon(0.05));
}

TEST_CASE("The power section is silent at rest and takes no memory while it plays", "[power]")
{
    dsp::PowerSection power;
    power.prepare(dsp::solved(reissue()), 192000.0);
    CHECK(power.process(0.0f) == 0.0f);
    test::AllocationGuard guard;
    float sum = 0.0f;
    for (int i = 0; i < 2000; ++i)
        sum += power.process(static_cast<float>(20.0 * std::sin(0.03 * i)));
    CHECK(guard.allocations() == 0);
    CHECK(std::isfinite(sum));
}

TEST_CASE("The tubes draw what their data sheets print", "[power][tubes]")
{
    // The sheets' own typical-operation figures (General Electric's for all four). The constants were
    // fitted to the curves on the same sheets: SOURCES.md, Tubes, has how far each fit is from them.
    // 12AX7: 1.2 mA at 250 V with -2 V on the grid, 0.5 mA at 100 V with -1 V.
    CHECK(dsp::twelveAX7.plateAmps(250.0, -2.0) == Catch::Approx(0.0012).epsilon(0.03));
    CHECK(dsp::twelveAX7.plateAmps(100.0, -1.0) == Catch::Approx(0.0005).epsilon(0.03));
    // 12AT7: 10 mA at 250 V with -2 V, 3.7 mA at 100 V with -1 V; its grid takes 13 mA at 4 V.
    CHECK(dsp::twelveAT7.plateAmps(250.0, -2.0) == Catch::Approx(0.010).epsilon(0.06));
    CHECK(dsp::twelveAT7.plateAmps(100.0, -1.0) == Catch::Approx(0.0037).epsilon(0.12));
    CHECK(dsp::twelveAT7.gridAmps(4.0) == Catch::Approx(0.013).epsilon(0.05));
    CHECK(dsp::twelveAT7.gridAmps(-0.5) == 0.0);
    // 6V6GT: 45 mA at the plate with 250 V on plate and screen and -12.5 V on the grid, 4.1 mA more for
    // each volt on the grid. The screen's 4.5 mA is where Koren's law is weakest: it has it a quarter low.
    const auto six = dsp::sixV6.amps(250.0, 250.0, -12.5);
    CHECK(six.plate == Catch::Approx(0.045).epsilon(0.05));
    CHECK(six.screen == Catch::Approx(0.0045).epsilon(0.3));
    CHECK(six.grid == 0.0);
    CHECK((dsp::sixV6.amps(250.0, 250.0, -12.0).plate - dsp::sixV6.amps(250.0, 250.0, -13.0).plate) ==
          Catch::Approx(0.0041).epsilon(0.1));
    CHECK(dsp::sixV6.gridAmps(10.0) == Catch::Approx(0.007).epsilon(0.1));
    // 6L6GC: 72 mA and 5 mA at 250 V, 250 V and -14 V; 204 mA at 400 V, 400 V and -14.6 V (its curves);
    // the grid takes 21.5 mA at 12 V.
    const auto big = dsp::sixL6.amps(250.0, 250.0, -14.0);
    CHECK(big.plate == Catch::Approx(0.072).epsilon(0.1));
    CHECK(big.screen == Catch::Approx(0.005).epsilon(0.3));
    CHECK(dsp::sixL6.amps(400.0, 400.0, -14.6).plate == Catch::Approx(0.204).epsilon(0.1));
    CHECK(dsp::sixL6.gridAmps(12.0) == Catch::Approx(0.0215).epsilon(0.05));
}
