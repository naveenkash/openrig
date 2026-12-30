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
// SOURCES.md, Tubes and Tarpit in volts. `screenAmps` of 0 says the screen's figure has not been matched: the
// KT66 and the EL34 were fitted to their plate curves and draw too little at the screen (SOURCES.md says how much).
struct SheetPoint
{
    const dsp::Tube* tube;
    const char* name;
    double plateVolts, screenVolts, gridVolts, plateAmps, plateWithin, screenAmps, screenWithin;
};
const std::array<SheetPoint, 6> sheetPoints{{
    {&dsp::sixV6, "6V6GT", 250.0, 250.0, -12.5, 0.045, 0.05, 0.0045, 0.3},
    {&dsp::sixL6, "6L6GC", 250.0, 250.0, -14.0, 0.072, 0.1, 0.005, 0.3},
    {&dsp::kt66, "KT66", 250.0, 250.0, -15.0, 0.085, 0.05, 0.0, 0.0},
    {&dsp::el34, "EL34", 250.0, 250.0, -12.2, 0.100, 0.05, 0.0, 0.0},
    {&dsp::sixtyFiveFifty, "6550", 250.0, 250.0, -14.0, 0.140, 0.05, 0.0, 0.0},
    // Ultra-linear at rest, which is how Tarpit runs it: 75 mA and 6 mA a tube at 450 V and -48 V. The plate
    // is a tenth low there (SOURCES.md).
    {&dsp::sixtyFiveFifty, "6550, ultra-linear", 450.0, 450.0, -48.0, 0.075, 0.12, 0.006, 0.05},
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
        // A new power tube needs its sheet's point here before an amp may use it.
        REQUIRE(std::any_of(sheetPoints.begin(), sheetPoints.end(), checked));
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
