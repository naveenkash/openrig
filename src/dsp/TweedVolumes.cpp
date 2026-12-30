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

} // namespace openrig::dsp
