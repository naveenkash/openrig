#include "dsp/Util.h"
#include "gear/stomps/Stomps.h"

#include <numbers>

namespace openrig::gear {

using namespace engine;

namespace {
constexpr double twoPi = 2.0 * std::numbers::pi;
}

// ------------------------------------------------------------------ chorus

ChorusBlock::ChorusBlock()
    : Block(typeName, {continuous("rate", "Rate", 0.05f, 8.0f, 0.8f, "Hz", 1.0f),
                       continuous("depth", "Depth", 0.0f, 10.0f, 5.0f),
                       continuous("mix", "Mix", 0.0f, 100.0f, 50.0f, "%")})
{
}

void ChorusBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    line.prepare(static_cast<int>(0.03 * sampleRate) + 8);
    depth.prepare(sampleRate, 0.05);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void ChorusBlock::reset() noexcept
{
    line.reset();
    phase = 0.0;
    depth.reset(params().get(Depth));
    mix.reset(params().get(Mix) * 0.01f);
}

void ChorusBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const double increment = twoPi * params().get(Rate) / sampleRate;
    depth.setTarget(params().get(Depth));
    mix.setTarget(params().get(Mix) * 0.01f);
    const float msToSamples = static_cast<float>(sampleRate * 0.001);
    float* left = io[0];
    float* right = io[1];

    for (int i = 0; i < numSamples; ++i)
    {
        const float in = left[i];
        line.push(in);
        const float swingMs = depth.next() * 0.6f; // up to 6 ms of sweep
        const float l = static_cast<float>(std::sin(phase));
        const float r = static_cast<float>(std::cos(phase)); // 90 degrees apart
        const float wetL = line.read((7.0f + swingMs * (0.5f + 0.5f * l)) * msToSamples);
        const float wetR = line.read((7.0f + swingMs * (0.5f + 0.5f * r)) * msToSamples);
        phase += increment;
        if (phase >= twoPi)
            phase -= twoPi;
        float dry = 1.0f, wet = 0.0f;
        dsp::mixGains(mix.next(), dry, wet);
        left[i] = dry * in + wet * wetL;
        right[i] = dry * in + wet * wetR;
    }
}

// ------------------------------------------------------------------ delay

namespace {
const std::vector<std::string> divisions{"1/1", "1/2", "1/4.", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16"};
}

DelayBlock::DelayBlock()
    : Block(typeName, {continuous("time", "Time", 10.0f, 2000.0f, 400.0f, "ms", 400.0f),
                       toggle("sync", "Sync", false),
                       choice("division", "Note", divisions, 3),
                       continuous("feedback", "Feedback", 0.0f, 95.0f, 35.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 35.0f, "%"),
                       continuous("tone", "Tone", 0.0f, 10.0f, 6.0f),
                       toggle("pingPong", "Ping-Pong", false)})
{
}

double DelayBlock::beatsFor(int division) noexcept
{
    static constexpr std::array<double, 9> beats{4.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.25};
    return beats[static_cast<std::size_t>(std::clamp(division, 0, 8))];
}

double DelayBlock::targetMs() const noexcept
{
    double ms = params().get(Time);
    if (params().getBool(Sync))
        ms = 60000.0 / std::clamp(bpm, 20.0, 400.0) * beatsFor(params().getInt(Division));
    return std::clamp(ms, 1.0, maxSeconds * 1000.0);
}

double DelayBlock::tailSeconds() const noexcept
{
    const double fb = params().get(Feedback) * 0.01;
    const double repeats = fb > 0.001 ? std::log(0.001) / std::log(fb) : 1.0; // to -60 dB
    return std::min(60.0, targetMs() * 0.001 * (repeats + 1.0));
}

void DelayBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    for (auto& l : lines)
        l.prepare(static_cast<int>(maxSeconds * sampleRate) + 8);
    for (auto& f : lowCut)
        f.setLowPass(sampleRate, 70.0);
    timeCoef = dsp::onePoleCoefficient(sampleRate, 0.08);
    feedback.prepare(sampleRate, 0.02);
    mix.prepare(sampleRate, 0.02);
    lastTone = -1.0f;
    reset();
}

void DelayBlock::reset() noexcept
{
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        lines[ch].reset();
        tone[ch].reset();
        lowCut[ch].reset();
    }
    delaySamples = static_cast<float>(targetMs() * 0.001 * sampleRate);
    feedback.reset(params().get(Feedback) * 0.01f);
    mix.reset(params().get(Mix) * 0.01f);
}

void DelayBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const float t = params().get(Tone);
    if (t != lastTone)
    {
        lastTone = t;
        const double cutoff = 1000.0 * std::pow(2.0, static_cast<double>(t) * 0.4); // 1 kHz .. 16 kHz
        for (auto& f : tone)
            f.setLowPass(sampleRate, cutoff);
    }
    const float target = static_cast<float>(targetMs() * 0.001 * sampleRate);
    const bool pingPong = params().getBool(PingPong);
    feedback.setTarget(params().get(Feedback) * 0.01f);
    mix.setTarget(params().get(Mix) * 0.01f);
    float* left = io[0];
    float* right = io[1];

    for (int i = 0; i < numSamples; ++i)
    {
        // Time changes glide, like turning the knob on a tape or analog delay.
        delaySamples += timeCoef * (target - delaySamples);
        const float readAt = std::max(0.0f, delaySamples - 1.0f); // read before this sample's write
        const float in = left[i];
        const float fb = feedback.next();
        float dry = 1.0f, wet = 0.0f;
        dsp::mixGains(mix.next(), dry, wet);

        const float echoL = lines[0].read(readAt);
        if (pingPong)
        {
            // Input enters on the left; each repeat crosses to the other side.
            const float echoR = lines[1].read(readAt);
            lines[0].push(tone[0].lowPass(in + fb * lowCut[0].highPass(echoR)));
            lines[1].push(tone[1].lowPass(fb * lowCut[1].highPass(echoL)));
            left[i] = dry * in + wet * echoL;
            right[i] = dry * in + wet * echoR;
        }
        else
        {
            lines[0].push(tone[0].lowPass(in + fb * lowCut[0].highPass(echoL)));
            lines[1].push(0.0f);
            const float out = dry * in + wet * echoL;
            left[i] = out;
            right[i] = out;
        }
    }
}

// ------------------------------------------------------------------ reverb

namespace {
// Mutually prime-ish line lengths in ms at size 1.
constexpr std::array<float, ReverbBlock::lines> lineMs{31.7f, 37.3f, 41.9f, 45.1f, 53.3f, 58.9f, 65.2f, 71.6f};
constexpr std::array<std::array<float, 4>, 2> diffuserMs{{{4.1f, 5.9f, 8.3f, 11.7f}, {4.4f, 6.3f, 8.9f, 12.3f}}};
constexpr std::array<float, ReverbBlock::lines> outL{1, -1, 1, -1, 1, -1, 1, -1};
constexpr std::array<float, ReverbBlock::lines> outR{1, 1, -1, -1, 1, 1, -1, -1};
constexpr float maxSizeScale = 1.4f;
constexpr float modulationMs = 0.25f;

float sizeScaleFor(float size) noexcept { return 0.4f + 0.1f * size; }
} // namespace

ReverbBlock::ReverbBlock()
    : Block(typeName, {continuous("size", "Size", 0.0f, 10.0f, 5.0f),
                       continuous("decay", "Decay", 0.2f, 12.0f, 2.0f, "s", 2.0f),
                       continuous("damping", "Damping", 0.0f, 10.0f, 5.0f),
                       continuous("preDelay", "Pre-Delay", 0.0f, 250.0f, 10.0f, "ms"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 30.0f, "%")})
{
}

double ReverbBlock::tailSeconds() const noexcept
{
    return params().get(Decay) + params().get(PreDelay) * 0.001 + 0.1;
}

void ReverbBlock::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    const double msToSamples = sampleRate * 0.001;
    for (std::size_t k = 0; k < fdn.size(); ++k)
        fdn[k].prepare(static_cast<int>((lineMs[k] * maxSizeScale + modulationMs * 2.0f) * msToSamples) + 8);
    for (std::size_t ch = 0; ch < 2; ++ch)
    {
        for (std::size_t s = 0; s < 4; ++s)
        {
            auto& ap = diffusers[ch][s];
            ap.length = std::max(1, static_cast<int>(diffuserMs[ch][s] * msToSamples));
            ap.line.prepare(ap.length + 4);
        }
        preDelay[ch].prepare(static_cast<int>(0.25 * sampleRate) + 8);
    }
    size.prepare(sampleRate, 0.3);
    mix.prepare(sampleRate, 0.02);
    preDelaySamples.prepare(sampleRate, 0.1);
    lastDamping = -1.0f;
    reset();
}

void ReverbBlock::reset() noexcept
{
    for (auto& l : fdn)
        l.reset();
    for (auto& f : damping)
        f.reset();
    for (auto& channel : diffusers)
        for (auto& ap : channel)
            ap.line.reset();
    for (auto& l : preDelay)
        l.reset();
    lfoPhase = 0.0;
    size.reset(sizeScaleFor(params().get(Size)));
    mix.reset(params().get(Mix) * 0.01f);
    preDelaySamples.reset(static_cast<float>(params().get(PreDelay) * 0.001 * sampleRate));
}

void ReverbBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const float dampingKnob = params().get(Damping);
    if (dampingKnob != lastDamping)
    {
        lastDamping = dampingKnob;
        const double cutoff = 18000.0 * std::pow(2.0, -0.37 * static_cast<double>(dampingKnob)); // 18 kHz .. 1.4 kHz
        for (auto& f : damping)
            f.setLowPass(sampleRate, cutoff);
    }
    size.setTarget(sizeScaleFor(params().get(Size)));
    mix.setTarget(params().get(Mix) * 0.01f);
    preDelaySamples.setTarget(static_cast<float>(params().get(PreDelay) * 0.001 * sampleRate));

    // Per-line feedback gains for the requested RT60 at this block's size.
    const double rt60 = std::max(0.05, static_cast<double>(params().get(Decay)));
    const float msToSamples = static_cast<float>(sampleRate * 0.001);
    const float scaleNow = size.value();
    for (std::size_t k = 0; k < fdn.size(); ++k)
    {
        const double lengthSamples = lineMs[k] * scaleNow * msToSamples;
        decayGain[k] = static_cast<float>(std::pow(10.0, -3.0 * lengthSamples / (rt60 * sampleRate)));
    }

    const double lfoIncrement = twoPi * 0.37 / sampleRate;
    const float modSamples = modulationMs * msToSamples;
    constexpr float householder = 2.0f / static_cast<float>(lines);
    constexpr float outputGain = 0.35f;
    float* left = io[0];
    float* right = io[1];

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i], inR = right[i];
        const float pre = preDelaySamples.next();
        preDelay[0].push(inL);
        preDelay[1].push(inR);
        float dl = preDelay[0].read(pre);
        float dr = preDelay[1].read(pre);
        for (auto& ap : diffusers[0])
            dl = ap.process(dl);
        for (auto& ap : diffusers[1])
            dr = ap.process(dr);

        const float scale = size.next();
        const float s = static_cast<float>(std::sin(lfoPhase)) * modSamples;
        const float c = static_cast<float>(std::cos(lfoPhase)) * modSamples;
        lfoPhase += lfoIncrement;
        if (lfoPhase >= twoPi)
            lfoPhase -= twoPi;

        std::array<float, lines> y{};
        float sum = 0.0f;
        for (std::size_t k = 0; k < fdn.size(); ++k)
        {
            const float mod = (k & 1) != 0 ? ((k & 2) != 0 ? s : -s) : ((k & 2) != 0 ? c : -c);
            const float length = lineMs[k] * scale * msToSamples + modSamples + mod;
            y[k] = damping[k].lowPass(fdn[k].read(length - 1.0f)) * decayGain[k];
            sum += y[k];
        }
        sum *= householder;
        float wetL = 0.0f, wetR = 0.0f;
        for (std::size_t k = 0; k < fdn.size(); ++k)
        {
            fdn[k].push(y[k] - sum + (k < lines / 2 ? dl : dr) * 0.5f);
            wetL += outL[k] * y[k];
            wetR += outR[k] * y[k];
        }
        float dry = 1.0f, wet = 0.0f;
        dsp::mixGains(mix.next(), dry, wet);
        left[i] = dry * inL + wet * outputGain * wetL;
        right[i] = dry * inR + wet * outputGain * wetR;
    }
}

} // namespace openrig::gear
