#pragma once

#include "dsp/Curve.h"
#include "dsp/Tube.h"

#include <compare>
#include <memory>
#include <vector>

namespace openrig::dsp {

// The back half of a push-pull amp as its drawing gives it: a long-tailed pair that splits the signal,
// a capacitor from each of its plates to a power tube's grid, the power tubes into the two halves of the
// output transformer, a share of the speaker's voltage fed back to the pair, and the supply they draw on.
struct PowerParts
{
    const Tube* inverter = nullptr;
    double inverterSupplyVolts = 0.0;
    double inverterPlateOhms = 0.0, inverterOtherPlateOhms = 0.0; // the side the signal enters, then the other
    double inverterCathodeOhms = 0.0, tailOhms = 0.0;
    double inverterSourceOhms = 0.0; // what its grid is fed through

    double couplingFarads = 0.0, leakOhms = 0.0, stopperOhms = 0.0;
    double biasVolts = 0.0; // on the power tubes' grids, negative

    const Tube* tube = nullptr;
    int perSide = 1;
    double supplyVolts = 0.0, screenOhms = 0.0;
    double primaryOhms = 0.0;                                    // the load, plate to plate
    double primaryWindingOhms = 0.0, secondaryWindingOhms = 0.0; // the copper's own resistance
    double loadOhms = 8.0;

    double feedback = 0.0; // the share of the speaker's voltage on the pair's other grid

    double supplyOhms = 0.0; // volts the supply loses for each amp more it gives
    double reservoirFarads = 0.0;

    auto operator<=>(const PowerParts&) const = default;
};

// What that circuit does, worked out once from its parts, off the audio thread.
struct PowerSolved
{
    explicit PowerSolved(const PowerParts& parts);

    PowerParts parts;
    // The pair's two plates with nothing hung on them, for a swing at the far end of its source resistance.
    Curve inverterPlate, inverterOtherPlate;
    double inverterCathodeVolts = 0.0, inverterGain = 0.0; // at rest; of the entering side, as it drives the power tube
    double plateOhms = 0.0, otherPlateOhms = 0.0;          // what each plate looks like to what hangs on it
    Curve gridDrop;                                        // volts a power tube's grid loses once it takes current
    double gridOhms = 0.0;                                 // through which it takes it

    // The speaker's volts and the amps drawn from the supply, by half the difference of the two grids'
    // voltages, their mean, and the supply's voltage.
    struct Out
    {
        float volts, amps;
    };
    Out pair(float half, float mean, float supply) const noexcept;
    double idleAmps = 0.0;  // drawn at rest
    double powerGain = 0.0; // speaker volts for a volt between the grids, at rest

private:
    void solvePair();
    void solveGridDrop();
    void solvePowerTubes();
    static constexpr int halves = 129, means = 13, supplies = 3;
    std::vector<Out> table;
    float halfStep = 1.0f, meanFrom = 0.0f, meanStep = 1.0f, supplyFrom = 0.0f, supplyStep = 1.0f;
};

std::shared_ptr<const PowerSolved> solved(const PowerParts& parts);

// One channel of sound through it: what remembers is each coupling capacitor's charge and the supply.
class PowerSection
{
public:
    void prepare(std::shared_ptr<const PowerSolved> circuit, double sampleRate);
    void reset() noexcept;
    // Volts at the pair's grid in, volts across the speaker out.
    float process(float volts) noexcept;
    float supplyVolts() const noexcept { return supply; }

private:
    struct Step
    {
        float speaker, drawn, charging, chargingOther;
    };
    Step at(float difference) const noexcept;

    std::shared_ptr<const PowerSolved> circuit;
    float charge = 0.0f, chargeOther = 0.0f; // volts on each coupling capacitor beyond what it rests at
    float supply = 0.0f, heard = 0.0f, slope = 0.0f, rest = 0.0f;
    float perCharge = 0.0f, perSupply = 0.0f, openVolts = 0.0f;
    float leakShare = 0.0f, leakShareOther = 0.0f;
};

} // namespace openrig::dsp
