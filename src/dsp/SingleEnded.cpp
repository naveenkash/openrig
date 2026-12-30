#include "dsp/SingleEnded.h"

#include "dsp/PowerSolve.h"
#include "dsp/Triode.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace openrig::dsp {

using solve::between;
using solve::rootBetween;

SingleEndedSolved::SingleEndedSolved(const SingleEndedParts& p) : parts(p)
{
    // What comes back through the feedback resistor lands on the cathode resistor, which is the same as that
    // share of it taken off the grid with the two resistors side by side under the cathode.
    const bool fedBack = p.feedbackOhms > 0.0;
    back = fedBack ? p.driverCathodeOhms / (p.driverCathodeOhms + p.feedbackOhms) : 0.0;
    const double under = fedBack ? p.driverCathodeOhms * (1.0 - back) : p.driverCathodeOhms;
    const TriodeStage driver({p.driver, p.driverSupplyVolts, p.driverPlateOhms, under, false, 0.0, p.driverSourceOhms});
    driverSwing = driver.swing;
    driverGain = driver.gain;
    driverOhms = driver.outputOhms;
    driverPlateVolts = driver.idlePlateVolts;
    driverCathodeVolts = driver.idleCathodeVolts;

    // The tube rests where its cathode resistor drops what its own current makes it.
    screenVolts = p.supplyVolts - p.screenDropVolts;
    const auto plateAt = [&](double cathode) {
        return rootBetween(0.0, p.supplyVolts, 40, [&](double at) {
            return at - (p.supplyVolts - cathode -
                         p.primaryWindingOhms * p.tube->amps(at, screenVolts - cathode, -cathode).plate);
        });
    };
    const auto restAt = [&](double cathode) { return p.tube->amps(plateAt(cathode), screenVolts - cathode, -cathode); };
    cathodeVolts = rootBetween(0.0, 0.5 * p.supplyVolts, 50, [&](double volts) {
        const Tube::Amps rest = restAt(volts);
        return volts - p.cathodeOhms * (rest.plate + rest.screen);
    });
    const Tube::Amps rest = restAt(cathodeVolts);
    plateAmps = rest.plate;
    screenAmps = rest.screen;
    turns = std::sqrt(p.primaryOhms / p.loadOhms);

    // The grid once it takes current, through the driver's plate and the leak side by side.
    const double through = driverOhms * p.leakOhms / (driverOhms + p.leakOhms);
    std::vector<std::array<double, 2>> rise(512);
    for (std::size_t i = 0; i < rise.size(); ++i)
    {
        const double grid =
            30.0 * static_cast<double>(i * i) / static_cast<double>((rise.size() - 1) * (rise.size() - 1));
        const double lost = through * p.tube->amps(0.2 * p.supplyVolts, screenVolts, grid).grid;
        rise[i] = {grid + lost, lost};
    }
    gridDrop.fill(0.0, rise.back()[0], 1024, between(rise, 1));

    const double screenRest = screenVolts - cathodeVolts;
    lowestScreen = static_cast<float>(0.3 * screenRest);
    perScreenVolt = static_cast<float>((screens - 1) / screenRest); // up to 1.3 of where it rests
    lowestGrid = static_cast<float>(-(1.3 * screenRest / p.tube->mu) * 1.6 - 5.0);
    perGridVolt = static_cast<float>(grids - 1) / (highestGrid - lowestGrid);
    sending.resize(screens * grids);
    taking.resize(screens * grids);
    for (std::size_t s = 0; s < screens; ++s)
        for (std::size_t g = 0; g < grids; ++g)
        {
            const double screen = lowestScreen + static_cast<double>(s) / perScreenVolt;
            const double grid = lowestGrid + static_cast<double>(g) / perGridVolt;
            sending[s * grids + g] = static_cast<float>(p.tube->sentAmps(screen, grid));
            taking[s * grids + g] = static_cast<float>(p.tube->screenAmps(screen, grid));
        }
    // The transformer's inductance can throw the plate well past the supply.
    perPlateVolt = static_cast<float>((plates - 1) / (3.0 * p.supplyVolts));
    shares.resize(plates);
    for (std::size_t i = 0; i < plates; ++i)
        shares[i] = static_cast<float>(p.tube->plateShare(static_cast<double>(i) / perPlateVolt));
}

float SingleEndedSolved::read(const std::vector<float>& table, float grid, float screen) const noexcept
{
    const float across = std::clamp((grid - lowestGrid) * perGridVolt, 0.0f, static_cast<float>(grids - 1) - 1.0e-3f);
    const float down =
        std::clamp((screen - lowestScreen) * perScreenVolt, 0.0f, static_cast<float>(screens - 1) - 1.0e-3f);
    const auto g = static_cast<std::size_t>(across), s = static_cast<std::size_t>(down);
    const float along = across - static_cast<float>(g), between = down - static_cast<float>(s);
    const float* row = table.data() + s * grids + g;
    const float upper = row[0] + (row[1] - row[0]) * along, lower = row[grids] + (row[grids + 1] - row[grids]) * along;
    return upper + (lower - upper) * between;
}

SingleEndedSolved::Share SingleEndedSolved::share(float plate) const noexcept
{
    if (plate <= 0.0f)
        return {0.0f, 0.0f};
    const float where = std::min(plate * perPlateVolt, static_cast<float>(plates - 1) - 1.0e-3f);
    const auto i = static_cast<std::size_t>(where);
    const float step = shares[i + 1] - shares[i];
    return {shares[i] + step * (where - static_cast<float>(i)), step * perPlateVolt};
}

void SingleEnded::prepare(std::shared_ptr<const SingleEndedSolved> made, double sampleRate)
{
    circuit = std::move(made);
    const SingleEndedParts& p = circuit->parts;
    perCharge = static_cast<float>(1.0 / (sampleRate * p.couplingFarads));
    perSupply = static_cast<float>(1.0 - std::exp(-1.0 / (sampleRate * p.supplyOhms * p.reservoirFarads)));
    perCathodeOhm = static_cast<float>(1.0 / p.cathodeOhms);
    perCathode = static_cast<float>(1.0 / (sampleRate * p.cathodeFarads));
    perScreen = static_cast<float>(1.0 - std::exp(-1.0 / (sampleRate * p.screenFeedOhms * p.screenFarads)));
    leakShare = static_cast<float>(p.leakOhms / (p.leakOhms + circuit->driverOhms));
    speaker.prepare(p.speaker, p.loadOhms, sampleRate);
    secondaryOhms = static_cast<float>(speaker.ohms() + p.secondaryWindingOhms);
    // The inductance as the resistor it looks like for one sample (the trapezoidal rule).
    coilPerVolt = static_cast<float>(0.5 / (sampleRate * p.primaryHenries));
    loadPerVolt = coilPerVolt + static_cast<float>(1.0 / (circuit->turns * circuit->turns)) / secondaryOhms;
    reset();
}

void SingleEnded::reset() noexcept
{
    charge = cathodeRise = screenLost = heard = heardBefore = acrossBefore = speakerHeld = 0.0f;
    speaker.reset();
    if (circuit == nullptr)
        return;
    supply = static_cast<float>(circuit->parts.supplyVolts);
    coilAmps = static_cast<float>(circuit->plateAmps);
    // At rest all of the plate's current is in the inductance, with nothing across it.
    for (int pass = 0; pass < 8; ++pass)
        coilAmps = at(0.0f, coilAmps).amps;
    amps = ampsBefore = coilAmps;
    const Step rest = at(0.0f, coilAmps);
    restScreenAmps = circuit->screenTakes(rest.grid, rest.screen);
    restDrawn = rest.amps + restScreenAmps;
    openVolts = supply + static_cast<float>(circuit->parts.supplyOhms) * restDrawn;
    constexpr float nudge = 0.01f;
    slope = (at(nudge, coilAmps).speaker - at(-nudge, coilAmps).speaker) / (2.0f * nudge);
}

// Everything from the driver's grid to the speaker, with the capacitors and the supply as they stand.
SingleEnded::Step SingleEnded::at(float drive, float from) const noexcept
{
    const SingleEndedSolved& c = *circuit;
    const float cathode = static_cast<float>(c.cathodeVolts) + cathodeRise;
    const float swing = c.driverSwing.at(drive) - charge;
    const float open = swing * leakShare - cathode;
    const float lost = open > 0.0f ? c.gridDrop.at(open) : 0.0f;
    Step step{};
    step.grid = open - lost;
    step.charging = (swing - cathode - step.grid) / static_cast<float>(c.driverOhms);
    step.screen = supply - static_cast<float>(c.parts.screenDropVolts) - screenLost - cathode;
    const float sending = c.sent(step.grid, step.screen);
    // What hangs on the plate takes `held` amps with nothing across the primary and `loadPerVolt` more for
    // each volt, so the plate's voltage falls in a straight line with its current.
    const auto turns = static_cast<float>(c.turns);
    const float held = coilAmps + coilPerVolt * acrossBefore - speakerHeld / (turns * secondaryOhms);
    const float ohms = static_cast<float>(c.parts.primaryWindingOhms) + 1.0f / loadPerVolt;
    const float unloaded = supply + held / loadPerVolt - cathode;
    // The plate cannot fall below the cathode, which bounds the current. Under that bound the share it takes
    // grows more slowly the higher it stands, so a step from too much current always lands on too much
    // again, nearer: once on the bound's side these close in without overshooting.
    const float most = std::max(0.0f, unloaded / ohms);
    float plate = std::min(from, most);
    for (int i = 0; i < 6; ++i)
    {
        const SingleEndedSolved::Share share = c.share(unloaded - ohms * plate);
        plate -= (plate - sending * share.taken) / (1.0f + sending * ohms * share.slope);
        plate = std::clamp(plate, 0.0f, most);
    }
    step.amps = plate;
    step.across = (plate - held) / loadPerVolt;
    step.through = (step.across / turns - speakerHeld) / secondaryOhms;
    // More on the driver's grid is less through the tube: heard the way round that makes what comes back
    // work against what went in.
    step.speaker = -(step.through * static_cast<float>(speaker.ohms()) + speakerHeld);
    return step;
}

float SingleEnded::process(float volts) noexcept
{
    const auto back = static_cast<float>(circuit->back);
    speakerHeld = speaker.held();
    // The speaker's voltage comes back at once, so what the driver sees depends on what comes out. Two
    // looks find it: one where the last sample left off, one where that and the local slope point.
    const float expected = 2.0f * heard - heardBefore;
    const float first = volts - back * expected;
    const Step one = at(first, 2.0f * amps - ampsBefore);
    const float guess = (one.speaker + slope * back * expected) / (1.0f + slope * back);
    const float second = volts - back * guess;
    const Step two = at(second, one.amps);
    if (std::abs(second - first) > 1.0e-3f)
        slope = std::clamp((two.speaker - one.speaker) / (second - first), 0.0f, 1.0e4f);
    heardBefore = heard;
    heard = (two.speaker + slope * back * guess) / (1.0f + slope * back);

    ampsBefore = amps;
    amps = two.amps;
    coilAmps += coilPerVolt * (acrossBefore + two.across);
    acrossBefore = two.across;
    speaker.settle(two.through);
    charge += two.charging * perCharge;
    const auto& p = circuit->parts;
    const float byScreen = circuit->screenTakes(two.grid, two.screen);
    const float drawn = two.amps + byScreen;
    supply += (openVolts - static_cast<float>(p.supplyOhms) * drawn - supply) * perSupply;
    // The cathode's capacitor takes what the tube passes beyond what its resistor does.
    cathodeRise += (drawn - restDrawn - cathodeRise * perCathodeOhm) * perCathode;
    screenLost += (static_cast<float>(p.screenFeedOhms) * (byScreen - restScreenAmps) - screenLost) * perScreen;
    return heard;
}

} // namespace openrig::dsp
