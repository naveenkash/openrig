#include "dsp/TweedVolumes.h"

#include <algorithm>

namespace openrig::dsp {

void wire(Network& network, const TweedVolumesParts& parts, double first, double second, double tone,
          double sampleRate) noexcept
{
    // Each side's tube and wiper, the grid, then the top and the foot of the Tone pot.
    constexpr int grid = 4, toneTop = 5, toneFoot = 6;
    network.start(7, sampleRate);
    const double up[2] = {std::clamp(first, 0.0, 1.0), std::clamp(second, 0.0, 1.0)};
    for (int s = 0; s < 2; ++s)
    {
        const int tube = 2 * s, wiper = 2 * s + 1;
        network.source(s, tube, parts.sourceOhms[static_cast<std::size_t>(s)]);
        network.capacitor(tube, wiper, parts.feedFarads);
        // Turned up, the wiper nears the end that is on the grid and leaves the one at ground.
        network.resistor(wiper, grid, parts.potOhms * (1.0 - up[s]));
        network.resistor(wiper, Network::ground, parts.potOhms * up[s]);
    }
    const double bright = std::clamp(tone, 0.0, 1.0);
    network.capacitor(1, toneTop, parts.toneTopFarads);
    network.resistor(toneTop, grid, parts.tonePotOhms * (1.0 - bright));
    network.resistor(grid, toneFoot, parts.tonePotOhms * bright);
    network.capacitor(toneFoot, Network::ground, parts.toneFootFarads);
    network.capacitor(grid, Network::ground, parts.gridFarads);
    network.listenAt(grid);
}

void wire(Network& network, const VolumeAndToneParts& parts, double volume, double tone, double sampleRate) noexcept
{
    constexpr int tube = 0, top = 1, wiper = 2, cutEnd = 3, pastEnd = 4;
    network.start(5, sampleRate);
    const double up = std::clamp(volume, 0.0, 1.0), bright = std::clamp(tone, 0.0, 1.0);
    network.source(0, tube, parts.sourceOhms);
    network.capacitor(tube, top, parts.feedFarads);
    network.resistor(top, wiper, parts.potOhms * (1.0 - up));
    network.resistor(wiper, Network::ground, parts.potOhms * up);
    // Turned up, the Tone's wiper leaves the end with the capacitor to ground for the one that leads past.
    network.resistor(top, cutEnd, parts.tonePotOhms * bright);
    network.capacitor(cutEnd, Network::ground, parts.cutFarads);
    network.resistor(top, pastEnd, parts.tonePotOhms * (1.0 - bright));
    network.capacitor(pastEnd, wiper, parts.pastFarads);
    network.capacitor(wiper, Network::ground, parts.gridFarads);
    network.listenAt(wiper);
}

void wire(Network& network, const GroundedToneParts& parts, double volume, double tone, double sampleRate) noexcept
{
    constexpr int tube = 0, top = 1, wiper = 2, toneTop = 3, toneFoot = 4, grid = 5;
    network.start(6, sampleRate);
    const double up = std::clamp(volume, 0.0, 1.0), bright = std::clamp(tone, 0.0, 1.0);
    network.source(0, tube, parts.sourceOhms);
    network.capacitor(tube, top, parts.feedFarads);
    network.resistor(top, wiper, parts.potOhms * (1.0 - up));
    network.resistor(wiper, Network::ground, parts.potOhms * up);
    // Turned up, the Tone's wiper leaves the end its capacitor is on for the one the resistor is on.
    network.capacitor(tube, toneTop, parts.toneFarads);
    network.resistor(toneTop, Network::ground, parts.tonePotOhms * bright);
    network.resistor(toneFoot, Network::ground, parts.tonePotOhms * (1.0 - bright));
    network.resistor(toneFoot, top, parts.linkOhms);
    network.capacitor(wiper, Network::ground, parts.gridFarads);
    // The current the lead and the leak take, through the resistance the next part counts on, is on top of
    // what the two of them have across them.
    network.capacitor(wiper, grid, parts.leadFarads);
    network.resistor(grid, Network::ground, parts.leakOhms);
    network.listenAt(wiper, grid, parts.takenAsOhms / parts.leakOhms);
}

void wire(Network& network, const MixedToneParts& parts, double volume, double tone, double sampleRate) noexcept
{
    constexpr int tube = 0, top = 1, wiper = 2, grid = 3, toneWiper = 4;
    network.start(5, sampleRate);
    const double up = std::clamp(volume, 0.0, 1.0), bright = std::clamp(tone, 0.0, 1.0);
    network.source(0, tube, parts.sourceOhms);
    network.capacitor(tube, top, parts.feedFarads);
    network.resistor(top, wiper, parts.potOhms * (1.0 - up));
    network.resistor(wiper, Network::ground, parts.potOhms * up);
    network.capacitor(top, wiper, parts.pastFarads);
    network.resistor(wiper, grid, parts.mixOhms);
    network.resistor(grid, Network::ground, parts.mixOhms);
    network.resistor(grid, toneWiper, parts.tonePotOhms * bright);
    network.resistor(toneWiper, Network::ground, parts.tonePotOhms * (1.0 - bright));
    network.capacitor(toneWiper, Network::ground, parts.toneFarads);
    network.capacitor(grid, Network::ground, parts.gridFarads);
    network.listenAt(grid);
}

} // namespace openrig::dsp
