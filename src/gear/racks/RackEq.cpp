#include "dsp/Util.h"
#include "gear/racks/Racks.h"

#include <cmath>
#include <numbers>

namespace openrig::gear::racks {

using engine::choice;
using engine::continuous;
using engine::PrepareSpec;
using Type = dsp::Biquad::Type;

namespace {
void runFilters(auto& filters, const auto& active, float* const* io, int numChannels, int numSamples) noexcept
{
    for (std::size_t s = 0; s < filters.size(); ++s)
        if (active[s])
            for (int ch = 0; ch < std::min(numChannels, 2); ++ch)
                filters[s][static_cast<std::size_t>(ch)].process(io[ch], numSamples);
}

void applyGain(dsp::Ramp& ramp, float* const* io, int numChannels, int numSamples) noexcept
{
    if (!ramp.isSmoothing() && ramp.value() == 1.0f)
        return; // unity: bit-transparent
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = ramp.next();
        for (int ch = 0; ch < std::min(numChannels, 2); ++ch)
            io[ch][i] *= g;
    }
}
} // namespace

// ------------------------------------------------------------ parametric

ParametricEq::ParametricEq()
    : Block(typeName, {continuous("lowCut", "Low Cut", 20.0f, 500.0f, 20.0f, "Hz", 80.0f),
                       continuous("lowFreq", "Low Freq", 30.0f, 500.0f, 100.0f, "Hz", 120.0f),
                       continuous("lowGain", "Low", -15.0f, 15.0f, 0.0f, "dB"),
                       continuous("mid1Freq", "Lo-Mid Freq", 100.0f, 2000.0f, 400.0f, "Hz", 450.0f),
                       continuous("mid1Gain", "Lo-Mid", -15.0f, 15.0f, 0.0f, "dB"),
                       continuous("mid1Q", "Lo-Mid Q", 0.3f, 6.0f, 1.0f, "", 1.2f),
                       continuous("mid2Freq", "Hi-Mid Freq", 500.0f, 8000.0f, 2500.0f, "Hz", 2000.0f),
                       continuous("mid2Gain", "Hi-Mid", -15.0f, 15.0f, 0.0f, "dB"),
                       continuous("mid2Q", "Hi-Mid Q", 0.3f, 6.0f, 1.0f, "", 1.2f),
                       continuous("highFreq", "High Freq", 2000.0f, 16000.0f, 8000.0f, "Hz", 6000.0f),
                       continuous("highGain", "High", -15.0f, 15.0f, 0.0f, "dB"),
                       continuous("highCut", "High Cut", 2000.0f, 20000.0f, 20000.0f, "Hz", 8000.0f),
                       continuous("output", "Output", -12.0f, 12.0f, 0.0f, "dB")})
{
}

void ParametricEq::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    output.prepare(sampleRate, 0.02);
    last.fill(-1000.0f);
    reset();
}

void ParametricEq::reset() noexcept
{
    for (auto& f : filters)
        for (auto& b : f)
            b.reset();
    output.reset(dsp::dbToGain(params().get(Output)));
}

void ParametricEq::process(float* const* io, int numChannels, int numSamples) noexcept
{
    std::array<float, 13> now{};
    for (int i = 0; i < 13; ++i)
        now[static_cast<std::size_t>(i)] = params().get(i);
    if (now != last)
    {
        last = now;
        const auto set = [&](int stage, Type type, float hz, float q, float gain = 0.0f) {
            for (auto& b : filters[static_cast<std::size_t>(stage)])
                b.set(type, sampleRate, std::min<double>(hz, sampleRate * 0.45), q, gain);
        };
        active[0] = now[LowCut] > 20.5f;
        set(0, Type::HighPass, now[LowCut], 0.707f);
        active[1] = std::abs(now[LowGain]) > 0.01f;
        set(1, Type::LowShelf, now[LowFreq], 0.707f, now[LowGain]);
        active[2] = std::abs(now[Mid1Gain]) > 0.01f;
        set(2, Type::Peak, now[Mid1Freq], now[Mid1Q], now[Mid1Gain]);
        active[3] = std::abs(now[Mid2Gain]) > 0.01f;
        set(3, Type::Peak, now[Mid2Freq], now[Mid2Q], now[Mid2Gain]);
        active[4] = std::abs(now[HighGain]) > 0.01f;
        set(4, Type::HighShelf, now[HighFreq], 0.707f, now[HighGain]);
        active[5] = now[HighCut] < 19900.0f && now[HighCut] < sampleRate * 0.45;
        set(5, Type::LowPass, now[HighCut], 0.707f);
    }
    runFilters(filters, active, io, numChannels, numSamples);
    output.setTarget(dsp::dbToGain(params().get(Output)));
    applyGain(output, io, numChannels, numSamples);
}

// ---------------------------------------------------------- graphic 10

namespace {
std::vector<engine::ParamSpec> graphicParams()
{
    static constexpr std::array<const char*, 10> names{"31", "62", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"};
    std::vector<engine::ParamSpec> p;
    for (std::size_t b = 0; b < names.size(); ++b)
        p.push_back(continuous("band" + std::to_string(b + 1), names[b], -12.0f, 12.0f, 0.0f, "dB"));
    p.push_back(continuous("level", "Level", -12.0f, 12.0f, 0.0f, "dB"));
    return p;
}
} // namespace

GraphicEq10::GraphicEq10() : Block(typeName, graphicParams()) {}

void GraphicEq10::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    level.prepare(sampleRate, 0.02);
    lastGain.fill(-1000.0f);
    reset();
}

void GraphicEq10::reset() noexcept
{
    for (auto& b : bands)
        for (auto& f : b)
            f.reset();
    level.reset(dsp::dbToGain(params().get(10)));
}

void GraphicEq10::process(float* const* io, int numChannels, int numSamples) noexcept
{
    for (std::size_t b = 0; b < bands.size(); ++b)
    {
        const float g = params().get(static_cast<int>(b));
        if (g == lastGain[b])
            continue;
        lastGain[b] = g;
        active[b] = std::abs(g) > 0.01f && bandHz[b] < sampleRate * 0.45;
        for (auto& f : bands[b])
            f.set(Type::Peak, sampleRate, bandHz[b], 1.4, g);
    }
    runFilters(bands, active, io, numChannels, numSamples);
    level.setTarget(dsp::dbToGain(params().get(10)));
    applyGain(level, io, numChannels, numSamples);
}

// ---------------------------------------------------------- program EQ

ProgramEq::ProgramEq()
    : Block(typeName, {choice("lowFreq", "Low Freq", {"20 Hz", "30 Hz", "60 Hz", "100 Hz"}, 2),
                       continuous("lowBoost", "Low Boost", 0.0f, 10.0f, 0.0f),
                       continuous("lowAtten", "Low Atten", 0.0f, 10.0f, 0.0f),
                       choice("highFreq", "High Freq", {"3k", "4k", "5k", "8k", "10k", "12k", "16k"}, 3),
                       continuous("highBoost", "High Boost", 0.0f, 10.0f, 0.0f),
                       continuous("bandwidth", "Bandwidth", 0.0f, 10.0f, 5.0f),
                       choice("attenFreq", "Atten Sel", {"5k", "10k", "20k"}, 1),
                       continuous("highAtten", "High Atten", 0.0f, 10.0f, 0.0f),
                       continuous("output", "Output", -12.0f, 12.0f, 0.0f, "dB"),
                       continuous("drive", "Tube", 0.0f, 10.0f, 0.0f)})
{
}

void ProgramEq::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    output.prepare(sampleRate, 0.02);
    drive.prepare(sampleRate, 0.02);
    last.fill(-1000.0f);
    reset();
}

void ProgramEq::reset() noexcept
{
    for (auto& f : filters)
        for (auto& b : f)
            b.reset();
    output.reset(dsp::dbToGain(params().get(Output)));
    drive.reset(params().get(Drive));
}

void ProgramEq::process(float* const* io, int numChannels, int numSamples) noexcept
{
    static constexpr std::array<float, 4> lowHz{20.0f, 30.0f, 60.0f, 100.0f};
    static constexpr std::array<float, 7> highHz{3000.0f, 4000.0f, 5000.0f, 8000.0f, 10000.0f, 12000.0f, 16000.0f};
    static constexpr std::array<float, 3> attenHz{5000.0f, 10000.0f, 20000.0f};
    std::array<float, 8> now{};
    for (int i = 0; i < 8; ++i)
        now[static_cast<std::size_t>(i)] = params().get(i);
    if (now != last)
    {
        last = now;
        const float fl = lowHz[static_cast<std::size_t>(std::clamp(params().getInt(LowFreq), 0, 3))];
        const float fh = highHz[static_cast<std::size_t>(std::clamp(params().getInt(HighFreq), 0, 6))];
        const float fa = std::min<float>(attenHz[static_cast<std::size_t>(std::clamp(params().getInt(AttenFreq), 0, 2))],
                                         static_cast<float>(sampleRate * 0.45));
        const auto set = [&](int stage, Type type, float hz, float q, float gain) {
            active[static_cast<std::size_t>(stage)] = std::abs(gain) > 0.01f;
            for (auto& b : filters[static_cast<std::size_t>(stage)])
                b.set(type, sampleRate, std::min<double>(hz, sampleRate * 0.45), q, gain);
        };
        // The boost is a broad shelf; the cut a wide dip a little above it,
        // so using both lifts the deep lows and scoops the low-mids.
        set(0, Type::LowShelf, fl * 1.5f, 0.5f, 1.35f * now[LowBoost]);
        set(1, Type::Peak, fl * 3.5f, 0.8f, -1.4f * now[LowAtten]);
        set(2, Type::Peak, fh, 0.5f + (10.0f - now[Bandwidth]) * 0.25f, 1.6f * now[HighBoost]);
        set(3, Type::HighShelf, fa, 0.7f, -1.6f * now[HighAtten]);
    }
    runFilters(filters, active, io, numChannels, numSamples);
    drive.setTarget(params().get(Drive));
    if (drive.isSmoothing() || drive.value() > 0.0f)
        for (int i = 0; i < numSamples; ++i)
        {
            const float k = 1.0f + 0.2f * drive.next();
            for (int ch = 0; ch < std::min(numChannels, 2); ++ch)
                io[ch][i] = std::tanh(k * io[ch][i]) / k;
        }
    output.setTarget(dsp::dbToGain(params().get(Output)));
    applyGain(output, io, numChannels, numSamples);
}

// -------------------------------------------------------------- filter

MultiFilter::MultiFilter()
    : Block(typeName, {choice("type", "Type", {"Low-pass", "Band-pass", "High-pass", "Notch"}, 0),
                       continuous("cutoff", "Cutoff", 40.0f, 12000.0f, 1000.0f, "Hz", 800.0f),
                       continuous("resonance", "Resonance", 0.0f, 10.0f, 4.0f),
                       choice("modulation", "Mod", {"Off", "LFO", "Envelope"}, 1),
                       continuous("rate", "Rate", 0.05f, 10.0f, 0.8f, "Hz", 1.0f),
                       continuous("depth", "Depth", 0.0f, 100.0f, 50.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{
}

void MultiFilter::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    envelope.prepare(sampleRate, 0.004, 0.15);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void MultiFilter::reset() noexcept
{
    for (auto& f : filters)
        f.reset();
    envelope.reset();
    phase = 0.0;
    mix.reset(params().get(Mix) * 0.01f);
}

void MultiFilter::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const int type = params().getInt(Type);
    const int mod = params().getInt(Modulation);
    const double cutoff = params().get(Cutoff);
    const double q = 0.6 * std::exp2(params().get(Resonance) * 0.45);
    const double depth = params().get(Depth) * 0.01;
    const double increment = 2.0 * std::numbers::pi * params().get(Rate) / sampleRate;
    mix.setTarget(params().get(Mix) * 0.01f);
    const int chans = std::min(numChannels, 2);
    constexpr int chunk = 16; // the cutoff moves every 16 samples
    for (int start = 0; start < numSamples; start += chunk)
    {
        const int n = std::min(chunk, numSamples - start);
        double octaves = 0.0;
        if (mod == 1)
            octaves = 3.0 * depth * std::sin(phase);
        else if (mod == 2)
        {
            float env = 0.0f;
            for (int i = 0; i < n; ++i)
                env = envelope.process(io[0][start + i]);
            octaves = 4.0 * depth * std::min(1.0, 4.0 * static_cast<double>(env));
        }
        phase += increment * n;
        if (phase > 2.0 * std::numbers::pi)
            phase -= 2.0 * std::numbers::pi;
        for (auto& f : filters)
            f.set(sampleRate, cutoff * std::exp2(octaves), q);
        for (int i = start; i < start + n; ++i)
        {
            const float m = mix.next();
            for (int ch = 0; ch < chans; ++ch)
            {
                const float x = io[ch][i];
                const auto o = filters[static_cast<std::size_t>(ch)].process(x);
                const float y = type == 0 ? o.low : type == 1 ? o.band : type == 2 ? o.high : o.low + o.high;
                io[ch][i] = x + m * (y - x);
            }
        }
    }
}

} // namespace openrig::gear::racks
