#include "gear/amps/AmpBlock.h"

#include "dsp/Util.h"
#include "gear/stomps/EchoPedals.h"

#include <nlohmann/json.hpp>

#include <numbers>
#include <ranges>

namespace openrig::gear {

using namespace engine;

namespace {

// Asymmetric triode transfer curve: the positive swing (grid conduction)
// clips early and hard, the negative swing (towards cutoff) later and
// softer. The asymmetry makes even harmonics.
inline float triode(float v) noexcept { return v >= 0.0f ? std::tanh(v) : 1.6f * std::tanh(v * (1.0f / 1.6f)); }

inline float clip(const PreampStage& s, float v) noexcept { return s.hard ? dsp::hardClip(v) : triode(v); }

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

    for (std::size_t s = 0; s < AmpModel::maxStages; ++s)
    {
        stageGain[s] = dsp::dbToGain(amp.preamp[s].gainDb);
        shelfCut[s] = 1.0f - dsp::dbToGain(-amp.preamp[s].shelfDb);
        stageOffset[s] = clip(amp.preamp[s], amp.preamp[s].bias);
    }
    for (auto& ch : channels)
    {
        ch.inputHighPass.setLowPass(sampleRate, amp.inputHighPassHz);
        if (const auto* in = amp.secondInput)
        {
            ch.second[0].set(dsp::Biquad::Type::LowShelf, sampleRate, in->lowHz, 0.5, in->lowDb);
            ch.second[1].set(dsp::Biquad::Type::HighShelf, sampleRate, in->highHz, 0.5, in->highDb);
            // The first channel's brightness as it is with its volume at noon, where the figures were taken.
            setBright(ch.second[2], amp, in->keepsBright, 0.5f, sampleRate);
        }
        for (std::size_t s = 0; s < static_cast<std::size_t>(amp.stages); ++s)
        {
            ch.shelf[s].setLowPass(osRate, amp.preamp[s].shelfHz);
            ch.coupling[s].setLowPass(osRate, amp.preamp[s].couplingHz);
            ch.dark[s].setLowPass(osRate, amp.preamp[s].darkHz);
        }
        ch.outputDc.setLowPass(sampleRate, 10.0);
        ch.sagEnvelope.prepare(osRate, 0.004, 0.12);
    }

    // The passive stack loses a lot of level; the next stage makes it up.
    // Normalise to the stack's 1 kHz gain at noon.
    if (amp.eq == nullptr)
    {
        dsp::ToneStack probe;
        probe.set(amp.stack, osRate, 0.25, 0.5, 0.5);
        stackRecovery = static_cast<float>(1.0 / std::max(1.0e-3, probe.magnitudeAt(1000.0, osRate)));
    }

    preGain.prepare(sampleRate, 0.03);
    secondGain.prepare(sampleRate, 0.03);
    powerGain.prepare(osRate, 0.03);
    outputGain.prepare(sampleRate, 0.03);
    reverbGain.prepare(osRate, 0.03);
    swayDepth.prepare(osRate, 0.03);
    if (tank != nullptr)
    {
        tank->prepare(spec);
        wet.assign(static_cast<std::size_t>(spec.maxBlockSize), 0.0f);
        wetRight = wet;
    }
    if (side != nullptr)
    {
        side->prepare(sampleRate, spec.maxBlockSize);
        sideOversampling = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
        sideOversampling->initProcessing(static_cast<std::size_t>(spec.maxBlockSize));
    }
    lastKnobs.fill(-1.0f);
    reset();
}

void AmpBlock::reset() noexcept
{
    if (oversampling != nullptr)
        oversampling->reset();
    for (auto& ch : channels)
    {
        ch.inputHighPass.reset();
        ch.bright.reset();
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
    }
    if (tank != nullptr)
        tank->reset();
    wetBefore = 0.0f;
    swayCos = 1.0f;
    swaySin = 0.0f;
    lastKnobs.fill(-1.0f);
    updateFilters();
    if (sideOversampling != nullptr)
    {
        side->reset();
        sideOversampling->reset();
    }
    for (auto* ramp : {&preGain, &secondGain, &powerGain, &outputGain, &reverbGain, &swayDepth})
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
    // Beside other channels, this one's volume has to close all the way too.
    const bool manyVolumes = side != nullptr || amp.secondInput != nullptr;
    preGain.setTarget(
        plugged(false) *
        (manyVolumes ? sideVolume(Gain) : dsp::dbToGain(amp.gainMinDb + (amp.gainMaxDb - amp.gainMinDb) * gain)));
    if (amp.secondInput != nullptr)
        secondGain.setTarget(sideVolume(Volume2) * dsp::dbToGain(amp.secondInput->levelDb));

    // Bass pot is audio taper; mid and treble are linear. With no Middle knob, the fixed resistor is its noon.
    const double l = std::pow(knob(Bass), 2.0), m = knob(Middle, 0.5f), t = knob(Treble);
    // With no switch on the panel, the capacitor is soldered in.
    const bool bright = amp.hasBright() && (at[Bright] < 0 || params().getBool(at[Bright]));
    // An amp with neither knob has neither lift.
    const float presenceDb = -3.0f + 9.0f * knob(Presence, 1.0f / 3.0f);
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
        else if (toneChanged)
            ch.stack.set(amp.stack, osRate, l, m, t);
        setLowSwitch(ch);
        setBright(ch.bright, amp, bright, gain, sampleRate);
        ch.presence.set(dsp::Biquad::Type::HighShelf, osRate, amp.presenceHz, 0.7, presenceDb);
        ch.depth.set(dsp::Biquad::Type::Peak, osRate, amp.depthHz, 0.8, depthDb);
    }

    // Master drives the power stage; past the point where it clips, the output stops
    // rising, as a real amp does. An amp without one is always at its full drive.
    powerGain.setTarget(dsp::dbToGain(-24.0f + (amp.powerGainDb + 24.0f) * knob(Master, 1.0f)));
    outputGain.setTarget(dsp::dbToGain(amp.outputDb));
    reverbGain.setTarget(reverbReturn * knob(Reverb));
    swayDepth.setTarget(deepestSway * knob(Intensity));
    if (at[Speed] < 0)
        return;
    const double turn =
        2.0 * std::numbers::pi * amp.slowestHz * std::pow(amp.fastestHz / amp.slowestHz, knob(Speed)) / osRate;
    swayStepCos = static_cast<float>(std::cos(turn));
    swayStepSin = static_cast<float>(std::sin(turn));
}

void AmpBlock::inputs(float* const* io, int numChannels, int numSamples) noexcept
{
    const auto preState = preGain, secondState = secondGain;
    for (int c = 0; c < numChannels; ++c)
    {
        auto ramp = preState, second = secondState;
        auto& ch = channels[static_cast<std::size_t>(c)];
        float* d = io[c];
        if (amp.secondInput == nullptr)
            for (int i = 0; i < numSamples; ++i)
                d[i] = ch.bright.process(ch.inputHighPass.highPass(d[i]) * ramp.next());
        else
            for (int i = 0; i < numSamples; ++i)
            {
                const float in = ch.inputHighPass.highPass(d[i]);
                const float other = ch.second[2].process(ch.second[1].process(ch.second[0].process(in)));
                d[i] = ch.bright.process(in * ramp.next()) + other * second.next();
            }
        if (amp.lowSwitch != nullptr)
            for (int i = 0; i < numSamples; ++i)
                d[i] = ch.lowSwitch[1].process(ch.lowSwitch[0].process(d[i]));
        if (c == numChannels - 1)
        {
            preGain = ramp;
            secondGain = second;
        }
    }
}

// A side channel's volume: the main knob's range, and silent at the bottom of its travel.
float AmpBlock::sideVolume(Param p) const noexcept
{
    const float k = knob(p);
    return dsp::dbToGain(amp.gainMinDb + (amp.gainMaxDb - amp.gainMinDb) * k) * std::min(1.0f, k * 10.0f);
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
    side->set({.second = sideVolume(Volume2) * plugged(true),
               .vibrato = sideVolume(Volume3),
               .speed = at[VibSpeed] < 0 ? 1 : params().getInt(at[VibSpeed]),
               .tremolo = at[VibMode] >= 0 && params().getInt(at[VibMode]) == 1,
               .running = at[Vibrato] >= 0 && params().getBool(at[Vibrato]),
               .bass = std::pow(knob(Bass2, 0.5f), 2.0),
               .middle = knob(Middle2, 0.5f),
               .treble = knob(Treble2, 0.5f),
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
    std::copy_n(dry, n, wet.begin());
    std::copy_n(dry, n, wetRight.begin());
    float* both[2] = {wet.data(), wetRight.data()};
    tank->process(both, 2, numSamples);
    for (std::size_t i = 0; i < n; ++i)
        wet[i] = 0.5f * (wet[i] + wetRight[i]);
}

// One channel at the tubes' rate: the preamp stages with the tone controls
// where the circuit has them, then the power stage.
void AmpBlock::tubes(Channel& ch, float* d, const float* join, int n, bool last) noexcept
{
    auto drive = powerGain, back = reverbGain, deep = swayDepth;
    float c = swayCos, s = swaySin;
    const auto toneControls = [&](float v) {
        return amp.eq == nullptr ? ch.stack.process(v) * stackRecovery
                                 : ch.eq[2].process(ch.eq[1].process(ch.eq[0].process(v)));
    };
    for (int i = 0; i < n; ++i)
    {
        float x = d[i];
        for (int st = 0; st < amp.stages; ++st)
        {
            if (st == amp.stackAfter)
                x = toneControls(x);
            if (tank != nullptr && st == amp.reverbInto)
            {
                const auto k = static_cast<std::size_t>(i / oversamplingFactor);
                const float from = k == 0 ? wetBefore : wet[k - 1];
                x += back.next() * (from + (wet[k] - from) * static_cast<float>(i % oversamplingFactor) * 0.25f);
            }
            const auto k = static_cast<std::size_t>(st);
            if (shelfCut[k] != 0.0f) // most stages have none
                x -= shelfCut[k] * ch.shelf[k].lowPass(x);
            // Each stage inverts the signal.
            x = -(clip(amp.preamp[k], x * stageGain[k] + amp.preamp[k].bias) - stageOffset[k]);
            x = ch.dark[k].lowPass(ch.coupling[k].highPass(x));
        }
        if (amp.stackAfter == amp.stages)
            x = toneControls(x);
        if (join != nullptr)
            x += join[i];
        x = ch.depth.process(ch.presence.process(x));
        if (amp.cut != nullptr)
            x = pastCut * x + (1.0f - pastCut) * ch.cut.lowPass(x);
        // Supply sag: heavy playing pulls the drive down a little.
        const float env = ch.sagEnvelope.process(x * drive.value());
        float push = drive.next() / (1.0f + amp.sag * env);
        if (at[Intensity] >= 0)
        {
            // The bias sways, and with it how hard the power tubes are driven.
            push *= 1.0f - deep.next() * (0.5f - 0.5f * c);
            const float turned = c * swayStepCos - s * swayStepSin;
            s = s * swayStepCos + c * swayStepSin;
            c = turned;
        }
        // A matched pair is even-handed, so mostly odd harmonics. A single tube reaches one end of its swing
        // before the other.
        d[i] = amp.singleEnded ? triode(x * push) : std::tanh(x * push);
    }
    if (last)
    {
        powerGain = drive;
        reverbGain = back;
        swayDepth = deep;
        // Rounding would let the point drift off its circle.
        const float size = std::sqrt(c * c + s * s);
        swayCos = c / size;
        swaySin = s / size;
    }
}

void AmpBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    numChannels = std::min(numChannels, 2);
    updateFilters();
    if (side != nullptr)
        otherChannels(io, numChannels, numSamples);

    inputs(io, numChannels, numSamples);
    if (tank != nullptr && numChannels > 0 && numSamples > 0)
        springs(io[0], numSamples);

    juce::dsp::AudioBlock<float> block(io, static_cast<std::size_t>(numChannels), static_cast<std::size_t>(numSamples));
    auto up = oversampling->processSamplesUp(block);
    for (int c = 0; c < numChannels; ++c)
        tubes(channels[static_cast<std::size_t>(c)], up.getChannelPointer(static_cast<std::size_t>(c)),
              side != nullptr ? joining[static_cast<std::size_t>(c)] : nullptr, static_cast<int>(up.getNumSamples()),
              c == numChannels - 1);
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

void AmpBlock::describe(nlohmann::json& j) const
{
    j["model"] = amp.name;
    j["defaultCab"] = amp.defaultCab;
    j["stages"] = amp.stages;
}

} // namespace openrig::gear
