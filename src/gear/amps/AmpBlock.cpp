#include "gear/amps/AmpBlock.h"

#include "dsp/Util.h"

#include <nlohmann/json.hpp>

namespace openrig::gear {

using namespace engine;

namespace {

// Asymmetric triode transfer curve: the positive swing (grid conduction)
// clips early and hard, the negative swing (towards cutoff) later and
// softer. The asymmetry makes even harmonics.
inline float triode(float v) noexcept { return v >= 0.0f ? std::tanh(v) : 1.6f * std::tanh(v * (1.0f / 1.6f)); }

inline float stage(const AmpModel& amp, float v) noexcept { return amp.solidState ? dsp::hardClip(v) : triode(v); }

// Push-pull power stage: symmetric, so mostly odd harmonics.
inline float powerStage(float v) noexcept { return std::tanh(v); }

float knob01(const ParamSet& p, int i) noexcept { return p.get(i) / 10.0f; }

std::vector<ParamSpec> ampParams(const AmpModel& model)
{
    std::vector<ParamSpec> specs{
        continuous("gain", "Gain", 0.0f, 10.0f, 5.0f),         continuous("bass", "Bass", 0.0f, 10.0f, 5.0f),
        continuous("middle", "Middle", 0.0f, 10.0f, 5.0f),     continuous("treble", "Treble", 0.0f, 10.0f, 5.0f),
        continuous("presence", "Presence", 0.0f, 10.0f, 5.0f), continuous("depth", "Depth", 0.0f, 10.0f, 3.0f),
        continuous("master", "Master", 0.0f, 10.0f, 5.0f)};
    if (model.hasBright())
        specs.push_back(toggle("bright", "Bright", false));
    return specs;
}

} // namespace

AmpBlock::AmpBlock(const AmpModel& model) : Block(model.type, ampParams(model)), amp(model) {}

AmpBlock::~AmpBlock() = default;

void AmpBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    osRate = sampleRate * oversamplingFactor;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
    oversampling->initProcessing(static_cast<std::size_t>(spec.maxBlockSize));
    latency = static_cast<int>(std::lround(oversampling->getLatencyInSamples()));

    for (int s = 0; s < 3; ++s)
        stageOffset[static_cast<std::size_t>(s)] = stage(amp, amp.stageBias[static_cast<std::size_t>(s)]);
    for (auto& ch : channels)
    {
        ch.inputHighPass.setLowPass(sampleRate, amp.inputHighPassHz);
        for (auto& f : ch.coupling)
            f.setLowPass(osRate, amp.couplingHz);
        for (auto& f : ch.miller)
            f.setLowPass(osRate, amp.millerHz);
        ch.outputDc.setLowPass(sampleRate, 10.0);
        ch.sagEnvelope.prepare(osRate, 0.004, 0.12);
    }

    // The passive stack loses a lot of level; the next stage makes it up.
    // Normalise to the stack's 1 kHz gain at noon.
    dsp::ToneStack probe;
    probe.set(amp.stack, osRate, 0.25, 0.5, 0.5);
    stackRecovery = static_cast<float>(1.0 / std::max(1.0e-3, probe.magnitudeAt(1000.0, osRate)));

    preGain.prepare(sampleRate, 0.03);
    powerGain.prepare(osRate, 0.03);
    outputGain.prepare(sampleRate, 0.03);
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
        for (auto& f : ch.coupling)
            f.reset();
        for (auto& f : ch.miller)
            f.reset();
        ch.stack.reset();
        ch.presence.reset();
        ch.depth.reset();
        ch.outputDc.reset();
        ch.sagEnvelope.reset();
    }
    lastKnobs.fill(-1.0f);
    updateFilters();
    preGain.reset(preGain.targetValue());
    powerGain.reset(powerGain.targetValue());
    outputGain.reset(outputGain.targetValue());
}

void AmpBlock::updateFilters() noexcept
{
    std::array<float, Bright + 1> knobs{};
    for (int i = 0; i < params().size(); ++i)
        knobs[static_cast<std::size_t>(i)] = params().get(i);
    if (knobs == lastKnobs)
        return;
    const bool toneChanged =
        knobs[Bass] != lastKnobs[Bass] || knobs[Middle] != lastKnobs[Middle] || knobs[Treble] != lastKnobs[Treble];
    lastKnobs = knobs;

    const float gain = knob01(params(), Gain);
    preGain.setTarget(dsp::dbToGain(amp.gainMinDb + (amp.gainMaxDb - amp.gainMinDb) * gain));

    // Bass pot is audio taper; mid and treble are linear.
    const double l = std::pow(knob01(params(), Bass), 2.0), m = knob01(params(), Middle), t = knob01(params(), Treble);
    // The bright cap matters less as the gain pot opens up.
    const float brightDb = amp.hasBright() && params().getBool(Bright) ? amp.brightDb * (1.0f - 0.8f * gain) : 0.0f;
    const float presenceDb = -3.0f + 9.0f * knob01(params(), Presence);
    const float depthDb = 8.0f * knob01(params(), Depth);
    for (auto& ch : channels)
    {
        if (toneChanged)
            ch.stack.set(amp.stack, osRate, l, m, t);
        if (brightDb > 0.05f)
            ch.bright.set(dsp::Biquad::Type::HighShelf, sampleRate, 1200.0, 0.6, brightDb);
        else
            ch.bright.setBypass();
        ch.presence.set(dsp::Biquad::Type::HighShelf, osRate, amp.presenceHz, 0.7, presenceDb);
        ch.depth.set(dsp::Biquad::Type::Peak, osRate, amp.depthHz, 0.8, depthDb);
    }

    // Master drives the power stage; past the point where it clips, the
    // output stops rising, as a real amp does.
    const float master = knob01(params(), Master);
    powerGain.setTarget(stackRecovery * dsp::dbToGain(-24.0f + (amp.powerGainDb + 24.0f) * master));
    outputGain.setTarget(dsp::dbToGain(amp.outputDb));
}

void AmpBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    numChannels = std::min(numChannels, 2);
    updateFilters();

    // Input stage at the base rate: input high-pass, gain pot, bright cap.
    const auto preState = preGain;
    for (int c = 0; c < numChannels; ++c)
    {
        auto ramp = preState;
        auto& ch = channels[static_cast<std::size_t>(c)];
        float* d = io[c];
        for (int i = 0; i < numSamples; ++i)
            d[i] = ch.bright.process(ch.inputHighPass.highPass(d[i]) * ramp.next());
        if (c == numChannels - 1)
            preGain = ramp;
    }

    juce::dsp::AudioBlock<float> block(io, static_cast<std::size_t>(numChannels), static_cast<std::size_t>(numSamples));
    auto up = oversampling->processSamplesUp(block);
    const int n = static_cast<int>(up.getNumSamples());
    std::array<float, 3> stageGain{};
    for (std::size_t s = 0; s < 3; ++s)
        stageGain[s] = dsp::dbToGain(amp.stageGainDb[s]);

    const auto powerState = powerGain;
    for (int c = 0; c < numChannels; ++c)
    {
        auto ramp = powerState;
        auto& ch = channels[static_cast<std::size_t>(c)];
        float* d = up.getChannelPointer(static_cast<std::size_t>(c));
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            for (int s = 0; s < amp.stages; ++s)
            {
                const auto k = static_cast<std::size_t>(s);
                // Each stage inverts the signal.
                x = -(stage(amp, x * stageGain[k] + amp.stageBias[k]) - stageOffset[k]);
                x = ch.miller[k].lowPass(ch.coupling[k].highPass(x));
            }
            x = ch.stack.process(x);
            x = ch.depth.process(ch.presence.process(x));
            // Supply sag: heavy playing pulls the drive down a little.
            const float env = ch.sagEnvelope.process(x * ramp.value());
            const float drive = ramp.next() / (1.0f + amp.sag * env);
            d[i] = powerStage(x * drive);
        }
        if (c == numChannels - 1)
            powerGain = ramp;
    }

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
