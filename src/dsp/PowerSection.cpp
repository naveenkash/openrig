#include "dsp/PowerSection.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <mutex>

namespace openrig::dsp {

namespace {

// The root of a function that rises through zero between two bounds.
template <typename F> double rootBetween(double low, double high, int steps, F&& f) noexcept
{
    for (int i = 0; i < steps; ++i)
    {
        const double mid = 0.5 * (low + high);
        (f(mid) < 0.0 ? low : high) = mid;
    }
    return 0.5 * (low + high);
}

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

std::mutex guard;
std::map<PowerParts, std::shared_ptr<const PowerSolved>> known;

} // namespace

std::shared_ptr<const PowerSolved> solved(const PowerParts& parts)
{
    const std::lock_guard lock(guard);
    auto& found = known[parts];
    if (found == nullptr)
        found = std::make_shared<const PowerSolved>(parts);
    return found;
}

// Reads column `which` of rows sorted by their first column, straight between neighbours. Asked for
// rising values only, so it never looks back.
template <std::size_t N> auto between(const std::vector<std::array<double, N>>& rows, std::size_t which)
{
    return [&rows, which, at = std::size_t{0}](double volts) mutable {
        while (at + 2 < rows.size() && rows[at + 1][0] < volts)
            ++at;
        const auto &a = rows[at], &b = rows[at + 1];
        const double along = std::clamp((volts - a[0]) / std::max(1.0e-12, b[0] - a[0]), 0.0, 1.0);
        return a[which] + (b[which] - a[which]) * along;
    };
}

PowerSolved::PowerSolved(const PowerParts& p) : parts(p)
{
    solvePair();
    solveGridDrop();
    solvePowerTubes();
}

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
    std::vector<std::array<double, 3>> walk(walked);
    for (int i = 0; i < walked; ++i)
    {
        const double difference = -reach + 2.0 * reach * i / (walked - 1);
        const Pair at = settle(p, fed, fedOther, restGrid, difference);
        walk[static_cast<std::size_t>(i)] = {
            difference + at.gridAmps * p.inverterSourceOhms, (at.plate - rest.plate) * open,
            (at.otherPlate - rest.otherPlate) * openOther};
    }
    inverterPlate.fill(walk.front()[0], walk.back()[0], 1024, between(walk, 1));
    inverterOtherPlate.fill(walk.front()[0], walk.back()[0], 1024, between(walk, 2));
    inverterGain = inverterPlate.at(0.01f) * 100.0 / open;
}

// A power tube's grid, fed through everything between it and the pair's plate, once it takes current.
void PowerSolved::solveGridDrop()
{
    const PowerParts& p = parts;
    // Every tube on a side draws through the plate and the leak; each has a stopper of its own.
    gridOhms = p.perSide * plateOhms * p.leakOhms / (plateOhms + p.leakOhms) + p.stopperOhms;
    std::vector<std::array<double, 2>> rise(512);
    for (std::size_t i = 0; i < rise.size(); ++i)
    {
        const double grid =
            30.0 * static_cast<double>(i * i) / static_cast<double>((rise.size() - 1) * (rise.size() - 1));
        const double lost = gridOhms * p.tube->amps(0.2 * p.supplyVolts, p.supplyVolts, grid).grid;
        rise[i] = {grid + lost, lost};
    }
    gridDrop.fill(0.0, rise.back()[0], 1024, between(rise, 1));
}

void PowerSolved::solvePowerTubes()
{
    const PowerParts& p = parts;
    // The two power tubes into the transformer: each half of the primary carries its own tube's current
    // through its own copper, and both share the voltage the speaker reflects.
    const double reflected = p.primaryOhms / 4.0 * (p.loadOhms + p.secondaryWindingOhms) / p.loadOhms;
    const double turns = std::sqrt(p.primaryOhms / (4.0 * p.loadOhms));
    const double copper = p.primaryWindingOhms / 2.0;
    struct Both
    {
        double difference, drawn;
    };
    const auto both = [&](double gridA, double gridB, double supply, double difference) {
        const auto one = [&](double grid, double across) {
            Tube::Amps amps{};
            double screen = supply;
            for (int pass = 0; pass < 3; ++pass)
            {
                amps = p.tube->amps(supply - across - p.perSide * amps.plate * copper, screen, grid);
                screen = supply - p.screenOhms * amps.screen;
            }
            return amps;
        };
        const Tube::Amps a = one(gridA, reflected * difference), b = one(gridB, -reflected * difference);
        return Both{p.perSide * (a.plate - b.plate), p.perSide * (a.plate + b.plate + a.screen + b.screen)};
    };
    const auto settled = [&](double gridA, double gridB, double supply) {
        const double most = supply / reflected;
        const double difference =
            rootBetween(-most, most, 24, [&](double x) { return x - both(gridA, gridB, supply, x).difference; });
        return Out{static_cast<float>(difference * turns * p.loadOhms),
                   static_cast<float>(both(gridA, gridB, supply, difference).drawn)};
    };
    const double swing = -2.2 * p.biasVolts;
    halfStep = static_cast<float>(2.0 * swing / (halves - 1));
    meanFrom = static_cast<float>(3.0 * p.biasVolts);
    meanStep = static_cast<float>(-3.0 * p.biasVolts / (means - 1));
    supplyFrom = static_cast<float>(0.75 * p.supplyVolts);
    supplyStep = static_cast<float>(0.15 * p.supplyVolts);
    table.resize(static_cast<std::size_t>(halves * means * supplies));
    for (int s = 0; s < supplies; ++s)
        for (int m = 0; m < means; ++m)
            for (int h = 0; h < halves; ++h)
            {
                const double half = -swing + h * static_cast<double>(halfStep),
                             mean = meanFrom + m * static_cast<double>(meanStep);
                table[static_cast<std::size_t>((s * means + m) * halves + h)] =
                    settled(std::min(mean + half, 10.0), std::min(mean - half, 10.0),
                            supplyFrom + s * static_cast<double>(supplyStep));
            }
    idleAmps = settled(p.biasVolts, p.biasVolts, p.supplyVolts).amps;
    powerGain = (settled(p.biasVolts + 0.5, p.biasVolts - 0.5, p.supplyVolts).volts -
                 settled(p.biasVolts - 0.5, p.biasVolts + 0.5, p.supplyVolts).volts) /
                2.0;
}

PowerSolved::Out PowerSolved::pair(float half, float mean, float supply) const noexcept
{
    const auto place = [](float x, int count, int& i) {
        x = std::clamp(x, 0.0f, static_cast<float>(count - 1) - 1.0e-3f);
        i = static_cast<int>(x);
        return x - static_cast<float>(i);
    };
    int h = 0, m = 0, s = 0;
    const float fh = place(half / halfStep + 0.5f * (halves - 1), halves, h),
                fm = place((mean - meanFrom) / meanStep, means, m),
                fs = place((supply - supplyFrom) / supplyStep, supplies, s);
    const auto sheet = [&](int si) {
        const Out* row = &table[static_cast<std::size_t>((si * means + m) * halves + h)];
        const Out* next = row + halves;
        const float v0 = row[0].volts + (row[1].volts - row[0].volts) * fh,
                    v1 = next[0].volts + (next[1].volts - next[0].volts) * fh;
        const float a0 = row[0].amps + (row[1].amps - row[0].amps) * fh,
                    a1 = next[0].amps + (next[1].amps - next[0].amps) * fh;
        return Out{v0 + (v1 - v0) * fm, a0 + (a1 - a0) * fm};
    };
    const Out low = sheet(s), high = sheet(s + 1);
    return {low.volts + (high.volts - low.volts) * fs, low.amps + (high.amps - low.amps) * fs};
}

void PowerSection::prepare(std::shared_ptr<const PowerSolved> made, double sampleRate)
{
    circuit = std::move(made);
    const PowerParts& p = circuit->parts;
    perCharge = static_cast<float>(1.0 / (sampleRate * p.couplingFarads));
    // The reservoir settles towards what the supply gives at the current being drawn.
    perSupply = static_cast<float>(1.0 - std::exp(-1.0 / (sampleRate * p.supplyOhms * p.reservoirFarads)));
    openVolts = static_cast<float>(p.supplyVolts + p.supplyOhms * circuit->idleAmps);
    leakShare = static_cast<float>(p.leakOhms / (p.leakOhms + circuit->plateOhms));
    leakShareOther = static_cast<float>(p.leakOhms / (p.leakOhms + circuit->otherPlateOhms));
    reset();
}

void PowerSection::reset() noexcept
{
    charge = chargeOther = heard = 0.0f;
    supply = circuit != nullptr ? static_cast<float>(circuit->parts.supplyVolts) : 0.0f;
    slope = circuit != nullptr ? static_cast<float>(-circuit->inverterGain * circuit->powerGain * 2.0) : 0.0f;
    // Silence in is exact silence out: between two points of a table the rest isn't quite zero.
    rest = 0.0f;
    if (circuit != nullptr)
        rest = at(0.0f).speaker;
}

// Everything from the pair's grids to the speaker, with the capacitors and the supply as they stand.
PowerSection::Step PowerSection::at(float difference) const noexcept
{
    const PowerSolved& c = *circuit;
    const auto bias = static_cast<float>(c.parts.biasVolts);
    const auto stopper = static_cast<float>(c.parts.stopperOhms), through = static_cast<float>(c.gridOhms);
    // One power tube's grid, and the current into its coupling capacitor.
    const auto grid = [&](float swing, float held, float share, float sourceOhms, float& charging) {
        const float open = bias + (swing - held) * share;
        const float lost = open > 0.0f ? c.gridDrop.at(open) : 0.0f;
        const float amps = lost / through, junction = open - lost + amps * stopper;
        charging = (bias + swing - held - junction) / sourceOhms;
        return open - lost;
    };
    Step step{};
    const float a =
        grid(c.inverterPlate.at(difference), charge, leakShare, static_cast<float>(c.plateOhms), step.charging);
    const float b = grid(c.inverterOtherPlate.at(difference), chargeOther, leakShareOther,
                         static_cast<float>(c.otherPlateOhms), step.chargingOther);
    // The entering side turns the signal over, so its tube pulls the speaker the other way.
    const auto out = c.pair(0.5f * (b - a), 0.5f * (a + b), supply);
    step.speaker = out.volts - rest;
    step.drawn = out.amps;
    return step;
}

float PowerSection::process(float volts) noexcept
{
    const auto back = static_cast<float>(circuit->parts.feedback);
    // The speaker's voltage comes back at once, so what the pair sees depends on what comes out. Two
    // looks find it: one where the last sample left off, one where that and the local slope point.
    const float first = volts - back * heard;
    const Step one = at(first);
    const float guess = (one.speaker + slope * back * heard) / (1.0f + slope * back);
    const float second = volts - back * guess;
    const Step two = at(second);
    if (std::abs(second - first) > 1.0e-6f)
        slope = std::clamp((two.speaker - one.speaker) / (second - first), 0.0f, 1.0e4f);
    heard = (two.speaker + slope * back * guess) / (1.0f + slope * back);

    charge += two.charging * perCharge;
    chargeOther += two.chargingOther * perCharge;
    const auto& p = circuit->parts;
    supply += (openVolts - static_cast<float>(p.supplyOhms) * two.drawn - supply) * perSupply;
    return heard;
}

} // namespace openrig::dsp
