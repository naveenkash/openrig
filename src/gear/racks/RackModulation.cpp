#include "dsp/Util.h"
#include "gear/racks/Racks.h"

#include <cmath>
#include <numbers>

namespace openrig::gear::racks {

using engine::choice;
using engine::continuous;
using engine::PrepareSpec;
using engine::toggle;

namespace {
constexpr double twoPi = 2.0 * std::numbers::pi;

void advance(double& phase, double increment) noexcept
{
    phase += increment;
    if (phase >= twoPi)
        phase -= twoPi;
}

// Copies the left channel to the right when a mono-to-stereo block is
// handed a mono signal in a stereo buffer (the engine gives it two
// channels with the input in the first).
float rightIn(float* const* io, int numChannels, int i) noexcept { return numChannels > 1 ? io[1][i] : io[0][i]; }
} // namespace

// --------------------------------------------------------------- phaser

Phaser::Phaser()
    : Block(typeName, {choice("stages", "Stages", {"4", "6", "8", "12"}, 1),
                       continuous("rate", "Rate", 0.02f, 8.0f, 0.5f, "Hz", 0.8f),
                       continuous("depth", "Depth", 0.0f, 100.0f, 70.0f, "%"),
                       continuous("centre", "Centre", 150.0f, 3000.0f, 700.0f, "Hz", 600.0f),
                       continuous("feedback", "Feedback", 0.0f, 90.0f, 30.0f, "%"),
                       continuous("stereo", "Stereo", 0.0f, 180.0f, 90.0f, "deg"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 50.0f, "%")})
{
}

void Phaser::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    mix.prepare(sampleRate, 0.02);
    reset();
}

void Phaser::reset() noexcept
{
    for (auto& s : state)
        s.fill(0.0f);
    fb.fill(0.0f);
    phase = 0.0;
    mix.reset(params().get(Mix) * 0.01f);
}

void Phaser::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    static constexpr std::array<int, 4> stageCounts{4, 6, 8, 12};
    const int stages = stageCounts[static_cast<std::size_t>(std::clamp(params().getInt(Stages), 0, 3))];
    const double increment = twoPi * params().get(Rate) / sampleRate;
    const double depth = params().get(Depth) * 0.01;
    const double centre = params().get(Centre);
    const float feedback = params().get(Feedback) * 0.01f;
    const double offset = params().get(Stereo) * std::numbers::pi / 180.0;
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float m = mix.next();
        const float in[2]{io[0][i], rightIn(io, numChannels, i)};
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            // The notches sweep two octaves either side of the centre.
            const double lfo = std::sin(phase + (ch == 1 ? offset : 0.0));
            const double hz = std::clamp(centre * std::exp2(2.0 * depth * lfo), 20.0, sampleRate * 0.45);
            const double t = std::tan(std::numbers::pi * hz / sampleRate);
            const float a = static_cast<float>((t - 1.0) / (t + 1.0));
            float x = in[ch] + feedback * fb[ch];
            for (int s = 0; s < stages; ++s)
            {
                // First-order allpass: y = a x + z; z = x - a y.
                float& z = state[ch][static_cast<std::size_t>(s)];
                const float y = a * x + z;
                z = x - a * y;
                x = y;
            }
            fb[ch] = std::clamp(x, -4.0f, 4.0f);
            float d = 0.0f, w = 0.0f;
            dsp::mixGains(m, d, w);
            io[ch][i] = d * in[ch] + w * x;
        }
        advance(phase, increment);
    }
}

// -------------------------------------------------------------- flanger

Flanger::Flanger()
    : Block(typeName, {continuous("rate", "Rate", 0.02f, 5.0f, 0.25f, "Hz", 0.5f),
                       continuous("depth", "Depth", 0.0f, 100.0f, 60.0f, "%"),
                       continuous("delay", "Manual", 0.5f, 8.0f, 2.0f, "ms"),
                       continuous("feedback", "Feedback", -95.0f, 95.0f, 50.0f, "%"),
                       continuous("stereo", "Stereo", 0.0f, 180.0f, 90.0f, "deg"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 50.0f, "%")})
{
}

void Flanger::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    for (auto& l : lines)
        l.prepare(static_cast<int>(0.02 * sampleRate) + 8);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void Flanger::reset() noexcept
{
    for (auto& l : lines)
        l.reset();
    fb.fill(0.0f);
    phase = 0.0;
    mix.reset(params().get(Mix) * 0.01f);
}

void Flanger::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const double increment = twoPi * params().get(Rate) / sampleRate;
    const double base = params().get(Delay) * 0.001 * sampleRate;
    const double sweep = base * 0.95 * params().get(Depth) * 0.01;
    const float feedback = params().get(Feedback) * 0.01f;
    const double offset = params().get(Stereo) * std::numbers::pi / 180.0;
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float m = mix.next();
        const float in[2]{io[0][i], rightIn(io, numChannels, i)};
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            // A triangle sweep, like a bucket-brigade flanger's.
            const double p = std::fmod(phase + (ch == 1 ? offset : 0.0), twoPi) / twoPi;
            const double tri = 1.0 - 4.0 * std::abs(p - 0.5); // -1..1
            const float delay = static_cast<float>(std::max(1.0, base + sweep * tri));
            lines[ch].push(in[ch] + feedback * fb[ch]);
            const float wet = lines[ch].read(delay);
            fb[ch] = std::tanh(wet);
            float d = 0.0f, w = 0.0f;
            dsp::mixGains(m, d, w);
            io[ch][i] = d * in[ch] + w * wet;
        }
        advance(phase, increment);
    }
}

// --------------------------------------------------------------- rotary

Rotary::Rotary()
    : Block(typeName, {choice("speed", "Speed", {"Slow", "Fast", "Brake"}, 0),
                       continuous("acceleration", "Accel", 0.2f, 5.0f, 1.2f, "s"),
                       continuous("balance", "Horn/Drum", -100.0f, 100.0f, 0.0f),
                       continuous("drive", "Drive", 0.0f, 10.0f, 2.0f),
                       continuous("spread", "Mic Spread", 0.0f, 100.0f, 80.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{
}

void Rotary::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    crossover.set(sampleRate, 800.0, 0.6);
    hornLine.prepare(static_cast<int>(0.004 * sampleRate) + 8);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void Rotary::reset() noexcept
{
    crossover.reset();
    hornLine.reset();
    hornAngle = drumAngle = 0.0;
    hornSpeed = 0.8f;
    drumSpeed = 0.67f;
    mix.reset(params().get(Mix) * 0.01f);
}

void Rotary::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const int speed = params().getInt(Speed);
    // Rotations per second: horn slow 0.8 / fast 6.7; the drum a little slower.
    const float hornTarget = speed == 0 ? 0.8f : speed == 1 ? 6.7f : 0.0f;
    const float drumTarget = speed == 0 ? 0.67f : speed == 1 ? 5.8f : 0.0f;
    const double seconds = numSamples / sampleRate;
    const double accel = params().get(Acceleration);
    // The drum is heavier: it takes about three times longer to change speed.
    hornSpeed += static_cast<float>((1.0 - std::exp(-seconds * 3.0 / accel))) * (hornTarget - hornSpeed);
    drumSpeed += static_cast<float>((1.0 - std::exp(-seconds * 1.0 / accel))) * (drumTarget - drumSpeed);
    const double hornInc = twoPi * hornSpeed / sampleRate;
    const double drumInc = twoPi * drumSpeed / sampleRate;
    const float balance = params().get(Balance) * 0.01f;
    const float hornGain = std::min(1.0f, 1.0f + balance), drumGain = std::min(1.0f, 1.0f - balance);
    const float drive = params().get(Drive);
    const float k = 1.0f + 0.4f * drive;
    const double spread = params().get(Spread) * 0.01 * std::numbers::pi * 0.5;
    const float depthSamples = static_cast<float>(0.0012 * sampleRate);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float m = mix.next();
        const float inL = io[0][i], inR = rightIn(io, numChannels, i);
        float x = 0.5f * (inL + inR);
        if (drive > 0.0f) // the amp in the cabinet
            x = std::tanh(k * x) / std::sqrt(k);
        const auto bands = crossover.process(x);
        // Horn: the moving source changes distance (Doppler) and points
        // at each mic in turn (amplitude); mics at +-spread.
        hornLine.push(bands.high + bands.band * 0.5f);
        float out[2]{};
        for (int ch = 0; ch < 2; ++ch)
        {
            const double a = hornAngle + (ch == 0 ? -spread : spread);
            const float c = static_cast<float>(std::cos(a));
            const float horn = hornLine.read(depthSamples * (1.0f + c)) * (0.6f + 0.4f * c);
            const float drum = (bands.low + bands.band * 0.5f) *
                               (0.75f + 0.25f * static_cast<float>(std::cos(drumAngle + (ch == 0 ? -spread : spread))));
            out[ch] = hornGain * horn + drumGain * drum;
        }
        advance(hornAngle, hornInc);
        advance(drumAngle, drumInc);
        io[0][i] = inL + m * (out[0] - inL);
        io[1][i] = inR + m * (out[1] - inR);
    }
}

// -------------------------------------------------------------- autopan

AutoPan::AutoPan()
    : Block(typeName, {choice("mode", "Mode", {"Pan", "Tremolo"}, 0),
                       continuous("rate", "Rate", 0.05f, 12.0f, 2.0f, "Hz", 2.0f),
                       choice("sync", "Sync", {"Free", "1/1", "1/2", "1/4", "1/8", "1/8T", "1/16"}, 0),
                       continuous("depth", "Depth", 0.0f, 100.0f, 70.0f, "%"),
                       choice("shape", "Shape", {"Sine", "Triangle", "Square"}, 0),
                       continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{
}

void AutoPan::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    depth.prepare(sampleRate, 0.02);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void AutoPan::reset() noexcept
{
    phase = 0.0;
    depth.reset(params().get(Depth) * 0.01f);
    mix.reset(params().get(Mix) * 0.01f);
}

void AutoPan::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    // Beats per cycle for each sync choice.
    static constexpr std::array<double, 7> beats{0.0, 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25};
    const int sync = std::clamp(params().getInt(Sync), 0, 6);
    const double hz = sync == 0 ? params().get(Rate) : std::max(1.0, bpm) / 60.0 / beats[static_cast<std::size_t>(sync)];
    const double increment = twoPi * hz / sampleRate;
    const bool tremolo = params().getInt(Mode) == 1;
    const int shape = params().getInt(Shape);
    depth.setTarget(params().get(Depth) * 0.01f);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float d = depth.next(), m = mix.next();
        const double p = phase / twoPi;
        float lfo = shape == 0   ? static_cast<float>(std::sin(phase))
                    : shape == 1 ? static_cast<float>(1.0 - 4.0 * std::abs(p - 0.5)) * -1.0f
                                 : static_cast<float>(std::tanh(8.0 * std::sin(phase))); // a softened square
        lfo = std::clamp(lfo, -1.0f, 1.0f);
        advance(phase, increment);
        const float inL = io[0][i], inR = rightIn(io, numChannels, i);
        float gl = 1.0f, gr = 1.0f;
        if (tremolo)
            gl = gr = 1.0f - d * 0.5f * (1.0f + lfo);
        else
        {
            // Equal-power pan around the centre.
            const float pos = d * lfo; // -1..1
            const float angle = (pos + 1.0f) * 0.25f * std::numbers::pi_v<float>;
            gl = std::numbers::sqrt2_v<float> * std::cos(angle);
            gr = std::numbers::sqrt2_v<float> * std::sin(angle);
        }
        io[0][i] = inL + m * (inL * gl - inL);
        io[1][i] = inR + m * (inR * gr - inR);
    }
}

// ------------------------------------------------------------- ensemble

Ensemble::Ensemble()
    : Block(typeName, {choice("voices", "Voices", {"2", "3", "4", "6"}, 2),
                       continuous("rate", "Rate", 0.05f, 5.0f, 0.6f, "Hz", 0.8f),
                       continuous("depth", "Depth", 0.0f, 100.0f, 50.0f, "%"),
                       continuous("delay", "Delay", 5.0f, 30.0f, 12.0f, "ms"),
                       continuous("width", "Width", 0.0f, 100.0f, 100.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 50.0f, "%")})
{
}

void Ensemble::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    line.prepare(static_cast<int>(0.05 * sampleRate) + 8);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void Ensemble::reset() noexcept
{
    line.reset();
    phase = 0.0;
    mix.reset(params().get(Mix) * 0.01f);
}

void Ensemble::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    static constexpr std::array<int, 4> voiceCounts{2, 3, 4, 6};
    const int voices = voiceCounts[static_cast<std::size_t>(std::clamp(params().getInt(Voices), 0, 3))];
    const double increment = twoPi * params().get(Rate) / sampleRate;
    const float base = static_cast<float>(params().get(Delay) * 0.001 * sampleRate);
    const float sweep = base * 0.4f * params().get(Depth) * 0.01f;
    const float width = params().get(Width) * 0.01f;
    const float norm = 1.0f / std::sqrt(static_cast<float>(voices) * 0.5f);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float m = mix.next();
        const float inL = io[0][i], inR = rightIn(io, numChannels, i);
        line.push(0.5f * (inL + inR));
        float wl = 0.0f, wr = 0.0f;
        for (int v = 0; v < voices; ++v)
        {
            // Voices spread evenly in phase, with slightly different rates.
            const double ph = phase * (1.0 + 0.13 * v) + twoPi * v / voices;
            const float tap = line.read(base * (1.0f + 0.07f * static_cast<float>(v)) + sweep * static_cast<float>(std::sin(ph)));
            // Alternate sides, scaled by width.
            const float pan = (v % 2 == 0 ? -1.0f : 1.0f) * width;
            wl += tap * (1.0f - pan) * 0.5f;
            wr += tap * (1.0f + pan) * 0.5f;
        }
        advance(phase, increment);
        float d = 0.0f, w = 0.0f;
        dsp::mixGains(m, d, w);
        io[0][i] = d * inL + w * wl * norm;
        io[1][i] = d * inR + w * wr * norm;
    }
}

// --------------------------------------------------------- ring modulator

RingModulator::RingModulator()
    : Block(typeName, {continuous("frequency", "Frequency", 5.0f, 2000.0f, 220.0f, "Hz", 150.0f),
                       choice("shape", "Shape", {"Sine", "Square"}, 0),
                       continuous("lfoRate", "LFO Rate", 0.05f, 10.0f, 0.5f, "Hz", 1.0f),
                       continuous("lfoDepth", "LFO Depth", 0.0f, 100.0f, 0.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{
}

void RingModulator::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    mix.prepare(sampleRate, 0.02);
    reset();
}

void RingModulator::reset() noexcept
{
    carrier = lfo = 0.0;
    mix.reset(params().get(Mix) * 0.01f);
}

void RingModulator::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const double hz = params().get(Frequency);
    const double lfoInc = twoPi * params().get(LfoRate) / sampleRate;
    const double lfoDepth = params().get(LfoDepth) * 0.01;
    const bool square = params().getInt(Shape) == 1;
    mix.setTarget(params().get(Mix) * 0.01f);
    const int chans = std::min(numChannels, 2);
    for (int i = 0; i < numSamples; ++i)
    {
        const double f = hz * std::exp2(lfoDepth * std::sin(lfo));
        advance(lfo, lfoInc);
        advance(carrier, twoPi * std::min(f, sampleRate * 0.45) / sampleRate);
        const double s = std::sin(carrier);
        const float c = static_cast<float>(square ? std::tanh(6.0 * s) : s);
        const float m = mix.next();
        for (int ch = 0; ch < chans; ++ch)
            io[ch][i] = io[ch][i] + m * (io[ch][i] * c - io[ch][i]);
    }
}

} // namespace openrig::gear::racks
