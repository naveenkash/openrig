#include "dsp/Util.h"
#include "gear/stomps/Stomps.h"

namespace openrig::gear {

using namespace engine;

// ------------------------------------------------------------------ volume

VolumePedalBlock::VolumePedalBlock()
    : Block(typeName, {continuous("position", "Volume", 0.0f, 100.0f, 100.0f, "%"),
                       choice("taper", "Taper", {"Audio", "Linear"}, 0),
                       continuous("minLevel", "Min Level", -96.0f, 0.0f, -96.0f, "dB")})
{}

float VolumePedalBlock::targetGain() const noexcept
{
    const float position = params().get(Position) * 0.01f;
    if (position >= 1.0f)
        return 1.0f; // fully up is exactly unity
    // Audio taper: about -18 dB at half travel, like a log pot.
    const float curve = params().getInt(Taper) == 0 ? position * position * position : position;
    const float floorGain = dsp::dbToGain(params().get(MinLevel), -95.9f);
    return floorGain + (1.0f - floorGain) * curve;
}

void VolumePedalBlock::prepare(const PrepareSpec& spec)
{
    gain.prepare(spec.sampleRate, 0.02);
    reset();
}

void VolumePedalBlock::reset() noexcept { gain.reset(targetGain()); }

void VolumePedalBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    gain.setTarget(targetGain());
    if (!gain.isSmoothing() && gain.value() == 1.0f)
        return;
    const auto state = gain;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto ramp = state;
        for (int i = 0; i < numSamples; ++i)
            io[ch][i] *= ramp.next();
        if (ch == numChannels - 1)
            gain = ramp;
    }
}

// ------------------------------------------------------------------ wah

WahBlock::WahBlock()
    : Block(typeName,
            {continuous("pedal", "Pedal", 0.0f, 100.0f, 50.0f, "%"), choice("mode", "Mode", {"Manual", "Auto"}, 0),
             continuous("sensitivity", "Sens", 0.0f, 10.0f, 5.0f), continuous("resonance", "Q", 1.0f, 12.0f, 4.0f),
             continuous("level", "Level", -12.0f, 12.0f, 0.0f, "dB")})
{}

double WahBlock::frequencyFor(float pos) noexcept
{
    return lowHz * std::pow(highHz / lowHz, static_cast<double>(std::clamp(pos, 0.0f, 1.0f)));
}

void WahBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    envelope.prepare(sampleRate, 0.004, 0.09);
    position.prepare(sampleRate, 0.03);
    level.prepare(sampleRate, 0.02);
    reset();
}

void WahBlock::reset() noexcept
{
    for (auto& f : filters)
        f.reset();
    envelope.reset();
    position.reset(params().get(Pedal) * 0.01f);
    level.reset(dsp::dbToGain(params().get(Level)));
}

void WahBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    numChannels = std::min(numChannels, 2);
    const bool autoMode = params().getInt(Mode) == 1;
    const float sensitivity = dsp::dbToGain(params().get(Sensitivity) * 4.0f) * 2.0f;
    const double q = params().get(Resonance);
    position.setTarget(params().get(Pedal) * 0.01f);
    level.setTarget(dsp::dbToGain(params().get(Level)));

    // Band output scaled to a resonance boost of sqrt(Q) at the peak, so the
    // swept peak stands out like a real wah's.
    float peakGain = 1.0f;
    constexpr int controlRate = 4; // update the filter every 4 samples
    for (int i = 0; i < numSamples; ++i)
    {
        float mono = io[0][i];
        if (numChannels > 1)
            mono = 0.5f * (mono + io[1][i]);
        const float env = envelope.process(mono);
        const float manual = position.next();
        if (i % controlRate == 0)
        {
            const float pos = autoMode ? std::min(1.0f, env * sensitivity) : manual;
            const double freq = frequencyFor(pos);
            // Measured on a real one: twice as sharp at the heel, half at the toe.
            const double sharp = q * std::exp2(1.0 - 2.0 * static_cast<double>(pos));
            peakGain = static_cast<float>(1.0 / std::sqrt(sharp));
            for (int ch = 0; ch < numChannels; ++ch)
                filters[static_cast<std::size_t>(ch)].set(sampleRate, freq, sharp);
        }
        const float g = level.next();
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& filter = filters[static_cast<std::size_t>(ch)];
            const auto out = filter.process(io[ch][i]);
            io[ch][i] = (out.band * peakGain + 0.2f * out.low) * g;
        }
    }
}

} // namespace openrig::gear
