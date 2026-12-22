#include "gear/racks/RackSynth.h"

#include "dsp/Util.h"

#include <cmath>
#include <numbers>

namespace openrig::gear::racks {

using engine::choice;
using engine::continuous;
using engine::PrepareSpec;

namespace {
constexpr double twoPi = 2.0 * std::numbers::pi;

void advance(double& phase, double increment) noexcept
{
    phase += increment;
    if (phase >= 1.0)
        phase -= std::floor(phase);
}
} // namespace

// ------------------------------------------------------ audio modulator

AudioModulator::AudioModulator()
    : Block(typeName, {choice("type", "Type", {"AM", "FM"}, 0),
                       continuous("frequency", "Frequency", 1.0f, 2000.0f, 90.0f, "Hz", 120.0f),
                       continuous("amount", "Amount", 0.0f, 100.0f, 50.0f, "%"),
                       continuous("follow", "Follow", -100.0f, 100.0f, 0.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

void AudioModulator::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    for (auto& l : lines)
        l.prepare(static_cast<int>(2.0 * fmBaseMs * 0.001 * sampleRate) + 8);
    envelope.prepare(sampleRate, 0.005, 0.15);
    amount.prepare(sampleRate, 0.02);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void AudioModulator::reset() noexcept
{
    for (auto& l : lines)
        l.reset();
    envelope.reset();
    phase = 0.0;
    amount.reset(params().get(Amount) * 0.01f);
    mix.reset(params().get(Mix) * 0.01f);
}

void AudioModulator::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const bool fm = params().getInt(Type) == 1;
    const double hz = params().get(Frequency);
    const double follow = params().get(Follow) * 0.01 * 3.0; // octaves at a hard pick
    const float base = static_cast<float>(fmBaseMs * 0.001 * sampleRate);
    // The deeper the delay swings the further the pitch moves, and faster
    // modulation moves it further still: this keeps the swing in hand.
    const float reach = base * 0.95f * static_cast<float>(1.0 / (1.0 + hz / 40.0));
    amount.setTarget(params().get(Amount) * 0.01f);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float env = envelope.process(io[0][i]);
        const float wave = static_cast<float>(std::sin(twoPi * phase));
        advance(phase, std::min(0.45, hz * std::exp2(follow * std::min(1.0f, 3.0f * env)) / sampleRate));
        const float a = amount.next(), m = mix.next();
        for (int c = 0; c < std::min(numChannels, 2); ++c)
        {
            const float x = io[c][i];
            auto& line = lines[static_cast<std::size_t>(c)];
            line.push(x);
            const float y = fm ? line.read(base + reach * a * wave) : x * (1.0f + a * wave);
            io[c][i] = x + m * (y - x);
        }
    }
}

// ------------------------------------------------------- formant filter

namespace {
struct Vowel
{
    std::array<double, 3> hz;
    std::array<float, 3> gain;
};
constexpr std::array<Vowel, 5> vowels{
    {{{730.0, 1090.0, 2440.0}, {1.0f, 0.7f, 0.25f}},   // A
     {{530.0, 1840.0, 2480.0}, {1.0f, 0.55f, 0.3f}},   // E
     {{300.0, 2290.0, 3010.0}, {1.0f, 0.4f, 0.3f}},    // I
     {{570.0, 840.0, 2410.0}, {1.0f, 0.65f, 0.12f}},   // O
     {{320.0, 870.0, 2240.0}, {1.0f, 0.45f, 0.08f}}}}; // U
} // namespace

FormantFilter::FormantFilter()
    : Block(typeName,
            {choice("from", "From", {"A", "E", "I", "O", "U"}, 0), choice("to", "To", {"A", "E", "I", "O", "U"}, 3),
             choice("move", "Move", {"By hand", "LFO", "Picking"}, 2),
             continuous("rate", "Rate", 0.05f, 10.0f, 1.0f, "Hz", 1.2f),
             continuous("morph", "Morph", 0.0f, 100.0f, 50.0f, "%"),
             continuous("sharpness", "Sharpness", 0.0f, 10.0f, 5.0f),
             continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

void FormantFilter::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    envelope.prepare(sampleRate, 0.008, 0.2);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void FormantFilter::reset() noexcept
{
    for (auto& set : formants)
        for (auto& f : set)
            f.reset();
    envelope.reset();
    phase = 0.0;
    mix.reset(params().get(Mix) * 0.01f);
}

void FormantFilter::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const auto& from = vowels[static_cast<std::size_t>(std::clamp(params().getInt(From), 0, 4))];
    const auto& to = vowels[static_cast<std::size_t>(std::clamp(params().getInt(To), 0, 4))];
    const int move = params().getInt(Move);
    const float morph = params().get(Morph) * 0.01f; // how far the LFO or the picking goes, too
    const double q = 2.5 + 1.1 * params().get(Sharpness);
    mix.setTarget(params().get(Mix) * 0.01f);
    constexpr int chunk = 16;
    for (int start = 0; start < numSamples; start += chunk)
    {
        const int n = std::min(chunk, numSamples - start);
        float env = 0.0f;
        for (int i = start; i < start + n; ++i)
            env = envelope.process(io[0][i]);
        const float lfo = 0.5f - 0.5f * static_cast<float>(std::cos(twoPi * phase));
        advance(phase, params().get(Rate) * n / sampleRate);
        const float t = morph * (move == 0 ? 1.0f : move == 1 ? lfo : std::min(1.0f, 4.0f * env));
        std::array<float, 3> gain{};
        for (std::size_t k = 0; k < 3; ++k)
        {
            gain[k] = 3.2f * (from.gain[k] + t * (to.gain[k] - from.gain[k]));
            const double hz = from.hz[k] * std::pow(to.hz[k] / from.hz[k], static_cast<double>(t));
            for (auto& set : formants)
                set[k].set(sampleRate, hz, q);
        }
        for (int i = start; i < start + n; ++i)
        {
            const float m = mix.next();
            for (int c = 0; c < std::min(numChannels, 2); ++c)
            {
                const float x = io[c][i];
                float y = 0.0f;
                for (std::size_t k = 0; k < 3; ++k)
                {
                    // Svf's band output rises with Q; this keeps each peak at its own gain.
                    y += gain[k] * formants[static_cast<std::size_t>(c)][k].process(x).band / static_cast<float>(q);
                }
                io[c][i] = x + m * (y - x);
            }
        }
    }
}

// ---------------------------------------------------------- step filter

namespace {
std::vector<engine::ParamSpec> stepFilterParams()
{
    static constexpr std::array<float, StepFilter::steps> pattern{
        20.0f, 70.0f, 40.0f, 90.0f, 30.0f, 60.0f, 80.0f, 50.0f};
    std::vector<engine::ParamSpec> p;
    for (int s = 0; s < StepFilter::steps; ++s)
        p.push_back(continuous("step" + std::to_string(s + 1), "Step " + std::to_string(s + 1), 0.0f, 100.0f,
                               pattern[static_cast<std::size_t>(s)], "%"));
    p.push_back(continuous("resonance", "Resonance", 0.0f, 10.0f, 5.0f));
    p.push_back(continuous("glide", "Glide", 0.0f, 100.0f, 10.0f, "%"));
    p.push_back(choice("sync", "Step length", {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"}, 3));
    p.push_back(choice("shape", "Filter", {"Low", "Band", "High"}, 0));
    p.push_back(continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%"));
    return p;
}
} // namespace

StepFilter::StepFilter() : Block(typeName, stepFilterParams()) {}

void StepFilter::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    mix.prepare(sampleRate, 0.02);
    reset();
}

void StepFilter::reset() noexcept
{
    for (auto& f : filters)
        f.reset();
    position = 0.0;
    cutoff = params().get(Step1) * 0.01f;
    mix.reset(params().get(Mix) * 0.01f);
}

void StepFilter::process(float* const* io, int numChannels, int numSamples) noexcept
{
    static constexpr std::array<double, 6> beats{1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125};
    const double perStep = beats[static_cast<std::size_t>(std::clamp(params().getInt(Sync), 0, 5))];
    const double stepsPerSecond = std::max(1.0, transport.bpm) / 60.0 / perStep;
    if (transport.playing) // the pattern starts with the song
        position = std::fmod(std::max(0.0, transport.ppqPosition) / perStep, static_cast<double>(steps));
    const double q = 0.7 * std::exp2(params().get(Resonance) * 0.4);
    const int shape = params().getInt(Shape);
    constexpr int chunk = 8;
    const float glide =
        dsp::onePoleCoefficient(sampleRate / chunk, 0.0015 + params().get(Glide) * 0.01 * 0.6 / stepsPerSecond);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int start = 0; start < numSamples; start += chunk)
    {
        const int n = std::min(chunk, numSamples - start);
        const int at = std::clamp(static_cast<int>(position), 0, steps - 1);
        cutoff += glide * (params().get(Step1 + at) * 0.01f - cutoff);
        position += stepsPerSecond * n / sampleRate;
        while (position >= steps)
            position -= steps;
        for (auto& f : filters)
            f.set(sampleRate, 90.0 * std::exp2(6.5 * static_cast<double>(cutoff)), q); // 90 Hz .. 8 kHz
        for (int i = start; i < start + n; ++i)
        {
            const float m = mix.next();
            for (int c = 0; c < std::min(numChannels, 2); ++c)
            {
                const float x = io[c][i];
                const auto o = filters[static_cast<std::size_t>(c)].process(x);
                io[c][i] = x + m * ((shape == 0 ? o.low : shape == 1 ? o.band : o.high) - x);
            }
        }
    }
}

} // namespace openrig::gear::racks
