#pragma once

#include "dsp/Curve.h"
#include "dsp/Tube.h"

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

} // namespace openrig::dsp
