#include "dsp/PowerSection.h"

#include "dsp/PowerSolve.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <mutex>
#include <numbers>

namespace openrig::dsp {

using solve::between;
using solve::rootBetween;

namespace {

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

PowerSolved::PowerSolved(const PowerParts& p) : parts(p)
{
    if (p.cathodeOhms > 0.0)
        solveCathode();
    if (p.driver != nullptr)
        solveSplit();
    else
        solvePair();
    solveGridDrop();
    solvePowerTubes();
}

// Tubes that bias themselves rest where their cathodes' resistor drops what their own current makes it.
void PowerSolved::solveCathode()
{
    const PowerParts given = parts;
    cathodeVolts = rootBetween(0.0, 0.5 * given.supplyVolts, 50, [&](double volts) {
        const double supply = given.supplyVolts - volts;
        const double screen = rootBetween(0.0, supply, 40, [&](double at) {
            return at - (supply - given.screenDropVolts - given.screenOhms * given.tube->screenAmps(at, -volts));
        });
        // At rest each plate is under the supply by its half of the primary's copper alone.
        const double plate = rootBetween(0.0, supply, 40, [&](double at) {
            return at - (supply - (given.primaryWindingOhms / 2.0 * given.perSide + given.plateLeadOhms) *
                                      given.tube->amps(at, screen, -volts).plate);
        });
        const Tube::Amps each = given.tube->amps(plate, screen, -volts);
        return volts - given.cathodeOhms * 2.0 * given.perSide * (each.plate + each.screen);
    });
    parts.biasVolts = -cathodeVolts;
    parts.supplyVolts = given.supplyVolts - cathodeVolts;
}

// A power tube's grid, fed through everything between it and the plate that drives it, once it takes current.
void PowerSolved::solveGridDrop()
{
    const PowerParts& p = parts;
    const auto drop = [&](double from, Curve& curve) {
        // Every tube on a side draws through the plate and the leak; each has a stopper of its own.
        const double ohms = p.perSide * from * p.leakOhms / (from + p.leakOhms) + p.stopperOhms;
        std::vector<std::array<double, 2>> rise(512);
        for (std::size_t i = 0; i < rise.size(); ++i)
        {
            const double grid =
                30.0 * static_cast<double>(i * i) / static_cast<double>((rise.size() - 1) * (rise.size() - 1));
            const double lost = ohms * p.tube->amps(0.2 * p.supplyVolts, p.supplyVolts, grid).grid;
            rise[i] = {grid + lost, lost};
        }
        curve.fill(0.0, rise.back()[0], 1024, between(rise, 1));
        return ohms;
    };
    gridOhms = drop(plateOhms, gridDrop);
    gridOhmsOther = drop(otherPlateOhms, gridDropOther);
}

void PowerSolved::solvePowerTubes()
{
    const PowerParts& p = parts;
    turns = std::sqrt(p.primaryOhms / (4.0 * p.loadOhms));
    lowestGrid = static_cast<float>(5.2 * p.biasVolts);
    // Screens on the transformer's taps swing with the plates, so their tables reach that much further.
    tap = static_cast<float>(p.screenTap);
    const double finer = p.screenTap > 0.0 ? 0.05 : 0.1;
    supplies = static_cast<std::size_t>(std::lround((0.4 + 2.0 * p.screenTap) / finer)) + 1;
    supplyFrom = static_cast<float>((0.8 - p.screenTap) * p.supplyVolts);
    supplyStep = static_cast<float>(finer * p.supplyVolts);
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
                return volts - (supply - p.screenDropVolts - p.screenOhms * p.tube->screenAmps(volts, grid));
            });
            sent[s * steps + g] = static_cast<float>(p.perSide * p.tube->sentAmps(screen, grid));
            screens[s * steps + g] = static_cast<float>(p.perSide * p.tube->screenAmps(screen, grid));
        }
    // A side's tubes with their half of the primary's copper in series: the share y of what is sent that
    // gets through, where y = atan(x - c y), x the voltage across both and c the copper's drop at all of
    // what the most open grid sends, both in knee voltages.
    perKnee = static_cast<float>(1.0 / p.tube->kvb);
    const double copper = (p.primaryWindingOhms / 2.0 + p.plateLeadOhms / p.perSide) / p.tube->kvb;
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
            at = pair(static_cast<float>(grid), static_cast<float>(otherGrid), supply, supply, ohms, 0.0f, at);
        return at;
    };
    const auto bias = static_cast<float>(p.biasVolts);
    const Sides idle = settled(p.biasVolts, p.biasVolts);
    idleScreenAmps = screenAmps(bias, bias, supply);
    // With the screens on taps, a side's current already has their share of the winding in it.
    idleAmps = idle.amps + idle.otherAmps + (1.0 - p.screenTap) * idleScreenAmps;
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

PowerSolved::Reading PowerSolved::reading(const std::vector<float>& table, Place p) const noexcept
{
    const float* low = &table[p.at];
    const float* high = low + steps;
    const float a = low[0] + (low[1] - low[0]) * p.along, b = high[0] + (high[1] - high[0]) * p.along;
    return {a + (b - a) * p.alongSupply, (b - a) / supplyStep};
}

// What a side passes with `volts` left for its tubes and their copper together, and how fast that rises.
PowerSolved::Side PowerSolved::side(float sending, float volts) const noexcept
{
    if (volts < 0.0f || sending <= 0.0f)
        return {0.0f, 0.0f};
    const float over = volts * perKnee, room = 1.0f / (over + squeeze);
    const float across = over * room * static_cast<float>(squeezed - 1);
    const float down = std::min(sending * perSent, static_cast<float>(coppers - 1) - 1.0e-3f);
    const auto x = std::min(static_cast<std::size_t>(across), squeezed - 2), c = static_cast<std::size_t>(down);
    const float* row = &taken[c * squeezed + x];
    const float* next = row + squeezed;
    const float along = down - static_cast<float>(c);
    const float low = row[0] + (next[0] - row[0]) * along, high = row[1] + (next[1] - row[1]) * along;
    const float share = low + (high - low) * (across - static_cast<float>(x));
    return {sending * share,
            sending * (high - low) * static_cast<float>(squeezed - 1) * squeeze * room * room * perKnee};
}

// Each side's plate sits below the supply by its half of the primary's voltage, one side's up as the
// other's goes down, and the difference of their currents is what the load takes at that voltage. The more
// voltage, the less the first passes and the more the load wants, so there is one answer, found by
// Newton's steps from where it was a sample ago: usually one. A step that leaves the range the answer is
// known to be in goes to its middle, so it can't wander.
PowerSolved::Sides PowerSolved::pair(float grid, float otherGrid, float supply, float screensFrom, float ohms,
                                     float held, Sides from, int tries) const noexcept
{
    return tap > 0.0f ? meet<true>(grid, otherGrid, supply, screensFrom, ohms, held, from, tries)
                      : meet<false>(grid, otherGrid, supply, screensFrom, ohms, held, from, tries);
}

// The search itself, made twice over so that an amp with its screens on the supply does none of the taps' work.
template <bool tapped>
PowerSolved::Sides PowerSolved::meet(float grid, float otherGrid, float supply, float screensFrom, float ohms,
                                     float held, Sides from, int tries) const noexcept
{
    // Screens on the transformer's taps follow the plates: a side sends less as its plate falls, and what
    // its screens take goes through their share of the winding. Both are then read at every step.
    const float top = tapped ? screensFrom + tap * supply : screensFrom; // the most a screen can be fed from
    const float sends = read(sent, place(grid, top)), otherSends = read(sent, place(otherGrid, top));
    constexpr float most = 1.5708f; // of what is sent, the plate takes this share at the very most
    float low = held - ohms * otherSends * most, high = held + ohms * sends * most;
    if constexpr (tapped)
    {
        low -= ohms * tap * read(screens, place(otherGrid, top));
        high += ohms * tap * read(screens, place(grid, top));
    }
    Sides now{0.0f, 0.0f, std::clamp(from.across, low, high)};
    const float perOhm = 1.0f / ohms;
    for (int pass = 0; pass < tries; ++pass)
    {
        const float left = supply - now.across, otherLeft = supply + now.across;
        Side a{}, b{};
        if constexpr (tapped)
        {
            const Place here = place(grid, screensFrom - tap * now.across),
                        there = place(otherGrid, screensFrom + tap * now.across);
            const Reading one = reading(sent, here), other = reading(sent, there);
            a = side(one.amps, left);
            b = side(other.amps, otherLeft);
            if (one.amps > 0.0f)
                a.slope += tap * one.rise * a.amps / one.amps;
            if (other.amps > 0.0f)
                b.slope += tap * other.rise * b.amps / other.amps;
            a.amps += tap * read(screens, here);
            b.amps += tap * read(screens, there);
        }
        else
        {
            a = side(sends, left);
            b = side(otherSends, otherLeft);
        }
        const float off = (now.across - held) * perOhm - (a.amps - b.amps);
        // Right where a side shuts off it rises on one hand and is flat on the other: the answer's hand counts.
        if (left == 0.0f && off < 0.0f)
            a.slope = 0.0f;
        if (otherLeft == 0.0f && off > 0.0f)
            b.slope = 0.0f;
        (off > 0.0f ? high : low) = now.across;
        float step = -off / (perOhm + a.slope + b.slope);
        // Each step leaves about its own square over the knee's voltage: under a millivolt at the speaker.
        const bool there = std::abs(step) < 0.1f;
        if (!there)
        {
            // A side is flat either side of where it shuts off and steep just inside, so a step across
            // that point stops on it and looks again.
            float next = now.across + step;
            const float nearer = step > 0.0f ? -supply : supply; // the first such point on the way
            if ((now.across - nearer) * (next - nearer) < 0.0f)
                next = nearer;
            else if ((now.across + nearer) * (next + nearer) < 0.0f)
                next = -nearer;
            if (!(next > low && next < high))
                next = 0.5f * (low + high);
            step = next - now.across;
        }
        now = {a.amps - a.slope * step, b.amps + b.slope * step, now.across + step};
        if (there)
            break;
    }
    return now;
}

float PowerSolved::screenAmps(float grid, float otherGrid, float screensFrom, float across) const noexcept
{
    return read(screens, place(grid, screensFrom - tap * across)) +
           read(screens, place(otherGrid, screensFrom + tap * across));
}

void PowerSection::prepare(std::shared_ptr<const PowerSolved> made, double sampleRate)
{
    circuit = std::move(made);
    const PowerParts& p = circuit->parts;
    perCharge = static_cast<float>(1.0 / (sampleRate * p.couplingFarads));
    // The reservoir settles towards what the supply gives at the current being drawn.
    perSupply = static_cast<float>(1.0 - std::exp(-1.0 / (sampleRate * p.supplyOhms * p.reservoirFarads)));
    openVolts = static_cast<float>(p.supplyVolts + p.supplyOhms * circuit->idleAmps);
    perCathodeOhm = p.cathodeOhms > 0.0 ? static_cast<float>(1.0 / p.cathodeOhms) : 0.0f;
    perCathode = p.cathodeFarads > 0.0 ? static_cast<float>(1.0 / (sampleRate * p.cathodeFarads)) : 0.0f;
    perScreen = p.screenFeedOhms > 0.0
                    ? static_cast<float>(1.0 - std::exp(-1.0 / (sampleRate * p.screenFeedOhms * p.screenFarads)))
                    : 0.0f;
    leakShare = static_cast<float>(p.leakOhms / (p.leakOhms + circuit->plateOhms));
    leakShareOther = static_cast<float>(p.leakOhms / (p.leakOhms + circuit->otherPlateOhms));
    perPlates = plateGives = otherPlateGives = 0.0f;
    if (p.platesFarads > 0.0)
    {
        // Each plate, with its grid leak on it, gives way to the capacitor's current by its own resistance.
        const double one = circuit->plateOhms * leakShare, other = circuit->otherPlateOhms * leakShareOther;
        perPlates = static_cast<float>(1.0 - std::exp(-1.0 / (sampleRate * p.platesFarads * (one + other))));
        plateGives = static_cast<float>(circuit->plateOhms / (one + other));
        otherPlateGives = static_cast<float>(circuit->otherPlateOhms / (one + other));
    }
    speaker.prepare(p.speaker, p.loadOhms, sampleRate);
    const double ohms = speaker.ohms();
    perSplit =
        p.driver != nullptr && p.inputFarads > 0.0 ? static_cast<float>(1.0 / (sampleRate * p.inputFarads)) : 0.0f;
    if (p.inputFarads > 0.0 && p.driver == nullptr)
    {
        inputShare = static_cast<float>(circuit->leakSeenOhms / (circuit->leakSeenOhms + p.inverterSourceOhms));
        perInput = static_cast<float>(1.0 / (sampleRate * p.inputFarads));
        perLeak = static_cast<float>(1.0 / circuit->leakSeenOhms);
        // The leak looks bigger than it is to a signal, because the tail it returns to follows the grid. A
        // steady charge is another matter: the other grid's leak returns to the same point, so the two grids
        // stand apart by the grid's current through the leak itself.
        const double together = p.otherGridFarads * p.inverterLeakOhms;
        perSteady = together > 0.0 ? static_cast<float>(1.0 - std::exp(-1.0 / (sampleRate * together))) : 0.0f;
        steadyLeak = together > 0.0 ? static_cast<float>(1.0 / p.inverterLeakOhms - 1.0 / circuit->leakSeenOhms) : 0.0f;
    }
    else
    {
        inputShare = 1.0f;
        perInput = perLeak = perSteady = steadyLeak = 0.0f;
    }
    rate = sampleRate;
    setPresence(0.0);
    seenOhms = static_cast<float>(circuit->turns * circuit->turns * (ohms + p.secondaryWindingOhms));
    perAmp = static_cast<float>(circuit->turns * ohms);
    reset();
}

void PowerSection::setPresence(double share) noexcept
{
    const PowerParts& p = circuit->parts;
    backShare = static_cast<float>(p.feedback);
    inputGain = inputShare;
    perFoot = lagPerSpeakerVolt = lagPerGridVolt = 0.0f;
    if (p.tailFootOhms <= 0.0)
        return;
    // The resistor under the tail in two parts, the capacitor across the lower one. What comes back at once
    // is what the upper part alone would give; the rest follows as the capacitor charges.
    // A pot in series with the capacitor leaves, once the capacitor passes everything, the resistor with
    // what is left of the pot beside it.
    const double pot = p.presencePotOhms * (1.0 - std::clamp(share, 0.0, 1.0));
    const bool inSeries = p.presencePotOhms > 0.0;
    const double upper = inSeries ? p.tailFootOhms * pot / (p.tailFootOhms + pot)
                                  : p.tailFootOhms * (1.0 - std::clamp(share, 0.0, 1.0)),
                 lower = p.tailFootOhms - upper;
    const auto beside = [&](double ohms) { return ohms * p.feedbackOhms / (ohms + p.feedbackOhms); };
    const bool held = lower * p.presenceFarads > 0.0;
    const double inTime = beside(p.tailFootOhms), atOnce = held ? beside(upper) : inTime;
    // The tail's own current lifts that resistor too, by as much as a resistor from the grid to it would.
    inputGain = static_cast<float>(inputShare / (1.0 + inputShare * atOnce / circuit->tailSeenOhms));
    backShare = static_cast<float>(p.feedbackTurns * atOnce / p.feedbackOhms);
    if (!held)
        return;
    const double seconds =
        inSeries ? p.presenceFarads * (pot + inTime)
                 : lower * p.presenceFarads * (upper + p.feedbackOhms) / (p.tailFootOhms + p.feedbackOhms);
    perFoot = static_cast<float>(1.0 - std::exp(-1.0 / (rate * seconds)));
    lagPerSpeakerVolt = static_cast<float>(p.feedbackTurns * (inTime - atOnce) / p.feedbackOhms);
    lagPerGridVolt = static_cast<float>((inTime - atOnce) / circuit->tailSeenOhms);
}

void PowerSection::reset() noexcept
{
    charge = chargeOther = inputCharge = steadyGrid = heard = heardBefore = 0.0f;
    speakerHeld = 0.0f;
    speaker.reset();
    sides = {};
    if (circuit == nullptr)
        return;
    supply = static_cast<float>(circuit->parts.supplyVolts);
    screenLost = cathodeRise = biasMoved = splitCharge = footLag = plateCharge = 0.0f;
    slope = static_cast<float>(-circuit->inverterGain * circuit->powerGain * 2.0);
    for (int pass = 0; pass < 8; ++pass)
        sides = at(0.0f, sides, PowerSolved::passes).sides;
    before = sides;
}

// Everything from the pair's grids to the speaker, with the capacitors and the supply as they stand.
PowerSection::Step PowerSection::at(float difference, PowerSolved::Sides from, int tries) const noexcept
{
    const PowerSolved& c = *circuit;
    const float bias = static_cast<float>(c.parts.biasVolts) + biasMoved - cathodeRise;
    const auto stopper = static_cast<float>(c.parts.stopperOhms);
    // One power tube's grid, and the current into its coupling capacitor.
    const auto grid = [&](float swing, float held, float share, float sourceOhms, const Curve& drop, double through,
                          float& charging) {
        const float open = bias + (swing - held) * share;
        const float lost = open > 0.0f ? drop.at(open) : 0.0f;
        const float amps = lost / static_cast<float>(through), junction = open - lost + amps * stopper;
        charging = (bias + swing - held - junction) / sourceOhms;
        return open - lost;
    };
    Step step{};
    step.into = c.parts.driver != nullptr ? c.driverSwing.at(difference) - splitCharge : difference;
    float plate = c.inverterPlate.at(step.into), otherPlate = c.inverterOtherPlate.at(step.into);
    // A capacitor from plate to plate holds them back from where they are headed by what it has yet to
    // charge by, once this sample's charging is done; each plate gives way by its own resistance.
    if (perPlates > 0.0f)
    {
        step.betweenPlates =
            charge + (plate - charge) * leakShare - chargeOther - (otherPlate - chargeOther) * leakShareOther;
        const float behind = (step.betweenPlates - plateCharge) * (1.0f - perPlates);
        plate -= behind * plateGives;
        otherPlate += behind * otherPlateGives;
    }
    const float a =
        grid(plate, charge, leakShare, static_cast<float>(c.plateOhms), c.gridDrop, c.gridOhms, step.charging);
    const float b = grid(otherPlate, chargeOther, leakShareOther, static_cast<float>(c.otherPlateOhms), c.gridDropOther,
                         c.gridOhmsOther, step.chargingOther);
    // The entering side turns the signal over, so its tube pulls the speaker the other way.
    const float over = supply - cathodeRise; // what the tubes have across them: their cathodes ride up
    step.sides =
        c.pair(b, a, over, over - screenLost, seenOhms, static_cast<float>(c.turns) * speakerHeld, from, tries);
    step.speaker = (step.sides.amps - step.sides.otherAmps) * perAmp + speakerHeld;
    step.grid = b;
    step.otherGrid = a;
    return step;
}

float PowerSection::process(float volts) noexcept
{
    // The feedback's voltage is on the pair's other grid and under the tail, so the capacitor in the grid's
    // lead and its leak work on the difference: what comes in less what comes back.
    const float back = backShare * inputGain;
    volts = (volts - inputCharge - footLag) * inputGain;
    // The speaker's voltage comes back at once, so what the pair sees depends on what comes out. Two
    // looks find it: one where the last sample left off, one where that and the local slope point.
    speakerHeld = speaker.held();
    // Both start from where the last two samples point.
    const float expected = 2.0f * heard - heardBefore;
    const float first = volts - back * expected;
    const Step one = at(first,
                        {2.0f * sides.amps - before.amps, 2.0f * sides.otherAmps - before.otherAmps,
                         2.0f * sides.across - before.across},
                        1);
    const float guess = (one.speaker + slope * back * expected) / (1.0f + slope * back);
    const float second = volts - back * guess;
    const float moved = (guess - one.speaker) / perAmp;
    const Step two =
        at(second,
           {one.sides.amps + 0.5f * moved, one.sides.otherAmps - 0.5f * moved, one.sides.across + seenOhms * moved},
           PowerSolved::passes);
    if (std::abs(second - first) > 1.0e-3f)
        slope = std::clamp((two.speaker - one.speaker) / (second - first), 0.0f, 1.0e4f);
    heardBefore = heard;
    heard = (two.speaker + slope * back * guess) / (1.0f + slope * back);

    before = sides;
    sides = two.sides;
    inputCharge += (second * perLeak + steadyGrid * steadyLeak + circuit->inverterGridAmps.at(second)) * perInput;
    steadyGrid += (second - steadyGrid) * perSteady;
    footLag += (lagPerSpeakerVolt * heard + lagPerGridVolt * second - footLag) * perFoot;
    if (perSplit > 0.0f)
        splitCharge += circuit->inverterGridAmps.at(two.into) * perSplit;
    const float through = static_cast<float>(circuit->turns) * (sides.amps - sides.otherAmps);
    speaker.settle(through);
    plateCharge += (two.betweenPlates - plateCharge) * perPlates;
    charge += two.charging * perCharge;
    chargeOther += two.chargingOther * perCharge;
    const auto& p = circuit->parts;
    const float byScreens =
        circuit->screenAmps(two.grid, two.otherGrid, supply - cathodeRise - screenLost, two.sides.across);
    // With the screens on taps, the sides' currents already have their share of the winding in them.
    const float drawn = two.sides.amps + two.sides.otherAmps + (1.0f - circuit->tap) * byScreens;
    supply += (openVolts - static_cast<float>(p.supplyOhms) * drawn - supply) * perSupply;
    // The cathodes' capacitor takes what the tubes pass beyond what its resistor does.
    cathodeRise += (drawn - static_cast<float>(circuit->idleAmps) - cathodeRise * perCathodeOhm) * perCathode;
    screenLost += (static_cast<float>(p.screenFeedOhms) * (byScreens - static_cast<float>(circuit->idleScreenAmps)) -
                   screenLost) *
                  perScreen;
    return heard;
}

} // namespace openrig::dsp
