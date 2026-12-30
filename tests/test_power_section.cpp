#include "dsp/PowerSection.h"
#include "support/AllocationGuard.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <random>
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

// The Princeton Reverb reissue's back half as Fender's service diagram has it: a stage that takes the signal
// and the feedback, one triode splitting it, two 6V6GT.
dsp::PowerParts smallReissue()
{
    return {
        .inverter = &dsp::twelveAX7,
        .inverterSupplyVolts = 250.0,
        .inverterPlateOhms = 56e3,
        .inverterCathodeOhms = 1e3,
        .tailOhms = 56e3,
        .inverterSourceOhms = 411e3,
        .inputFarads = 0.022e-6,
        .inverterLeakOhms = 1.0e6,
        .driver = &dsp::twelveAX7,
        .driverSupplyVolts = 250.0,
        .driverPlateOhms = 100e3,
        .driverCathodeOhms = 1500.0,
        .driverFootOhms = 47.0,
        .couplingFarads = 0.1e-6,
        .leakOhms = 220e3,
        .stopperOhms = 1500.0,
        .biasVolts = -40.0,
        .tube = &dsp::sixV6,
        .supplyVolts = 445.0,
        .screenOhms = 470.0,
        .screenDropVolts = 20.0,
        .screenFeedOhms = 1e3,
        .screenFarads = 22e-6,
        .primaryOhms = 8500.0,
        .primaryWindingOhms = 300.0,
        .secondaryWindingOhms = 0.45,
        .loadOhms = 8.0,
        .feedback = 47.0 / 2747.0,
        .supplyOhms = 1.0e-3,
        .reservoirFarads = 22e-6};
}

struct Heard
{
    double volts, distortion, supply;
};
// A 1 kHz sine of `rms` volts into the pair, once everything has settled.
Heard sine(dsp::PowerSection& power, double rms, double seconds = 0.4, double hz = 1000.0)
{
    constexpr double rate = 192000.0;
    // Whole cycles, so a tone that isn't 1 kHz measures as cleanly.
    const int n = static_cast<int>(rate * seconds),
              last = static_cast<int>(std::round(std::round(hz * 0.01) * rate / hz));
    double sum = 0.0, inPhase = 0.0, across = 0.0, steady = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double turn = 2.0 * std::numbers::pi * hz * i / rate;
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

TEST_CASE("Into a speaker the power section is louder where the speaker's impedance is high", "[power]")
{
    // The same circuit solved whole, with the speaker's coil and resonance on the transformer in place of
    // 8 ohms, is this many decibels louder at the speaker.
    const dsp::SpeakerParts speaker{7.4425, 1.0575e-3, 6.535, 0.4611e-3, 54.76, 112.83, 118.63, 15.32};
    auto parts = reissue();
    parts.speaker = speaker;
    dsp::PowerSection plain, real;
    plain.prepare(dsp::solved(reissue()), 192000.0);
    real.prepare(dsp::solved(parts), 192000.0);
    const std::pair<double, double> lifted[] = {
        {60.0, 1.52}, {119.0, 8.30}, {200.0, 1.19}, {400.0, 0.37}, {1000.0, 2.43}, {4000.0, 4.89}, {8000.0, 6.30}};
    for (const auto& [hz, db] : lifted)
    {
        INFO(hz);
        const double into8 = sine(plain, 0.02, 0.5, hz).volts, intoSpeaker = sine(real, 0.02, 0.5, hz).volts;
        CHECK(into8 > 0.05);
        CHECK(20.0 * std::log10(intoSpeaker / into8) == Catch::Approx(db).margin(0.3));
    }
    // Driven far past clipping it stays inside what the supply and the coil's kick allow.
    real.reset();
    float most = 0.0f;
    for (int i = 0; i < 96000; ++i)
        most = std::max(most, std::abs(real.process(static_cast<float>(30.0 * std::sin(0.0036 * i)))));
    CHECK(std::isfinite(most));
    CHECK(most > 10.0f);
    CHECK(most < 200.0f);
}

TEST_CASE("The power tubes settle where their law and the transformer agree", "[power]")
{
    // The per-sample solve against the tube's law itself, from a standing start: each side's current is what
    // its tube passes at the plate voltage left to it, and the two together are what the load takes.
    const dsp::PowerParts p = reissue();
    const auto circuit = dsp::solved(p);
    const double ohms = circuit->turns * circuit->turns * (p.loadOhms + p.secondaryWindingOhms);
    for (const double held : {0.0, -150.0, 300.0})
        for (double grid = -70.0; grid <= 5.0; grid += 7.5)
        {
            const double other = 2.0 * p.biasVolts - grid;
            dsp::PowerSolved::Sides at{};
            for (int call = 0; call < 3; ++call)
                at = circuit->pair(static_cast<float>(grid), static_cast<float>(other), 396.0f, 396.0f,
                                   static_cast<float>(ohms), static_cast<float>(held), at);
            const auto passes = [&](double g, double plate) {
                double screen = 396.0;
                for (int i = 0; i < 50; ++i)
                    screen = 396.0 - p.screenOhms * p.tube->screenAmps(screen, g);
                return p.tube->amps(plate, screen, g).plate;
            };
            INFO(grid << " V, holding " << held);
            const double copper = p.primaryWindingOhms / 2.0;
            CHECK(at.amps == Catch::Approx(passes(grid, 396.0 - at.across - copper * at.amps)).margin(3.0e-4));
            CHECK(at.otherAmps ==
                  Catch::Approx(passes(other, 396.0 + at.across - copper * at.otherAmps)).margin(3.0e-4));
            CHECK((at.across - held) / ohms == Catch::Approx(at.amps - at.otherAmps).margin(3.0e-4));
        }
}

TEST_CASE("Into a speaker that pushes back, the power tubes settle from wherever they were", "[power]")
{
    // A speaker's coil looks like many ohms to a fast move and holds a voltage of its own, so a plate can
    // be thrown past the supply and a tube shut right off. One call has to land where two hundred steps do.
    const dsp::PowerParts p = reissue();
    const auto circuit = dsp::solved(p);
    const auto ohms = static_cast<float>(circuit->turns * circuit->turns * 40.0);
    const auto supply = static_cast<float>(p.supplyVolts);
    std::mt19937 random(7);
    std::uniform_real_distribution<float> grids(2.5f * static_cast<float>(p.biasVolts), 5.0f),
        starts(-2.0f * supply, 2.0f * supply), holds(-300.0f, 300.0f);
    int missed = 0;
    float worst = 0.0f;
    const int tried = 100000;
    for (int i = 0; i < tried; ++i)
    {
        const float grid = grids(random), other = grids(random), held = holds(random);
        const dsp::PowerSolved::Sides from{0.0f, 0.0f, starts(random)};
        const float settled = circuit->pair(grid, other, supply, supply, ohms, held, from, 200).across;
        const float apart = std::abs(circuit->pair(grid, other, supply, supply, ohms, held, from).across - settled);
        worst = std::max(worst, apart);
        missed += apart > 0.5f ? 1 : 0;
    }
    CHECK(missed < tried / 10000);
    CHECK(worst < 10.0f);
}

// Two 6V6GT biasing themselves as RCA's sheet has them in class AB1: 285 V on plates and screens over the
// cathodes, 19 V on the cathodes, so 304 V of supply and the resistor that drops 19 V at the sheet's 74 mA.
dsp::PowerParts selfBiased()
{
    dsp::PowerParts p = reissue();
    p.biasVolts = 0.0;
    p.cathodeOhms = 19.0 / 0.074;
    p.cathodeFarads = 25e-6;
    p.supplyVolts = 304.0;
    p.screenOhms = 0.0;
    p.primaryOhms = 8000.0;
    p.primaryWindingOhms = 1.0;
    p.feedback = 0.0;
    return p;
}

TEST_CASE("Power tubes that bias themselves rest where their data sheet has them", "[power]")
{
    // RCA, 6V6GTA, push-pull class AB1, two tubes: 70 mA at the plates and 4 mA at the screens with no
    // signal. The screens are where the tube's law is weakest, so the total is held, and the plates.
    const auto circuit = dsp::solved(selfBiased());
    CHECK(circuit->cathodeVolts == Catch::Approx(19.0).epsilon(0.06));
    CHECK(circuit->idleAmps == Catch::Approx(0.074).epsilon(0.06));
    CHECK(circuit->idleAmps - circuit->idleScreenAmps == Catch::Approx(0.070).epsilon(0.06));
    CHECK(circuit->parts.supplyVolts == Catch::Approx(304.0 - circuit->cathodeVolts));
}

TEST_CASE("Driven hard, self-biased power tubes lift their own cathodes and give less for it", "[power]")
{
    // The sheet's figures are for a fixed 19 V: 14 W with 38 V peak between the grids, the pair then drawing
    // 105.5 mA against 74 at rest. Through the cathodes' resistor that much current would be 27 V, so the
    // capacitor across it charges, the bias grows, and the tubes settle short of both figures.
    const double rate = 192000.0;
    const auto watts = [&](dsp::PowerParts parts, float& cathode, float& rested) {
        parts.secondaryWindingOhms = 0.01;
        const auto circuit = dsp::solved(parts);
        dsp::PowerSection power;
        power.prepare(circuit, rate);
        const double full = 19.0 / std::abs(circuit->inverterGain);
        double sum = 0.0;
        const int n = static_cast<int>(0.25 * rate);
        for (int i = 0; i < n; ++i)
        {
            const float out =
                power.process(static_cast<float>(full * std::sin(2.0 * std::numbers::pi * 1000.0 * i / rate)));
            if (i >= n / 2)
                sum += static_cast<double>(out) * out;
        }
        cathode = power.cathodeVolts();
        for (int i = 0; i < n; ++i)
            power.process(0.0f);
        rested = power.cathodeVolts();
        return sum / (n / 2) / parts.loadOhms;
    };
    float cathode = 0.0f, rested = 0.0f;
    auto fixed = selfBiased();
    fixed.cathodeOhms = fixed.cathodeFarads = 0.0;
    fixed.biasVolts = -19.0;
    fixed.supplyVolts = 285.0;
    const double held = watts(fixed, cathode, rested);
    CHECK(held == Catch::Approx(14.0).epsilon(0.08));
    CHECK(cathode == 0.0f);

    const double own = watts(selfBiased(), cathode, rested);
    CHECK(own < 0.9 * held);
    CHECK(own > 0.6 * held);
    CHECK(cathode > 19.0f + 1.5f);
    CHECK(cathode < 27.0f);
    CHECK(rested == Catch::Approx(19.0).epsilon(0.06));
    CHECK(rested == Catch::Approx(dsp::solved(selfBiased())->cathodeVolts).margin(0.05));
}

TEST_CASE("The power section is silent at rest and takes no memory while it plays", "[power]")
{
    dsp::PowerSection power;
    auto parts = GENERATE(reissue(), smallReissue(), selfBiased());
    parts.speaker = {7.4425, 1.0575e-3, 6.535, 0.4611e-3, 54.76, 112.83, 118.63, 15.32};
    power.prepare(dsp::solved(parts), 192000.0);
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
    // 6550 (Tung-Sol): 140 mA at 250 V, 250 V and -14 V; wired as a triode off its screen, 150 mA at 450 V
    // and -48 V for the pair, which the law has a tenth low.
    CHECK(dsp::sixtyFiveFifty.amps(250.0, 250.0, -14.0).plate == Catch::Approx(0.140).epsilon(0.05));
    // Ultra-linear at rest, Tung-Sol and GE alike: 6 mA on each screen at 450 V and -48 V.
    CHECK(dsp::sixtyFiveFifty.amps(450.0, 450.0, -48.0).screen == Catch::Approx(0.006).epsilon(0.05));
}

TEST_CASE("With one triode splitting, the power section rests and passes what the service diagram prints", "[power]")
{
    // Fender's diagram for the Princeton Reverb reissue: +56 V on the splitter's cathode, 23 mA through each
    // 6V6 with about -40 V on its grid, and at 1 kHz 350 mV on the driver's grid for 6.6 V at an 8 ohm resistor.
    const auto circuit = dsp::solved(smallReissue());
    CHECK(circuit->inverterCathodeVolts == Catch::Approx(56.0).margin(3.0));
    CHECK(circuit->idleAmps / 2.0 == Catch::Approx(0.023).margin(0.003));
    dsp::PowerSection power;
    power.prepare(circuit, 192000.0);
    const Heard h = sine(power, 0.35);
    CHECK(h.volts == Catch::Approx(6.6).epsilon(0.15));
    CHECK(h.distortion < 0.03);
}

TEST_CASE("The splitter's two sides swing alike until its grid takes current", "[power]")
{
    const auto circuit = dsp::solved(smallReissue());
    // What each side puts on its power tube's grid leak, for a swing asked of the splitter's grid.
    const auto sides = [&](float asked) {
        return std::pair{circuit->inverterPlate.at(asked) * 220e3 / (220e3 + circuit->plateOhms),
                         circuit->inverterOtherPlate.at(asked) * 220e3 / (220e3 + circuit->otherPlateOhms)};
    };
    for (const float asked : {-20.0f, -5.0f, 5.0f, 20.0f})
    {
        INFO(asked);
        const auto [under, over] = sides(asked);
        CHECK(under == Catch::Approx(0.97 * asked).epsilon(0.03));
        CHECK(over == Catch::Approx(-under).epsilon(0.03));
    }
    // Asked for more than its plate has room for, the grid passes the cathode and drags it up, while the
    // plate has stopped; the other way the tube shuts off and both stop.
    CHECK(sides(80.0f).first > 50.0);
    CHECK(sides(80.0f).second > -40.0);
    CHECK(sides(-80.0f).first == Catch::Approx(sides(-150.0f).first).margin(0.1));
    CHECK(circuit->inverterGridAmps.at(20.0f) < 5.0e-6f);
    CHECK(circuit->inverterGridAmps.at(60.0f) > 1.0e-4f);
}

TEST_CASE("Driven hard, the splitter's grid charges the capacitor in front of it, and it wears off", "[power]")
{
    dsp::PowerSection power;
    power.prepare(dsp::solved(smallReissue()), 192000.0);
    const Heard quiet = sine(power, 0.05);
    CHECK(quiet.distortion < 0.002);
    sine(power, 3.0, 0.5);
    // The splitter now rests off its mark, so a quiet note comes through bent.
    CHECK(sine(power, 0.05, 0.02).distortion > 0.2);
    const Heard later = sine(power, 0.05, 1.0);
    CHECK(later.distortion < 0.005);
    CHECK(later.volts == Catch::Approx(quiet.volts).epsilon(0.01));
}

TEST_CASE("Moving the power tubes' bias turns a quiet note down and up", "[power]")
{
    dsp::PowerSection power;
    power.prepare(dsp::solved(smallReissue()), 192000.0);
    const double rest = sine(power, 0.05).volts;
    power.swayBias(-12.0f);
    const double colder = sine(power, 0.05).volts;
    power.swayBias(12.0f);
    const double hotter = sine(power, 0.05).volts;
    CHECK(colder < 0.8 * rest);
    CHECK(colder > 0.3 * rest); // still a note
    CHECK(hotter > 1.1 * rest);
    power.reset();
    CHECK(sine(power, 0.05).volts == Catch::Approx(rest).epsilon(0.001));
}
