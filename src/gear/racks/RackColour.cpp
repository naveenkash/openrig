#include "dsp/Util.h"
#include "gear/racks/RackSynth.h"
#include "gear/racks/RackTone.h"
#include "gear/racks/Racks.h"

#include <cmath>

namespace openrig::gear::racks {

using engine::choice;
using engine::continuous;
using engine::PrepareSpec;
using Type = dsp::Biquad::Type;

const std::vector<const char*>& rackTypes()
{
    static const std::vector<const char*> types{
        FetCompressor::typeName,  OptoLeveler::typeName,     TubeCompressor::typeName, BusLimiter::typeName,
        ParametricEq::typeName,   GraphicEq10::typeName,     ProgramEq::typeName,      MultiFilter::typeName,
        Phaser::typeName,         Flanger::typeName,         Ensemble::typeName,       Rotary::typeName,
        AutoPan::typeName,        RingModulator::typeName,   StereoDelay::typeName,    TapeEcho::typeName,
        PlateReverb::typeName,    HallReverb::typeName,      RoomReverb::typeName,     ShimmerReverb::typeName,
        ReverseReverb::typeName,  PitchShift::typeName,      TapeSaturator::typeName,  StereoEnhancer::typeName,
        BitCrusher::typeName,     TransientShaper::typeName, RhythmGate::typeName,     NoiseFloor::typeName,
        Resonator::typeName,      GrainDelay::typeName,      GrainScrub::typeName,     Slicer::typeName,
        Stutter::typeName,        ConsoleEq::typeName,       StepFilter::typeName,     FormantFilter::typeName,
        AudioModulator::typeName, Saturator::typeName,       CassetteDeck::typeName};
    return types;
}

// --------------------------------------------------------- pitch shifter

PitchShift::PitchShift()
    : Block(typeName, {continuous("shift", "Shift", -24.0f, 24.0f, 12.0f, "st"),
                       continuous("fine", "Fine", -50.0f, 50.0f, 0.0f, "ct"),
                       continuous("feedback", "Feedback", 0.0f, 80.0f, 0.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 50.0f, "%")})
{}

void PitchShift::prepare(const PrepareSpec& spec)
{
    for (auto& s : shifters)
        s.prepare(spec.sampleRate, 40.0);
    mix.prepare(spec.sampleRate, 0.02);
    reset();
}

void PitchShift::reset() noexcept
{
    for (auto& s : shifters)
        s.reset();
    fb.fill(0.0f);
    mix.reset(params().get(Mix) * 0.01f);
}

void PitchShift::process(float* const* io, int numChannels, int numSamples) noexcept
{
    // The shift snaps to whole semitones; Fine adds cents.
    const float semis = std::round(params().get(Shift)) + params().get(Fine) * 0.01f;
    const float ratio = dsp::PitchShifter::ratioFor(semis);
    const float feedback = params().get(Feedback) * 0.01f;
    mix.setTarget(params().get(Mix) * 0.01f);
    const int chans = std::min(numChannels, 2);
    for (auto& s : shifters)
        s.setRatio(ratio);
    for (int i = 0; i < numSamples; ++i)
    {
        float d = 0.0f, w = 0.0f;
        dsp::mixGains(mix.next(), d, w);
        for (int ch = 0; ch < chans; ++ch)
        {
            const auto c = static_cast<std::size_t>(ch);
            const float x = io[ch][i];
            const float y = shifters[c].process(x + feedback * fb[c]);
            fb[c] = dsp::softClip(y);
            io[ch][i] = d * x + w * y;
        }
    }
}

// ---------------------------------------------------------- tape machine

TapeSaturator::TapeSaturator()
    : Block(typeName,
            {continuous("drive", "Drive", 0.0f, 10.0f, 4.0f),
             choice("speed", "Speed", {"7.5 ips", "15 ips", "30 ips"}, 1),
             continuous("bias", "Bias", -5.0f, 5.0f, 0.0f), continuous("output", "Output", -12.0f, 12.0f, 0.0f, "dB"),
             continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

TapeSaturator::~TapeSaturator() = default;

void TapeSaturator::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false, true);
    oversampling->initProcessing(static_cast<std::size_t>(spec.maxBlockSize));
    latency = static_cast<int>(std::lround(oversampling->getLatencyInSamples()));
    // The whole block goes in before any of it is read back.
    for (auto& d : dryDelay)
        d.prepare(latency + spec.maxBlockSize + 4);
    // Record pre-emphasis lifts the highs before saturation and the
    // playback de-emphasis takes them back down, so the highs distort first
    // (and less of the lows), as on tape.
    for (auto& f : emphasis)
        f.set(Type::HighShelf, sampleRate, 3000.0, 0.7, 6.0);
    for (auto& f : deEmphasis)
        f.set(Type::HighShelf, sampleRate, 3000.0, 0.7, -6.0);
    for (auto* r : {&drive, &output, &mix})
        r->prepare(sampleRate, 0.02);
    lastSpeed = -1;
    reset();
}

void TapeSaturator::reset() noexcept
{
    if (oversampling != nullptr)
        oversampling->reset();
    for (auto& d : dryDelay)
        d.reset();
    for (auto* set : {&bump, &rolloff, &emphasis, &deEmphasis})
        for (auto& f : *set)
            f.reset();
    drive.reset(params().get(Drive));
    output.reset(dsp::dbToGain(params().get(Output)));
    mix.reset(params().get(Mix) * 0.01f);
}

void TapeSaturator::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (oversampling == nullptr)
        return;
    const int chans = std::min(numChannels, 2);
    const int speed = std::clamp(params().getInt(Speed), 0, 2);
    if (speed != lastSpeed)
    {
        lastSpeed = speed;
        // Slower tape: a lower, bigger head bump and an earlier top-end loss.
        static constexpr std::array<double, 3> bumpHz{55.0, 80.0, 115.0};
        static constexpr std::array<double, 3> bumpDb{3.0, 2.2, 1.5};
        static constexpr std::array<double, 3> rolloffHz{11000.0, 16000.0, 21000.0};
        for (auto& f : bump)
            f.set(Type::Peak, sampleRate, bumpHz[static_cast<std::size_t>(speed)], 1.1,
                  bumpDb[static_cast<std::size_t>(speed)]);
        for (auto& f : rolloff)
            f.set(Type::LowPass, sampleRate, std::min(rolloffHz[static_cast<std::size_t>(speed)], sampleRate * 0.45),
                  0.6);
    }
    // Keep the dry signal, to be read back aligned with the oversampler's latency.
    for (int ch = 0; ch < chans; ++ch)
    {
        auto& d = dryDelay[static_cast<std::size_t>(ch)];
        for (int i = 0; i < numSamples; ++i)
            d.push(io[ch][i]);
        emphasis[static_cast<std::size_t>(ch)].process(io[ch], numSamples);
    }

    juce::dsp::AudioBlock<float> block(io, static_cast<std::size_t>(chans), static_cast<std::size_t>(numSamples));
    auto up = oversampling->processSamplesUp(block);
    drive.setTarget(params().get(Drive));
    const float bias = params().get(Bias) * 0.04f;
    const int upN = static_cast<int>(up.getNumSamples());
    for (int i = 0; i < upN; ++i)
    {
        // The drive ramp runs at the base rate: advance it every other sample.
        const float d = (i & 1) == 0 ? drive.next() : drive.value();
        const float k = dsp::dbToGain(1.8f * d);
        const float offset = std::tanh(k * bias);
        for (int ch = 0; ch < chans; ++ch)
        {
            float* p = up.getChannelPointer(static_cast<std::size_t>(ch));
            // Tape's gentle, slightly asymmetric curve; the bias offset is
            // removed so silence stays silent. Level-compensated by 1/k.
            p[i] = (std::tanh(k * (p[i] + bias)) - offset) / k;
        }
    }
    oversampling->processSamplesDown(block);
    for (int ch = 0; ch < chans; ++ch)
    {
        const auto c = static_cast<std::size_t>(ch);
        deEmphasis[c].process(io[ch], numSamples);
        bump[c].process(io[ch], numSamples);
        rolloff[c].process(io[ch], numSamples);
    }
    output.setTarget(dsp::dbToGain(params().get(Output)));
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = output.next(), m = mix.next();
        for (int ch = 0; ch < chans; ++ch)
        {
            const float dry = dryDelay[static_cast<std::size_t>(ch)].readInteger(numSamples - 1 - i + latency);
            io[ch][i] = dry + m * (io[ch][i] * g - dry);
        }
    }
}

// ------------------------------------------------------ stereo enhancer

StereoEnhancer::StereoEnhancer()
    : Block(typeName, {continuous("width", "Width", 0.0f, 200.0f, 130.0f, "%"),
                       continuous("bassMono", "Mono Below", 20.0f, 400.0f, 120.0f, "Hz", 120.0f),
                       continuous("haas", "Haas", 0.0f, 30.0f, 0.0f, "ms"),
                       continuous("output", "Output", -12.0f, 12.0f, 0.0f, "dB")})
{}

void StereoEnhancer::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    haas.prepare(static_cast<int>(0.032 * sampleRate) + 8);
    width.prepare(sampleRate, 0.02);
    haasSamples.prepare(sampleRate, 0.05);
    output.prepare(sampleRate, 0.02);
    lastBass = -1.0f;
    reset();
}

void StereoEnhancer::reset() noexcept
{
    haas.reset();
    sideHighPass.reset();
    width.reset(params().get(Width) * 0.01f);
    haasSamples.reset(static_cast<float>(params().get(Haas) * 0.001 * sampleRate));
    output.reset(dsp::dbToGain(params().get(Output)));
}

void StereoEnhancer::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const float bass = params().get(BassMono);
    if (bass != lastBass)
    {
        lastBass = bass;
        sideFiltered = bass > 20.5f;
        sideHighPass.set(Type::HighPass, sampleRate, bass, 0.707);
    }
    width.setTarget(params().get(Width) * 0.01f);
    haasSamples.setTarget(static_cast<float>(params().get(Haas) * 0.001 * sampleRate));
    output.setTarget(dsp::dbToGain(params().get(Output)));
    for (int i = 0; i < numSamples; ++i)
    {
        float l = io[0][i];
        float r = io[1][i];
        // Haas: the right side a few ms late makes a mono source wide.
        haas.push(r);
        const float h = haasSamples.next();
        if (h > 0.0f || haasSamples.isSmoothing())
            r = haas.read(h);
        float mid = 0.5f * (l + r);
        float side = 0.5f * (l - r);
        if (sideFiltered)
            side = sideHighPass.process(side); // the lows stay in the middle
        side *= width.next();
        const float g = output.next();
        io[0][i] = (mid + side) * g;
        io[1][i] = (mid - side) * g;
    }
}

} // namespace openrig::gear::racks
