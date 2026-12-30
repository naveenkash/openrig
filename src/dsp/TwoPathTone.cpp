#include "dsp/TwoPathTone.h"

#include <algorithm>

namespace openrig::dsp {

void wire(Network& network, const TwoPathToneParts& p, double sourceOhms, double masterOhms, double bass, double middle,
          double treble, double sampleRate) noexcept
{
    // The plates; where the two treble capacitors meet; the Treble pot's top, wiper and foot; the top of the
    // Middle pot; the top of the Bass pot; where the two bass capacitors meet.
    enum { plates, meet, top, wiper, foot, middleTop, bassTop, lows, count };
    const auto turned = [](double share) { return std::clamp(share, 0.0, 1.0); };
    network.start(count, sampleRate);
    network.source(0, plates, sourceOhms);
    network.capacitor(plates, meet, p.firstFarads);
    network.capacitor(meet, top, p.trebleFarads);
    network.resistor(meet, foot, p.betweenOhms);
    network.resistor(top, wiper, p.treblePotOhms * (1.0 - turned(treble)));
    network.resistor(wiper, foot, p.treblePotOhms * turned(treble));
    network.resistor(foot, middleTop, p.footOhms);
    network.resistor(middleTop, bassTop, p.middlePotOhms * turned(middle));
    network.capacitor(middleTop, bassTop, p.middleFarads);
    network.resistor(plates, lows, p.bassFeedOhms);
    network.capacitor(lows, bassTop, p.bassFarads);
    network.capacitor(lows, Network::ground, p.bassShuntFarads);
    network.resistor(bassTop, Network::ground, p.bassPotOhms * turned(bass));
    network.resistor(wiper, Network::ground, p.outOhms + masterOhms);
    network.listenAt(wiper);
}

} // namespace openrig::dsp
