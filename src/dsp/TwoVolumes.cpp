#include "dsp/TwoVolumes.h"

#include <algorithm>

namespace openrig::dsp {

void wire(Network& network, const TwoVolumesParts& parts, double first, double second, double sampleRate) noexcept
{
    // Each side's tube end of its capacitor, top of its pot and wiper; then the grid.
    constexpr int gridNode = 6;
    network.start(7, sampleRate);
    const double under[2] = {std::clamp(first, 0.0, 1.0), std::clamp(second, 0.0, 1.0)};
    for (int s = 0; s < 2; ++s)
    {
        const auto& side = parts.side[static_cast<std::size_t>(s)];
        const int tube = 3 * s, top = 3 * s + 1, wiper = 3 * s + 2;
        network.source(s, tube, side.sourceOhms);
        network.capacitor(tube, top, side.feedFarads);
        network.resistor(top, wiper, parts.potOhms * (1.0 - under[s]));
        network.resistor(wiper, Network::ground, parts.potOhms * under[s]);
        network.capacitor(top, wiper, side.brightFarads);
        network.resistor(wiper, gridNode, parts.mixerOhms);
        network.capacitor(wiper, gridNode, side.mixerFarads);
    }
    network.capacitor(gridNode, Network::ground, parts.gridFarads);
    network.listenAt(gridNode);
}

} // namespace openrig::dsp
