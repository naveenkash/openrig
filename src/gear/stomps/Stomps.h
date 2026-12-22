#pragma once

// The core stomps (F9): gate, compressor, overdrive, 5-band EQ, chorus,
// delay and reverb, plus the volume pedal and wah. All DSP is OpenRig's own.

#include "dsp/Biquad.h"
#include "dsp/DelayLine.h"
#include "dsp/Smooth.h"
#include "engine/Block.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>

namespace openrig::gear {

// Noise gate with hysteresis and hold. All channels share one gain, so the
// stereo image doesn't move.
class NoiseGateBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "gate";
    enum Param { Threshold, Release, Range };

    NoiseGateBlock();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

    float currentGain() const noexcept { return gain; }

private:
    double sampleRate = 48000.0;
    dsp::EnvelopeFollower detector;
    float attackCoef = 1.0f;
    float gain = 1.0f;
    int hold = 0, holdSamples = 0;
    bool open = true;
};

// Feed-forward compressor with a soft knee and automatic make-up gain.
// Sustain sets threshold and ratio together, like a one-knob pedal.
class CompressorBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "compressor";
    enum Param { Sustain, Attack, Level, Blend };

    CompressorBlock();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

    // Static gain-computer curve in dB, for tests and the UI.
    static float gainReductionDb(float inputDb, float sustain) noexcept;
    static float makeupDb(float sustain) noexcept;

private:
    double sampleRate = 48000.0;
    float reductionDb = 0.0f;
    float releaseCoef = 1.0f;
    dsp::Ramp level, blend;
};

// Overdrive: a high-passed drive path into an asymmetric soft clipper,
// summed with the clean signal (the classic mid-hump topology), run at 2x
// oversampling, then a tone control.
class OverdriveBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "overdrive";
    enum Param { Drive, Tone, Level };

    OverdriveBlock();
    ~OverdriveBlock() override;
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return latency; }

private:
    void updateTone(float tone) noexcept;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    double sampleRate = 48000.0;
    int latency = 0;
    std::array<dsp::OnePole, 2> driveHighPass, dcBlock, tone;
    std::array<dsp::Biquad, 2> fizz;
    dsp::Ramp driveGain, level;
    float lastTone = -1.0f;
};

// Five-band graphic EQ with a level control. Bands at 0 dB are skipped, so
// the pedal at its defaults is bit-transparent.
class GraphicEqBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "eq5";
    static constexpr std::array<float, 5> bandHz{80.0f, 250.0f, 800.0f, 2500.0f, 6400.0f};
    static constexpr float bandQ = 1.0f;
    enum Param { Band1, Band2, Band3, Band4, Band5, Level };

    GraphicEqBlock();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0;
    std::array<std::array<dsp::Biquad, 2>, 5> bands;
    std::array<float, 5> lastGain{};
    std::array<bool, 5> active{};
    dsp::Ramp level;
};

// Stereo chorus: one modulated delay read by two taps with LFOs 90° apart.
class ChorusBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "chorus";
    enum Param { Rate, Depth, Mix };

    ChorusBlock();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::MonoToStereo; }
    double tailSeconds() const noexcept override { return 0.03; }

private:
    double sampleRate = 48000.0;
    dsp::DelayLine line;
    double phase = 0.0;
    dsp::Ramp depth, mix;
};

// Echo with tempo sync, feedback tone and ping-pong.
class DelayBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "delay";
    static constexpr double maxSeconds = 4.0;
    enum Param { Time, Sync, Division, Feedback, Mix, Tone, PingPong };

    DelayBlock();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    void setContext(const engine::ProcessContext& context) noexcept override { bpm = context.bpm; }
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::MonoToStereo; }
    double tailSeconds() const noexcept override;

    // Delay time in ms the current settings ask for.
    double targetMs() const noexcept;
    static double beatsFor(int division) noexcept;

private:
    double sampleRate = 48000.0;
    double bpm = 120.0;
    std::array<dsp::DelayLine, 2> lines;
    std::array<dsp::OnePole, 2> tone, lowCut;
    float delaySamples = 0.0f, timeCoef = 1.0f;
    float lastTone = -1.0f;
    dsp::Ramp feedback, mix;
};

// Stereo reverb: input diffusion into an 8-line feedback delay network with
// a Householder matrix, per-line damping and slow modulation.
class ReverbBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "reverb";
    static constexpr int lines = 8;
    enum Param { Size, Decay, Damping, PreDelay, Mix };

    ReverbBlock();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    double tailSeconds() const noexcept override;

private:
    struct Allpass
    {
        dsp::DelayLine line;
        int length = 1;
        float process(float x) noexcept
        {
            constexpr float g = 0.6f;
            const float delayed = line.readInteger(length - 1);
            const float w = x + g * delayed;
            line.push(w);
            return delayed - g * w;
        }
    };

    double sampleRate = 48000.0;
    std::array<dsp::DelayLine, lines> fdn;
    std::array<dsp::OnePole, lines> damping;
    std::array<float, lines> decayGain{};
    std::array<std::array<Allpass, 4>, 2> diffusers;
    std::array<dsp::DelayLine, 2> preDelay;
    dsp::Ramp size, mix, preDelaySamples;
    double lfoPhase = 0.0;
    float lastDamping = -1.0f;
};

// Volume pedal with audio or linear taper. Fully up is bit-transparent.
class VolumePedalBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "volume";
    enum Param { Position, Taper, MinLevel };

    VolumePedalBlock();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

    float targetGain() const noexcept;

private:
    dsp::Ramp gain;
};

// Wah: a resonant state-variable band-pass swept from 450 Hz to 1.6 kHz by
// the pedal, or by the input envelope in Auto mode.
class WahBlock final : public engine::Block
{
public:
    static constexpr const char* typeName = "wah";
    static constexpr double lowHz = 450.0, highHz = 1600.0;
    enum Param { Pedal, Mode, Sensitivity, Resonance, Level };

    WahBlock();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

    static double frequencyFor(float position) noexcept;

private:
    double sampleRate = 48000.0;
    std::array<dsp::Svf, 2> filters;
    dsp::EnvelopeFollower envelope;
    dsp::Ramp position, level;
};

} // namespace openrig::gear
