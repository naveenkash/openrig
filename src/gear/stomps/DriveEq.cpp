#include "dsp/Util.h"
#include "gear/stomps/Stomps.h"

namespace openrig::gear {

using namespace engine;

// ------------------------------------------------------------------ overdrive

namespace {
// Asymmetric soft clipper: the negative half clips later and softer, which
// adds even harmonics (the DC it creates is removed afterwards).
inline float asymmetricClip(float v) noexcept
{
    return v >= 0.0f ? std::tanh(v) : std::tanh(0.7f * v) * (1.0f / 0.7f) * 0.85f;
}

float driveGainFor(float drive) noexcept { return dsp::dbToGain(6.0f + 4.2f * drive); }
} // namespace

OverdriveBlock::OverdriveBlock()
    : Block(typeName, {continuous("drive", "Drive", 0.0f, 10.0f, 5.0f),
                       continuous("tone", "Tone", 0.0f, 10.0f, 5.0f),
                       continuous("level", "Level", -24.0f, 12.0f, 0.0f, "dB")})
{
}

OverdriveBlock::~OverdriveBlock() = default;

void OverdriveBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, false);
    oversampling->initProcessing(static_cast<std::size_t>(spec.maxBlockSize));
    latency = static_cast<int>(std::lround(oversampling->getLatencyInSamples()));
    for (auto& f : driveHighPass)
        f.setLowPass(sampleRate * 2.0, 720.0);
    for (auto& f : dcBlock)
        f.setLowPass(sampleRate, 12.0);
    for (auto& f : fizz)
        f.set(dsp::Biquad::Type::LowPass, sampleRate, 9000.0, 0.7071);
    driveGain.prepare(sampleRate * 2.0, 0.02);
    level.prepare(sampleRate, 0.02);
    lastTone = -1.0f;
    reset();
}

void OverdriveBlock::reset() noexcept
{
    if (oversampling != nullptr)
        oversampling->reset();
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        driveHighPass[ch].reset();
        dcBlock[ch].reset();
        tone[ch].reset();
        fizz[ch].reset();
    }
    driveGain.reset(driveGainFor(params().get(Drive)));
    level.reset(dsp::dbToGain(params().get(Level)));
}

void OverdriveBlock::updateTone(float t) noexcept
{
    if (t == lastTone)
        return;
    lastTone = t;
    const double cutoff = 500.0 * std::pow(2.0, static_cast<double>(t) * 0.5); // 500 Hz .. 16 kHz
    for (auto& f : tone)
        f.setLowPass(sampleRate, cutoff);
}

void OverdriveBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    numChannels = std::min(numChannels, 2);
    updateTone(params().get(Tone));
    driveGain.setTarget(driveGainFor(params().get(Drive)));
    level.setTarget(dsp::dbToGain(params().get(Level)));

    juce::dsp::AudioBlock<float> block(io, static_cast<std::size_t>(numChannels), static_cast<std::size_t>(numSamples));
    auto up = oversampling->processSamplesUp(block);
    const int upSamples = static_cast<int>(up.getNumSamples());

    // Drive gain is shared, so ramp it once per sample and reuse it per channel.
    const auto rampState = driveGain;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto ramp = rampState;
        auto* d = up.getChannelPointer(static_cast<std::size_t>(ch));
        auto& hp = driveHighPass[static_cast<std::size_t>(ch)];
        for (int i = 0; i < upSamples; ++i)
        {
            const float x = d[i];
            const float clipped = asymmetricClip(ramp.next() * hp.highPass(x));
            d[i] = 0.35f * x + 0.18f * clipped;
        }
        if (ch == numChannels - 1)
            driveGain = ramp;
    }

    oversampling->processSamplesDown(block);

    const auto levelState = level;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto ramp = levelState;
        auto* d = io[ch];
        const auto c = static_cast<std::size_t>(ch);
        for (int i = 0; i < numSamples; ++i)
        {
            float y = fizz[c].process(tone[c].lowPass(d[i]));
            y = dcBlock[c].highPass(y);
            d[i] = y * ramp.next();
        }
        if (ch == numChannels - 1)
            level = ramp;
    }
}

// ------------------------------------------------------------------ graphic EQ

GraphicEqBlock::GraphicEqBlock()
    : Block(typeName, {continuous("band1", "80", -12.0f, 12.0f, 0.0f, "dB"),
                       continuous("band2", "250", -12.0f, 12.0f, 0.0f, "dB"),
                       continuous("band3", "800", -12.0f, 12.0f, 0.0f, "dB"),
                       continuous("band4", "2.5k", -12.0f, 12.0f, 0.0f, "dB"),
                       continuous("band5", "6.4k", -12.0f, 12.0f, 0.0f, "dB"),
                       continuous("level", "Level", -12.0f, 12.0f, 0.0f, "dB")})
{
}

void GraphicEqBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    level.prepare(sampleRate, 0.02);
    lastGain.fill(1000.0f);
    reset();
}

void GraphicEqBlock::reset() noexcept
{
    for (auto& band : bands)
        for (auto& f : band)
            f.reset();
    level.reset(dsp::dbToGain(params().get(Level)));
}

void GraphicEqBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    numChannels = std::min(numChannels, 2);
    for (std::size_t b = 0; b < bands.size(); ++b)
    {
        const float g = params().get(static_cast<int>(b));
        if (g == lastGain[b])
            continue;
        lastGain[b] = g;
        const bool nowActive = std::abs(g) >= 0.01f;
        if (nowActive && !active[b])
            for (auto& f : bands[b])
                f.reset();
        active[b] = nowActive;
        for (auto& f : bands[b])
            f.set(dsp::Biquad::Type::Peak, sampleRate, bandHz[b], bandQ, g);
    }

    level.setTarget(dsp::dbToGain(params().get(Level)));
    const auto levelState = level;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* d = io[ch];
        for (std::size_t b = 0; b < bands.size(); ++b)
            if (active[b])
                bands[b][static_cast<std::size_t>(ch)].process(d, numSamples);
        auto ramp = levelState;
        if (ramp.isSmoothing() || ramp.value() != 1.0f)
            for (int i = 0; i < numSamples; ++i)
                d[i] *= ramp.next();
        else
            ramp.skip(numSamples);
        if (ch == numChannels - 1)
            level = ramp;
    }
}

} // namespace openrig::gear
