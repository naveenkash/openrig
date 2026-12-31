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

// One volume and a Tone as a small British combo has them: the tube's plate feeds the top of the volume pot
// through one capacitor and the top of the Tone pot through another. The Tone pot's wiper is at ground and its
// foot goes through a resistor to the volume's top: turned down it takes the treble off the plate, turned up
// it takes the bass off the volume.
struct GroundedToneParts
{
    double sourceOhms = 0.0; // the tube that feeds it
    double feedFarads = 0.0; // from the plate to the volume's top
    double potOhms = 1.0e6, tonePotOhms = 1.0e6;
    double toneFarads = 0.0; // from the plate to the Tone pot's top
    double linkOhms = 0.0;   // from the Tone pot's foot to the volume's top
    double gridFarads = 0.0; // what the grid past the volume's wiper looks like to them
    // The wiper leads to a phase inverter's grid through a capacitor, with the grid's leak after it: those two,
    // the leak as a signal sees it. What takes the voltage from here has both in it already, behind one fixed
    // resistance where this network has the real, moving one: that resistance.
    double leadFarads = 0.0, leakOhms = 0.0, takenAsOhms = 0.0;
};

// Wires them, so the network gives what would stand behind `takenAsOhms` to put the same voltage on the grid
// as the tube's voltage does through all of this.
void wire(Network& network, const GroundedToneParts& parts, double volume, double tone, double sampleRate) noexcept;

// One volume and a Tone as a small sixties combo with two channels has them: the plate feeds the top of the
// volume pot through a capacitor, a small capacitor leads from the pot's top to its wiper, and the wiper reaches
// the next grid through a mixing resistor. The other channel's resistor, the same size, hangs on that grid too
// and ends at ground with that channel's volume at 0. The Tone pot goes from the grid to ground with a
// capacitor from its wiper to ground: turned down, the wiper is at the grid and the capacitor takes the treble.
struct MixedToneParts
{
    double sourceOhms = 0.0; // the tube that feeds it
    double feedFarads = 0.0; // from the plate to the volume's top
    double potOhms = 1.0e6, tonePotOhms = 1.0e6;
    double pastFarads = 0.0; // from the volume's top to its wiper
    double mixOhms = 0.0;    // from each channel's wiper to the grid
    double toneFarads = 0.0; // from the Tone pot's wiper to ground
    double gridFarads = 0.0; // what else hangs between that grid and ground
};

// Wires them, so the network gives the voltage on that grid for the tube's voltage.
void wire(Network& network, const MixedToneParts& parts, double volume, double tone, double sampleRate) noexcept;

} // namespace openrig::dsp
