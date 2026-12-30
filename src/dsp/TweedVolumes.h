#pragma once

#include "dsp/Network.h"

#include <array>

namespace openrig::dsp {

// Two volumes and one Tone as the small tweed amps have them, with no mixing resistors: each first tube feeds
// its pot's wiper through a capacitor, one end of each pot is at ground and the other ends meet on the next
// grid. The Tone pot's wiper is on that grid too, a small capacitor from the first volume's wiper on its top
// and a larger one to ground under it. Either volume loads the other, and the tone both.
struct TweedVolumesParts
{
    std::array<double, 2> sourceOhms{}; // the tube that feeds each
    double feedFarads = 0.0;            // from each tube to its pot's wiper
    double potOhms = 1.0e6, tonePotOhms = 1.0e6;
    double toneTopFarads = 0.0, toneFootFarads = 0.0;
    double gridFarads = 0.0; // what the grid they meet at looks like to them
};

// Wires them, so the network gives the voltage on that grid for the two tubes' voltages. `first`, `second`
// and `tone`: how far each pot is turned up, 0..1.
void wire(Network& network, const TweedVolumesParts& parts, double first, double second, double tone,
          double sampleRate) noexcept;

// One volume and a Tone, as the smallest tweed amp with a tone control has them: the first tube feeds the top
// of the volume pot through a capacitor, and the Tone pot's wiper is on that same point. One end of the Tone
// pot goes through a capacitor to ground, which takes treble away; the other goes through a small capacitor
// to the volume's wiper, which lets treble past the volume.
struct VolumeAndToneParts
{
    double sourceOhms = 0.0; // the tube that feeds it
    double feedFarads = 0.0;
    double potOhms = 1.0e6, tonePotOhms = 1.0e6;
    double cutFarads = 0.0, pastFarads = 0.0; // to ground, and past the volume
    double gridFarads = 0.0;                  // what the grid on the volume's wiper looks like to them
};

// Wires them, so the network gives the voltage on the volume's wiper for the tube's voltage.
void wire(Network& network, const VolumeAndToneParts& parts, double volume, double tone, double sampleRate) noexcept;

} // namespace openrig::dsp
