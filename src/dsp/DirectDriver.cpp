#include "dsp/DirectDriver.h"

#include "dsp/PowerSection.h"
#include "dsp/PowerSolve.h"

#include <algorithm>
#include <cmath>

namespace openrig::dsp {

namespace {

constexpr double least = 1.0e-3; // ohms: a pot at its end stop

// The cathode's resistor, the pot beside it and the feedback's resistor, as a steady current sees them: the
// speaker's winding is at ground and the wiper's capacitor passes nothing.
double steadyCathodeOhms(const PowerParts& p) noexcept
{
    return 1.0 / (1.0 / p.driverCathodeOhms + 1.0 / p.drivePotOhms + 1.0 / p.feedbackOhms);
}

} // namespace

double directRestPlate(const PowerParts& p) noexcept
{
    const Tube& t = *p.driver;
    const double under = steadyCathodeOhms(p);
    double plate = 0.0;
    // The higher the cathode is taken to be, the less the tube passes: one crossing.
    solve::rootBetween(0.0, 10.0, 48, [&](double cathode) {
        // The grid's own trickle runs down its leak.
        const double grid = solve::rootBetween(-5.0, 0.0, 48, [&](double volts) {
            return volts + p.driverLeakOhms * t.gridAmps(volts - cathode);
        });
        const double amps = solve::rootBetween(0.0, p.driverSupplyVolts / p.driverPlateOhms, 48, [&](double i) {
            return i - t.plateAmps(p.driverSupplyVolts - p.driverPlateOhms * i - cathode, grid - cathode);
        });
        plate = p.driverSupplyVolts - p.driverPlateOhms * amps;
        return cathode - under * (amps + t.gridAmps(grid - cathode));
    });
    return plate;
}

void TriodeTable::fill(const Tube& tube, double highestPlate)
{
    plateSteps = static_cast<float>((plates - 1) / highestPlate);
    table.resize(grids * plates);
    gridTable.resize(grids);
    for (std::size_t g = 0; g < grids; ++g)
    {
        const double volts = lowestGrid + static_cast<double>(g) / gridSteps;
        gridTable[g] = static_cast<float>(tube.gridAmps(volts));
        for (std::size_t p = 0; p < plates; ++p)
            table[p * grids + g] = static_cast<float>(tube.plateAmps(static_cast<double>(p) / plateSteps, volts));
    }
}

void DirectDriver::prepare(const PowerParts& p, const TriodeTable& table, const Curve& splitterAmps,
                           double sampleRate) noexcept
{
    tube = &table;
    splitter = &splitterAmps;
    rate = sampleRate;
    supply = static_cast<float>(p.driverSupplyVolts);
    leak = p.driverLeakOhms;
    lead = p.driverLeadOhms;
    perFeedbackOhm = static_cast<float>(1.0 / p.feedbackOhms);
    pot = p.drivePotOhms;
    wiperSiemens = 2.0 * p.driveFarads * rate;
    restCathodeOhms = static_cast<float>(steadyCathodeOhms(p));
    under = 1.0 / p.driverCathodeOhms + 1.0 / p.feedbackOhms;
    plateSiemens = static_cast<float>(2.0 * p.driverPlateFarads * rate);
    plateOhms = static_cast<float>(1.0 / (1.0 / p.driverPlateOhms + plateSiemens));
    plateResistor = static_cast<float>(p.driverPlateOhms);
    acrossSiemens = static_cast<float>(2.0 * p.driverGridFarads * rate);
    setLead(p.inputFarads, 0.0);
    setDrive(0.5);
    reset();
}

void DirectDriver::setLead(double farads, double sourceOhms) noexcept
{
    leadSiemens = static_cast<float>(2.0 * farads * rate);
    const double seen = sourceOhms + lead + 1.0 / leadSiemens;
    perLeadSeen = static_cast<float>(1.0 / seen);
    gridOhms = static_cast<float>(seen * leak / (seen + leak));
    gridShare = static_cast<float>(leak / (seen + leak));
    // The far plate's swing is given with this lead and leak hung on it; the capacitor works on what that
    // plate would swing with nothing on it, behind its own resistance.
    opened = static_cast<float>((lead + leak + sourceOhms) / (lead + leak));
}

void DirectDriver::setDrive(double share) noexcept
{
    const double above = std::max(least, pot * (1.0 - std::clamp(share, 0.0, 1.0))),
                 below = std::max(least, pot * std::clamp(share, 0.0, 1.0));
    // The wiper stands at this share of the cathode's volts and of what its capacitor carries over through
    // the pot's upper part; the pot's branch takes so many amps for a volt on the cathode.
    const double onWiper = 1.0 / below + wiperSiemens, share0 = 1.0 / (1.0 + above * onWiper);
    wiperShare = static_cast<float>(share0);
    upper = static_cast<float>(above);
    wiperRests = static_cast<float>(below / (above + below));
    cathodeOhms = static_cast<float>(1.0 / (under + onWiper * share0));
    if (resting) // the wiper's capacitor stands where the pot now puts it
        wiperVolts = rest.cathode * wiperRests;
}

void DirectDriver::reset() noexcept
{
    if (tube == nullptr)
        return;
    // Where it rests: nothing through any capacitor. The splitter's grid takes what it does at rest, which
    // its curve counts as none, so the plate's own rest is found with it.
    rest = {-1.0f, 0.5f * supply, 0.0f};
    restPlate = 0.5f * supply;
    for (int pass = 0; pass < 60; ++pass)
    {
        rest = solve(0.0f, static_cast<float>(leak), 0.0f, restCathodeOhms, supply, plateResistor, 0.0f, 0.0f, rest);
        restPlate = rest.plate + rest.cathode;
    }
    found = rest;
    leadVolts = -(rest.grid + rest.cathode);
    wiperVolts = rest.cathode * wiperRests;
    plateVolts = supply - restPlate;
    acrossVolts = rest.plate - rest.grid;
    leadAmps = wiperAmps = plateAmps = acrossAmps = 0.0f;
    resting = true;
}

// The tube between three nodes, each a voltage behind a resistance: the grid's lead, what is under the
// cathode, and the plate's resistor with the splitter's grid on it. Newton's steps on the grid's and the
// plate's volts against the cathode, from where they were.
DirectDriver::Found
DirectDriver::solve(float gridVolts, float gridFed, float cathodeVolts, float cathodeFed, float plateVoltsFed,
                    float plateFed, float across, float carried, Found f) const noexcept
{
    constexpr float nudge = 0.25f;
    for (int pass = 0; pass < 12; ++pass)
    {
        const TriodeTable::Read t = tube->at(f.grid, f.plate), g = tube->gridAt(f.grid);
        const float cathode = cathodeVolts + cathodeFed * (t.amps + g.amps), plate = f.plate + cathode;
        const float taken = splitter->at(plate - restPlate),
                    takenRise = (splitter->at(plate - restPlate + nudge) - taken) / nudge;
        // The tube's own capacitor brings some of the plate's current round to the grid.
        const float round = across * (f.plate - f.grid) - carried;
        const float offGrid = f.grid + cathode - gridVolts + gridFed * (g.amps - round),
                    offPlate = plate - plateVoltsFed + plateFed * (t.amps + taken + round);
        const float liftByGrid = cathodeFed * (t.perGridVolt + g.perGridVolt),
                    liftByPlate = cathodeFed * t.perPlateVolt, onPlate = 1.0f + plateFed * takenRise;
        const float a = 1.0f + liftByGrid + gridFed * (g.perGridVolt + across), b = liftByPlate - gridFed * across,
                    c = liftByGrid * onPlate + plateFed * (t.perGridVolt - across),
                    d = onPlate + liftByPlate * onPlate + plateFed * (t.perPlateVolt + across);
        const float per = 1.0f / (a * d - b * c);
        const float byGrid = std::clamp(-(offGrid * d - b * offPlate) * per, -0.5f, 0.5f),
                    byPlate = std::clamp(-(a * offPlate - c * offGrid) * per, -40.0f, 40.0f);
        f.grid += byGrid;
        f.plate += byPlate;
        // Where it is headed, by the slopes just read: a step this small leaves its own square behind.
        f.cathode = cathode + liftByGrid * byGrid + liftByPlate * byPlate;
        if (std::abs(byGrid) < 5.0e-5f && std::abs(byPlate) < 5.0e-3f)
            break;
    }
    return f;
}

float DirectDriver::look(float leadIn, float speaker) noexcept
{
    // Each capacitor is a resistor for one sample, with what it carries over as a voltage in series.
    asked = leadIn * opened - (leadVolts + leadAmps / leadSiemens);
    const float carried = wiperSiemens * wiperVolts + wiperAmps;
    found = solve(asked * gridShare, gridOhms, cathodeOhms * (speaker * perFeedbackOhm + carried * wiperShare),
                  cathodeOhms, supply - plateOhms * (plateSiemens * plateVolts + plateAmps), plateOhms, acrossSiemens,
                  acrossSiemens * acrossVolts + acrossAmps, found);
    return found.plate + found.cathode - restPlate;
}

void DirectDriver::keep() noexcept
{
    resting = false;
    const float through = (asked - (found.grid + found.cathode)) * perLeadSeen;
    leadVolts += (through + leadAmps) / leadSiemens;
    leadAmps = through;
    const float carried = wiperSiemens * wiperVolts + wiperAmps;
    const float wiper = wiperShare * (found.cathode + upper * carried);
    wiperAmps = wiperSiemens * wiper - carried;
    wiperVolts = wiper;
    const float across = supply - (found.plate + found.cathode), had = plateSiemens * plateVolts + plateAmps;
    plateAmps = plateSiemens * across - had;
    plateVolts = across;
    const float between = found.plate - found.grid;
    acrossAmps = acrossSiemens * (between - acrossVolts) - acrossAmps;
    acrossVolts = between;
}

} // namespace openrig::dsp
