#include "dsp/Triode.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace openrig::dsp {

namespace {

// The root of a function that rises through zero between two bounds.
template <typename F> double rootBetween(double low, double high, F&& f) noexcept
{
    for (int i = 0; i < 48; ++i)
    {
        const double mid = 0.5 * (low + high);
        (f(mid) < 0.0 ? low : high) = mid;
    }
    return 0.5 * (low + high);
}

struct Point
{
    double source, plate, cathode;
};

// The half that follows the plate: its cathode's voltage for each voltage on its grid, and the current
// that grid takes once the plate has lifted it above the cathode.
struct Follower
{
    std::vector<double> cathode, gridAmps; // at even steps of the grid's voltage, from 0 to `top`
    double top = 0.0;
    bool fitted = false;

    // `fedVolts` through `fedOhms` is what the cathode works into: its resistor, with any load beside it.
    void solve(const TriodeStageParts& p, double fedVolts, double fedOhms)
    {
        const Tube& t = *p.tube;
        constexpr std::size_t points = 1024;
        top = p.supplyVolts;
        cathode.resize(points);
        gridAmps.resize(points);
        for (std::size_t i = 0; i < points; ++i)
        {
            const double grid = top * static_cast<double>(i) / (points - 1);
            cathode[i] = rootBetween(0.0, top, [&](double volts) {
                return (volts - fedVolts) / fedOhms - t.cathodeAmps(top - volts, grid - volts);
            });
            gridAmps[i] = t.gridAmps(grid - cathode[i]);
        }
        fitted = true;
    }

    static double read(const std::vector<double>& table, double top, double grid) noexcept
    {
        const double place = std::clamp(grid / top, 0.0, 1.0) * static_cast<double>(table.size() - 1);
        const auto i = std::min(static_cast<std::size_t>(place), table.size() - 2);
        return table[i] + (table[i + 1] - table[i]) * (place - static_cast<double>(i));
    }
    // What the cathode looks like to the next part of the circuit with the grid at `grid`, beside `fedOhms`.
    // A volt on the far end of the cathode's resistor moves the cathode by r/(r + that resistor), where r is
    // what the follower itself looks like there.
    static double ohmsUnder(const TriodeStageParts& p, double grid, double fedOhms)
    {
        Follower lifted, flat;
        lifted.solve(p, 1.0, p.followerOhms);
        flat.solve(p, 0.0, p.followerOhms);
        const double moved = lifted.cathodeAt(grid) - flat.cathodeAt(grid);
        const double own = p.followerOhms * moved / std::max(1.0e-9, 1.0 - moved);
        return own * fedOhms / (own + fedOhms);
    }
    double cathodeAt(double grid) const noexcept { return read(cathode, top, grid); }
    double gridAmpsAt(double grid) const noexcept { return read(gridAmps, top, grid); }
};

// The stage at rest with its grid `gridToCathode` above its cathode: what that takes at the far end of
// the source resistance, and where the plate and cathode sit. `heldCathode` is the cathode's voltage
// where a capacitor holds it, or negative where it follows the current.
Point settle(const TriodeStageParts& p, double gridToCathode, double supply, double supplyOhms, double heldCathode,
             const Follower& follower = {}) noexcept
{
    const Tube& t = *p.tube;
    const double gridAmps = t.gridAmps(gridToCathode);
    // Both by what the two resistors carry: this half's plate current, and its twin's where there is one.
    const auto cathodeAt = [&](double through) {
        return heldCathode >= 0.0 ? heldCathode : (through + gridAmps) * p.cathodeOhms;
    };
    // A follower's grid takes its share of what the plate resistor brings once the plate is above its cathode.
    const auto plateAt = [&](double through) {
        if (!follower.fitted)
            return supply - supplyOhms * through;
        return rootBetween(0.0, supply, [&](double volts) {
            return volts - (supply - supplyOhms * (through + follower.gridAmpsAt(volts)));
        });
    };
    // What a twin passes, its grid at ground, while this half passes `plateAmps`: the more it is taken to
    // pass, the lower the plate and the higher the cathode, and the less it does.
    const auto withTwin = [&](double plateAmps) {
        if (!p.twin)
            return plateAmps;
        return plateAmps + rootBetween(0.0, supply / supplyOhms, [&](double twin) {
                   const double cathode = cathodeAt(plateAmps + twin);
                   return twin - t.plateAmps(plateAt(plateAmps + twin) - cathode, -cathode);
               });
    };
    // The more current, the lower the plate and the less the valve passes: one crossing.
    const auto shortBy = [&](double i) {
        const double through = withTwin(i);
        return i - t.plateAmps(plateAt(through) - cathodeAt(through), gridToCathode);
    };
    const double through = withTwin(rootBetween(0.0, supply / supplyOhms, shortBy));
    const double cathode = cathodeAt(through);
    return {gridToCathode + cathode + gridAmps * p.sourceOhms, plateAt(through), cathode};
}

} // namespace

TriodeStage::TriodeStage(const TriodeStageParts& p)
{
    // At rest the plate resistor alone feeds the plate, and the grid sits at ground.
    TriodeStageParts direct = p;
    direct.sourceOhms = 0.0;
    const double deepest = -(2.0 * p.supplyVolts / p.tube->mu + 6.0);
    const auto gridFor = [&](double supply, double ohms, double held, const Follower& follower = {}) {
        return rootBetween(deepest, 0.0,
                           [&](double u) { return settle(direct, u, supply, ohms, held, follower).source; });
    };
    const Point idle = settle(direct, gridFor(p.supplyVolts, p.plateOhms, -1.0), p.supplyVolts, p.plateOhms, -1.0);
    idlePlateVolts = idle.plate;
    idleCathodeVolts = idle.cathode;

    // For a signal the load past the coupling capacitor, itself charged to the idle voltage of what feeds
    // it, sits beside that part's resistor: together they are one smaller resistor to another supply.
    const bool loaded = p.loadOhms > 0.0, follows = p.followerOhms > 0.0;
    const auto beside = [&](double ohms) { return loaded ? ohms * p.loadOhms / (ohms + p.loadOhms) : ohms; };
    Follower follower;
    if (follows)
    {
        follower.solve(p, 0.0, p.followerOhms);
        const Point alone = settle(
            direct, gridFor(p.supplyVolts, p.plateOhms, -1.0, follower), p.supplyVolts, p.plateOhms, -1.0, follower);
        idlePlateVolts = alone.plate;
        idleCathodeVolts = alone.cathode;
        idleFollowerVolts = follower.cathodeAt(idlePlateVolts);
        if (loaded)
            follower.solve(p, idleFollowerVolts * p.followerOhms / (p.followerOhms + p.loadOhms),
                           beside(p.followerOhms));
    }
    const double ohms = follows ? p.plateOhms : beside(p.plateOhms);
    const double supply =
        loaded && !follows ? (p.supplyVolts * p.loadOhms + idlePlateVolts * p.plateOhms) / (p.plateOhms + p.loadOhms)
                           : p.supplyVolts;
    const double held = p.bypassed ? idleCathodeVolts : -1.0;
    // What the next part of the circuit is handed: the plate, or the follower's cathode under it.
    const auto handed = [&](double plate) { return follows ? follower.cathodeAt(plate) : plate; };
    const double idleHanded = follows ? idleFollowerVolts : idlePlateVolts;

    // Walk the grid from far past cut-off to far into grid current, noting what each point takes at
    // the source; then read that off at even steps of the source's voltage.
    const double up = idleCathodeVolts + 6.0;
    constexpr int walked = 2048;
    std::vector<Point> walk(walked);
    for (int i = 0; i < walked; ++i)
        walk[static_cast<std::size_t>(i)] =
            settle(p, deepest + (up - deepest) * i / (walked - 1), supply, ohms, held, follower);
    std::size_t at = 0;
    swing.fill(walk.front().source, std::min(walk.back().source, 80.0), 2048, [&](double volts) {
        while (at + 2 < walk.size() && walk[at + 1].source < volts)
            ++at;
        const Point &a = walk[at], &b = walk[at + 1];
        const double along = std::clamp((volts - a.source) / std::max(1.0e-12, b.source - a.source), 0.0, 1.0);
        return handed(a.plate + (b.plate - a.plate) * along) - idleHanded;
    });

    constexpr double small = 1.0e-3;
    const double rest = gridFor(supply, ohms, held, follower);
    const Point above = settle(direct, rest + small, supply, ohms, held, follower),
                below = settle(direct, rest - small, supply, ohms, held, follower);
    gain = (handed(above.plate) - handed(below.plate)) / (above.source - below.source);
    if (follows)
    {
        outputOhms = Follower::ohmsUnder(p, idlePlateVolts, beside(p.followerOhms));
        return;
    }
    // A volt more supply through the plate resistor moves the plate by r/(r + plateOhms), where r is
    // the valve's own resistance seen at its plate.
    const double moved =
        settle(direct, gridFor(p.supplyVolts + 1.0, p.plateOhms, held), p.supplyVolts + 1.0, p.plateOhms, held).plate -
        idlePlateVolts;
    const double valveOhms = p.plateOhms * moved / std::max(1.0e-9, 1.0 - moved);
    outputOhms = valveOhms * p.plateOhms / (valveOhms + p.plateOhms);
}

} // namespace openrig::dsp
