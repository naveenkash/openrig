// The amp block's knobs on an amp whose two volumes each have a triode of their own on one plate resistor.
#include "gear/amps/AmpBlock.h"

#include <numbers>

namespace openrig::gear {

void AmpBlock::setPair(bool toneChanged) noexcept
{
    // The Master's wiper is the last stage's grid, and the power stage is always driven whole.
    powerGain.setTarget(1.0f);
    // The tone network gives the Treble wiper's voltage; the resistor from there to the Master takes its share.
    const double reachesMaster = amp.masterPotOhms / (amp.tones.outOhms + amp.masterPotOhms);
    masterGain.setTarget(static_cast<float>(reachesMaster) * potTaper(knob(Master), amp.masterPot));
    // The Presence pot's other end: a capacitor from the last stage's plate, which that plate feeds beside
    // the inverter's grid leak. Turned up, all of the pot is in that capacitor's way.
    const double leftIn =
                     amp.power.presenceStopOhms + amp.power.presencePotOhms * potTaper(knob(Presence), amp.presencePot),
                 plate = amp.power.inverterSourceOhms * amp.power.inverterLeakOhms /
                         (amp.power.inverterSourceOhms + amp.power.inverterLeakOhms),
                 around = 2.0 * std::numbers::pi * amp.presenceLeadFarads;
    for (auto& ch : channels)
    {
        ch.pair.setVolumes(volume(Gain), volume(Volume2));
        if (toneChanged)
            dsp::wire(ch.tones, amp.tones, ch.pair.outputOhms(), amp.masterPotOhms, bassShare(knob(Bass)),
                      middleShare(knob(Middle)), trebleShare(knob(Treble)), osRate);
        ch.presence.setStep(osRate, 1.0 / (around * leftIn), 1.0 / (around * (leftIn + plate)));
    }
}

} // namespace openrig::gear
