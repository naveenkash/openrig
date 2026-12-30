#include "gear/amps/AmpBlock.h"

#include "dsp/Level.h"
#include "dsp/Util.h"
#include "gear/stomps/EchoPedals.h"

#include <nlohmann/json.hpp>

#include <numbers>
#include <ranges>

namespace openrig::gear {

using namespace engine;

namespace {

// The knobs' names in presets, by AmpBlock::Param.
constexpr std::array<const char*, AmpBlock::numParams> ids{
    "gain",     "bass",    "middle",    "treble",  "presence",     "depth",    "master",  "bright",
    "reverb",   "speed",   "intensity", "cut",     "midfrequency", "lowboost", "volume2", "volume3",
    "vibspeed", "vibmode", "vibrato",   "treble2", "bass2",        "middle2",  "bright2", "input"};

// How loud the springs come back with Reverb at 10, against the note itself, and how
// far Intensity at 10 pulls the power tubes down. Neither is in the drawing.
constexpr float reverbReturn = 2.0f, deepestSway = 0.9f;

// What each knob is called where the panel doesn't say, and where it stands on a new amp.
constexpr std::array<const char*, AmpBlock::numParams> names{
    "Gain",   "Bass",     "Middle",    "Treble",   "Presence",      "Depth",     "Master",   "Bright",
    "Reverb", "Speed",    "Intensity", "Cut",      "Mid Frequency", "Low Boost", "Volume 2", "Volume 3",
    "Speed",  "Vib-Trem", "Vibrato",   "Treble 2", "Bass 2",        "Middle 2",  "Bright 2", "Input"};
constexpr std::array<float, AmpBlock::numParams> standsAt{
    5.0f, 5.0f, 5.0f, 5.0f, 5.0f, 3.0f, 5.0f, 0.0f, 3.0f, 5.0f, 0.0f, 0.0f,
    1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 5.0f, 5.0f, 5.0f, 0.0f, 0.0f};

std::vector<ParamSpec> ampParams(const AmpModel& model)
{
    std::vector<ParamSpec> specs;
    for (const auto word : std::string_view(model.panel) | std::views::split(' '))
    {
        const std::string_view entry(word.begin(), word.end());
        const auto equals = entry.find('=');
        const auto id = entry.substr(0, equals);
        const auto p = static_cast<std::size_t>(
            std::ranges::find(ids, id, [](const char* known) { return std::string_view(known); }) - ids.begin());
        jassert(p < ids.size());
        // An underscore in a printed name is a space.
        std::string name(equals == std::string_view::npos ? std::string_view(names[p]) : entry.substr(equals + 1));
        std::ranges::replace(name, '_', ' ');
        if (p == AmpBlock::MidFrequency)
        {
            std::vector<std::string> positions;
            for (const float hz : model.midSwitchHz)
                positions.push_back(hz < 1000.0f ? juce::String(hz, 0).toStdString() + " Hz"
                                                 : juce::String(hz / 1000.0f, 0).toStdString() + " kHz");
            specs.push_back(choice(std::string(id), name, positions, 1));
        }
        else if (p == AmpBlock::LowBoost || p == AmpBlock::Vibrato || p == AmpBlock::Bright2)
            specs.push_back(toggle(std::string(id), name, false));
        else if (p == AmpBlock::Input && model.secondChannel != nullptr)
            specs.push_back(choice(std::string(id), name, {"Normal 1", "Normal 2", "Vibrato 1", "Vibrato 2"}, 2));
        else if (p == AmpBlock::Input)
            specs.push_back(choice(std::string(id), name, {"1", "2"}, 0));
        else if (p == AmpBlock::VibSpeed)
            specs.push_back(choice(std::string(id), name, {"Slow", "Medium", "Fast"}, 1));
        else if (p == AmpBlock::VibMode)
            specs.push_back(choice(std::string(id), name, {"Vib", "Trem"}, 0));
        else if (p != AmpBlock::Bright)
            specs.push_back(continuous(std::string(id), name, 0.0f, 10.0f, standsAt[p]));
        else if (model.hasBright())
            specs.push_back(toggle("bright", name, false));
    }
    return specs;
}

} // namespace

AmpBlock::AmpBlock(const AmpModel& model) : Block(model.type, ampParams(model)), amp(model)
{
    for (std::size_t p = 0; p < numParams; ++p)
        at[p] = params().indexOf(ids[p]);
    if (at[Reverb] >= 0)
    {
        jassert(amp.reverbInto >= 0);
        tank = std::make_unique<SpringReverbPedal>();
        tank->params().set("mix", 100.0f);
    }
    if (amp.secondChannel != nullptr || amp.vibratoChannel != nullptr)
        side = std::make_unique<SideChannels>(amp.secondChannel, amp.vibratoChannel);
}

float AmpBlock::knob(Param p, float without) const noexcept
{
    return at[p] < 0 ? without : params().get(at[p]) / 10.0f;
}

double AmpBlock::tailSeconds() const noexcept { return tank != nullptr ? tank->tailSeconds() : 0.0; }

AmpBlock::~AmpBlock() = default;

void AmpBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    osRate = sampleRate * oversamplingFactor;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
    oversampling->initProcessing(static_cast<std::size_t>(spec.maxBlockSize));
    latency = static_cast<int>(std::lround(oversampling->getLatencyInSamples()));

    curves = curvesOf(amp);
    for (std::size_t s = 0; s < AmpModel::maxStages; ++s)
        shelfCut[s] = 1.0f - dsp::dbToGain(-amp.preamp[s].shelfDb);
    const std::shared_ptr<const dsp::SingleEndedSolved> oneTube =
        amp.onePower.tube != nullptr ? std::make_shared<const dsp::SingleEndedSolved>(amp.onePower) : nullptr;
    for (auto& ch : channels)
    {
        ch.inputHighPass.setLowPass(sampleRate, amp.inputHighPassHz);
        if (const auto* in = amp.secondInput)
        {
            ch.second[0].set(dsp::Biquad::Type::LowShelf, osRate, in->lowHz, 0.5, in->lowDb);
            ch.second[1].set(dsp::Biquad::Type::HighShelf, osRate, in->highHz, 0.5, in->highDb);
            // The first channel's brightness as it is with its volume at noon, where the figures were taken.
            setBright(ch.second[2], amp, in->keepsBright, 0.5f, osRate);
        }
        for (std::size_t s = 0; s < static_cast<std::size_t>(amp.stages); ++s)
        {
            ch.shelf[s].setLowPass(osRate, amp.preamp[s].shelfHz);
            ch.coupling[s].setLowPass(osRate, amp.preamp[s].couplingHz);
            ch.dark[s].setLowPass(osRate, amp.preamp[s].darkHz);
        }
        ch.outputDc.setLowPass(sampleRate, 10.0);
        ch.sagEnvelope.prepare(osRate, 0.004, 0.12);
        if (amp.power.tube != nullptr)
            ch.power.prepare(dsp::solved(amp.power), osRate);
        if (oneTube != nullptr)
            ch.onePower.prepare(oneTube, osRate);
    }

    feedStack();
    if (amp.drawn())
        workInVolts();

    preGain.prepare(osRate, 0.03);
    secondGain.prepare(osRate, 0.03);
    sendGain.prepare(sampleRate, 0.03);
    powerGain.prepare(osRate, 0.03);
    outputGain.prepare(sampleRate, 0.03);
    reverbGain.prepare(osRate, 0.03);
    swayDepth.prepare(osRate, 0.03);
    if (amp.lamp != nullptr)
    {
        lamp.prepare(*amp.lamp, osRate);
        lampOnAbove = static_cast<float>(std::cos(std::numbers::pi * amp.lamp->litShare));
    }
    if (tank != nullptr)
    {
        tank->prepare(spec);
        wet.assign(static_cast<std::size_t>(spec.maxBlockSize), 0.0f);
        wetRight = wet;
    }
    if (side != nullptr)
    {
        side->prepare(sampleRate, spec.maxBlockSize,
                      {stack.sourceOhms, stack.loadOhms, bassShare(0.5f), middleShare(0.5f), trebleShare(0.5f)});
        sideOversampling = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
        sideOversampling->initProcessing(static_cast<std::size_t>(spec.maxBlockSize));
    }
    lastKnobs.fill(-1.0f);
    reset();
}

// What the passive stack passes at 1 kHz with its knobs at noon. An amp worked out from its drawing
// loses that much, as the real one does; in the others the next stage is taken to make it up.
void AmpBlock::feedStack() noexcept
{
    stack = amp.stack;
    stackRecovery = stackPasses = 1.0f;
    if (amp.tonePotOhms > 0.0)
        return; // its one Tone is part of the volumes' network
    if (amp.drawn() && amp.stackAfter > 0)
    {
        // The plate before the stack feeds it through its own resistance, and the volume pot loads it.
        // That plate's curve already has the stack's load at 1 kHz on it, so that much is given back.
        const auto before = static_cast<std::size_t>(amp.stackAfter - 1);
        stack.sourceOhms = curves.outputOhms[before];
        stack.loadOhms = stackBeforeVolume() ? volumePotOhms : amp.masterPotOhms;
        const double load = amp.preamp[before].valve.loadOhms;
        stackRecovery = static_cast<float>((load + stack.sourceOhms) / load);
    }
    if (amp.eq == nullptr)
    {
        dsp::ToneStack probe;
        probe.set(stack, osRate, bassShare(0.5f), middleShare(0.5f), trebleShare(0.5f));
        stackPasses = stackRecovery * static_cast<float>(std::max(1.0e-3, probe.magnitudeAt(1000.0, osRate)));
    }
    if (!amp.drawn())
        stackRecovery = 1.0f / stackPasses;
}

// An amp worked out from its drawing carries the signal in volts: how a sample, the side channels and the
// springs are scaled to that.
void AmpBlock::workInVolts() noexcept
{
    inScale = static_cast<float>(dsp::fullScaleVolts) * amp.inputPasses;
    // A side channel's level is given against this one's with every knob alike.
    sideScale = inScale * stackPasses;
    for (std::size_t s = 0; s < static_cast<std::size_t>(amp.stages); ++s)
    {
        // At 1 kHz, where the level is given: a stage's step lets through 1 - cut / (1 + jf/corner).
        const float ratio = 1000.0f / std::max(1.0f, amp.preamp[s].shelfHz);
        const float kept = 1.0f - shelfCut[s] / (1.0f + ratio * ratio),
                    turned = shelfCut[s] * ratio / (1.0f + ratio * ratio);
        sideScale *= std::abs(curves.gain[s]) * std::sqrt(kept * kept + turned * turned);
    }
    // How hard the springs are driven isn't in any drawing: with the volume at noon they get
    // the note at the level it came in at, as they always did.
    tankVolts = inScale * amp.volumeShare(0.5f) * (stackBeforeVolume() ? stackPasses : 1.0f);
    for (std::size_t s = 0; s < static_cast<std::size_t>(amp.volumeAfter); ++s)
        tankVolts *= std::abs(curves.gain[s]);
    // The springs come back as loud against the note as they did when a tube that amplified it
    // 7 dB stood between the two, whatever stands there now. On the amps done from their drawings that is
    // inside what the service manual's drive and a measured tank come to (SOURCES.md, Reverb).
    float gained = !stackBeforeVolume() && amp.stackAfter < amp.reverbInto ? stackPasses : 1.0f;
    for (int s = amp.volumeAfter; s < amp.reverbInto; ++s)
        gained *= std::abs(curves.gain[static_cast<std::size_t>(s)]);
    returnScale = tankVolts * gained / dsp::dbToGain(7.0f);
}

// The bass pot is an audio taper and the treble pot linear, unless the amp's parts list says otherwise.
double AmpBlock::bassShare(float turned) const noexcept
{
    return amp.drawn() ? potTaper(turned, amp.pots[2]) : std::pow(turned, 2.0);
}

double AmpBlock::trebleShare(float turned) const noexcept
{
    return amp.drawn() ? potTaper(turned, amp.pots[1]) : turned;
}

double AmpBlock::middleShare(float turned) const noexcept
{
    // No Middle knob: a fixed resistor, which the tone circuit has as its pot half way.
    return amp.drawn() && at[Middle] >= 0 ? potTaper(turned, amp.pots[3]) : turned;
}

void AmpBlock::reset() noexcept
{
    // Cleared, the two sides are alike.
    alikeSamples = 0;
    asOne = true;
    if (oversampling != nullptr)
        oversampling->reset();
    for (auto& ch : channels)
    {
        ch.inputHighPass.reset();
        ch.bright.reset();
        ch.volumes.reset();
        for (auto& filter : ch.lowSwitch)
            filter.reset();
        for (auto& filter : ch.second)
            filter.reset();
        for (auto* filters : {&ch.shelf, &ch.coupling, &ch.dark})
            for (auto& f : *filters)
                f.reset();
        ch.stack.reset();
        for (auto& f : ch.eq)
            f.reset();
        ch.presence.reset();
        ch.cut.reset();
        ch.depth.reset();
        ch.outputDc.reset();
        ch.sagEnvelope.reset();
        if (amp.power.tube != nullptr)
            ch.power.reset();
        if (amp.onePower.tube != nullptr)
            ch.onePower.reset();
    }
    if (tank != nullptr)
        tank->reset();
    wetBefore = 0.0f;
    swayCos = 1.0f;
    swaySin = 0.0f;
    lamp.reset();
    lastKnobs.fill(-1.0f);
    updateFilters();
    if (sideOversampling != nullptr)
    {
        side->reset();
        sideOversampling->reset();
    }
    for (auto* ramp : {&preGain, &secondGain, &powerGain, &outputGain, &reverbGain, &swayDepth, &sendGain})
        ramp->reset(ramp->targetValue());
}

void AmpBlock::setLowSwitch(Channel& ch) noexcept
{
    if (at[LowBoost] >= 0 && params().getBool(at[LowBoost]))
    {
        ch.lowSwitch[0].set(dsp::Biquad::Type::LowShelf, sampleRate, amp.lowSwitch->liftHz, 0.7, amp.lowSwitch->liftDb);
        ch.lowSwitch[1].set(dsp::Biquad::Type::Peak, sampleRate, amp.lowSwitch->dipHz, 0.7, amp.lowSwitch->dipDb);
    }
    else
        for (auto& filter : ch.lowSwitch)
            filter.setBypass();
}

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

void AmpBlock::updateFilters() noexcept
{
    std::array<float, numParams> knobs{};
    for (int i = 0; i < params().size(); ++i)
        knobs[static_cast<std::size_t>(i)] = params().get(i);
    if (knobs == lastKnobs)
        return;
    const auto moved = [&](Param p) {
        const auto i = static_cast<std::size_t>(std::max(0, at[p]));
        return at[p] >= 0 && knobs[i] != lastKnobs[i];
    };
    const bool toneChanged = moved(Bass) || moved(Middle) || moved(Treble) || moved(MidFrequency);
    lastKnobs = knobs;

    const float gain = knob(Gain);
    // With no switch on the panel, the capacitor is soldered in.
    const bool bright = amp.hasBright() && (at[Bright] < 0 || params().getBool(at[Bright]));
    setVolumes(bright);
    // The springs hear the note as it leaves the volume control, taking the tubes before it as clean.
    float send =
        preGain.targetValue() * inScale / tankVolts * (amp.drawn() && stackBeforeVolume() ? stackPasses : 1.0f);
    for (std::size_t s = 0; s < static_cast<std::size_t>(amp.volumeAfter); ++s)
        send *= std::abs(curves.gain[s]);
    sendGain.setTarget(send);

    // With no Middle knob, the fixed resistor is its noon.
    const double l = bassShare(knob(Bass)), m = middleShare(knob(Middle, 0.5f)), t = trebleShare(knob(Treble));
    // An amp with neither knob has neither lift.
    // Where the drawing's own Presence circuit is worked out, the power section has the knob.
    const bool presenceDrawn = amp.power.tailFootOhms > 0.0;
    // A Presence pot in series with its capacitor is a reverse-log one: the audio taper turned round.
    const float presenceShare =
        amp.power.presencePotOhms > 0.0 ? 1.0f - potTaper(1.0f - knob(Presence)) : knob(Presence);
    const float presenceDb = presenceDrawn ? 0.0f : -3.0f + 9.0f * knob(Presence, 1.0f / 3.0f);
    const float depthDb = 8.0f * knob(Depth);
    if (amp.cut != nullptr)
    {
        // An audio-taper pot wired as a rheostat: all of it in at 0, none at 10.
        const double turned = amp.cut->potOhms * std::pow(1.0 - knob(Cut), 2.0);
        const double r = turned * amp.cut->acrossOhms / (turned + amp.cut->acrossOhms);
        pastCut = static_cast<float>(r / (r + amp.cut->sourceOhms));
        for (auto& ch : channels)
            ch.cut.setLowPass(osRate, 1.0 / (2.0 * std::numbers::pi * (r + amp.cut->sourceOhms) * amp.cut->farads));
    }
    // Where Middle works: fixed, or wherever the amp's switch puts it.
    const double midHz =
        amp.eq == nullptr      ? 0.0
        : at[MidFrequency] < 0 ? amp.eq->midHz
                               : amp.midSwitchHz[static_cast<std::size_t>(params().getInt(at[MidFrequency]))];
    for (auto& ch : channels)
    {
        if (toneChanged && amp.eq != nullptr)
        {
            using Type = dsp::Biquad::Type;
            const auto turn = [this](Param p) { return 2.0f * knob(p, 0.5f) - 1.0f; };
            ch.eq[0].set(Type::LowShelf, osRate, amp.eq->lowHz, 0.6, amp.eq->lowDb * turn(Bass));
            ch.eq[1].set(Type::Peak, osRate, midHz, 0.6, amp.eq->midCentreDb + amp.eq->midDb * turn(Middle));
            ch.eq[2].set(Type::HighShelf, osRate, amp.eq->highHz, 0.6, amp.eq->highDb * turn(Treble));
        }
        else if (toneChanged && amp.tonePotOhms == 0.0)
            ch.stack.set(stack, osRate, l, m, t);
        setLowSwitch(ch);
        setBright(ch.bright, amp, bright && !amp.volumesMeet(), gain, osRate);
        ch.presence.set(dsp::Biquad::Type::HighShelf, osRate, amp.presenceHz, 0.7, presenceDb);
        if (presenceDrawn)
            ch.power.setPresence(presenceShare);
        ch.depth.set(dsp::Biquad::Type::Peak, osRate, amp.depthHz, 0.8, depthDb);
    }

    // Master drives the power stage; past the point where it clips, the output stops
    // rising, as a real amp does. An amp without one is always at its full drive.
    if (amp.drawn())
        powerGain.setTarget(at[Master] < 0 ? 1.0f : potTaper(knob(Master), amp.masterPot));
    else
        powerGain.setTarget(dsp::dbToGain(-24.0f + (amp.powerGainDb + 24.0f) * knob(Master, 1.0f)));
    outputGain.setTarget(dsp::dbToGain(amp.outputDb));
    reverbGain.setTarget(reverbReturn * knob(Reverb) * returnScale);
    setTremolo();
}

void AmpBlock::setTremolo() noexcept
{
    // With a lamp, what sways is how much of the Intensity pot stands between the signal and the lamp's
    // resistor: the pot is wired backwards, so all of it at 0 and none at 10.
    double hz = amp.slowestHz * std::pow(amp.fastestHz / amp.slowestHz, knob(Speed));
    if (const BiasTremolo* sway = amp.biasTremolo)
    {
        // Speed's pot is reverse audio and wired backwards, all of it in at 0; Intensity's is linear (the
        // AA1164 layout: 3.0M-RA and 250K-L).
        const float left = sway->speedPotOhms * potTaper(1.0f - knob(Speed), Taper::audio10);
        std::size_t k = 1;
        while (k + 1 < sway->speeds.size() && sway->speeds[k].potOhms > left)
            ++k;
        const auto &from = sway->speeds[k - 1], &to = sway->speeds[k];
        const float along = (from.potOhms - left) / (from.potOhms - to.potOhms);
        hz = from.hz + (to.hz - from.hz) * along;
        static constexpr std::array<float, 6> track{0.0f, 0.1f, 0.25f, 0.5f, 0.75f, 1.0f};
        const std::array<float, 6> share{
            0.0f, sway->shares[0], sway->shares[1], sway->shares[2], sway->shares[3], 1.0f};
        const float behind = knob(Intensity);
        std::size_t t = 1;
        while (t + 1 < track.size() && track[t] < behind)
            ++t;
        const float part =
            share[t - 1] + (share[t] - share[t - 1]) * (behind - track[t - 1]) / (track[t] - track[t - 1]);
        swayDepth.setTarget((from.volts + (to.volts - from.volts) * along) * part);
    }
    else
        swayDepth.setTarget(
            amp.lamp != nullptr ? potTaper(1.0f - knob(Intensity), Taper::audio30) : deepestSway * knob(Intensity));
    if (at[Speed] < 0)
        return;
    const double turn = 2.0 * std::numbers::pi * hz / osRate;
    swayStepCos = static_cast<float>(std::cos(turn));
    swayStepSin = static_cast<float>(std::sin(turn));
}

void AmpBlock::describe(nlohmann::json& j) const
{
    j["model"] = amp.name;
    j["defaultCab"] = amp.defaultCab;
    j["stages"] = amp.stages;
}

} // namespace openrig::gear
