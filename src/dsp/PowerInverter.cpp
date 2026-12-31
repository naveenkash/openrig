// The part of a power section that splits the signal in two: a long-tailed pair, one triode with the
// stage in front of it, or a second stage that turns over a share of what the first power tube is given.
#include "dsp/PowerSection.h"
#include "dsp/PowerSolve.h"
#include "dsp/Triode.h"

#include <array>
#include <utility>
#include <vector>

namespace openrig::dsp {

using solve::between;
using solve::rootBetween;

namespace {

// One plate of the pair as its tube sees it: a resistor to a supply.
struct Fed
{
    double volts, ohms;
};

// The long-tailed pair with the entering grid `difference` above the other, which a capacitor holds
// where both rest: `restGrid` above ground. `pushed` amps are forced into the entering side's plate.
struct Pair
{
    double plate, otherPlate, cathode, gridAmps;
};
Pair settle(const PowerParts& p, Fed entering, Fed other, double restGrid, double difference, double pushed = 0.0,
            double pushedOther = 0.0) noexcept
{
    const Tube& t = *p.inverter;
    const double tail = p.inverterCathodeOhms + p.tailOhms;
    // One side's plate with the shared cathode at `cathode`.
    const auto plate = [&](Fed fed, double grid, double cathode, double push) {
        const double amps = rootBetween(0.0, fed.volts / fed.ohms + push, 32, [&](double i) {
            return i - t.plateAmps(fed.volts - fed.ohms * (i - push) - cathode, grid - cathode);
        });
        return fed.volts - fed.ohms * (amps - push);
    };
    Pair found{};
    // The higher the cathode, the less both pass and the more the tail carries away: one crossing.
    found.cathode = rootBetween(0.0, p.inverterSupplyVolts, 32, [&](double cathode) {
        found.plate = plate(entering, restGrid + difference, cathode, pushed);
        found.otherPlate = plate(other, restGrid, cathode, pushedOther);
        found.gridAmps = t.gridAmps(restGrid + difference - cathode);
        const double through = (entering.volts - found.plate) / entering.ohms + pushed +
                               (other.volts - found.otherPlate) / other.ohms + pushedOther + found.gridAmps;
        return cathode / tail - through;
    });
    return found;
}

// One triode splitting the signal, with its grid held at a voltage: the cathode's, the plate's, and what the
// grid and its leak take. The grid's current goes down through the cathode's resistors with the plate's.
std::array<double, 3> held(const PowerParts& p, Fed fed, Fed fedBelow, double grid)
{
    const Tube& t = *p.inverter;
    double plate = 0.0, drawn = 0.0;
    const double cathode = rootBetween(0.0, p.inverterSupplyVolts, 36, [&](double volts) {
        drawn = t.gridAmps(grid - volts);
        const double amps = rootBetween(0.0, fed.volts / fed.ohms, 36, [&](double i) {
            return i - t.plateAmps(std::max(0.0, fed.volts - fed.ohms * i - volts), grid - volts);
        });
        plate = fed.volts - fed.ohms * amps;
        return (volts - fedBelow.volts) / fedBelow.ohms - amps - drawn;
    });
    const double meet = cathode * p.tailOhms / (p.inverterCathodeOhms + p.tailOhms);
    return {cathode, plate, drawn + (p.inverterLeakOhms > 0.0 ? (grid - meet) / p.inverterLeakOhms : 0.0)};
}

// The plate's swing of the stage in front of a splitter, by the swing on its grid. Its own current through the
// resistor the feedback lands on works against it a little.
Curve swingOf(const PowerParts& p, const TriodeStage& driver)
{
    const double foot = p.driverFootOhms * (1.0 - p.feedback) / p.driverPlateOhms;
    constexpr double reach = 12.0;
    Curve swing;
    swing.fill(-reach, reach, 2048, [&](double in) {
        double out = 0.0;
        for (int pass = 0; pass < 12; ++pass)
            out = driver.swing.at(static_cast<float>(in + foot * out));
        return out;
    });
    return swing;
}

} // namespace

void PowerSolved::solvePair()
{
    // A resistor under the tail carries the pair's current, so it rests some volts up. From there on the pair
    // is worked out from that resistor's top, which is where the other grid and the tail are tied.
    PowerParts p = parts;
    const double tail = p.inverterCathodeOhms + p.tailOhms;
    const auto restingOn = [&](double foot) {
        p.inverterSupplyVolts = parts.inverterSupplyVolts - foot;
        const Fed plate{p.inverterSupplyVolts, p.inverterPlateOhms},
            other{p.inverterSupplyVolts, p.inverterOtherPlateOhms};
        // Grids held from elsewhere stand where that puts them; the others where their leaks tie them.
        const double grid =
            p.inverterGridVolts > 0.0
                ? p.inverterGridVolts - foot
                : rootBetween(0.0, p.inverterSupplyVolts, 40, [&](double at) {
                      return at - settle(p, plate, other, at, 0.0).cathode * p.tailOhms / tail;
                  });
        return std::pair{grid, settle(p, plate, other, grid, 0.0)};
    };
    if (p.tailFootOhms > 0.0)
    {
        // The feedback's resistor goes to ground through the transformer's secondary, beside the one under the tail.
        const double under = p.tailFootOhms * p.feedbackOhms / (p.tailFootOhms + p.feedbackOhms);
        footVolts = rootBetween(0.0, 0.5 * parts.inverterSupplyVolts, 24, [&](double foot) {
            return foot - restingOn(foot).second.cathode / tail * under;
        });
    }
    // At rest no grid takes current, so both sit where their leaks tie them.
    const auto [restGrid, rest] = restingOn(footVolts);
    inverterCathodeVolts = rest.cathode + footVolts;

    // For a signal each plate also feeds its power tube's grid leak, through a capacitor charged to
    // where the plate rests: one smaller resistor to a lower supply. What one side is loaded with
    // changes what the other does, so the pair is worked out with both leaks on.
    const auto loaded = [&](double ohms, double restsAt) {
        return Fed{(p.inverterSupplyVolts * p.leakOhms + restsAt * ohms) / (ohms + p.leakOhms),
                   ohms * p.leakOhms / (ohms + p.leakOhms)};
    };
    const Fed fed = loaded(p.inverterPlateOhms, rest.plate),
              fedOther = loaded(p.inverterOtherPlateOhms, rest.otherPlate);
    constexpr double small = 1.0e-6;
    const auto without = [&](double both) { return 1.0 / (1.0 / both - 1.0 / p.leakOhms); };
    plateOhms = without((settle(p, fed, fedOther, restGrid, 0.0, small).plate - rest.plate) / small);
    otherPlateOhms =
        without((settle(p, fed, fedOther, restGrid, 0.0, 0.0, small).otherPlate - rest.otherPlate) / small);

    // The curves are of each plate with its leak taken off again, which is how the grids are fed them.
    constexpr int walked = 384;
    constexpr double reach = 60.0;
    const double open = (p.leakOhms + plateOhms) / p.leakOhms, openOther = (p.leakOhms + otherPlateOhms) / p.leakOhms;
    std::vector<std::array<double, 4>> walk(walked);
    for (int i = 0; i < walked; ++i)
    {
        const double difference = -reach + 2.0 * reach * i / (walked - 1);
        const Pair at = settle(p, fed, fedOther, restGrid, difference);
        walk[static_cast<std::size_t>(i)] = {
            difference + at.gridAmps * p.inverterSourceOhms, (at.plate - rest.plate) * open,
            (at.otherPlate - rest.otherPlate) * openOther, at.gridAmps};
    }
    inverterPlate.fill(walk.front()[0], walk.back()[0], 1024, between(walk, 1));
    inverterOtherPlate.fill(walk.front()[0], walk.back()[0], 1024, between(walk, 2));
    inverterGridAmps.fill(walk.front()[0], walk.back()[0], 1024, between(walk, 3));
    inverterGain = inverterPlate.at(0.01f) * 100.0 / open;
    if (p.inverterLeakOhms > 0.0)
    {
        const double follows =
            (settle(p, fed, fedOther, restGrid, 0.01).cathode - settle(p, fed, fedOther, restGrid, -0.01).cathode) /
            0.02;
        // A leak that ends on a steady voltage is only itself.
        leakSeenOhms =
            p.inverterGridVolts > 0.0 ? p.inverterLeakOhms : p.inverterLeakOhms / (1.0 - follows * p.tailOhms / tail);
        tailSeenOhms = tail / follows;
    }
}

// One triode splitting the signal, and the stage in front of it that takes the signal and the feedback.
void PowerSolved::solveSplit()
{
    const PowerParts& p = parts;
    const Tube& t = *p.inverter;
    const double under = p.inverterCathodeOhms + p.tailOhms;
    // The splitter with its plate and its cathode each a resistor to a voltage, and its grid at `grid`.
    struct Split
    {
        double plate, cathode;
    };
    const auto settle = [&](Fed above, Fed below, double grid, double pushed = 0.0, double pushedBelow = 0.0) {
        const auto at = [&](double amps) {
            return Split{above.volts - above.ohms * (amps - pushed), below.volts + below.ohms * (amps + pushedBelow)};
        };
        return at(rootBetween(0.0, p.inverterSupplyVolts / (above.ohms + below.ohms), 48, [&](double amps) {
            const Split s = at(amps);
            return amps - t.plateAmps(std::max(0.0, s.plate - s.cathode), grid - s.cathode);
        }));
    };
    // At rest its grid's leak holds the grid where the two cathode resistors meet, or the plate it is
    // straight on holds it where that rests.
    const Fed plain{p.inverterSupplyVolts, p.inverterPlateOhms}, plainBelow{0.0, under};
    const double restGrid =
        p.direct() ? directRestPlate(p) : rootBetween(0.0, p.inverterSupplyVolts, 40, [&](double grid) {
            return grid - settle(plain, plainBelow, grid).cathode * p.tailOhms / under;
        });
    const Split rest = settle(plain, plainBelow, restGrid);
    inverterCathodeVolts = rest.cathode;

    // For a signal the plate and the cathode each also feed a power tube's grid leak.
    const auto loaded = [&](double towards, double ohms, double restsAt) {
        return Fed{(towards * p.leakOhms + restsAt * ohms) / (ohms + p.leakOhms),
                   ohms * p.leakOhms / (ohms + p.leakOhms)};
    };
    const Fed fed = loaded(p.inverterSupplyVolts, p.inverterPlateOhms, rest.plate),
              fedBelow = loaded(0.0, under, rest.cathode);
    constexpr double small = 1.0e-6;
    const auto without = [&](double both) { return 1.0 / (1.0 / both - 1.0 / p.leakOhms); };
    // The cathode's side takes the place of the pair's entering plate: it turns the signal over too.
    plateOhms = without((settle(fed, fedBelow, restGrid, 0.0, small).cathode - rest.cathode) / small);
    otherPlateOhms = without((settle(fed, fedBelow, restGrid, small).plate - rest.plate) / small);

    // The stage in front: with its plate straight on this grid it is worked out as it plays, and what the
    // grid takes is asked of it there.
    double driverOhms = 0.0;
    if (p.direct())
        driverTube.fill(*p.driver, p.driverSupplyVolts);
    else
    {
        const TriodeStage driver({p.driver, p.driverSupplyVolts, p.driverPlateOhms,
                                  p.driverCathodeOhms + p.driverFootOhms, true, 0.0, p.inverterSourceOhms});
        driverSwing = swingOf(p, driver);
        driverOhms = driver.outputOhms;
    }

    // The splitter, by what the stage in front asks of its grid through the capacitor between them. Swung far
    // enough up, the grid passes its cathode and takes current, which that stage can only give through its
    // own plate: there the swing stops following, and the current charges the capacitor.
    const double open = (p.leakOhms + plateOhms) / p.leakOhms, openOther = (p.leakOhms + otherPlateOhms) / p.leakOhms;
    constexpr int walked = 1024;
    constexpr double farthest = 200.0;
    const auto holding = [&](double grid) { return held(p, fed, fedBelow, grid); };
    const double takenAtRest = holding(restGrid)[2];
    std::vector<std::array<double, 4>> walk(walked);
    for (int i = 0; i < walked; ++i)
    {
        const double moved = -farthest + (farthest + 80.0) * i / (walked - 1);
        const auto at = holding(restGrid + moved);
        const double charging = at[2] - takenAtRest;
        walk[static_cast<std::size_t>(i)] = {
            moved + driverOhms * charging, (at[0] - rest.cathode) * open, (at[1] - rest.plate) * openOther, charging};
    }
    inverterPlate.fill(-farthest, farthest, 8192, between(walk, 1));
    inverterOtherPlate.fill(-farthest, farthest, 8192, between(walk, 2));
    inverterGridAmps.fill(-farthest, farthest, 8192, between(walk, 3));
    inverterGain = (p.direct() ? inverterPlate.at(0.001f) : inverterPlate.at(driverSwing.at(0.001f))) * 1000.0 / open;
}

// No splitter: the stage in front is one side as it stands, and a plain stage fed from a tap on the first
// power tube's grid leak is the other.
void PowerSolved::solveTurnedOver()
{
    const PowerParts& p = parts;
    const TriodeStage turner({p.inverter, p.inverterSupplyVolts, p.inverterOtherPlateOhms, p.inverterCathodeOhms, false,
                              0.0, p.tapOhms * (p.leakOhms - p.tapOhms) / p.leakOhms});
    plateOhms = p.inverterSourceOhms;
    otherPlateOhms = turner.outputOhms;
    inverterPlate.fill(-1.0, 1.0, 2, [](double volts) { return volts; });
    inverterOtherPlate = turner.swing;
    inverterCathodeVolts = turner.idleCathodeVolts;
    inverterGain = p.leakOhms / (p.leakOhms + plateOhms);
}

} // namespace openrig::dsp
