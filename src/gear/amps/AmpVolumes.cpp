// The amp block's volume knobs: where each leaves its channel, as the drawing has them wired.
#include "dsp/Util.h"
#include "gear/amps/AmpBlock.h"

namespace openrig::gear {

// Where each volume knob leaves its channel.
void AmpBlock::setVolumes(bool bright) noexcept
{
    if (amp.tonePotOhms > 0.0 && amp.secondInput == nullptr)
    {
        preGain.setTarget(plugged(false));
        const dsp::VolumeAndToneParts parts{
            .sourceOhms = curves.outputOhms[0],
            .feedFarads = amp.volumeFeedFarads[0],
            .potOhms = volumePotOhms,
            .tonePotOhms = amp.tonePotOhms,
            .cutFarads = amp.toneFootFarads,
            .pastFarads = amp.toneTopFarads,
            .gridFarads = amp.mixedGridFarads};
        for (auto& ch : channels)
            dsp::wire(ch.volumes, parts, volume(Gain), trebleShare(knob(Treble)), osRate);
    }
    else if (amp.tonePotOhms > 0.0)
    {
        preGain.setTarget(plugged(false));
        secondGain.setTarget(1.0f);
        const dsp::TweedVolumesParts parts{
            .sourceOhms = {curves.outputOhms[0], curves.outputOhms[0]},
            .feedFarads = amp.volumeFeedFarads[0],
            .potOhms = volumePotOhms,
            .tonePotOhms = amp.tonePotOhms,
            .toneTopFarads = amp.toneTopFarads,
            .toneFootFarads = amp.toneFootFarads,
            .gridFarads = amp.mixedGridFarads};
        for (auto& ch : channels)
            dsp::wire(ch.volumes, parts, volume(Gain), volume(Volume2), trebleShare(knob(Treble)), osRate);
    }
    else if (amp.mixerOhms > 0.0)
    {
        // The network has the knobs in it; the lead's socket still sets how much goes in.
        preGain.setTarget(plugged(false));
        secondGain.setTarget(1.0f);
        const bool own = amp.secondValve.tube != nullptr;
        const dsp::TwoVolumesParts parts{
            .side = {{{curves.outputOhms[0], amp.volumeFeedFarads[0], bright ? amp.brightFarads : 0.0, amp.mixerFarads},
                      {own ? curves.secondOutputOhms : curves.outputOhms[0], amp.volumeFeedFarads[1], 0.0, 0.0}}},
            .potOhms = volumePotOhms,
            .mixerOhms = amp.mixerOhms,
            .gridFarads = amp.mixedGridFarads};
        for (auto& ch : channels)
            dsp::wire(ch.volumes, parts, volume(Gain), volume(Volume2), osRate);
    }
    else
    {
        preGain.setTarget(plugged(false) * volume(Gain));
        if (amp.secondInput != nullptr)
            secondGain.setTarget(volume(Volume2) * dsp::dbToGain(amp.secondInput->levelDb));
    }
}

} // namespace openrig::gear
