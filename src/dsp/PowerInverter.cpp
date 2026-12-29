// The part of a power section that splits the signal in two.
#include "dsp/PowerSection.h"
#include "dsp/PowerSolve.h"

#include <array>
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

} // namespace

void PowerSolved::solvePair()
{
    const PowerParts& p = parts;
    // At rest no grid takes current, so both sit where their leaks tie them: the top of the tail resistor.
    const double tail = p.inverterCathodeOhms + p.tailOhms;
    const Fed plain{p.inverterSupplyVolts, p.inverterPlateOhms},
        plainOther{p.inverterSupplyVolts, p.inverterOtherPlateOhms};
    const double restGrid = rootBetween(0.0, p.inverterSupplyVolts, 40, [&](double grid) {
        return grid - settle(p, plain, plainOther, grid, 0.0).cathode * p.tailOhms / tail;
    });
    const Pair rest = settle(p, plain, plainOther, restGrid, 0.0);
    inverterCathodeVolts = rest.cathode;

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
            0.02 * p.tailOhms / tail;
        leakSeenOhms = p.inverterLeakOhms / (1.0 - follows);
    }
}

} // namespace openrig::dsp
