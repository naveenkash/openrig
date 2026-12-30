#pragma once

#include "dsp/Network.h"

#include <compare>

namespace openrig::dsp {

// Tone controls with two ways through, as one loud British amp has them. The treble goes by two small
// capacitors in a row to the top of the Treble pot. The lows go by a resistor to a pair of capacitors, one to
// ground and one to the top of the Bass pot, and come up from there through the Middle pot to the Treble
// pot's foot. Bass and Middle are each a pot with its wiper tied to its top; a resistor from the Treble
// pot's wiper leads to the top of the Master.
struct TwoPathToneParts
{
    double firstFarads = 0.0, trebleFarads = 0.0; // the two in a row: from the plates, then to the pot's top
    double betweenOhms = 0.0;                     // from where those two meet to the Treble pot's foot
    double treblePotOhms = 0.0;
    double footOhms = 0.0;                          // from the Treble pot's foot to the top of the Middle pot
    double middlePotOhms = 0.0, middleFarads = 0.0; // the pot, and the capacitor across all of it
    double bassFeedOhms = 0.0;                      // from the plates to the two bass capacitors
    double bassFarads = 0.0, bassShuntFarads = 0.0; // to the top of the Bass pot, and to ground
    double bassPotOhms = 0.0;
    double outOhms = 0.0; // from the Treble wiper to the top of the Master

    auto operator<=>(const TwoPathToneParts&) const = default;
};

// Wires them, so the network gives the Treble wiper's voltage for the plates' (its first input), fed through
// `sourceOhms`, with a Master pot of `masterOhms` on the end of it. `bass`, `middle`: how much of each pot is
// left in. `treble`: how far its wiper is up the pot.
void wire(Network& network, const TwoPathToneParts& parts, double sourceOhms, double masterOhms, double bass,
          double middle, double treble, double sampleRate) noexcept;

} // namespace openrig::dsp
