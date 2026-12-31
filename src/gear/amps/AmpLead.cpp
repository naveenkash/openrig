// The amp block's knobs on an amp with a lead channel between its tubes (dsp::LeadChannel).
#include "gear/amps/AmpBlock.h"

#include <cmath>

namespace openrig::gear {

namespace {

// The stage in front of the channel: its plate and cathode parts are solved with the channel.
constexpr std::size_t before = AmpModel::leadStage - 1;

// A plate with nothing hung on it, from its curve with `load` on it.
double unloaded(double load, double outputOhms) noexcept { return (load + outputOhms) / load; }

} // namespace

void AmpBlock::prepareLead()
{
    // The last plate's curve has what hangs on it at 1 kHz as its load. The network after it takes the plate
    // through its own resistance, so that much is given back.
    const auto last = static_cast<std::size_t>(amp.stages - 1);
    const auto back = static_cast<float>(unloaded(amp.preamp[last].valve.loadOhms, curves.outputOhms[last]));
    curves.stage[last].scale(back);
    curves.gain[last] *= back;
    // The first stage and the one in front of the channel are solved with what follows them, which takes what
    // each grid asks of its plate, before the tube's own resistance.
    for (const std::size_t k : {std::size_t{0}, before})
    {
        const dsp::TriodeStageParts& valve = amp.preamp[k].valve;
        const double open = curves.gain[k] * unloaded(valve.loadOhms, curves.outputOhms[k]);
        leadFront[k] = dsp::StageAtRest::from(valve, open, curves.outputOhms[k]);
        curves.stage[k].scale(static_cast<float>(leadFront[k].mu / std::abs(curves.gain[k])));
    }
    const auto circuit = dsp::solved(amp.lead);
    for (auto& ch : channels)
        ch.lead.prepare(circuit, osRate);
}

void AmpBlock::setLead() noexcept
{
    const auto last = static_cast<std::size_t>(amp.stages - 1);
    const dsp::LeadChannelParts& lead = amp.lead;
    const double toPlate = lead.gridPlateFarads, both = lead.gridCathodeFarads + toPlate;
    const auto looks = [&](std::size_t k, const dsp::PlateLoad& load) {
        return dsp::GridLooks{both, toPlate, leadFront[k].mu / leadFront[k].tubeOhms, load};
    };
    for (auto& ch : channels)
    {
        ch.lead.set(leadFront[before], knob(LeadMaster)); // a linear pot
        dsp::wire(ch.input, amp.preamp[0].valve.sourceOhms,
                  looks(0, dsp::plateLoad(amp.gainPot, leadFront[0], volume(Gain))), osRate);
        dsp::wire(ch.volumes, amp.gainPot, leadFront[0], volume(Gain), looks(before, ch.lead.frontLoad()), osRate);
        // The splitter's cathode follows its grid half way, and its plate swings the other way.
        dsp::wire(ch.tones, amp.tandem, curves.outputOhms[last],
                  {.bass = bassShare(knob(Bass)),
                   .middle = middleShare(knob(Middle)),
                   .treble = trebleShare(knob(Treble)),
                   .master = potTaper(knob(Master), amp.masterPot),
                   .leakOhms = ch.power.leakSeenOhms(),
                   .gridFarads = 0.5 * lead.gridCathodeFarads + toPlate * (1.0 + std::abs(ch.power.inverterGain()))},
                  osRate);
    }
    // The power stage takes its volts as they stand before what feeds its grid, and loses the leak's share
    // itself: the network has already hung the leak on the Master, so that share is given back.
    const double leak = channels[0].power.leakSeenOhms();
    stackRecovery = static_cast<float>((leak + amp.power.inverterSourceOhms) / leak);
}

} // namespace openrig::gear
