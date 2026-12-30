#pragma once

#include "dsp/Network.h"

namespace openrig::dsp {

// One volume between two tubes, where the capacitors on it are small enough to shape the sound: the tube
// before it feeds the top of the pot through a capacitor, the wiper is on the next grid, and a second
// capacitor goes from the wiper to the pot's foot, beside the grid's own.
struct OneVolumeParts
{
    double sourceOhms = 0.0; // the tube that feeds it
    double feedFarads = 0.0;
    double potOhms = 1.0e6;
    double footFarads = 0.0; // from the wiper to the foot of the pot
    double gridFarads = 0.0; // what the grid on the wiper looks like to them
};

// Wires it, so the network gives the voltage on the wiper for the tube's voltage. `volume`: how far the pot
// is turned up, 0..1.
void wire(Network& network, const OneVolumeParts& parts, double volume, double sampleRate) noexcept;

// How much of the tube's voltage the wiper has at one pitch.
double passes(const OneVolumeParts& parts, double volume, double hz) noexcept;

} // namespace openrig::dsp
