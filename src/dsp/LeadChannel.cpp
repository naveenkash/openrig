#include "dsp/LeadChannel.h"

#include "dsp/PowerSolve.h"

#include <cmath>
#include <map>
#include <mutex>

namespace openrig::dsp {

namespace {

using solve::rootBetween;

std::mutex guard;
std::map<LeadChannelParts, std::shared_ptr<const LeadChannelSolved>> known;

constexpr double least = 1.0e-3;  // ohms: a pot at its end stop is shut, to a player's ears
constexpr double mostAmps = 0.05; // far more than the resistor in front of the clipper can bring
constexpr int points = 4096;

} // namespace

std::shared_ptr<const LeadChannelSolved> solved(const LeadChannelParts& parts)
{
    const std::lock_guard lock(guard);
    auto& found = known[parts];
    if (found == nullptr)
        found = std::make_shared<const LeadChannelSolved>(parts);
    return found;
}

LeadChannelSolved::LeadChannelSolved(const LeadChannelParts& p) : parts(p)
{
    // One lamp and the diodes after it carry the same current: their volts add.
    const auto across = [&](double amps, int diodes) { return p.lamp->volts(amps) + diodes * p.diode->volts(amps); };
    clip.fill(-across(mostAmps, p.diodesDown), across(mostAmps, p.diodesUp), points, [&](double volts) {
        const int diodes = volts >= 0.0 ? p.diodesUp : p.diodesDown;
        const double amps =
            rootBetween(0.0, mostAmps, 60, [&](double i) { return across(i, diodes) - std::abs(volts); });
        return std::copysign(amps, volts);
    });
    // The second pair has only its own slope's worth of volts across it before it takes all there is.
    const double most = p.diode->slopeVolts * std::log(mostAmps / p.diode->saturationAmps);
    clamp.fill(-most, most, points, [&](double volts) { return p.diode->pairAmps(volts); });

    // The stage by its grid's own volts: its plate, and from the plate's current where its cathode stands.
    const TriodeStage stage(p.valve);
    const double load = p.valve.loadOhms, ohms = p.valve.plateOhms * load / (p.valve.plateOhms + load),
                 supply = (p.valve.supplyVolts * load + stage.idlePlateVolts * p.valve.plateOhms) /
                          (p.valve.plateOhms + load);
    const Tube& tube = *p.valve.tube;
    grid.fill(-(2.0 * p.valve.supplyVolts / tube.mu + 6.0), stage.idleCathodeVolts + 6.0, points, [&](double volts) {
        const double swing = stage.swing.at(static_cast<float>(volts)),
                     plateAmps = (supply - stage.idlePlateVolts - swing) / ohms;
        const double cathode = p.valve.bypassed ? stage.idleCathodeVolts : rootBetween(0.0, 100.0, 60, [&](double k) {
            return k - (plateAmps + tube.gridAmps(volts - k)) * p.valve.cathodeOhms;
        });
        return tube.gridAmps(volts - cathode) + (volts - swing) / p.feedbackOhms;
    });
    plate = stage.swing;
    plate.scale(static_cast<float>(p.passes));
    gain = stage.gain;
    gridFarads = p.gridCathodeFarads + p.gridPlateFarads * (1.0 - gain);
}

void LeadChannel::prepare(std::shared_ptr<const LeadChannelSolved> solvedCircuit, double sampleRate) noexcept
{
    circuit = std::move(solvedCircuit);
    rate = sampleRate;
    reset();
}

void LeadChannel::reset() noexcept
{
    held.fill(0.0);
    volts.fill(0.0);
}

void LeadChannel::set(const StageAtRest& front, double volume) noexcept
{
    const LeadChannelParts& p = circuit->parts;
    const double up = std::clamp(volume, 0.0, 1.0), image = front.mu + 1.0;
    step = {2.0 * rate * p.cathodeFarads / image,
            2.0 * rate * p.plateFarads,
            2.0 * rate * p.leadFarads,
            2.0 * rate * p.clipFarads,
            2.0 * rate * circuit->gridFarads,
            2.0 * rate * p.clampFarads};
    // Every part between two points, or from one to ground, as what it passes for a volt.
    std::array<std::array<double, count>, count> wired{};
    const auto join = [&](int a, int b, double siemens) {
        wired[static_cast<std::size_t>(a)][static_cast<std::size_t>(a)] += siemens;
        if (b < 0)
            return;
        wired[static_cast<std::size_t>(b)][static_cast<std::size_t>(b)] += siemens;
        wired[static_cast<std::size_t>(a)][static_cast<std::size_t>(b)] -= siemens;
        wired[static_cast<std::size_t>(b)][static_cast<std::size_t>(a)] -= siemens;
    };
    constexpr int ground = -1;
    perSource = 1.0 / front.tubeOhms;
    join(inside, ground, perSource);
    join(inside, plate, 1.0 / (image * front.cathodeOhms) + step[cathodeCap]);
    join(plate, ground, 1.0 / front.plateOhms + step[plateCap]);
    join(plate, lead, step[leadCap]);
    join(lead, ground, 1.0 / p.plateLoadOhms);
    join(lead, clip, 1.0 / p.feedOhms);
    join(clip, ground, step[clipCap]);
    join(clip, wiper, 1.0 / std::max(p.volumePotOhms * (1.0 - up), least));
    join(wiper, ground, 1.0 / std::max(p.volumePotOhms * up, least));
    join(wiper, grid, 1.0 / p.gridOhms);
    join(grid, ground, 1.0 / p.gridLeakOhms + step[gridCap]);
    join(grid, clamp, 1.0 / p.clampOhms);
    join(clamp, ground, step[clampCap]);
    fold(wired);

    // At rest each law is its slope, and the capacitor in the plate's lead passes all that matters.
    const double pastWiper = p.gridOhms + 1.0 / (1.0 / p.gridLeakOhms + circuit->grid.at(0.0).perVolt +
                                                 1.0 / (p.clampOhms + 1.0 / circuit->clamp.at(0.0).perVolt));
    const double pastClip =
        p.volumePotOhms * (1.0 - up) + 1.0 / (1.0 / std::max(p.volumePotOhms * up, least) + 1.0 / pastWiper);
    onFront = {.ohms = 1.0 / (1.0 / front.tubeOhms + 1.0 / front.plateOhms + 1.0 / p.plateLoadOhms),
               .farads = p.plateFarads,
               .rowOhms = p.feedOhms,
               .acrossOhms = 1.0 / (circuit->clip.at(0.0).perVolt + 1.0 / pastClip),
               .acrossFarads = p.clipFarads};
}

// The following points for what is pushed into them and what the points with laws stand at, and those three
// with the others folded in: Gauss-Jordan on the following points' own corner of the matrix, which is a passive
// network's and so has an inverse.
void LeadChannel::fold(const std::array<std::array<double, count>, count>& wired) noexcept
{
    std::array<Row, follow> m{}, inverse{};
    for (std::size_t r = 0; r < follow; ++r)
    {
        std::copy_n(wired[r].begin(), follow, m[r].begin());
        inverse[r][r] = 1.0;
    }
    for (std::size_t column = 0; column < follow; ++column)
    {
        const double scale = 1.0 / m[column][column];
        for (std::size_t k = 0; k < follow; ++k)
        {
            m[column][k] *= scale;
            inverse[column][k] *= scale;
        }
        for (std::size_t row = 0; row < follow; ++row)
        {
            const double times = m[row][column];
            if (row == column || times == 0.0)
                continue;
            for (std::size_t k = 0; k < follow; ++k)
            {
                m[row][k] -= times * m[column][k];
                inverse[row][k] -= times * inverse[column][k];
            }
        }
    }
    fromInto = inverse;
    std::array<std::array<double, laws>, laws> left{};
    for (std::size_t n = 0; n < laws; ++n)
    {
        for (std::size_t r = 0; r < follow; ++r)
        {
            fromLaw[r][n] = intoLaw[n][r] = 0.0;
            for (std::size_t k = 0; k < follow; ++k)
            {
                fromLaw[r][n] -= inverse[r][k] * wired[k][follow + n];
                intoLaw[n][r] -= wired[follow + n][k] * inverse[k][r];
            }
        }
    }
    for (std::size_t n = 0; n < laws; ++n)
        for (std::size_t o = 0; o < laws; ++o)
        {
            left[n][o] = wired[follow + n][follow + o];
            for (std::size_t r = 0; r < follow; ++r)
                left[n][o] += wired[follow + n][r] * fromLaw[r][o];
        }
    clipSelf = left[0][0];
    clipGrid = left[0][1];
    gridSelf = left[1][1];
    gridClamp = left[1][2];
    clampSelf = left[2][2];
}

float LeadChannel::process(float in) noexcept
{
    // What each capacitor remembers comes in as a current beside it.
    const Row into{in * perSource + held[cathodeCap], held[plateCap] + held[leadCap] - held[cathodeCap], -held[leadCap],
                   0.0};
    std::array<double, laws> want{held[clipCap], held[gridCap], held[clampCap]};
    for (std::size_t n = 0; n < laws; ++n)
        for (std::size_t r = 0; r < follow - 1; ++r) // nothing is pushed into the wiper
            want[n] += intoLaw[n][r] * into[r];
    double clipAt = volts[0], gridAt = volts[1], clampAt = volts[2];
    for (int i = 0; i < 40; ++i)
    {
        const Law::At a = circuit->clip.at(clipAt), b = circuit->grid.at(gridAt), c = circuit->clamp.at(clampAt);
        const double shortClip = clipSelf * clipAt + clipGrid * gridAt - want[0] + a.amps,
                     shortGrid = clipGrid * clipAt + gridSelf * gridAt + gridClamp * clampAt - want[1] + b.amps,
                     shortClamp = gridClamp * gridAt + clampSelf * clampAt - want[2] + c.amps;
        // Each end point only meets the grid's, so the three are solved from the middle out.
        const double clipAll = clipSelf + a.perVolt, clampAll = clampSelf + c.perVolt;
        const double gridAll = gridSelf + b.perVolt - clipGrid * clipGrid / clipAll - gridClamp * gridClamp / clampAll;
        const double gridBy =
            (-shortGrid + clipGrid * shortClip / clipAll + gridClamp * shortClamp / clampAll) / gridAll;
        // A diode's current runs away from a step taken whole: no step is longer than its law can follow.
        const double moveGrid = std::clamp(gridBy, -1.0, 1.0),
                     moveClip = std::clamp((-shortClip - clipGrid * gridBy) / clipAll, -0.25, 0.25),
                     moveClamp = std::clamp((-shortClamp - gridClamp * gridBy) / clampAll, -0.1, 0.1);
        clipAt += moveClip;
        gridAt += moveGrid;
        clampAt += moveClamp;
        if (std::abs(moveClip) + std::abs(moveGrid) + std::abs(moveClamp) < 1.0e-7)
            break;
    }
    volts = {clipAt, gridAt, clampAt};
    Row at{};
    for (std::size_t r = 0; r < follow - 1; ++r) // the wiper holds no capacitor
    {
        for (std::size_t k = 0; k < follow - 1; ++k)
            at[r] += fromInto[r][k] * into[k];
        for (std::size_t n = 0; n < laws; ++n)
            at[r] += fromLaw[r][n] * volts[n];
    }
    const std::array<double, caps> across{
        at[inside] - at[plate], at[plate], at[plate] - at[lead], clipAt, gridAt, clampAt};
    for (std::size_t c = 0; c < caps; ++c)
        held[c] = 2.0 * step[c] * across[c] - held[c];
    return circuit->plate.at(static_cast<float>(gridAt));
}

} // namespace openrig::dsp
