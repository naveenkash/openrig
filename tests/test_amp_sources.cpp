// Every amp worked out from a drawing stands on data sheets as well as the drawing. These checks hold for all of
// them at once, so the next amp can't arrive with a power tube nobody compared with its maker's printed figures.
#include "dsp/Tube.h"
#include "gear/amps/AmpBlock.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>

using namespace openrig;

namespace {
// A sheet's printed operating point, in the mode an amp here uses the tube. The figures and their sheets are in
// SOURCES.md, Tubes and Tarpit in volts. `screenAmps` of 0 marks a point whose sheet prints no screen current.
struct SheetPoint
{
    const dsp::Tube* tube;
    const char* name;
    double plateVolts, screenVolts, gridVolts, plateAmps, plateWithin, screenAmps, screenWithin;
};
const std::array<SheetPoint, 15> sheetPoints{{
    {&dsp::sixV6, "6V6GT", 250.0, 250.0, -12.5, 0.045, 0.05, 0.0045, 0.3},
    {&dsp::sixL6, "6L6GC", 250.0, 250.0, -14.0, 0.072, 0.1, 0.005, 0.3},
    {&dsp::kt66, "KT66", 250.0, 250.0, -15.0, 0.085, 0.05, 0.0, 0.0},
    // GEC's push-pull pair at rest: 52 mA and 2.5 mA. The same pair at full output averages 9 mA a screen, more
    // than three times as much for a fifth more plate current, which a screen that follows the plate cannot do:
    // the law lies between the two, 4.6 mA here and 5.7 mA there (SOURCES.md, Tubes).
    {&dsp::kt66, "KT66, a pair at rest", 415.0, 300.0, -27.0, 0.052, 0.12, 0.0025, 0.85},
    {&dsp::el34, "EL34", 250.0, 250.0, -12.2, 0.100, 0.05, 0.0, 0.0},
    // Philips' pair at rest on 500 V, screens from 400 V through 750 ohms they share: 30 mA and 4 mA.
    {&dsp::el34, "EL34, a pair at rest", 495.0, 394.0, -36.0, 0.030, 0.06, 0.004, 0.05},
    {&dsp::sixtyFiveFifty, "6550", 250.0, 250.0, -14.0, 0.140, 0.05, 0.0, 0.0},
    // Ultra-linear at rest, which is how Tarpit runs it: 75 mA and 6 mA a tube at 450 V and -48 V. The plate
    // is a tenth low there (SOURCES.md).
    {&dsp::sixtyFiveFifty, "6550, ultra-linear", 450.0, 450.0, -48.0, 0.075, 0.12, 0.006, 0.05},
    // Three makers print the same three points. One tube alone: 48 mA and 5.5 mA.
    {&dsp::el84, "EL84", 250.0, 250.0, -7.3, 0.048, 0.05, 0.0055, 0.1},
    // A pair at rest on the 130 ohms they share, which is the mode Chimewood runs four in: 36 mA and 4 mA a
    // tube on 300 V (10.4 V across the resistor), 31 mA and 3.5 mA on 250 V (9.0 V).
    {&dsp::el84, "EL84, a pair at rest on 300 V", 300.0, 300.0, -10.4, 0.036, 0.05, 0.004, 0.05},
    {&dsp::el84, "EL84, a pair at rest on 250 V", 250.0, 250.0, -8.97, 0.031, 0.1, 0.0035, 0.12},
    // RCA's sheet, one tube alone: 46 mA and 3.5 mA.
    {&dsp::sixtyNineSeventyThree, "6973", 250.0, 250.0, -15.0, 0.046, 0.05, 0.0035, 0.15},
    // RCA's pair at rest on the resistor they share, which is the mode Dustbowl runs them in: 40 mA and 3 mA a
    // tube on 300 V and 230 ohms (19.8 V across it), 38.5 mA and 2.5 mA on 310 V and 270 ohms (22.1 V). Held at
    // the second point's own volts the law is 14% low; solved with the resistor, which gives a little, it rests
    // at 21.3 V and is 4% low (tests/test_amp_dustbowl.cpp).
    {&dsp::sixtyNineSeventyThree, "6973, a pair at rest on 230 ohms", 280.2, 280.2, -19.78, 0.040, 0.05, 0.003, 0.15},
    {&dsp::sixtyNineSeventyThree, "6973, a pair at rest on 270 ohms", 287.9, 287.9, -22.14, 0.0385, 0.16, 0.0025, 0.15},
    // Nearest cut-off of the points RCA prints: a pair at rest at -25 V, 25 mA and 1.25 mA a tube.
    {&dsp::sixtyNineSeventyThree, "6973, a pair at rest at -25 V", 400.0, 290.0, -25.0, 0.025, 0.07, 0.00125, 0.3},
}};
} // namespace

TEST_CASE("Every power tube in an amp from a drawing draws what its data sheet prints", "[amps][sources]")
{
    for (const auto& model : gear::ampModels())
    {
        if (!model.drawn())
            continue;
        INFO(model.name);
        const auto* tube = model.power.tube != nullptr ? model.power.tube : model.onePower.tube;
        REQUIRE(tube != nullptr);
        const auto checked = [tube](const SheetPoint& point) { return point.tube == tube; };
        // A new power tube needs its sheet's point here, screen current included, before an amp may use it.
        REQUIRE(std::any_of(sheetPoints.begin(), sheetPoints.end(), [&](const SheetPoint& point) {
            return checked(point) && point.screenAmps > 0.0;
        }));
        // An amp with its screens on the transformer's taps needs a point with the screen at the plate's volts.
        if (model.power.screenTap > 0.0)
            REQUIRE(std::any_of(sheetPoints.begin(), sheetPoints.end(), [&](const SheetPoint& point) {
                return checked(point) && point.screenVolts == point.plateVolts && point.screenAmps > 0.0 &&
                       point.plateVolts >= 400.0;
            }));
    }
    for (const auto& point : sheetPoints)
    {
        INFO(point.name);
        const auto amps = point.tube->amps(point.plateVolts, point.screenVolts, point.gridVolts);
        CHECK(amps.plate == Catch::Approx(point.plateAmps).epsilon(point.plateWithin));
        if (point.screenAmps > 0.0)
            CHECK(amps.screen == Catch::Approx(point.screenAmps).epsilon(point.screenWithin));
        CHECK(amps.grid == 0.0);
    }
}
