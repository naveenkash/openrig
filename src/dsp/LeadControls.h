#pragma once

#include "dsp/Network.h"
#include "dsp/Triode.h"

#include <compare>

namespace openrig::dsp {

// A gain pot between two tubes with a bright capacitor across its upper part: the plate in front feeds its top
// through a capacitor, and the wiper reaches the next grid through a resistor, with that grid's leak after it.
// The stage in front is solved with it, because the capacitor under its cathode is small enough to let the
// cathode move at a guitar's pitches, and how far depends on what the pot hangs on the plate.
struct GainPotParts
{
    double cathodeFarads = 0.0; // under the cathode in front
    double plateFarads = 0.0;   // from that plate to its cathode
    double feedFarads = 0.0;
    double potOhms = 0.0;
    double brightFarads = 0.0; // from the pot's top to its wiper
    double leadOhms = 0.0;     // from the wiper to the grid
    double leakOhms = 0.0;     // from the grid to ground

    auto operator<=>(const GainPotParts&) const = default;
};

// Hangs on `grid` what that grid looks like, using three nodes from `free` on. The current through the
// capacitance from grid to plate is that capacitance times how fast the plate moves; with the plate's swing
// written as its current into its load, the same current flows in a row of parts to ground whose values are the
// load's turned over: a capacitor for each of its resistors, a resistor for each of its capacitors.
void wireGrid(Network& network, int grid, int free, const GridLooks& looks) noexcept;

// A grid behind a resistor and nothing else: the network gives the grid's voltage for the lead's.
void wire(Network& network, double leadOhms, const GridLooks& grid, double sampleRate) noexcept;

// What the pot and all after it hang on the plate in front, for that stage's own grid.
PlateLoad plateLoad(const GainPotParts& parts, const StageAtRest& front, double gain) noexcept;

// Wires it, so the network gives the grid's voltage for what the grid in front asks of its plate, before that
// tube's own resistance (mu times the grid's swing, turned over). `gain`: how far the pot is turned up, 0..1.
void wire(Network& network, const GainPotParts& parts, const StageAtRest& front, double gain, const GridLooks& grid,
          double sampleRate) noexcept;

// Tone controls with a Bass pot in two halves on one shaft. The plate feeds the top of the first half through
// a large capacitor; that half's wiper is where the highs join it through a small one, and its foot stands on
// a resistor. From there a small capacitor leads to the top of the Treble pot and a resistor to where the lows
// gather. The lows reach the Treble pot's foot through a capacitor and a resistor in a row, and the Middle
// pot's wiper through a capacitor; the Middle pot's top hangs on the Treble pot's by a small capacitor. The
// Treble pot's foot has a capacitor to ground, and a resistor to the Bass pot's second half, which is all in
// at 10 and shorted at 0. The Master hangs on the Treble pot's wiper.
struct TandemToneParts
{
    double feedFarads = 0.0;                      // from the plate to the top of the Bass pot's first half
    double bassPotOhms = 0.0, bassFootOhms = 0.0; // each half; and under the first half's foot
    double pastFarads = 0.0;                      // from the plate straight to that half's wiper
    double linkOhms = 0.0;                        // from that wiper to where the lows gather
    double trebleFarads = 0.0, treblePotOhms = 0.0;
    double middleTopFarads = 0.0, middlePotOhms = 0.0, middleFarads = 0.0; // to its top, the pot, to its wiper
    double lowFarads = 0.0, lowOhms = 0.0;                                 // in a row to the Treble pot's foot
    double footFarads = 0.0, footOhms = 0.0; // from that foot to ground, and to the Bass pot's second half
    double masterPotOhms = 0.0;

    auto operator<=>(const TandemToneParts&) const = default;
};

// Where its knobs stand, each 0..1 of its pot's track, and what hangs on the Master's wiper.
struct TandemToneAt
{
    double bass, middle, treble, master;
    double leakOhms, gridFarads;
};

// Wires them, so the network gives the Master wiper's voltage for the plate's, fed through `sourceOhms`.
void wire(Network& network, const TandemToneParts& parts, double sourceOhms, const TandemToneAt& at,
          double sampleRate) noexcept;

} // namespace openrig::dsp
