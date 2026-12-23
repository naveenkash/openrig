#include "gear/stomps/EchoPedals.h"

#include "dsp/Util.h"

#include <numbers>

namespace openrig::gear {

using namespace engine;

namespace {
void advance(double& phase, double increment) noexcept
{
    phase += increment;
    if (phase >= 1.0)
        phase -= std::floor(phase);
}

float wave(double phase) noexcept { return static_cast<float>(std::sin(2.0 * std::numbers::pi * phase)); }
} // namespace

// ------------------------------------------------------------------- echo

const std::vector<EchoModel>& echoModels()
{
    static const std::vector<EchoModel> models{
        // Its sister pedal is filtered at 1.9 kHz on the way out.
        {"echo.analog", "Analog Echo", "Dark, warm repeats that sink behind your playing.", 800.0f, 320.0f, 1900.0f,
         72.0f, 1.2f, 0.7f, 0.0f, 1.6f, 0.0f},
        // 550 ms at most, 3 dB down at 3.2 kHz, and a clock that swings by a tenth just under once a second.
        {"echo.drift", "Drift Echo", "Clearer analog repeats that drift in and out of tune, like a chorus behind you.",
         550.0f, 380.0f, 3200.0f, 70.0f, 0.8f, 0.95f, 0.0f, 10.0f, 0.0f},
        {"echo.reel", "Reel Echo", "Worn tape: repeats that soften, flutter and thicken as they go.", 1200.0f, 380.0f,
         4200.0f, 130.0f, 2.0f, 0.9f, 6.5f, 2.4f, 0.0f},
        {"echo.oil", "Oil Can Echo", "Murky, swimming repeats that smear into each other.", 600.0f, 240.0f, 1700.0f,
         160.0f, 1.6f, 2.3f, 0.35f, 5.0f, 0.55f}};
    return models;
}

EchoPedal::EchoPedal(const EchoModel& model)
    : Block(model.type,
            {continuous("time", "Time", 30.0f, model.maxMs, model.defaultMs, "ms", model.maxMs * 0.35f),
             choice("sync", "Sync", {"Free", "1/4", "1/8.", "1/8", "1/8T", "1/16"}, 0),
             continuous("repeats", "Repeats", 0.0f, 10.0f, 4.0f), continuous("mix", "Mix", 0.0f, 100.0f, 35.0f, "%"),
             continuous("wobble", "Wobble", 0.0f, 10.0f, 3.0f)}),
      pedal(model)
{}

double EchoPedal::targetMs() const noexcept
{
    static constexpr std::array<double, 6> beats{0.0, 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25};
    const auto sync = static_cast<std::size_t>(std::clamp(params().getInt(Sync), 0, 5));
    double ms = params().get(Time);
    if (sync > 0)
    {
        ms = 60000.0 / std::clamp(bpm, 20.0, 400.0) * beats[sync];
        while (ms > pedal.maxMs) // too long for this echo: half as long is still in time
            ms *= 0.5;
    }
    return ms;
}

double EchoPedal::tailSeconds() const noexcept
{
    const double fed = std::min(0.98, params().get(Repeats) * 0.105);
    return std::min(30.0, targetMs() * 0.001 * (fed > 0.01 ? 1.0 + std::log(0.001) / std::log(fed) : 1.0));
}

void EchoPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    glide = dsp::onePoleCoefficient(sampleRate, 0.12); // a motor or a clock changing speed
    for (auto& ch : channels)
    {
        ch.line.prepare(static_cast<int>((pedal.maxMs + 4.0 * pedal.wobbleMs) * 0.001 * sampleRate) + 8);
        ch.blur.prepare(static_cast<int>(0.03 * sampleRate) + 8);
        ch.top.setLowPass(sampleRate, pedal.topHz);
        ch.low.setLowPass(sampleRate, pedal.lowHz);
    }
    repeats.prepare(sampleRate, 0.02);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void EchoPedal::reset() noexcept
{
    for (auto& ch : channels)
    {
        ch.line.reset();
        ch.blur.reset();
        ch.top.reset();
        ch.low.reset();
    }
    slowPhase = fastPhase = 0.0;
    delay = static_cast<float>(targetMs() * 0.001 * sampleRate);
    repeats.reset(params().get(Repeats) * 0.105f);
    mix.reset(params().get(Mix) * 0.01f);
}

void EchoPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const float target = static_cast<float>(targetMs() * 0.001 * sampleRate);
    const float wobble = static_cast<float>(params().get(Wobble) * 0.1 * pedal.wobbleMs * 0.001 * sampleRate);
    const float perGrit = 1.0f / pedal.grit;
    const float blurAt = static_cast<float>(0.023 * sampleRate);
    repeats.setTarget(params().get(Repeats) * 0.105f); // past 9.5 it feeds itself, held by the saturation
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        delay += glide * (target - delay);
        const float at = delay + wobble * (1.0f + 0.8f * wave(slowPhase) + 0.2f * wave(fastPhase));
        advance(slowPhase, pedal.wobbleHz / sampleRate);
        advance(fastPhase, pedal.flutterHz / sampleRate);
        const float fed = repeats.next();
        float dry = 1.0f, wet = 0.0f;
        dsp::mixGains(mix.next(), dry, wet);
        for (int c = 0; c < std::min(numChannels, 2); ++c)
        {
            auto& ch = channels[static_cast<std::size_t>(c)];
            const float x = io[c][i];
            float late = ch.low.highPass(ch.top.lowPass(ch.line.read(at)));
            if (pedal.smear > 0.0f)
            {
                // An allpass blurs the repeat without changing its tone.
                const float held = ch.blur.read(blurAt);
                const float in = late + pedal.smear * held;
                ch.blur.push(in);
                late = held - pedal.smear * in;
            }
            ch.line.push(perGrit * std::tanh(pedal.grit * (x + fed * late)));
            io[c][i] = dry * x + wet * late;
        }
    }
}

// ----------------------------------------------------------- spring reverb

SpringReverbPedal::SpringReverbPedal()
    : Block(typeName,
            {continuous("dwell", "Dwell", 0.0f, 10.0f, 5.0f), continuous("decay", "Decay", 0.5f, 5.0f, 2.0f, "s"),
             continuous("tone", "Tone", 0.0f, 10.0f, 5.0f), continuous("mix", "Mix", 0.0f, 100.0f, 30.0f, "%")})
{
    // A two-spring tank: 33 and 41 ms a trip, part of it in the allpass chain.
    constexpr double chainMs = static_cast<double>(stages) / 8.0;
    springs[0].lengthMs = 33.0 - chainMs;
    springs[1].lengthMs = 41.0 - chainMs;
}

double SpringReverbPedal::tailSeconds() const noexcept { return params().get(Decay); }

void SpringReverbPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    // Each allpass spans several samples, which puts the springs' cutoff at
    // about 4 kHz at any sample rate.
    stretch = std::clamp(static_cast<int>(std::lround(sampleRate / 8000.0)), 1, maxStretch);
    for (auto& s : springs)
    {
        s.line.prepare(static_cast<int>(s.lengthMs * 0.0011 * sampleRate) + 16);
        s.low.setLowPass(sampleRate, 200.0);
    }
    dwell.prepare(sampleRate, 0.02);
    mix.prepare(sampleRate, 0.02);
    lastTone = -1.0f;
    reset();
}

void SpringReverbPedal::reset() noexcept
{
    for (auto& s : springs)
    {
        s.line.reset();
        s.top.reset();
        s.low.reset();
        for (auto& m : s.memory)
            m.fill(0.0f);
        s.at = 0;
        s.fed = 0.0f;
    }
    phase = 0.0;
    dwell.reset(dsp::dbToGain(-6.0f + 2.4f * params().get(Dwell)));
    mix.reset(params().get(Mix) * 0.01f);
}

float SpringReverbPedal::disperse(Spring& s, float x) noexcept
{
    constexpr float a = 0.62f;
    const auto k = static_cast<std::size_t>(s.at);
    for (auto& m : s.memory)
    {
        const float w = x + a * m[k];
        x = m[k] - a * w;
        m[k] = w;
    }
    s.at = s.at + 1 >= stretch ? 0 : s.at + 1;
    return x;
}

void SpringReverbPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    if (const float t = params().get(Tone); t != lastTone)
    {
        lastTone = t;
        for (auto& s : springs)
            s.top.setLowPass(sampleRate, 900.0 * std::exp2(static_cast<double>(t) * 0.26)); // 900 Hz .. 5.4 kHz
    }
    // One trip along a spring: its delay and the allpass chain's.
    std::array<float, 2> loop{};
    for (std::size_t k = 0; k < 2; ++k)
    {
        const double trip = springs[k].lengthMs * 0.001 + static_cast<double>(stages) * stretch / sampleRate;
        loop[k] = static_cast<float>(-std::pow(10.0, -3.0 * trip / params().get(Decay)));
    }
    dwell.setTarget(dsp::dbToGain(-6.0f + 2.4f * params().get(Dwell)));
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float x = io[0][i];
        const float drive = dwell.next();
        const float in = std::tanh(drive * x); // the driver transformer gives in first
        const float sway = 1.0f + 0.0008f * wave(phase);
        advance(phase, 0.9 / sampleRate);
        std::array<float, 2> out{};
        for (std::size_t k = 0; k < 2; ++k)
        {
            auto& s = springs[k];
            s.line.push(in + loop[k] * s.fed);
            const float at = static_cast<float>(s.lengthMs * 0.001 * sampleRate) * sway;
            s.fed = s.low.highPass(s.top.lowPass(disperse(s, s.line.read(at))));
            out[k] = s.fed;
        }
        float dry = 1.0f, wet = 0.0f;
        dsp::mixGains(mix.next(), dry, wet);
        io[0][i] = dry * x + wet * (0.95f * out[0] + 0.45f * out[1]);
        io[1][i] = dry * x + wet * (0.95f * out[1] + 0.45f * out[0]);
    }
}

} // namespace openrig::gear
