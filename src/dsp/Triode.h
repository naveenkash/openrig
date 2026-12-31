#pragma once

#include "dsp/Curve.h"
#include "dsp/Tube.h"

#include <compare>

namespace openrig::dsp {

// One common-cathode stage as its drawing gives it.
struct TriodeStageParts
{
    const Tube* tube = nullptr;
    double supplyVolts = 0.0; // at the top of the plate resistor
    double plateOhms = 0.0;
    double cathodeOhms = 0.0;
    bool bypassed = true;    // a capacitor across the cathode resistor holds the cathode still
    double loadOhms = 0.0;   // what hangs on the plate past its coupling capacitor; 0 for nothing
    double sourceOhms = 0.0; // what the grid is fed through
    // Where the plate goes straight to the grid of the tube's other half, which follows it: the resistor
    // under that half's cathode. The load then hangs on that cathode, and the swing is the cathode's.
    double followerOhms = 0.0;
    // Where the tube's other half hangs on the same plate and cathode resistors with its grid at ground (the
    // socket nobody is plugged into): it takes its own share of the current, and loads the plate.
    bool twin = false;

    auto operator<=>(const TriodeStageParts&) const = default;
};

// What such a stage does to a voltage, with nothing in it that remembers: its coupling capacitor is
// taken as charged to the idle plate voltage and a bypassed cathode as held at its idle voltage.
struct TriodeStage
{
    explicit TriodeStage(const TriodeStageParts& parts);

    // The plate's swing about its idle voltage, for a swing at the far end of the source resistance.
    // A stage turns the signal over.
    Curve swing;
    double idlePlateVolts = 0.0, idleCathodeVolts = 0.0, idleFollowerVolts = 0.0;
    double gain = 0.0;       // of a small signal at idle: negative, since it inverts
    double outputOhms = 0.0; // what the plate, or the follower's cathode, looks like to the next part of the circuit
};

// A stage at rest as a small signal sees it from its plate: the tube's own resistance, how many volts there
// one on its grid counts for, and the resistors on its plate and under its cathode. Where the capacitor under
// the cathode is too small to hold it still at every pitch, the cathode's resistor and capacitor stand in a
// row with the tube's resistance, as (mu + 1) times the resistor with the capacitor that much smaller across.
struct StageAtRest
{
    double tubeOhms = 0.0, mu = 0.0, plateOhms = 0.0, cathodeOhms = 0.0;
    // From what the stage gives with nothing hung on the plate and the cathode held still.
    static StageAtRest from(const TriodeStageParts& parts, double openGain, double outputOhms) noexcept
    {
        const double own = outputOhms * parts.plateOhms / (parts.plateOhms - outputOhms);
        return {own, (openGain < 0.0 ? -openGain : openGain) * (own + parts.plateOhms) / parts.plateOhms,
                parts.plateOhms, parts.cathodeOhms};
    }
};

// What hangs on a plate at a guitar's pitches, the tube's own resistance with it: a resistance with a capacitor
// across it, and beside them a resistor in a row with a second one that has a capacitor across it.
struct PlateLoad
{
    double ohms = 0.0, farads = 0.0, rowOhms = 0.0, acrossOhms = 0.0, acrossFarads = 0.0;
};

// A grid as what feeds it sees it. The capacitance from grid to plate passes a current that goes by the plate's
// swing, which is many times the grid's and falls behind it where the plate's load has capacitors in it: to
// the grid that looks like more capacitance and, where the plate lags, like a resistor as well.
struct GridLooks
{
    double farads = 0.0;      // from grid to cathode and from grid to plate, as they are
    double plateFarads = 0.0; // from grid to plate
    double perVolt = 0.0;     // the plate's amps for a volt on the grid
    PlateLoad plate{};
};

} // namespace openrig::dsp
