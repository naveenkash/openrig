#pragma once

#include "dsp/Curve.h"
#include "dsp/Tube.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace openrig::dsp {

struct PowerParts;

// A triode's plate current by its grid's and its plate's volts against its cathode, read from a table, with
// how fast it rises with each.
class TriodeTable
{
public:
    struct Read
    {
        float amps, perGridVolt, perPlateVolt;
    };
    void fill(const Tube& tube, double highestPlate);
    // Straight between two plate voltages, and a curve through four grid voltages: a straight line there would
    // give the tube one gain on each side of a table point, and a quiet note would hear which side it is on.
    Read at(float grid, float plate) const noexcept
    {
        const float across = std::clamp((grid - lowestGrid) * gridSteps, 1.0f, static_cast<float>(grids - 2) - 1.0e-3f),
                    up = std::clamp(plate * plateSteps, 0.0f, static_cast<float>(plates - 1) - 1.0e-3f);
        const auto g = static_cast<std::size_t>(across), p = static_cast<std::size_t>(up);
        const float t = across - static_cast<float>(g), alongPlate = up - static_cast<float>(p);
        const auto through = [t](const float* y) {
            const float c1 = 0.5f * (y[2] - y[0]), c2 = y[0] - 2.5f * y[1] + 2.0f * y[2] - 0.5f * y[3],
                        c3 = 0.5f * (y[3] - y[0]) + 1.5f * (y[1] - y[2]);
            return Read{((c3 * t + c2) * t + c1) * t + y[1], (3.0f * c3 * t + 2.0f * c2) * t + c1, 0.0f};
        };
        const float* low = &table[p * grids + g - 1];
        const Read a = through(low), b = through(low + grids);
        return {a.amps + (b.amps - a.amps) * alongPlate,
                (a.perGridVolt + (b.perGridVolt - a.perGridVolt) * alongPlate) * gridSteps,
                (b.amps - a.amps) * plateSteps};
    }
    // What the grid itself takes, and how fast that rises (`perPlateVolt` is nothing).
    Read gridAt(float volts) const noexcept
    {
        const float across =
            std::clamp((volts - lowestGrid) * gridSteps, 0.0f, static_cast<float>(grids - 1) - 1.0e-3f);
        const auto g = static_cast<std::size_t>(across);
        const float rise = gridTable[g + 1] - gridTable[g];
        return {gridTable[g] + rise * (across - static_cast<float>(g)), rise * gridSteps, 0.0f};
    }

private:
    static constexpr std::size_t grids = 1537, plates = 257;
    static constexpr float lowestGrid = -8.0f, gridSteps = 128.0f; // steps for a volt
    float plateSteps = 1.0f;
    std::vector<float> table, gridTable;
};

// Where such a stage's plate rests, by the tube's own law.
double directRestPlate(const PowerParts& parts) noexcept;

// The stage in front of a splitter where its plate is straight on the splitter's grid, with a capacitor
// across its plate resistor. The lead reaches its grid through a capacitor and a resistor, with a leak to
// ground; under its cathode are a resistor, a pot beside it with a capacitor from the wiper to ground, and the
// resistor the speaker's voltage comes back through. The tube stands between those three nodes, each of
// which is a voltage behind a resistance for one sample (the trapezoidal rule).
class DirectDriver
{
public:
    // The tube's table and the splitter's grid current (by its grid's volts beyond rest) are the solved
    // circuit's; they outlive this.
    void prepare(const PowerParts& parts, const TriodeTable& tube, const Curve& splitterAmps,
                 double sampleRate) noexcept;
    // The capacitor in the lead, and the resistance of the plate that feeds it.
    void setLead(double farads, double sourceOhms) noexcept;
    // How far the pot's wiper is from ground: at 1 the capacitor is on the cathode.
    void setDrive(double share) noexcept;
    void reset() noexcept;
    // The plate's volts beyond where it rests, with `lead` volts on the far plate (its swing as it stands with
    // this stage's lead and leak hung on it) and `speaker` volts coming back.
    float look(float lead, float speaker) noexcept;
    // The capacitors take what the last look found.
    void keep() noexcept;

private:
    struct Found
    {
        float grid, plate; // against the cathode
        float cathode;
    };
    // `across`: what the capacitor from grid to plate passes for a volt, and what it carries over.
    Found solve(float gridVolts, float gridFed, float cathodeVolts, float cathodeFed, float plateVoltsFed,
                float plateFed, float across, float carried, Found from) const noexcept;
    const TriodeTable* tube = nullptr;
    const Curve* splitter = nullptr;
    double rate = 0.0, leak = 0.0, lead = 0.0, pot = 0.0, under = 0.0, wiperSiemens = 0.0;
    float supply = 0.0f, plateResistor = 0.0f, perFeedbackOhm = 0.0f, restCathodeOhms = 0.0f;
    // For one sample: what the grid is fed through and the share of what is asked that it has with no
    // current of its own; the same for the cathode and the plate.
    float leadSiemens = 1.0f, perLeadSeen = 0.0f, gridOhms = 0.0f, gridShare = 0.0f, opened = 1.0f;
    float cathodeOhms = 0.0f, wiperShare = 0.0f, upper = 0.0f, wiperRests = 0.0f;
    float plateOhms = 0.0f, plateSiemens = 0.0f;
    float acrossSiemens = 0.0f, acrossVolts = 0.0f, acrossAmps = 0.0f; // the tube's own, from grid to plate
    // Each capacitor's volts and amps a sample ago.
    float leadVolts = 0.0f, leadAmps = 0.0f, wiperVolts = 0.0f, wiperAmps = 0.0f, plateVolts = 0.0f, plateAmps = 0.0f;
    Found rest{}, found{};
    float restPlate = 0.0f, asked = 0.0f;
    bool resting = true; // nothing has been through it since it was reset
};

} // namespace openrig::dsp
