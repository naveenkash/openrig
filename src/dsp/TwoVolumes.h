#pragma once

#include "dsp/Network.h"

#include <array>

namespace openrig::dsp {

// Two volume pots that meet at one grid, as an old two-channel amp has them: each fed from its tube through a
// capacitor, each wiper through a mixing resistor to the grid they share.
struct TwoVolumesParts
{
    struct Side
    {
        double sourceOhms = 0.0;   // the tube that feeds it
        double feedFarads = 0.0;   // from that tube to the top of the pot
        double brightFarads = 0.0; // across the pot's upper part, where there is one
        double mixerFarads = 0.0;  // across its mixing resistor, where there is one
    };
    std::array<Side, 2> side{};
    double potOhms = 1.0e6, mixerOhms = 0.0;
    double gridFarads = 0.0; // what the grid they meet at looks like to them
};

// Wires them, so the network gives the voltage on that grid for the two tubes' voltages. `first` and
// `second`: how much of each pot is under its wiper, 0..1.
void wire(Network& network, const TwoVolumesParts& parts, double first, double second, double sampleRate) noexcept;

} // namespace openrig::dsp
