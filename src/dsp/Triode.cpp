#include "dsp/Triode.h"

#include <algorithm>
#include <cmath>

namespace openrig::dsp {

namespace {

// log(1 + exp(x)) without overflowing.
double softPlus(double x) noexcept { return x > 30.0 ? x : std::log1p(std::exp(x)); }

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

// The stage at rest with its grid `gridToCathode` above its cathode: what that takes at the far end of
// the source resistance, and where the plate and cathode sit. `heldCathode` is the cathode's voltage
// where a capacitor holds it, or negative where it follows the current.
Point settle(const TriodeStageParts& p, double gridToCathode, double supply, double supplyOhms,
             double heldCathode) noexcept
{
    const Triode& t = *p.tube;
    const double gridAmps = t.gridAmps(gridToCathode);
    const auto cathodeAt = [&](double amps) { return heldCathode >= 0.0 ? heldCathode : amps * p.cathodeOhms; };
    const auto plateAt = [&](double amps) { return supply - supplyOhms * (amps - gridAmps); };
    // The more current, the lower the plate and the less the valve passes: one crossing.
    const double amps = rootBetween(0.0, supply / supplyOhms + gridAmps, [&](double i) {
        return i - t.cathodeAmps(plateAt(i) - cathodeAt(i), gridToCathode);
    });
    const double cathode = cathodeAt(amps);
    return {gridToCathode + cathode + gridAmps * p.sourceOhms, plateAt(amps), cathode};
}

} // namespace

double Triode::cathodeAmps(double plateToCathode, double gridToCathode) const noexcept
{
    return G * std::pow(softPlus(C * (plateToCathode / mu + gridToCathode)) / C, gamma);
}

double Triode::gridAmps(double gridToCathode) const noexcept
{
    return Gg * std::pow(softPlus(Cg * gridToCathode) / Cg, xi) + Ig0;
}

TriodeStage::TriodeStage(const TriodeStageParts& p)
{
    // At rest the plate resistor alone feeds the plate, and the grid sits at ground.
    TriodeStageParts direct = p;
    direct.sourceOhms = 0.0;
    const double deepest = -(2.0 * p.supplyVolts / p.tube->mu + 6.0);
    const auto gridFor = [&](double supply, double ohms, double held) {
        return rootBetween(deepest, 0.0, [&](double u) { return settle(direct, u, supply, ohms, held).source; });
    };
    const Point idle = settle(direct, gridFor(p.supplyVolts, p.plateOhms, -1.0), p.supplyVolts, p.plateOhms, -1.0);
    idlePlateVolts = idle.plate;
    idleCathodeVolts = idle.cathode;

    // For a signal the load past the coupling capacitor, itself charged to the idle plate voltage,
    // sits beside the plate resistor: together they are one smaller resistor to a lower supply.
    const bool loaded = p.loadOhms > 0.0;
    const double ohms = loaded ? p.plateOhms * p.loadOhms / (p.plateOhms + p.loadOhms) : p.plateOhms;
    const double supply =
        loaded ? (p.supplyVolts * p.loadOhms + idlePlateVolts * p.plateOhms) / (p.plateOhms + p.loadOhms)
               : p.supplyVolts;
    const double held = p.bypassed ? idleCathodeVolts : -1.0;

    // Walk the grid from far past cut-off to far into grid current, noting what each point takes at
    // the source; then read that off at even steps of the source's voltage.
    const double up = idleCathodeVolts + 6.0;
    constexpr int walked = 2048;
    std::vector<Point> walk(walked);
    for (int i = 0; i < walked; ++i)
        walk[static_cast<std::size_t>(i)] = settle(p, deepest + (up - deepest) * i / (walked - 1), supply, ohms, held);
    std::size_t at = 0;
    swing.fill(walk.front().source, std::min(walk.back().source, 80.0), 2048, [&](double volts) {
        while (at + 2 < walk.size() && walk[at + 1].source < volts)
            ++at;
        const Point &a = walk[at], &b = walk[at + 1];
        const double along = std::clamp((volts - a.source) / std::max(1.0e-12, b.source - a.source), 0.0, 1.0);
        return a.plate + (b.plate - a.plate) * along - idlePlateVolts;
    });

    constexpr double small = 1.0e-3;
    const double rest = gridFor(supply, ohms, held);
    const Point above = settle(direct, rest + small, supply, ohms, held),
                below = settle(direct, rest - small, supply, ohms, held);
    gain = (above.plate - below.plate) / (above.source - below.source);
    // A volt more supply through the plate resistor moves the plate by r/(r + plateOhms), where r is
    // the valve's own resistance seen at its plate.
    const double moved =
        settle(direct, gridFor(p.supplyVolts + 1.0, p.plateOhms, held), p.supplyVolts + 1.0, p.plateOhms, held).plate -
        idlePlateVolts;
    const double valveOhms = p.plateOhms * moved / std::max(1.0e-9, 1.0 - moved);
    outputOhms = valveOhms * p.plateOhms / (valveOhms + p.plateOhms);
}

} // namespace openrig::dsp
