// The amp block's signal path: what happens to each sample.
#include "dsp/Util.h"
#include "gear/amps/AmpBlock.h"
#include "gear/stomps/EchoPedals.h"

#include <map>
#include <mutex>
#include <tuple>

namespace openrig::gear {

namespace {

// Asymmetric triode transfer curve: the positive swing (grid conduction)
// clips early and hard, the negative swing (towards cutoff) later and
// softer. The asymmetry makes even harmonics.
inline float triode(float v) noexcept { return v >= 0.0f ? std::tanh(v) : 1.6f * std::tanh(v * (1.0f / 1.6f)); }

inline float clip(const PreampStage& s, float v) noexcept { return s.hard ? dsp::hardClip(v) : triode(v); }

// Solving a valve stage takes a few hundredths of a second, and the same stage is in many blocks.
dsp::TriodeStage solved(const dsp::TriodeStageParts& p)
{
    using Key = std::tuple<const dsp::Tube*, double, double, double, bool, double, double, double, bool>;
    static std::mutex guard;
    static std::map<Key, dsp::TriodeStage> known;
    const Key key{p.tube,     p.supplyVolts, p.plateOhms,    p.cathodeOhms, p.bypassed,
                  p.loadOhms, p.sourceOhms,  p.followerOhms, p.twin};
    const std::lock_guard lock(guard);
    const auto found = known.find(key);
    return found != known.end() ? found->second : known.emplace(key, dsp::TriodeStage(p)).first->second;
}

} // namespace

AmpCurves curvesOf(const AmpModel& amp)
{
    AmpCurves made;
    for (std::size_t k = 0; k < static_cast<std::size_t>(amp.stages); ++k)
    {
        const PreampStage& stage = amp.preamp[k];
        if (stage.valve.tube != nullptr)
        {
            const dsp::TriodeStage valve = solved(stage.valve);
            made.stage[k] = valve.swing;
            made.stage[k].scale(stage.passes);
            made.gain[k] = static_cast<float>(valve.gain) * stage.passes;
            made.outputOhms[k] = valve.outputOhms;
            continue;
        }
        // A stage with no drawing behind it: a gain, a curve that flattens at 1 and where on it the
        // stage rests. It turns the signal over, as a tube does.
        const float gain = dsp::dbToGain(stage.gainDb), rest = clip(stage, stage.bias);
        made.stage[k].fill((-12.0 - stage.bias) / gain, (12.0 - stage.bias) / gain, 4096,
                           [&](double x) { return -(clip(stage, static_cast<float>(x) * gain + stage.bias) - rest); });
        made.gain[k] = made.stage[k].at(1.0e-3f) * 1.0e3f;
    }
    if (amp.secondValve.tube != nullptr)
    {
        const dsp::TriodeStage valve = solved(amp.secondValve);
        made.second = valve.swing;
        made.second.scale(amp.preamp[0].passes);
        made.secondOutputOhms = valve.outputOhms;
    }
    return made;
}

void AmpBlock::inputs(float* const* io, int numChannels, int numSamples) noexcept
{
    for (int c = 0; c < numChannels; ++c)
    {
        auto& ch = channels[static_cast<std::size_t>(c)];
        float* d = io[c];
        for (int i = 0; i < numSamples; ++i)
            d[i] = ch.inputHighPass.highPass(d[i]);
        // The low switch is known as what it does to the amp's response, not as parts.
        if (amp.lowSwitch != nullptr)
            for (int i = 0; i < numSamples; ++i)
                d[i] = ch.lowSwitch[1].process(ch.lowSwitch[0].process(d[i]));
    }
    if (tank != nullptr && numChannels > 0 && numSamples > 0)
        springs(io[0], numSamples);
}

// A volume knob: all the way shut is silence.
float AmpBlock::volume(Param p) const noexcept
{
    const float k = knob(p);
    if (amp.drawn())
        return amp.volumeShare(k);
    const float gain = dsp::dbToGain(amp.gainMinDb + (amp.gainMaxDb - amp.gainMinDb) * k);
    // Beside other channels, each volume has to close all the way too.
    return side != nullptr || amp.secondInput != nullptr ? gain * std::min(1.0f, k * 10.0f) : gain;
}

// How much of the guitar a channel gets from the socket the lead is in: all of it from socket 1, half from
// socket 2 (68k from the socket and 68k to ground through socket 1's switch), none if it is in the other channel.
// An amp whose sockets aren't modelled has the lead in each channel's first.
float AmpBlock::plugged(bool normalChannel) const noexcept
{
    if (at[Input] < 0)
        return 1.0f;
    const int socket = params().getInt(at[Input]);
    const bool inNormal = amp.secondChannel != nullptr && socket < 2;
    return inNormal != normalChannel ? 0.0f : socket % 2 == 1 ? 0.5f : 1.0f;
}

void AmpBlock::otherChannels(float* const* io, int numChannels, int numSamples) noexcept
{
    const float brightTurned = at[Bright2] >= 0 && params().getBool(at[Bright2]) ? knob(Volume2) : -1.0f;
    dsp::Biquad normalBright;
    setBright(normalBright, amp, brightTurned >= 0.0f, brightTurned, sampleRate);
    side->set({.second = volume(Volume2) * plugged(true) * sideScale,
               .vibrato = volume(Volume3) * sideScale,
               .speed = at[VibSpeed] < 0 ? 1 : params().getInt(at[VibSpeed]),
               .tremolo = at[VibMode] >= 0 && params().getInt(at[VibMode]) == 1,
               .running = at[Vibrato] >= 0 && params().getBool(at[Vibrato]),
               .bass = bassShare(knob(Bass2, 0.5f)),
               .middle = middleShare(knob(Middle2, 0.5f)),
               .treble = trebleShare(knob(Treble2, 0.5f)),
               .brightTurned = brightTurned,
               .bright = normalBright});
    side->process(io, numChannels, numSamples);
    juce::dsp::AudioBlock<float> made(
        side->heard(), static_cast<std::size_t>(numChannels), static_cast<std::size_t>(numSamples));
    const auto up = sideOversampling->processSamplesUp(made);
    for (int c = 0; c < numChannels; ++c)
        joining[static_cast<std::size_t>(c)] = up.getChannelPointer(static_cast<std::size_t>(c));
}

// The tank hears the note as it leaves the volume control.
void AmpBlock::springs(const float* dry, int numSamples) noexcept
{
    const auto n = static_cast<std::size_t>(numSamples);
    for (std::size_t i = 0; i < n; ++i)
        wet[i] = wetRight[i] = dry[i] * sendGain.next();
    float* both[2] = {wet.data(), wetRight.data()};
    tank->process(both, 2, numSamples);
    for (std::size_t i = 0; i < n; ++i)
        wet[i] = 0.5f * (wet[i] + wetRight[i]);
}

float AmpBlock::atVolume(Channel& ch, float x, float in, float turned, float other) noexcept
{
    // Each wiper on a triode of its own: the other channel's first tube is the same triode on the same cathode.
    if (amp.pair.tube != nullptr)
        return ch.pair.process(x, curves.stage[0].at(in));
    const bool mixed = amp.volumesMeet();
    x = mixed ? x * turned : ch.bright.process(x * turned);
    if (mixed && amp.secondInput == nullptr)
        return ch.volumes.process(x, 0.0f);
    if (amp.secondInput != nullptr)
    {
        // The other input has tubes of its own before its volume, like these.
        float second = ch.second[2].process(ch.second[1].process(ch.second[0].process(in)));
        const bool own = amp.secondValve.tube != nullptr;
        for (std::size_t k = 0; k < static_cast<std::size_t>(amp.volumeAfter); ++k)
            second = k == 0 && own ? curves.second.at(second) : curves.stage[k].at(second);
        x = mixed ? ch.volumes.process(x, second * other) : x + second * other;
    }
    return x;
}

// The tone controls, of whichever kind the amp has. `master`: what a Master on the end of them passes,
// moved on only where there is one.
float AmpBlock::toned(Channel& ch, float v, dsp::Ramp& master) noexcept
{
    if (amp.eq != nullptr)
        return ch.eq[2].process(ch.eq[1].process(ch.eq[0].process(v)));
    return amp.tones.treblePotOhms > 0.0 ? ch.tones.process(v, 0.0f) * master.next()
                                         : ch.stack.process(v) * stackRecovery;
}

// Presence and Depth, where they are filters in front of the power stage. A Presence pot with the last
// stage's treble on its far end has that end riding on the pot's wiper.
float AmpBlock::voiced(Channel& ch, float x) noexcept
{
    const float riding = amp.power.inverterGridVolts > 0.0 ? ch.power.presenceWiper() : 0.0f;
    return ch.depth.process(ch.presence.process(x - riding) + riding);
}

// The power stage of an amp worked out from its drawing.
float AmpBlock::powered(Channel& ch, float volts) noexcept
{
    if (amp.power.tube == nullptr)
        return ch.onePower.process(volts);
    return amp.power.inverterGridVolts > 0.0 ? ch.power.processHeld(volts) : ch.power.process(volts);
}

// What the springs give at sample `i` of the tubes' rate: they run at the base rate.
float AmpBlock::springsAt(int i) const noexcept
{
    const auto k = static_cast<std::size_t>(i / oversamplingFactor);
    const float from = k == 0 ? wetBefore : wet[k - 1];
    return from + (wet[k] - from) * static_cast<float>(i % oversamplingFactor) * 0.25f;
}

// One channel at the tubes' rate: the preamp stages with the volume and tone controls
// where the circuit has them, then the power stage.
void AmpBlock::tubes(Channel& ch, float* d, const float* join, int n, bool last) noexcept
{
    if (amp.power.direct())
        tubesAs<directAmp>(ch, d, join, n, last);
    else if (amp.hasLead())
        tubesAs<leadAmp>(ch, d, join, n, last);
    else
        tubesAs<plainAmp>(ch, d, join, n, last);
}

template <int kind> void AmpBlock::tubesAs(Channel& ch, float* d, const float* join, int n, bool last) noexcept
{
    auto drive = powerGain, back = reverbGain, deep = swayDepth, turned = preGain, other = secondGain;
    auto master = masterGain;
    float c = swayCos, s = swaySin;
    auto cell = lamp;
    // The volume and the tone controls, where they come after `st` of the stages.
    const auto controls = [&](int st, float v, float in) {
        if constexpr (kind == leadAmp)
            return leadControls(ch, st, v);
        if (st == amp.volumeAfter && !amp.volumeFollowsStack)
            v = atVolume(ch, v, in, turned.next(), other.next());
        if constexpr (kind == directAmp)
        {
            if (st == amp.stackAfter)
                v = ch.tones.process(v, 0.0f);
        }
        else if (st == amp.stackAfter && amp.tonePotOhms == 0.0) // a tweed's one Tone is in its volumes' network
            v = toned(ch, v, master);
        if (st == amp.volumeAfter && amp.volumeFollowsStack)
            v = atVolume(ch, v, in, turned.next(), other.next());
        return v;
    };
    for (int i = 0; i < n; ++i)
    {
        const float in = d[i] * inScale;
        float x = in;
        for (int st = 0; st < amp.stages; ++st)
        {
            x = controls(st, x, in);
            if (tank != nullptr && st == amp.reverbInto)
                x += back.next() * springsAt(i);
            const auto k = static_cast<std::size_t>(st);
            if (shelfCut[k] != 0.0f) // most stages have none
                x -= shelfCut[k] * ch.shelf[k].lowPass(x);
            x = kind == leadAmp && st == AmpModel::leadStage ? ch.lead.process(x) : curves.stage[k].at(x);
            x = ch.dark[k].lowPass(ch.coupling[k].highPass(x));
        }
        x = controls(amp.stages, x, in);
        // The springs come back into the stage the drawing has them at, which may be the power section's own.
        if (tank != nullptr && amp.stages == amp.reverbInto)
            x += back.next() * springsAt(i);
        if (amp.lamp != nullptr)
            x *= cell.process(c > lampOnAbove, deep.next());
        if (join != nullptr)
            x += join[i];
        x = voiced(ch, x);
        if (amp.cut != nullptr)
            x = pastCut * x + (1.0f - pastCut) * ch.cut.lowPass(x);
        float push = drive.next();
        if (at[Intensity] >= 0)
        {
            // The tremolo pulls the drive down as it goes round, where no lamp has done it already.
            if (amp.biasTremolo != nullptr)
                ch.power.swayBias(deep.next() * s);
            else if (amp.lamp == nullptr)
                push *= 1.0f - deep.next() * (0.5f - 0.5f * c);
            const float moved = c * swayStepCos - s * swayStepSin;
            s = s * swayStepCos + c * swayStepSin;
            c = moved;
        }
        if constexpr (kind == directAmp)
        {
            d[i] = ch.power.processDirect(x * push);
            continue;
        }
        if (amp.power.tube != nullptr || amp.onePower.tube != nullptr)
        {
            d[i] = powered(ch, x * push);
            continue;
        }
        // Supply sag: heavy playing pulls the drive down a little.
        push /= 1.0f + amp.sag * ch.sagEnvelope.process(x * drive.value());
        // A matched pair is even-handed, so mostly odd harmonics.
        d[i] = std::tanh(x * push);
    }
    if (last)
    {
        powerGain = drive;
        masterGain = master;
        reverbGain = back;
        swayDepth = deep;
        preGain = turned;
        secondGain = other;
        // Rounding would let the point drift off its circle.
        const float size = std::sqrt(c * c + s * s);
        swayCos = c / size;
        swaySin = s / size;
        lamp = cell;
    }
}

void AmpBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    numChannels = std::min(numChannels, 2);
    updateFilters();
    // A guitar is one signal on both sides: the tubes are then worked out once. The second side's tubes are
    // set to the first's when the sides part again, and are only left out once the two have come out alike
    // for a second, so nothing they remembered of a difference is still heard.
    const bool same = numChannels == 2 && std::equal(io[0], io[0] + numSamples, io[1]);
    if (!same)
        alikeSamples = 0;
    const bool once = same && (asOne || alikeSamples > static_cast<int>(sampleRate));
    if (asOne && !once)
        channels[1] = channels[0];
    asOne = once;
    if (side != nullptr)
        otherChannels(io, numChannels, numSamples);

    inputs(io, numChannels, numSamples);

    juce::dsp::AudioBlock<float> block(io, static_cast<std::size_t>(numChannels), static_cast<std::size_t>(numSamples));
    auto up = oversampling->processSamplesUp(block);
    const int worked = asOne ? 1 : numChannels;
    for (int c = 0; c < worked; ++c)
        tubes(channels[static_cast<std::size_t>(c)], up.getChannelPointer(static_cast<std::size_t>(c)),
              side != nullptr ? joining[static_cast<std::size_t>(c)] : nullptr, static_cast<int>(up.getNumSamples()),
              c == worked - 1);
    if (asOne)
        std::copy_n(up.getChannelPointer(0), up.getNumSamples(), up.getChannelPointer(1));
    else if (same &&
             std::equal(up.getChannelPointer(0), up.getChannelPointer(0) + up.getNumSamples(), up.getChannelPointer(1)))
        alikeSamples += numSamples;
    else
        alikeSamples = 0;
    if (tank != nullptr && numSamples > 0)
        wetBefore = wet[static_cast<std::size_t>(numSamples - 1)];
    oversampling->processSamplesDown(block);

    const auto outState = outputGain;
    for (int c = 0; c < numChannels; ++c)
    {
        auto ramp = outState;
        auto& ch = channels[static_cast<std::size_t>(c)];
        float* d = io[c];
        for (int i = 0; i < numSamples; ++i)
            d[i] = ch.outputDc.highPass(d[i]) * ramp.next();
        if (c == numChannels - 1)
            outputGain = ramp;
    }
}

} // namespace openrig::gear
