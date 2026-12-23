#include "gear/racks/RackTone.h"

#include "dsp/Util.h"

#include <cmath>
#include <numbers>

namespace openrig::gear::racks {

using engine::choice;
using engine::continuous;
using engine::PrepareSpec;
using Filter = dsp::Biquad::Type;

// ----------------------------------------------------------- console EQ

ConsoleEq::ConsoleEq()
    : Block(
          typeName,
          {choice("lowCut", "Low Cut", {"Off", "50 Hz", "80 Hz", "160 Hz", "300 Hz"}, 0),
           choice("lowFreq", "Low", {"35 Hz", "60 Hz", "110 Hz", "220 Hz"}, 1),
           continuous("lowGain", "Low Gain", -16.0f, 16.0f, 0.0f, "dB"),
           choice("lowMidFreq", "Low Mid", {"220 Hz", "360 Hz", "560 Hz", "820 Hz", "1.2 kHz"}, 1),
           continuous("lowMidGain", "Low Mid Gain", -18.0f, 18.0f, 0.0f, "dB"),
           choice("highMidFreq", "High Mid", {"1.5 kHz", "2.4 kHz", "3.3 kHz", "4.8 kHz", "7 kHz"}, 2),
           continuous("highMidGain", "High Mid Gain", -18.0f, 18.0f, 0.0f, "dB"),
           continuous("highGain", "High Gain", -16.0f, 16.0f, 0.0f, "dB"),
           continuous("drive", "Drive", 0.0f, 10.0f, 0.0f), continuous("output", "Output", -12.0f, 12.0f, 0.0f, "dB")})
{}

void ConsoleEq::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    drive.prepare(sampleRate, 0.02);
    output.prepare(sampleRate, 0.02);
    lastKnobs.fill(-100.0f);
    reset();
}

void ConsoleEq::reset() noexcept
{
    for (auto& set : filters)
        for (auto& f : set)
            f.reset();
    for (auto& f : steeper)
        f.reset();
    drive.reset(params().get(Drive) * 0.1f);
    output.reset(dsp::dbToGain(params().get(Output)));
}

void ConsoleEq::updateFilters() noexcept
{
    std::array<float, eqKnobs> knobs{};
    for (std::size_t k = 0; k < eqKnobs; ++k)
        knobs[k] = params().get(static_cast<int>(k));
    if (knobs == lastKnobs)
        return;
    lastKnobs = knobs;
    static constexpr std::array<double, 5> cutHz{20.0, 50.0, 80.0, 160.0, 300.0};
    static constexpr std::array<double, 4> lowHz{35.0, 60.0, 110.0, 220.0};
    static constexpr std::array<double, 5> lowMidHz{220.0, 360.0, 560.0, 820.0, 1200.0};
    static constexpr std::array<double, 5> highMidHz{1500.0, 2400.0, 3300.0, 4800.0, 7000.0};
    const auto pick = [&](const auto& list, int param) {
        return list[static_cast<std::size_t>(std::clamp(params().getInt(param), 0, static_cast<int>(list.size()) - 1))];
    };
    const std::array<bool, bands> on{
        params().getInt(LowCut) > 0, params().get(LowGain) != 0.0f, params().get(LowMidGain) != 0.0f,
        params().get(HighMidGain) != 0.0f, params().get(HighGain) != 0.0f};
    for (auto& f : steeper)
        f.setLowPass(sampleRate, pick(cutHz, LowCut));
    for (auto& f : filters)
    {
        for (std::size_t b = 0; b < bands; ++b)
            if (on[b] && !active[b])
                f[b].reset();
        f[0].set(Filter::HighPass, sampleRate, pick(cutHz, LowCut), 1.0);
        f[1].set(Filter::LowShelf, sampleRate, pick(lowHz, LowFreq) * 1.6, 0.65, params().get(LowGain));
        f[2].set(Filter::Peak, sampleRate, pick(lowMidHz, LowMidFreq), 0.8, params().get(LowMidGain));
        f[3].set(Filter::Peak, sampleRate, pick(highMidHz, HighMidFreq), 0.8, params().get(HighMidGain));
        f[4].set(Filter::HighShelf, sampleRate, 12000.0, 0.6, params().get(HighGain));
    }
    active = on;
}

void ConsoleEq::process(float* const* io, int numChannels, int numSamples) noexcept
{
    updateFilters();
    drive.setTarget(params().get(Drive) * 0.1f);
    output.setTarget(dsp::dbToGain(params().get(Output)));
    const auto driveStart = drive, outputStart = output;
    for (int c = 0; c < std::min(numChannels, 2); ++c)
    {
        drive = driveStart;
        output = outputStart;
        for (std::size_t b = 0; b < bands; ++b)
            if (active[b])
                filters[static_cast<std::size_t>(c)][b].process(io[c], numSamples);
        if (active[0]) // the third 6 dB an octave of the cut
            for (int i = 0; i < numSamples; ++i)
                io[c][i] = steeper[static_cast<std::size_t>(c)].highPass(io[c][i]);
        for (int i = 0; i < numSamples; ++i)
        {
            const float d = drive.next(), x = io[c][i];
            // The transformer: a gentle curve that only bends as Drive comes up.
            const float push = 1.0f + 3.0f * d;
            io[c][i] = (x + d * (std::tanh(push * x) / push * (1.0f + d) - x)) * output.next();
        }
    }
}

// ------------------------------------------------------------ saturator

namespace {
float saturate(int type, float v) noexcept
{
    switch (type)
    {
    case 0: // tube: one side gives in first
        return v >= 0.0f ? std::tanh(v) : 1.5f * std::tanh(v * (1.0f / 1.5f));
    case 1: // transistor: clean, then suddenly flat
        return std::clamp(v, -1.0f, 1.0f);
    case 2: // transformer: soft all the way up
        return v / (1.0f + std::abs(v)) * 1.3f;
    default: // fold: past the top the wave turns back on itself
        return std::sin(1.5f * v);
    }
}
} // namespace

Saturator::Saturator()
    : Block(typeName, {choice("type", "Type", {"Tube", "Transistor", "Transformer", "Fold"}, 0),
                       continuous("drive", "Drive", 0.0f, 36.0f, 12.0f, "dB"),
                       continuous("tilt", "Tilt", -6.0f, 6.0f, 0.0f, "dB"),
                       continuous("output", "Output", -24.0f, 12.0f, 0.0f, "dB"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

Saturator::~Saturator() = default;

void Saturator::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, true);
    oversampling->initProcessing(static_cast<std::size_t>(spec.maxBlockSize));
    latency = static_cast<int>(std::lround(oversampling->getLatencyInSamples()));
    for (auto& d : dry) // the whole block goes in before any of it is read back
        d.prepare(latency + spec.maxBlockSize + 4);
    for (auto& f : dcBlock)
        f.setLowPass(sampleRate, 8.0);
    for (auto& f : tilt)
        f.setLowPass(sampleRate, 900.0);
    drive.prepare(sampleRate * 4.0, 0.02);
    output.prepare(sampleRate, 0.02);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void Saturator::reset() noexcept
{
    if (oversampling != nullptr)
        oversampling->reset();
    for (auto& d : dry)
        d.reset();
    for (auto* set : {&dcBlock, &tilt})
        for (auto& f : *set)
            f.reset();
    drive.reset(dsp::dbToGain(params().get(Drive)));
    output.reset(dsp::dbToGain(params().get(Output)));
    mix.reset(params().get(Mix) * 0.01f);
}

void Saturator::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (oversampling == nullptr)
        return;
    const int chans = std::min(numChannels, 2), curve = params().getInt(Type);
    drive.setTarget(dsp::dbToGain(params().get(Drive)));
    output.setTarget(dsp::dbToGain(params().get(Output)));
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int c = 0; c < chans; ++c)
        for (int i = 0; i < numSamples; ++i)
            dry[static_cast<std::size_t>(c)].push(io[c][i]);

    juce::dsp::AudioBlock<float> block(io, static_cast<std::size_t>(chans), static_cast<std::size_t>(numSamples));
    auto up = oversampling->processSamplesUp(block);
    const auto driveStart = drive;
    for (int c = 0; c < chans; ++c)
    {
        drive = driveStart;
        auto* d = up.getChannelPointer(static_cast<std::size_t>(c));
        float last = 0.0f, makeUp = 1.0f; // worked out again only while Drive moves
        for (std::size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const float g = drive.next();
            if (g != last)
            {
                last = g;
                makeUp = std::pow(g, 0.6f); // more drive, not much louder
            }
            d[i] = saturate(curve, g * d[i]) / makeUp;
        }
    }
    oversampling->processSamplesDown(block);

    const float slope = params().get(Tilt);
    const float lows = dsp::dbToGain(-slope), highs = dsp::dbToGain(slope);
    const auto outputStart = output, mixStart = mix;
    for (int c = 0; c < chans; ++c)
    {
        output = outputStart;
        mix = mixStart;
        const auto ch = static_cast<std::size_t>(c);
        for (int i = 0; i < numSamples; ++i)
        {
            const float y = dcBlock[ch].highPass(io[c][i]);
            const float low = tilt[ch].lowPass(y);
            const float wet = (lows * low + highs * (y - low)) * output.next();
            const float x = dry[ch].readInteger(latency + numSamples - 1 - i);
            io[c][i] = x + mix.next() * (wet - x);
        }
    }
}

// ------------------------------------------------------------- cassette

CassetteDeck::CassetteDeck()
    : Block(typeName,
            {continuous("age", "Age", 0.0f, 10.0f, 5.0f), continuous("wow", "Wow", 0.0f, 10.0f, 4.0f),
             continuous("flutter", "Flutter", 0.0f, 10.0f, 3.0f), continuous("hiss", "Hiss", 0.0f, 10.0f, 2.0f),
             continuous("dropouts", "Dropouts", 0.0f, 10.0f, 1.0f),
             continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

float CassetteDeck::random() noexcept
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return static_cast<float>(seed) * (2.0f / 4294967296.0f) - 1.0f;
}

void CassetteDeck::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    for (auto& l : lines)
        l.prepare(static_cast<int>(0.02 * sampleRate) + 8);
    for (auto& f : low)
        f.setLowPass(sampleRate, 65.0);
    for (auto& f : hissTone)
        f.setLowPass(sampleRate, 6500.0);
    for (auto& f : bump)
        f.set(Filter::Peak, sampleRate, 95.0, 0.9, 2.5);
    mix.prepare(sampleRate, 0.02);
    lastAge = -1.0f;
    reset();
}

void CassetteDeck::reset() noexcept
{
    for (auto& l : lines)
        l.reset();
    for (auto* set : {&low, &hissTone})
        for (auto& f : *set)
            f.reset();
    for (auto* set : {&top, &bump})
        for (auto& f : *set)
            f.reset();
    seed = 0x2545F491u;
    wowPhase = flutterPhase = 0.0;
    drift = driftTo = 0.0f;
    contact = contactTo = 1.0f;
    untilDrift = untilDropout = 0;
    mix.reset(params().get(Mix) * 0.01f);
}

void CassetteDeck::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const float age = params().get(Age);
    if (age != lastAge)
    {
        lastAge = age;
        for (auto& f : top)
            f.set(Filter::LowPass, sampleRate, 14000.0 * std::exp2(-0.2 * static_cast<double>(age)), 0.8);
    }
    const float grit = 1.0f + 0.35f * age;
    const float even = 1.0f / std::pow(grit, 0.9f); // an old tape is dirtier, not louder
    const float ms = static_cast<float>(sampleRate * 0.001);
    const float wow = params().get(Wow) * 0.11f * ms, flutter = params().get(Flutter) * 0.009f * ms;
    const float hiss = params().get(Hiss) > 0.0f ? dsp::dbToGain(-78.0f + 3.0f * params().get(Hiss)) : 0.0f;
    const float dropouts = params().get(Dropouts);
    const float slow = dsp::onePoleCoefficient(sampleRate, 0.25), quick = dsp::onePoleCoefficient(sampleRate, 0.012);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        if (--untilDrift <= 0) // the motor never quite settles
        {
            driftTo = random();
            untilDrift = static_cast<int>(0.35 * sampleRate);
        }
        if (--untilDropout <= 0)
        {
            const bool lift = random() * 0.5f + 0.5f < dropouts * 0.04f;
            contactTo = lift ? 0.35f + 0.25f * random() : 1.0f;
            untilDropout = static_cast<int>((lift ? 0.05 : 0.12) * sampleRate);
        }
        drift += slow * (driftTo - drift);
        contact += quick * (contactTo - contact);
        wowPhase += 0.8 / sampleRate;
        wowPhase -= std::floor(wowPhase);
        flutterPhase += 9.3 / sampleRate;
        flutterPhase -= std::floor(flutterPhase);
        const float at =
            8.0f * ms + wow * (0.6f * static_cast<float>(std::sin(2.0 * std::numbers::pi * wowPhase)) + 0.9f * drift) +
            flutter * static_cast<float>(std::sin(2.0 * std::numbers::pi * flutterPhase));
        const float m = mix.next();
        for (int c = 0; c < std::min(numChannels, 2); ++c)
        {
            const auto ch = static_cast<std::size_t>(c);
            const float x = io[c][i];
            lines[ch].push(std::tanh(grit * x) * even);
            const float played = low[ch].highPass(bump[ch].process(top[ch].process(lines[ch].read(at))));
            const float y = contact * played + hiss * hissTone[ch].lowPass(random());
            io[c][i] = x + m * (y - x);
        }
    }
}

} // namespace openrig::gear::racks
