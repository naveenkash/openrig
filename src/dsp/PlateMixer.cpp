#include "dsp/PlateMixer.h"

#include "dsp/PowerSolve.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

namespace openrig::dsp {

using solve::rootBetween;

namespace {

// The plates' resistor as the tubes see it: so many ohms to so many volts.
struct Fed
{
    double volts, ohms;
};

// A triode on a resistor of its own: where its cathode stands with its plate and grid at these voltages.
// The higher the cathode, the less the tube passes: one crossing.
double cathodeOn(const Tube& t, double ohms, double plate, double grid) noexcept
{
    return rootBetween(0.0, std::max({plate, grid, 0.0}) + 1.0, 28,
                       [&](double k) { return k - ohms * t.cathodeAmps(plate - k, grid - k); });
}

struct Rest
{
    double plate, cathode, otherCathode;
};

// The pair with its grids at these voltages. `heldAt` is the first cathode where its capacitor holds it,
// or negative where it follows its own current.
Rest settle(const PlateMixerParts& p, Fed fed, double grid, double otherGrid, double heldAt) noexcept
{
    const Tube& t = *p.tube;
    Rest found{};
    // The lower the plates, the less both triodes pass and the more the resistor brings.
    found.plate = rootBetween(0.0, fed.volts, 40, [&](double plate) {
        found.cathode = heldAt >= 0.0 ? heldAt : cathodeOn(t, p.cathodeOhms, plate, grid);
        found.otherCathode = cathodeOn(t, p.otherCathodeOhms, plate, otherGrid);
        return t.plateAmps(plate - found.cathode, grid - found.cathode) +
               t.plateAmps(plate - found.otherCathode, otherGrid - found.otherCathode) - (fed.volts - plate) / fed.ohms;
    });
    return found;
}

std::mutex guard;
std::map<PlateMixerParts, std::shared_ptr<const PlateMixerSolved>> known;

} // namespace

std::shared_ptr<const PlateMixerSolved> solved(const PlateMixerParts& parts)
{
    const std::lock_guard lock(guard);
    auto& found = known[parts];
    if (found == nullptr)
        found = std::make_shared<const PlateMixerSolved>(parts);
    return found;
}

PlateMixerSolved::PlateMixerSolved(const PlateMixerParts& p) : parts(p)
{
    const Tube& t = *p.tube;
    const Fed plain{p.supplyVolts, p.plateOhms};
    const Rest rest = settle(p, plain, 0.0, 0.0, -1.0);
    idlePlateVolts = rest.plate;
    cathodeVolts = rest.cathode;
    otherCathodeVolts = rest.otherCathode;

    constexpr double small = 1.0e-3;
    const auto slope = [&](Fed fed, double first, double second, double heldAt) {
        return (settle(p, fed, first * small, second * small, heldAt).plate -
                settle(p, fed, -first * small, -second * small, heldAt).plate) /
               (2.0 * small);
    };
    gain = slope(plain, 1.0, 0.0, cathodeVolts);
    otherGain = slope(plain, 0.0, 1.0, cathodeVolts);
    // A volt more on the resistor's top moves the plates by r / (r + the resistor), r being the tubes' own.
    const double moved = settle(p, {p.supplyVolts + 1.0, p.plateOhms}, 0.0, 0.0, cathodeVolts).plate - rest.plate;
    const double tubes = p.plateOhms * moved / std::max(1.0e-9, 1.0 - moved);
    outputOhms = tubes * p.plateOhms / (tubes + p.plateOhms);
    // A tube's current goes by its grid and a share of its plate, both counted from its cathode.
    liftCounts = 1.0 + 1.0 / t.mu;

    // For a signal the load sits beside the resistor, past a capacitor charged to where the plates rest.
    const bool loaded = p.loadOhms > 0.0;
    const Fed fed = loaded ? Fed{(p.supplyVolts * p.loadOhms + rest.plate * p.plateOhms) / (p.plateOhms + p.loadOhms),
                                 p.plateOhms * p.loadOhms / (p.plateOhms + p.loadOhms)}
                           : plain;
    recovers = loaded ? (p.loadOhms + outputOhms) / p.loadOhms : 1.0;

    // Each triode's current by its grid and the plates' voltage, then the plates where the two currents and
    // the resistor's agree. A grid can't get far above its cathode, nor does going further below cut-off matter.
    const double low = -(p.supplyVolts / t.mu + 6.0), high = p.supplyVolts / p.plateOhms * p.otherCathodeOhms + 6.0;
    constexpr std::size_t levels = 97;
    const double perLevel = (levels - 1) / fed.volts;
    std::vector<double> first(steps * levels), second(steps * levels), under(steps * levels), through(steps * levels);
    for (std::size_t g = 0; g < steps; ++g)
        for (std::size_t v = 0; v < levels; ++v)
        {
            const double grid = low + (high - low) * static_cast<double>(g) / (steps - 1),
                         plate = static_cast<double>(v) / perLevel;
            const double k = cathodeOn(t, p.otherCathodeOhms, plate, grid);
            first[g * levels + v] = t.plateAmps(plate - cathodeVolts, grid - cathodeVolts);
            through[g * levels + v] = t.cathodeAmps(plate - cathodeVolts, grid - cathodeVolts);
            second[g * levels + v] = t.plateAmps(plate - k, grid - k);
            under[g * levels + v] = k;
        }
    const auto read = [&](const std::vector<double>& table, std::size_t g, double plate) {
        const double place = std::clamp(plate * perLevel, 0.0, static_cast<double>(levels - 1) - 1.0e-9);
        const auto v = static_cast<std::size_t>(place);
        const double* row = &table[g * levels + v];
        return row[0] + (row[1] - row[0]) * (place - static_cast<double>(v));
    };
    plates.resize(steps * steps);
    cathodes.resize(steps * steps);
    firstAmps.resize(steps * steps);
    for (std::size_t a = 0; a < steps; ++a)
        for (std::size_t b = 0; b < steps; ++b)
        {
            const double plate = rootBetween(0.0, fed.volts, 30, [&](double at) {
                return read(first, a, at) + read(second, b, at) - (fed.volts - at) / fed.ohms;
            });
            plates[a * steps + b] = static_cast<float>(plate - rest.plate);
            cathodes[a * steps + b] = static_cast<float>(read(under, b, plate));
            firstAmps[a * steps + b] = static_cast<float>(read(through, a, plate) - rest.cathode / p.cathodeOhms);
        }
    lowest = low;
    perVolt = (steps - 1) / (high - low);
    const Out silent = at(0.0f, 0.0f); // silence in is exact silence out
    plateAtRest = silent.plate;
    ampsAtRest = silent.amps;

    taken.fill(-2.0, 8.0, 4096, [&](double above) { return t.gridAmps(above); });
    rise.fill(-2.0, 8.0, 4096,
              [&](double above) { return (t.gridAmps(above + 1.0e-4) - t.gridAmps(above - 1.0e-4)) / 2.0e-4; });
    takenLevel = static_cast<float>(t.gridAmps(0.0));
    riseLevel = static_cast<float>((t.gridAmps(1.0e-4) - t.gridAmps(-1.0e-4)) / 2.0e-4);
}

PlateMixerSolved::Out PlateMixerSolved::at(float grid, float otherGrid) const noexcept
{
    // A quiet note is millionths of the volts the table starts below: its place is worked out in doubles.
    const double last = static_cast<double>(steps - 1) - 1.0e-3;
    const double down = std::clamp((static_cast<double>(grid) - lowest) * perVolt, 0.0, last),
                 across = std::clamp((static_cast<double>(otherGrid) - lowest) * perVolt, 0.0, last);
    const auto a = static_cast<std::size_t>(down), b = static_cast<std::size_t>(across);
    const auto alongA = static_cast<float>(down - static_cast<double>(a)),
               alongB = static_cast<float>(across - static_cast<double>(b));
    const auto read = [&](const std::vector<float>& table) {
        const float* row = &table[a * steps + b];
        const float* next = row + steps;
        const float near = row[0] + (row[1] - row[0]) * alongB, far = next[0] + (next[1] - next[0]) * alongB;
        return std::pair{near + (far - near) * alongA, (far - near) * static_cast<float>(perVolt)};
    };
    const auto [amps, perGridVolt] = read(firstAmps);
    const auto [plate, platePerVolt] = read(plates);
    return {plate - plateAtRest, read(cathodes).first, amps - ampsAtRest, perGridVolt, platePerVolt};
}

void PlateMixer::prepare(std::shared_ptr<const PlateMixerSolved> made, double sourceOhms, double sampleRate)
{
    circuit = std::move(made);
    fedThrough = sourceOhms;
    rate = sampleRate;
    liftCounts = static_cast<float>(circuit->liftCounts);
    perFarad = static_cast<float>(1.0 / (sampleRate * circuit->parts.cathodeFarads));
    perCathodeOhm = static_cast<float>(1.0 / circuit->parts.cathodeOhms);
    recovers = static_cast<float>(circuit->recovers);
    held = static_cast<float>(circuit->cathodeVolts);
    setVolumes(0.0, 0.0);
    reset();
}

void PlateMixer::setVolumes(double first, double second) noexcept
{
    const PlateMixerParts& p = circuit->parts;
    const double under[2] = {std::clamp(first, 0.0, 1.0), std::clamp(second, 0.0, 1.0)};
    for (std::size_t s = 0; s < 2; ++s)
    {
        // The first tube, its capacitor and the pot's upper part in a row; the lower part to ground.
        const double above = fedThrough + p.potOhms * (1.0 - under[s]), below = p.potOhms * under[s];
        sides[s].share = static_cast<float>(below / (above + below));
        sides[s].seenOhms = static_cast<float>(above * below / (above + below));
        sides[s].perSeries = static_cast<float>(1.0 / above);
        sides[s].perAmp = static_cast<float>(1.0 / (rate * p.feedFarads[s]));
    }
}

void PlateMixer::reset() noexcept
{
    for (auto& side : sides)
        side.charge = side.grid = 0.0f;
    lift = charging = 0.0f;
    lifted = circuit != nullptr ? static_cast<float>(circuit->otherCathodeVolts) : 0.0f;
}

// One grid: where the wiper would stand with nothing on it, then where the grid holds it once it takes
// current, and what that leaves to charge the capacitor.
float PlateMixer::settle(Side& side, float volts, float cathode) noexcept
{
    const float open = (volts - side.charge) * side.share;
    float grid = open;
    // Within a volt of its cathode a grid starts to take current, through whatever the pot leaves in the way.
    if (open - cathode > -1.0f && side.seenOhms > 0.0f)
    {
        // The current only ever bends upwards, so a step from either side lands on or above the answer and
        // closes in from there: usually one, from where the grid stood a sample ago.
        grid = std::min(open, side.grid);
        for (int pass = 0; pass < 5; ++pass)
        {
            const float above = grid - cathode;
            const float step = (grid + side.seenOhms * circuit->gridAmps(above) - open) /
                               (1.0f + side.seenOhms * std::max(0.0f, circuit->gridRise(above)));
            grid -= step;
            if (std::abs(step) < 1.0e-4f)
                break;
        }
    }
    side.grid = grid;
    side.charge += (volts - side.charge - grid) * side.perSeries * side.perAmp;
    return grid;
}

float PlateMixer::process(float first, float second) noexcept
{
    const float grid = settle(sides[0], first, held + lift), otherGrid = settle(sides[1], second, lifted);
    const PlateMixerSolved::Out out = circuit->at(grid - lift * liftCounts, otherGrid);
    lifted = out.otherCathode;
    // The first cathode's capacitor takes what the tube passes beyond what its resistor carries away: the
    // mean of that a sample ago and now. The tube passes less as the cathode rises, which is counted in the
    // step, and the plates are moved on by what the step does to them.
    const float eases = std::max(0.0f, out.ampsRise) * liftCounts + perCathodeOhm;
    const float now = out.amps - lift * perCathodeOhm;
    const float step = 0.5f * perFarad * (charging + now) / (1.0f + 0.5f * perFarad * eases);
    lift += step;
    charging = now - eases * step;
    return (out.plate - out.plateRise * liftCounts * step) * recovers;
}

} // namespace openrig::dsp
