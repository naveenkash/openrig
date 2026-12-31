#include "dsp/LeadControls.h"

#include <algorithm>

namespace openrig::dsp {

namespace {

double beside(double a, double b) noexcept { return a * b / (a + b); }

} // namespace

void wireGrid(Network& network, int grid, int free, const GridLooks& looks) noexcept
{
    // A capacitor that came to nothing would be left out, and the ones after it would lose their place.
    const auto farads = [&](double ohms) { return std::max(looks.plateFarads * looks.perVolt * ohms, 1.0e-15); };
    const auto ohms = [&](double capacitor) { return capacitor / (looks.plateFarads * looks.perVolt); };
    const int first = free, second = free + 1, third = free + 2;
    network.capacitor(grid, Network::ground, looks.farads);
    network.capacitor(grid, first, farads(looks.plate.ohms));
    network.resistor(first, second, ohms(looks.plate.farads));
    network.capacitor(second, Network::ground, farads(looks.plate.rowOhms));
    network.resistor(second, third, ohms(looks.plate.acrossFarads));
    network.capacitor(third, Network::ground, farads(looks.plate.acrossOhms));
}

void wire(Network& network, double leadOhms, const GridLooks& looks, double sampleRate) noexcept
{
    enum { grid, free, count = free + 3 };
    network.start(count, sampleRate);
    network.source(0, grid, leadOhms);
    wireGrid(network, grid, free, looks);
    network.listenAt(grid);
}

PlateLoad plateLoad(const GainPotParts& p, const StageAtRest& front, double gain) noexcept
{
    // The capacitor in the plate's lead passes all that matters here, and the cathode stands still.
    const double up = std::clamp(gain, 0.0, 1.0);
    return {.ohms = beside(front.tubeOhms, front.plateOhms),
            .farads = p.plateFarads,
            .rowOhms = beside(std::max(p.potOhms * up, 1.0e-3), p.leadOhms + p.leakOhms),
            .acrossOhms = p.potOhms * (1.0 - up),
            .acrossFarads = p.brightFarads};
}

void wire(Network& network, const GainPotParts& p, const StageAtRest& front, double gain, const GridLooks& looks,
          double sampleRate) noexcept
{
    enum { inside, plate, top, wiper, grid, free, count = free + 3 };
    const double up = std::clamp(gain, 0.0, 1.0), image = front.mu + 1.0;
    network.start(count, sampleRate);
    network.source(0, inside, front.tubeOhms);
    network.resistor(inside, plate, image * front.cathodeOhms);
    network.capacitor(inside, plate, p.cathodeFarads / image);
    network.resistor(plate, Network::ground, front.plateOhms);
    // The cathode is held still by its own capacitor at the pitches this one matters at.
    network.capacitor(plate, Network::ground, p.plateFarads);
    network.capacitor(plate, top, p.feedFarads);
    network.resistor(top, wiper, p.potOhms * (1.0 - up));
    network.resistor(wiper, Network::ground, p.potOhms * up);
    network.capacitor(top, wiper, p.brightFarads);
    network.resistor(wiper, grid, p.leadOhms);
    network.resistor(grid, Network::ground, p.leakOhms);
    wireGrid(network, grid, free, looks);
    network.listenAt(grid);
}

void wire(Network& network, const TandemToneParts& p, double sourceOhms, const TandemToneAt& at,
          double sampleRate) noexcept
{
    // The plate; the top of the Bass pot's first half and its wiper; where the lows gather; the Treble pot's
    // top; the Middle pot's top and wiper; between the lows' capacitor and resistor; the Treble pot's foot and
    // wiper; the Master's wiper.
    enum { plate, bassTop, mix, lows, top, middleTop, middleWiper, between, foot, wiper, out, count };
    const auto turned = [](double share) { return std::clamp(share, 0.0, 1.0); };
    const double bass = turned(at.bass), middle = turned(at.middle), treble = turned(at.treble),
                 master = turned(at.master);
    network.start(count, sampleRate);
    network.source(0, plate, sourceOhms);
    network.capacitor(plate, bassTop, p.feedFarads);
    network.resistor(bassTop, mix, p.bassPotOhms * (1.0 - bass));
    network.resistor(mix, Network::ground, p.bassPotOhms * bass + p.bassFootOhms);
    network.capacitor(plate, mix, p.pastFarads);
    network.resistor(mix, lows, p.linkOhms);
    network.capacitor(mix, top, p.trebleFarads);
    network.capacitor(top, middleTop, p.middleTopFarads);
    network.resistor(middleTop, middleWiper, p.middlePotOhms * (1.0 - middle));
    network.resistor(middleWiper, Network::ground, p.middlePotOhms * middle);
    network.capacitor(lows, middleWiper, p.middleFarads);
    network.capacitor(lows, between, p.lowFarads);
    network.resistor(between, foot, p.lowOhms);
    network.capacitor(foot, Network::ground, p.footFarads);
    network.resistor(foot, Network::ground, p.footOhms + p.bassPotOhms * bass);
    network.resistor(top, wiper, p.treblePotOhms * (1.0 - treble));
    network.resistor(wiper, foot, p.treblePotOhms * treble);
    network.resistor(wiper, out, p.masterPotOhms * (1.0 - master));
    network.resistor(out, Network::ground, p.masterPotOhms * master);
    network.resistor(out, Network::ground, at.leakOhms);
    network.capacitor(out, Network::ground, at.gridFarads);
    network.listenAt(out);
}

} // namespace openrig::dsp
