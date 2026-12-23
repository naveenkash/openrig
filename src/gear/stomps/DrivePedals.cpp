#include "gear/stomps/DrivePedals.h"

#include "dsp/Util.h"
#include "gear/stomps/Stomps.h"

#include <algorithm>

namespace openrig::gear {

using namespace engine;
using Filter = dsp::Biquad::Type;

namespace {

inline float clipSample(Clip clip, float v) noexcept
{
    switch (clip)
    {
    case Clip::Soft:
        return std::tanh(v);
    case Clip::Hard:
    case Clip::Octave:
        return dsp::hardClip(v);
    case Clip::Uneven:
        return v >= 0.0f ? std::tanh(v) : 0.45f * std::tanh(v * (1.0f / 0.45f));
    case Clip::Gated:
    {
        // Nothing passes until the wave gets over the transistor's threshold.
        const float over = std::abs(v) - 0.6f;
        return over <= 0.0f ? 0.0f : std::copysign(dsp::hardClip(over), v);
    }
    }
    return v;
}

} // namespace

DrivePedal::DrivePedal(const DriveModel& model)
    : Block(model.type, {continuous("drive", "Drive", 0.0f, 10.0f, 5.0f), continuous("tone", "Tone", 0.0f, 10.0f, 5.0f),
                         continuous("body", "Body", -12.0f, 12.0f, 0.0f, "dB"),
                         continuous("level", "Level", -24.0f, 12.0f, 0.0f, "dB")}),
      pedal(model)
{}

DrivePedal::~DrivePedal() = default;

float DrivePedal::driveGain() const noexcept
{
    return dsp::dbToGain(pedal.gainMinDb + (pedal.gainMaxDb - pedal.gainMinDb) * params().get(Drive) * 0.1f);
}

float DrivePedal::cleanGain() const noexcept
{
    const float fromNoon = params().get(Drive) * 0.2f - 1.0f;
    return pedal.clean * dsp::dbToGain(fromNoon < 0.0f ? -fromNoon * pedal.cleanMinDb : fromNoon * pedal.cleanMaxDb);
}

float DrivePedal::levelGain() const noexcept { return dsp::dbToGain(params().get(Level) + pedal.outputDb); }

void DrivePedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
    oversampling->initProcessing(static_cast<std::size_t>(spec.maxBlockSize));
    latency = static_cast<int>(std::lround(oversampling->getLatencyInSamples()));
    const double osRate = sampleRate * 4.0;
    for (auto& ch : channels)
    {
        ch.dark.setLowPass(osRate, pedal.darkHz);
        ch.push.set(Filter::Peak, osRate, pedal.midHz, pedal.midQ, pedal.midDb);
        ch.between.setLowPass(osRate, pedal.clip == Clip::Octave ? 120.0 : 5000.0);
        ch.scoop.set(Filter::Peak, sampleRate, pedal.scoopHz, 0.7, pedal.scoopDb);
        ch.low.set(Filter::Peak, sampleRate, pedal.low.hz, pedal.low.q, pedal.low.db);
        ch.high.set(Filter::Peak, sampleRate, pedal.high.hz, pedal.high.q, pedal.high.db);
        ch.fizz.set(Filter::LowPass, sampleRate, pedal.fizzHz, 0.7071);
        ch.dcBlock.setLowPass(sampleRate, std::max(14.0f, pedal.thinHz));
    }
    gainRamp.prepare(osRate, 0.02);
    cleanRamp.prepare(osRate, 0.02);
    level.prepare(sampleRate, 0.02);
    lastTone = lastBody = lastDrive = -100.0f;
    updateFilters();
    reset();
}

void DrivePedal::reset() noexcept
{
    if (oversampling != nullptr)
        oversampling->reset();
    for (auto& ch : channels)
    {
        for (auto* f : {&ch.highPass, &ch.dark, &ch.between, &ch.tone, &ch.dcBlock})
            f->reset();
        for (auto* f : {&ch.push, &ch.scoop, &ch.low, &ch.high, &ch.body, &ch.fizz})
            f->reset();
    }
    gainRamp.reset(driveGain());
    cleanRamp.reset(cleanGain());
    level.reset(levelGain());
}

void DrivePedal::updateFilters() noexcept
{
    if (const float d = params().get(Drive); d != lastDrive)
    {
        lastDrive = d;
        const float from = pedal.highPassAtZeroHz > 0.0f ? pedal.highPassAtZeroHz : pedal.highPassHz;
        for (auto& ch : channels)
            ch.highPass.setLowPass(sampleRate * 4.0, from * std::pow(pedal.highPassHz / from, d * 0.1f));
    }
    if (const float t = params().get(Tone); t != lastTone)
    {
        lastTone = t;
        for (auto& ch : channels)
            ch.tone.setLowPass(sampleRate, 700.0 * std::exp2(static_cast<double>(t) * 0.46)); // 700 Hz .. 17 kHz
    }
    if (const float b = params().get(Body); b != lastBody)
    {
        lastBody = b;
        for (auto& ch : channels)
            ch.body.set(Filter::LowShelf, sampleRate, pedal.bodyHz, 0.7, b);
    }
}

void DrivePedal::clipSamples(float* d, int n, std::size_t c, dsp::Ramp& gain, dsp::Ramp& clean) noexcept
{
    // Local copies: written through `d`, the compiler can't tell that the
    // filters and traits stay put, and goes back to memory for every sample.
    auto ch = channels[c];
    auto ramp = gain, cleanRamped = clean;
    const Clip clip = pedal.clip;
    const float second = pedal.secondStageDb > 0.0f ? dsp::dbToGain(pedal.secondStageDb) : 0.0f;
    const float room = pedal.headroom, perRoom = 1.0f / pedal.headroom;
    const float lowsKept = pedal.lowsKept;
    for (int i = 0; i < n; ++i)
    {
        const float x = d[i];
        const float lows = ch.highPass.lowPass(x);
        float v = ch.push.process(ch.dark.lowPass(x - lows + lowsKept * lows));
        // Folding the wave over doubles its pitch. It has to happen before
        // the clipping: a square wave folded over is nothing at all.
        if (clip == Clip::Octave)
            v = ch.between.highPass(std::abs(v)) + 0.12f * v;
        float y = clipSample(clip, v * ramp.next() * perRoom);
        if (second > 0.0f)
            y = std::tanh(second * ch.between.lowPass(y));
        d[i] = room * y + cleanRamped.next() * x;
    }
    channels[c] = ch;
    gain = ramp;
    clean = cleanRamped;
}

void DrivePedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (oversampling == nullptr)
        return;
    numChannels = std::min(numChannels, 2);
    updateFilters();
    gainRamp.setTarget(driveGain());
    cleanRamp.setTarget(cleanGain());
    level.setTarget(levelGain());

    juce::dsp::AudioBlock<float> block(io, static_cast<std::size_t>(numChannels), static_cast<std::size_t>(numSamples));
    auto up = oversampling->processSamplesUp(block);
    const auto gainStart = gainRamp, cleanStart = cleanRamp;
    for (int c = 0; c < numChannels; ++c)
    {
        cleanRamp = cleanStart;
        gainRamp = gainStart; // both channels follow the same moving knob
        clipSamples(up.getChannelPointer(static_cast<std::size_t>(c)), static_cast<int>(up.getNumSamples()),
                    static_cast<std::size_t>(c), gainRamp, cleanRamp);
    }
    oversampling->processSamplesDown(block);

    const auto levelStart = level;
    for (int c = 0; c < numChannels; ++c)
    {
        auto ramp = levelStart;
        auto ch = channels[static_cast<std::size_t>(c)]; // a local copy, as above
        float* d = io[c];
        for (int i = 0; i < numSamples; ++i)
        {
            const float y =
                ch.body.process(ch.high.process(ch.low.process(ch.scoop.process(ch.dcBlock.highPass(d[i])))));
            d[i] = ch.fizz.process(ch.tone.lowPass(y)) * ramp.next();
        }
        channels[static_cast<std::size_t>(c)] = ch;
        level = ramp;
    }
}

bool isDrivePedal(std::string_view type)
{
    return type == OverdriveBlock::typeName ||
           std::any_of(driveModels().begin(), driveModels().end(), [&](const auto& m) { return type == m.type; });
}

} // namespace openrig::gear
