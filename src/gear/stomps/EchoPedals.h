#pragma once

// Echo pedals with a character of their own, and the spring reverb.

#include "dsp/DelayLine.h"
#include "dsp/Smooth.h"
#include "engine/Block.h"

#include <array>
#include <vector>

namespace openrig::gear {

struct EchoModel
{
    const char* type;
    const char* name;
    const char* description;
    float maxMs, defaultMs;
    float topHz, lowHz; // what each repeat loses
    float grit;         // drive into the echo's own saturation
    float wobbleHz, flutterHz;
    float wobbleMs; // how far the Wobble knob moves the time
    float smear;    // each repeat blurred into the next, 0..1
};
const std::vector<EchoModel>& echoModels();

class EchoPedal final : public engine::Block
{
public:
    enum Param { Time, Sync, Repeats, Mix, Wobble };

    explicit EchoPedal(const EchoModel& model);
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    void setContext(const engine::ProcessContext& context) noexcept override { bpm = context.bpm; }
    double tailSeconds() const noexcept override;

private:
    double targetMs() const noexcept;

    const EchoModel& pedal;
    double sampleRate = 48000.0, bpm = 120.0, slowPhase = 0.0, fastPhase = 0.0;
    struct Channel
    {
        dsp::DelayLine line, blur;
        dsp::OnePole top, low;
    };
    std::array<Channel, 2> channels;
    float delay = 0.0f, glide = 1.0f;
    dsp::Ramp repeats, mix;
};

// A pair of springs: the boing is their highs arriving later than their
// lows, from a long chain of allpass filters round a delay.
class SpringReverbPedal final : public engine::Block
{
public:
    static constexpr const char* typeName = "spring";
    enum Param { Dwell, Decay, Tone, Mix };

    SpringReverbPedal();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::MonoToStereo; }
    double tailSeconds() const noexcept override;

private:
    static constexpr std::size_t stages = 40;
    static constexpr int maxStretch = 24; // at 192 kHz
    struct Spring
    {
        dsp::DelayLine line;
        dsp::OnePole top, low;
        std::array<std::array<float, maxStretch>, stages> memory{};
        int at = 0;
        float fed = 0.0f;
        double lengthMs = 0.0;
    };
    float disperse(Spring& s, float x) noexcept;

    double sampleRate = 48000.0, phase = 0.0;
    int stretch = 6;
    std::array<Spring, 2> springs;
    dsp::Ramp dwell, mix;
    float lastTone = -1.0f;
};

} // namespace openrig::gear
