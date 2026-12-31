// The amp block's volume knobs: where each leaves its channel, as the drawing has them wired.
#include "dsp/Util.h"
#include "gear/amps/AmpBlock.h"

#include <cmath>
#include <numbers>

namespace openrig::gear {

// Where each volume knob leaves its channel.
void AmpBlock::setVolumes(bool bright) noexcept
{
    if (amp.twoBand.bassPotOhms > 0.0)
        setDirect();
    else if (amp.tonePotOhms > 0.0 && amp.mixerOhms > 0.0)
        setMixedTone(bright);
    else if (amp.hasLead())
        setLead();
    else if (amp.toneLinkOhms > 0.0)
    {
        preGain.setTarget(plugged(false));
        const dsp::GroundedToneParts parts{
            .sourceOhms = curves.outputOhms[0],
            .feedFarads = amp.volumeFeedFarads[0],
            .potOhms = amp.volumeOhms,
            .tonePotOhms = amp.tonePotOhms,
            .toneFarads = amp.toneTopFarads,
            .linkOhms = amp.toneLinkOhms,
            .gridFarads = amp.mixedGridFarads,
            .leadFarads = amp.power.inputFarads,
            .leakOhms = channels[0].power.leakSeenOhms(),
            .takenAsOhms = amp.power.inverterSourceOhms};
        for (auto& ch : channels)
            dsp::wire(ch.volumes, parts, volume(Gain), trebleShare(knob(Treble)), osRate);
    }
    else if (amp.tonePotOhms > 0.0 && amp.secondInput == nullptr)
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
    else if (amp.volumeFootFarads > 0.0)
    {
        preGain.setTarget(plugged(false));
        for (auto& ch : channels)
            dsp::wire(ch.volumes, oneVolume(), volume(Gain), osRate);
    }
    else if (amp.mixerOhms > 0.0)
        setTwoVolumes(bright);
    else
    {
        preGain.setTarget(plugged(false) * volume(Gain));
        if (amp.secondInput != nullptr)
            secondGain.setTarget(volume(Volume2) * dsp::dbToGain(amp.secondInput->levelDb));
    }
}

void AmpBlock::setTwoVolumes(bool bright) noexcept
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

void AmpBlock::setDirect() noexcept
{
    // The volume is in the tone controls' network, so the lead's socket alone sets how much goes in.
    preGain.setTarget(plugged(false));
    // The switch puts one more of its capacitors in a row with the lead's own at each step.
    double perFarad = 1.0 / amp.power.inputFarads;
    const int steps = at[LowCut] < 0 ? 0 : params().getInt(at[LowCut]);
    for (int k = 0; k < steps; ++k)
        perFarad += 1.0 / amp.lowCutFarads[static_cast<std::size_t>(k)];
    const auto last = static_cast<std::size_t>(amp.stages - 1);
    for (auto& ch : channels)
    {
        dsp::wire(ch.tones, amp.twoBand, curves.outputOhms[0], bassShare(knob(Bass)), trebleShare(knob(Treble)),
                  volume(Gain), osRate);
        ch.power.setLead(1.0 / perFarad, curves.outputOhms[last]);
        ch.power.setDrive(knob(Presence)); // a linear pot
    }
}

// One volume behind a mixing resistor, with the Tone pot on the grid the resistor leads to.
void AmpBlock::setMixedTone(bool bright) noexcept
{
    preGain.setTarget(plugged(false));
    const dsp::MixedToneParts parts{
        .sourceOhms = curves.outputOhms[0],
        .feedFarads = amp.volumeFeedFarads[0],
        .potOhms = amp.volumeOhms,
        .tonePotOhms = amp.tonePotOhms,
        .pastFarads = bright ? amp.brightFarads : 0.0,
        .mixOhms = amp.mixerOhms,
        .toneFarads = amp.toneFootFarads,
        .gridFarads = amp.mixedGridFarads};
    for (auto& ch : channels)
        dsp::wire(ch.volumes, parts, volume(Gain), trebleShare(knob(Treble)), osRate);
}

// An audio-taper pot wired as a rheostat: all of it in at 0, none at 10.
void AmpBlock::setCut() noexcept
{
    const double r = amp.cut->potOhms * std::pow(1.0 - knob(Cut), 2.0);
    pastCut = static_cast<float>(r / (r + amp.cut->sourceOhms));
    for (auto& ch : channels)
        ch.cut.setLowPass(osRate, 1.0 / (2.0 * std::numbers::pi * (r + amp.cut->sourceOhms) * amp.cut->farads));
}

dsp::OneVolumeParts AmpBlock::oneVolume() const noexcept
{
    return {.sourceOhms = curves.outputOhms[0],
            .feedFarads = amp.volumeFeedFarads[0],
            .potOhms = amp.volumeOhms,
            .footFarads = amp.volumeFootFarads,
            .gridFarads = amp.mixedGridFarads};
}

// The tone controls' wiper reaches the inverter through one mixing resistor and the other channel's volume
// through a second: the wiper is loaded by both and by what that pot looks like from its own wiper, and the
// second resistor and the pot keep that share of what the wiper has. `otherTurned`: that pot's share, 0..1.
void AmpBlock::mixStack(double otherTurned) noexcept
{
    const double behind = amp.volumeOhms * otherTurned,
                 above = amp.volumeOhms * (1.0 - otherTurned) + curves.outputOhms[0];
    const double other = amp.stackMixOhms + behind * above / (behind + above);
    const auto before = static_cast<std::size_t>(amp.stackAfter - 1);
    const double load = amp.preamp[before].valve.loadOhms;
    stack.loadOhms = amp.stackMixOhms + other;
    stackRecovery = static_cast<float>((load + stack.sourceOhms) / load * other / stack.loadOhms);
}

} // namespace openrig::gear
