// The envelope filter, the acoustic body and the swell pedal.
#include "dsp/Util.h"
#include "gear/stomps/VoicePedals.h"

namespace openrig::gear {

using namespace engine;
using Filter = dsp::Biquad::Type;

// -------------------------------------------------------- envelope filter

EnvelopeFilterPedal::EnvelopeFilterPedal()
    : Block(typeName,
            {continuous("sensitivity", "Sensitivity", 0.0f, 10.0f, 5.0f), continuous("peak", "Peak", 0.0f, 10.0f, 5.0f),
             choice("range", "Range", {"Low", "High"}, 0), choice("direction", "Sweep", {"Up", "Down"}, 0),
             choice("shape", "Filter", {"Low", "Band", "High"}, 0),
             continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

void EnvelopeFilterPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    envelope.prepare(sampleRate, 0.0016, 0.22);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void EnvelopeFilterPedal::reset() noexcept
{
    for (auto& f : filters)
        f.reset();
    envelope.reset();
    mix.reset(params().get(Mix) * 0.01f);
}

void EnvelopeFilterPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const float sensitivity = dsp::dbToGain(-6.0f + 4.0f * params().get(Sensitivity));
    const float peak = params().get(Peak);
    const double q = 1.8 * std::exp2(static_cast<double>(peak) * 0.33);
    const double lowHz = params().getInt(Range) == 0 ? 181.0 : 402.0;
    const bool down = params().getInt(Direction) == 1;
    const int shape = params().getInt(Shape);
    const float trim = 1.0f / (1.0f + 0.2f * peak); // a sharper peak is louder
    mix.setTarget(params().get(Mix) * 0.01f);
    const int chans = std::min(numChannels, 2);
    constexpr int chunk = 8;
    for (int start = 0; start < numSamples; start += chunk)
    {
        const int n = std::min(chunk, numSamples - start);
        float env = 0.0f;
        for (int i = start; i < start + n; ++i)
            env = envelope.process(io[0][i]);
        const double open = std::min(1.0f, env * sensitivity);
        const double hz = lowHz * std::exp2(4.5 * (down ? 1.0 - open : open));
        for (auto& f : filters)
            f.set(sampleRate, hz, q);
        for (int i = start; i < start + n; ++i)
        {
            const float m = mix.next();
            for (int c = 0; c < chans; ++c)
            {
                const float x = io[c][i];
                const auto o = filters[static_cast<std::size_t>(c)].process(x);
                const float y = 1.4f * trim * (shape == 0 ? o.low : shape == 1 ? o.band * 1.3f : o.high);
                io[c][i] = x + m * (y - x);
            }
        }
    }
}

// --------------------------------------------------------- acoustic body

AcousticPedal::AcousticPedal()
    : Block(typeName,
            {choice("size", "Size", {"Parlour", "Stage", "Jumbo"}, 1), continuous("body", "Body", 0.0f, 10.0f, 5.0f),
             continuous("top", "Top", 0.0f, 10.0f, 5.0f), continuous("level", "Level", -12.0f, 12.0f, 0.0f, "dB")})
{}

void AcousticPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    level.prepare(sampleRate, 0.02);
    lastKnobs.fill(-1.0f);
    reset();
}

void AcousticPedal::reset() noexcept
{
    for (auto& set : filters)
        for (auto& f : set)
            f.reset();
    level.reset(dsp::dbToGain(params().get(Level)));
}

void AcousticPedal::updateFilters() noexcept
{
    const std::array<float, 3> knobs{params().get(Size), params().get(Body), params().get(Top)};
    if (knobs == lastKnobs)
        return;
    lastKnobs = knobs;
    // The air resonance and the top plate's, lower in a bigger body.
    static constexpr std::array<double, 3> airHz{125.0, 105.0, 88.0}, plateHz{245.0, 205.0, 170.0};
    const auto size = static_cast<std::size_t>(std::clamp(params().getInt(Size), 0, 2));
    const double body = params().get(Body), top = params().get(Top);
    for (auto& f : filters)
    {
        f[0].set(Filter::HighPass, sampleRate, 60.0, 0.7);
        f[1].set(Filter::Peak, sampleRate, airHz[size], 2.5, body * 0.9);
        f[2].set(Filter::Peak, sampleRate, plateHz[size], 2.2, body * 0.7);
        f[3].set(Filter::Peak, sampleRate, 750.0, 0.6, -9.0); // the electric pickup's midrange
        f[4].set(Filter::Peak, sampleRate, 2600.0, 0.9, -4.0);
        f[5].set(Filter::HighShelf, sampleRate, 5200.0, 0.6, top * 1.8);
    }
}

void AcousticPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    updateFilters();
    level.setTarget(dsp::dbToGain(params().get(Level)));
    const auto start = level;
    for (int c = 0; c < std::min(numChannels, 2); ++c)
    {
        level = start;
        for (auto& f : filters[static_cast<std::size_t>(c)])
            f.process(io[c], numSamples);
        for (int i = 0; i < numSamples; ++i)
            io[c][i] *= level.next();
    }
}

// ------------------------------------------------------------------ swell

SwellPedal::SwellPedal()
    : Block(typeName, {continuous("attack", "Attack", 20.0f, 2000.0f, 200.0f, "ms", 300.0f),
                       continuous("sensitivity", "Sensitivity", 0.0f, 10.0f, 5.0f),
                       continuous("level", "Level", -12.0f, 12.0f, 0.0f, "dB")})
{}

void SwellPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    fast.prepare(sampleRate, 0.001, 0.03);
    slow.prepare(sampleRate, 0.03, 0.12);
    level.prepare(sampleRate, 0.02);
    reset();
}

void SwellPedal::reset() noexcept
{
    fast.reset();
    slow.reset();
    rise = gain = 0.0f;
    wait = 0;
    level.reset(dsp::dbToGain(params().get(Level)));
}

void SwellPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const float step = static_cast<float>(1000.0 / (params().get(Attack) * sampleRate));
    const float jump = 3.0f - 0.18f * params().get(Sensitivity); // how much louder than the last moment a pick is
    const float floor = dsp::dbToGain(-46.0f - 2.0f * params().get(Sensitivity));
    const float close = dsp::onePoleCoefficient(sampleRate, 0.004);
    level.setTarget(dsp::dbToGain(params().get(Level)));
    const int chans = std::min(numChannels, 2);
    for (int i = 0; i < numSamples; ++i)
    {
        const float x = chans > 1 ? 0.5f * (io[0][i] + io[1][i]) : io[0][i];
        const float now = fast.process(x), before = slow.process(x);
        wait = std::max(0, wait - 1);
        if (now > floor && now > before * jump && wait == 0)
        {
            rise = 0.0f;
            wait = static_cast<int>(0.06 * sampleRate);
        }
        rise = std::min(1.0f, rise + step);
        // Down quickly but without a click, up along the swell.
        const float target = rise * rise * (3.0f - 2.0f * rise);
        gain = target < gain ? gain + close * (target - gain) : target;
        const float g = gain * level.next();
        for (int c = 0; c < chans; ++c)
            io[c][i] *= g;
    }
}

} // namespace openrig::gear
