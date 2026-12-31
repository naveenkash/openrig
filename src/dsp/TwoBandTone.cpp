#include "dsp/TwoBandTone.h"

#include <algorithm>

namespace openrig::dsp {

void wire(Network& network, const TwoBandToneParts& p, double sourceOhms, double bass, double treble, double volume,
          double sampleRate) noexcept
{
    // The plate; the feed past its capacitor; the Bass pot's top, wiper and foot; the Treble pot's top and
    // foot; where the two wipers' ways meet on the volume's top; the volume's wiper.
    enum { plate, feed, bassTop, bassWiper, bassFoot, trebleTop, trebleFoot, meet, wiper, count };
    const auto turned = [](double share) { return std::clamp(share, 0.0, 1.0); };
    network.start(count, sampleRate);
    network.source(0, plate, sourceOhms);
    network.capacitor(plate, feed, p.feedFarads);
    network.resistor(feed, bassTop, p.bassFeedOhms);
    network.resistor(bassTop, bassWiper, p.bassPotOhms * (1.0 - turned(bass)));
    network.resistor(bassWiper, bassFoot, p.bassPotOhms * turned(bass));
    network.capacitor(bassTop, bassWiper, p.bassTopFarads);
    network.capacitor(bassWiper, bassFoot, p.bassFootFarads);
    network.resistor(bassFoot, Network::ground, p.bassFootOhms);
    network.resistor(bassWiper, meet, p.bassOutOhms);
    network.capacitor(feed, trebleTop, p.trebleTopFarads);
    network.resistor(trebleTop, meet, p.treblePotOhms * (1.0 - turned(treble)));
    network.resistor(meet, trebleFoot, p.treblePotOhms * turned(treble));
    network.capacitor(trebleFoot, Network::ground, p.trebleFootFarads);
    network.resistor(meet, wiper, p.volumePotOhms * (1.0 - turned(volume)));
    network.resistor(wiper, Network::ground, p.volumePotOhms * turned(volume));
    network.capacitor(meet, wiper, p.volumeFarads);
    network.capacitor(wiper, Network::ground, p.gridFarads);
    network.listenAt(wiper);
}

} // namespace openrig::dsp
