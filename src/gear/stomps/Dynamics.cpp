#include "dsp/Util.h"
#include "gear/stomps/Stomps.h"

namespace openrig::gear {

using namespace engine;

namespace {
float linkedPeak(float* const* io, int numChannels, int i) noexcept
{
    float x = std::abs(io[0][i]);
    for (int ch = 1; ch < numChannels; ++ch)
        x = std::max(x, std::abs(io[ch][i]));
    return x;
}
} // namespace

// ------------------------------------------------------------------ gate

NoiseGateBlock::NoiseGateBlock()
    : Block(typeName, {continuous("threshold", "Threshold", -96.0f, 0.0f, -60.0f, "dB"),
                       continuous("release", "Release", 5.0f, 1000.0f, 120.0f, "ms", 150.0f),
                       continuous("range", "Range", -96.0f, 0.0f, -80.0f, "dB")})
{}

void NoiseGateBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    detector.prepare(sampleRate, 0.0003, 0.02);
    attackCoef = dsp::onePoleCoefficient(sampleRate, 0.0005);
    holdSamples = static_cast<int>(0.02 * sampleRate);
    reset();
}

void NoiseGateBlock::reset() noexcept
{
    detector.reset();
    gain = 1.0f;
    hold = holdSamples;
    open = true;
}

void NoiseGateBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const float threshold = dsp::dbToGain(params().get(Threshold), -200.0f);
    const float closeBelow = threshold * 0.5f; // 6 dB of hysteresis
    const float floorGain = dsp::dbToGain(params().get(Range), -95.9f);
    // Release is the time to close: about four time constants.
    const float releaseCoef = dsp::onePoleCoefficient(sampleRate, params().get(Release) * 0.001 / 4.0);

    for (int i = 0; i < numSamples; ++i)
    {
        const float env = detector.process(linkedPeak(io, numChannels, i));
        if (env > threshold)
        {
            open = true;
            hold = holdSamples;
        }
        else if (env < closeBelow)
        {
            if (hold > 0)
                --hold;
            else
                open = false;
        }
        const float target = open ? 1.0f : floorGain;
        gain += (target > gain ? attackCoef : releaseCoef) * (target - gain);
        if (open && gain > 0.99999f)
            gain = 1.0f;
        if (gain != 1.0f)
            for (int ch = 0; ch < numChannels; ++ch)
                io[ch][i] *= gain;
    }
}

// ------------------------------------------------------------------ compressor

namespace {
constexpr float kneeDb = 6.0f;
// Measured on the real pedal: Sustain moves the threshold by 25 dB, and
// above it the output stays level to a tenth of a dB.
float thresholdDb(float sustain) noexcept { return -23.0f - 2.5f * sustain; }
constexpr float slope = 1.0f / 20.0f - 1.0f;
constexpr float heldDb = -12.0f; // where loud notes come out
// A pick gets past before the gain comes down, but the circuit runs out of
// room at 2.3 times the level it holds.
const float ceiling = 2.3f * dsp::dbToGain(heldDb);
} // namespace

CompressorBlock::CompressorBlock()
    : Block(typeName, {continuous("sustain", "Sustain", 0.0f, 10.0f, 5.0f),
                       continuous("attack", "Attack", 0.5f, 50.0f, 1.0f, "ms", 8.0f),
                       continuous("level", "Level", -20.0f, 12.0f, 0.0f, "dB"),
                       continuous("blend", "Blend", 0.0f, 100.0f, 100.0f, "%")})
{}

float CompressorBlock::gainReductionDb(float inputDb, float sustain) noexcept
{
    const float over = inputDb - thresholdDb(sustain);
    if (2.0f * over < -kneeDb)
        return 0.0f;
    if (2.0f * std::abs(over) <= kneeDb)
    {
        const float x = over + kneeDb * 0.5f;
        return slope * x * x / (2.0f * kneeDb);
    }
    return slope * over;
}

// Loud notes come out at the same level wherever Sustain is; it lifts the
// quiet ones.
float CompressorBlock::makeupDb(float sustain) noexcept { return heldDb - thresholdDb(sustain); }

void CompressorBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    releaseCoef = dsp::onePoleCoefficient(sampleRate, 0.4);
    level.prepare(sampleRate, 0.02);
    blend.prepare(sampleRate, 0.02);
    reset();
}

void CompressorBlock::reset() noexcept
{
    reductionDb = 0.0f;
    level.reset(params().get(Level));
    blend.reset(params().get(Blend) * 0.01f);
}

void CompressorBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const float sustain = params().get(Sustain);
    const float makeup = makeupDb(sustain);
    const float attackCoef = dsp::onePoleCoefficient(sampleRate, params().get(Attack) * 0.001);
    level.setTarget(params().get(Level));
    blend.setTarget(params().get(Blend) * 0.01f);

    for (int i = 0; i < numSamples; ++i)
    {
        const float inDb = dsp::gainToDb(linkedPeak(io, numChannels, i), -120.0f);
        const float target = gainReductionDb(inDb, sustain);
        reductionDb += (target < reductionDb ? attackCoef : releaseCoef) * (target - reductionDb);
        const float wet = std::pow(10.0f, (reductionDb + makeup) * 0.05f);
        const float out = dsp::dbToGain(level.next());
        const float b = blend.next();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float x = io[ch][i];
            io[ch][i] = (1.0f - b) * x + b * out * ceiling * dsp::hardClip(wet * x / ceiling);
        }
    }
}

} // namespace openrig::gear
