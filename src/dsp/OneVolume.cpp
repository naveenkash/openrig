#include "dsp/OneVolume.h"

#include <algorithm>
#include <complex>
#include <numbers>

namespace openrig::dsp {

void wire(Network& network, const OneVolumeParts& parts, double volume, double sampleRate) noexcept
{
    constexpr int tube = 0, top = 1, wiper = 2;
    network.start(3, sampleRate);
    const double up = std::clamp(volume, 0.0, 1.0);
    network.source(0, tube, parts.sourceOhms);
    network.capacitor(tube, top, parts.feedFarads);
    network.resistor(top, wiper, parts.potOhms * (1.0 - up));
    network.resistor(wiper, Network::ground, parts.potOhms * up);
    network.capacitor(wiper, Network::ground, parts.footFarads + parts.gridFarads);
    network.listenAt(wiper);
}

double passes(const OneVolumeParts& parts, double volume, double hz) noexcept
{
    using Complex = std::complex<double>;
    const double up = std::clamp(volume, 0.0, 1.0), turn = 2.0 * std::numbers::pi * hz;
    const Complex across =
        Complex(1.0 / std::max(parts.potOhms * up, 1.0e-3), turn * (parts.footFarads + parts.gridFarads));
    const Complex below = 1.0 / across;
    const Complex above = Complex(parts.sourceOhms + parts.potOhms * (1.0 - up), -1.0 / (turn * parts.feedFarads));
    return std::abs(below / (below + above));
}

} // namespace openrig::dsp
