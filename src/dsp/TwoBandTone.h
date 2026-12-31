#pragma once

#include "dsp/Network.h"

namespace openrig::dsp {

// Bass and Treble as two pots that each stand between a way up and a way down, and the volume they end on,
// as one British head has them. The plate's capacitor feeds a resistor to the top of the Bass pot, whose foot
// goes to ground through another; a capacitor lies across each part of that pot, and a resistor leads from
// its wiper to where the Treble pot's wiper and the volume's top meet. The Treble pot hangs between two small
// capacitors, one from the feed and one to ground. The volume has a capacitor from its top to its wiper, and
// the next grid on the wiper.
struct TwoBandToneParts
{
    double feedFarads = 0.0;                                             // from the plate
    double bassFeedOhms = 0.0;                                           // from there to the top of the Bass pot
    double bassPotOhms = 0.0, bassTopFarads = 0.0, bassFootFarads = 0.0; // the pot; top to wiper, wiper to foot
    double bassFootOhms = 0.0;                                           // from the pot's foot to ground
    double bassOutOhms = 0.0;                                            // from the Bass wiper to where the three meet
    double trebleTopFarads = 0.0;                                        // from the feed to the top of the Treble pot
    double treblePotOhms = 0.0;
    double trebleFootFarads = 0.0;                  // from the Treble pot's foot to ground
    double volumePotOhms = 0.0, volumeFarads = 0.0; // the volume, and the capacitor from its top to its wiper
    double gridFarads = 0.0;                        // what the grid on the wiper looks like to them
};

// Wires them, so the network gives the volume wiper's voltage for the plate's (its first input), fed through
// `sourceOhms`. `bass`, `treble`, `volume`: how far each wiper is up its pot, 0..1.
void wire(Network& network, const TwoBandToneParts& parts, double sourceOhms, double bass, double treble, double volume,
          double sampleRate) noexcept;

} // namespace openrig::dsp
