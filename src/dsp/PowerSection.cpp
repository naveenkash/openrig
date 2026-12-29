#include "dsp/PowerSection.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <mutex>
#include <numbers>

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
    turns = std::sqrt(p.primaryOhms / (4.0 * p.loadOhms));
    lowestGrid = static_cast<float>(5.2 * p.biasVolts);
    supplyFrom = static_cast<float>(0.8 * p.supplyVolts);
    supplyStep = static_cast<float>(0.1 * p.supplyVolts);
    perGridVolt = static_cast<float>(steps - 1) / (highestGrid - lowestGrid);
    sent.resize(supplies * steps);
    screens.resize(supplies * steps);
    for (std::size_t s = 0; s < supplies; ++s)
        for (std::size_t g = 0; g < steps; ++g)
        {
            const double supply = supplyFrom + static_cast<double>(s) * supplyStep,
                         grid = lowestGrid + static_cast<double>(g) / perGridVolt;
            // The screen sits below the supply by what it draws through its own resistor.
            const double screen = rootBetween(0.0, supply, 40, [&](double volts) {
                return volts - (supply - p.screenOhms * p.tube->screenAmps(volts, grid));
            });
            sent[s * steps + g] = static_cast<float>(p.perSide * p.tube->sentAmps(screen, grid));
            screens[s * steps + g] = static_cast<float>(p.perSide * p.tube->screenAmps(screen, grid));
        }
    // A side's tubes with their half of the primary's copper in series: the share y of what is sent that
    // gets through, where y = atan(x - c y), x the voltage across both and c the copper's drop at all of
    // what the most open grid sends, both in knee voltages.
    const double copper = p.primaryWindingOhms / 2.0 / p.tube->kvb;
    const double mostSent = *std::max_element(sent.begin(), sent.end());
    perSent = static_cast<float>((coppers - 1) / mostSent);
    taken.resize(coppers * squeezed);
    for (std::size_t c = 0; c < coppers; ++c)
        for (std::size_t x = 0; x + 1 < squeezed; ++x)
        {
            const double part = static_cast<double>(x) / (squeezed - 1), over = squeeze * part / (1.0 - part),
                         drop = copper * mostSent * static_cast<double>(c) / (coppers - 1);
            taken[c * squeezed + x] = static_cast<float>(
                rootBetween(0.0, std::numbers::pi / 2.0, 50, [&](double y) { return y - std::atan(over - drop * y); }));
        }
    for (std::size_t c = 0; c < coppers; ++c)
        taken[c * squeezed + squeezed - 1] = static_cast<float>(std::numbers::pi / 2.0);
    const auto supply = static_cast<float>(p.supplyVolts);
    const auto ohms = static_cast<float>(turns * turns * (p.loadOhms + p.secondaryWindingOhms));
    const auto settled = [&](double grid, double otherGrid) {
        Sides at{};
        for (int pass = 0; pass < 8; ++pass)
            at = pair(static_cast<float>(grid), static_cast<float>(otherGrid), supply, ohms, 0.0f, at);
        return at;
    };
    const auto bias = static_cast<float>(p.biasVolts);
    idleAmps = drawn(bias, bias, supply, settled(p.biasVolts, p.biasVolts));
    const auto speaker = [&](Sides at) { return (at.amps - at.otherAmps) * turns * p.loadOhms; };
    powerGain = (speaker(settled(p.biasVolts + 0.5, p.biasVolts - 0.5)) -
                 speaker(settled(p.biasVolts - 0.5, p.biasVolts + 0.5))) /
                2.0;
}

PowerSolved::Place PowerSolved::place(float grid, float supply) const noexcept
{
    const float across = std::clamp((grid - lowestGrid) * perGridVolt, 0.0f, static_cast<float>(steps - 1) - 1.0e-3f);
    const float up = std::clamp((supply - supplyFrom) / supplyStep, 0.0f, static_cast<float>(supplies - 1) - 1.0e-3f);
    const auto g = static_cast<std::size_t>(across), s = static_cast<std::size_t>(up);
    return {s * steps + g, across - static_cast<float>(g), up - static_cast<float>(s)};
}

float PowerSolved::read(const std::vector<float>& table, Place p) noexcept
{
    const float* low = &table[p.at];
    const float* high = low + steps;
    const float a = low[0] + (low[1] - low[0]) * p.along, b = high[0] + (high[1] - high[0]) * p.along;
    return a + (b - a) * p.alongSupply;
}

// What a side passes with `volts` left for its tubes and their copper together, and how fast that rises.
PowerSolved::Side PowerSolved::side(float sending, float volts) const noexcept
{
    if (volts <= 0.0f || sending <= 0.0f)
        return {0.0f, 0.0f};
    const auto knee = static_cast<float>(parts.tube->kvb);
    const float over = volts / knee, room = 1.0f / (over + squeeze);
    const float across = over * room * static_cast<float>(squeezed - 1);
    const float down = std::min(sending * perSent, static_cast<float>(coppers - 1) - 1.0e-3f);
    const auto x = std::min(static_cast<std::size_t>(across), squeezed - 2), c = static_cast<std::size_t>(down);
    const float* row = &taken[c * squeezed + x];
    const float* next = row + squeezed;
    const float along = down - static_cast<float>(c);
    const float low = row[0] + (next[0] - row[0]) * along, high = row[1] + (next[1] - row[1]) * along;
    const float share = low + (high - low) * (across - static_cast<float>(x));
    return {sending * share, sending * (high - low) * static_cast<float>(squeezed - 1) * squeeze * room * room / knee};
}

// Each side's plate sits below the supply by its half of the primary's voltage, one side's up as the
// other's goes down, and the difference of their currents is what the load takes at that voltage. The more
// voltage, the less the first passes and the more the load wants, so there is one answer, found by
// Newton's steps from where it was a sample ago: usually one. A step that leaves the range the answer is
// known to be in goes where a side cuts off, or to the middle, so it can't wander.
PowerSolved::Sides PowerSolved::pair(float grid, float otherGrid, float supply, float ohms, float held,
                                     Sides from) const noexcept
{
    const float sends = read(sent, place(grid, supply)), otherSends = read(sent, place(otherGrid, supply));
    constexpr float most = 1.5708f; // of what is sent, the plate takes this share at the very most
    float low = held - ohms * otherSends * most, high = held + ohms * sends * most;
    Sides now{0.0f, 0.0f, std::clamp(from.across, low, high)};
    for (int pass = 0; pass < passes; ++pass)
    {
        const Side a = side(sends, supply - now.across), b = side(otherSends, supply + now.across);
        const float off = (now.across - held) / ohms - (a.amps - b.amps);
        (off > 0.0f ? high : low) = now.across;
        float step = -off / (1.0f / ohms + a.slope + b.slope);
        // Each step leaves about its own square over the knee's voltage: under a millivolt at the speaker.
        const bool there = std::abs(step) < 0.1f;
        if (const float next = now.across + step; !there && !(next > low && next < high))
        {
            const float cut = now.across < supply ? supply : -supply;
            step = (cut > low && cut < high ? cut : 0.5f * (low + high)) - now.across;
        }
        now = {a.amps - a.slope * step, b.amps + b.slope * step, now.across + step};
        if (there)
            break;
    }
    return now;
}

float PowerSolved::drawn(float grid, float otherGrid, float supply, Sides sides) const noexcept
{
    return sides.amps + sides.otherAmps + read(screens, place(grid, supply)) + read(screens, place(otherGrid, supply));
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
    // Each coil and capacitor as the resistor it looks like for one sample (the trapezoidal rule).
    const SpeakerParts& speaker = p.speaker;
    remembering = speaker.coilOhms > 0.0 ? 3 : 0;
    double ohms = remembering > 0 ? speaker.coilOhms : p.loadOhms;
    const auto leg = [&](double across, double henries, double farads) {
        Leg made;
        made.coil = static_cast<float>(0.5 / (sampleRate * henries));
        made.cone = static_cast<float>(2.0 * sampleRate * farads);
        made.perVolt = static_cast<float>(1.0 / across) + made.coil + made.cone;
        ohms += 1.0 / made.perVolt;
        return made;
    };
    if (remembering > 0)
    {
        const double turning = 2.0 * std::numbers::pi * speaker.peakHz;
        legs = {leg(speaker.acrossOhms, speaker.henries, 0.0), leg(speaker.upperAcrossOhms, speaker.upperHenries, 0.0),
                leg(speaker.peakOhms, speaker.peakOhms / (turning * speaker.peakQ),
                    speaker.peakQ / (turning * speaker.peakOhms))};
    }
    if (p.inputFarads > 0.0)
    {
        inputShare = static_cast<float>(circuit->leakSeenOhms / (circuit->leakSeenOhms + p.inverterSourceOhms));
        perInput = static_cast<float>(1.0 / (sampleRate * p.inputFarads));
        perLeak = static_cast<float>(1.0 / circuit->leakSeenOhms);
    }
    else
    {
        inputShare = 1.0f;
        perInput = perLeak = 0.0f;
    }
    seenOhms = static_cast<float>(circuit->turns * circuit->turns * (ohms + p.secondaryWindingOhms));
    perAmp = static_cast<float>(circuit->turns * ohms);
    reset();
}

void PowerSection::Leg::settle(float amps) noexcept
{
    const float now = (amps - carried()) / perVolt;
    coilAmps += coil * (volts + now);
    coneAmps = cone * (now - volts) - coneAmps;
    volts = now;
}

void PowerSection::reset() noexcept
{
    charge = chargeOther = inputCharge = heard = heardBefore = 0.0f;
    speakerHeld = 0.0f;
    for (Leg& leg : legs)
        leg.coilAmps = leg.coneAmps = leg.volts = 0.0f;
    sides = {};
    if (circuit == nullptr)
        return;
    supply = static_cast<float>(circuit->parts.supplyVolts);
    slope = static_cast<float>(-circuit->inverterGain * circuit->powerGain * 2.0);
    for (int pass = 0; pass < 8; ++pass)
        sides = at(0.0f, sides).sides;
    before = sides;
}

// Everything from the pair's grids to the speaker, with the capacitors and the supply as they stand.
PowerSection::Step PowerSection::at(float difference, PowerSolved::Sides from) const noexcept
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
    step.sides = c.pair(b, a, supply, seenOhms, static_cast<float>(c.turns) * speakerHeld, from);
    step.speaker = (step.sides.amps - step.sides.otherAmps) * perAmp + speakerHeld;
    step.grid = b;
    step.otherGrid = a;
    return step;
}

float PowerSection::process(float volts) noexcept
{
    // The feedback's voltage is on the pair's other grid and under the tail, so the capacitor in the grid's
    // lead and its leak work on the difference: what comes in less what comes back.
    const auto back = static_cast<float>(circuit->parts.feedback) * inputShare;
    volts = (volts - inputCharge) * inputShare;
    // The speaker's voltage comes back at once, so what the pair sees depends on what comes out. Two
    // looks find it: one where the last sample left off, one where that and the local slope point.
    speakerHeld = 0.0f;
    for (int i = 0; i < remembering; ++i)
        speakerHeld -= legs[static_cast<std::size_t>(i)].carried() / legs[static_cast<std::size_t>(i)].perVolt;
    // Both start from where the last two samples point.
    const float expected = 2.0f * heard - heardBefore;
    const float first = volts - back * expected;
    const Step one = at(first, {2.0f * sides.amps - before.amps, 2.0f * sides.otherAmps - before.otherAmps,
                                2.0f * sides.across - before.across});
    const float guess = (one.speaker + slope * back * expected) / (1.0f + slope * back);
    const float second = volts - back * guess;
    const float moved = (guess - one.speaker) / perAmp;
    const Step two =
        at(second,
           {one.sides.amps + 0.5f * moved, one.sides.otherAmps - 0.5f * moved, one.sides.across + seenOhms * moved});
    if (std::abs(second - first) > 1.0e-3f)
        slope = std::clamp((two.speaker - one.speaker) / (second - first), 0.0f, 1.0e4f);
    heardBefore = heard;
    heard = (two.speaker + slope * back * guess) / (1.0f + slope * back);

    before = sides;
    sides = two.sides;
    inputCharge += (second * perLeak + circuit->inverterGridAmps.at(second)) * perInput;
    const float through = static_cast<float>(circuit->turns) * (sides.amps - sides.otherAmps);
    for (int i = 0; i < remembering; ++i)
        legs[static_cast<std::size_t>(i)].settle(through);
    charge += two.charging * perCharge;
    chargeOther += two.chargingOther * perCharge;
    const auto& p = circuit->parts;
    const float drawn = circuit->drawn(two.grid, two.otherGrid, supply, two.sides);
    supply += (openVolts - static_cast<float>(p.supplyOhms) * drawn - supply) * perSupply;
    return heard;
}

} // namespace openrig::dsp
