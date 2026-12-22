#pragma once

// Racks that borrow from synthesisers: audio-rate modulation, vowels and
// step sequences.

#include "dsp/DelayLine.h"
#include "dsp/Smooth.h"
#include "engine/Block.h"

#include <array>

namespace openrig::gear::racks {

// Amplitude or frequency modulation at audio rates, by a sine, for bells,
// growls and robots.
class AudioModulator final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.modulator";
    enum Param { Type, Frequency, Amount, Follow, Mix };
    AudioModulator();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    static constexpr double fmBaseMs = 3.0;
    double sampleRate = 48000.0, phase = 0.0;
    std::array<dsp::DelayLine, 2> lines;
    dsp::EnvelopeFollower envelope;
    dsp::Ramp amount, mix;
};

// Three resonances shaped like a mouth, moving between two vowels.
class FormantFilter final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.formant";
    enum Param { From, To, Move, Rate, Morph, Sharpness, Mix };
    FormantFilter();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0, phase = 0.0;
    std::array<std::array<dsp::Svf, 3>, 2> formants;
    dsp::EnvelopeFollower envelope;
    dsp::Ramp mix;
};

// A resonant filter that jumps through eight cutoffs in time.
class StepFilter final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.stepfilter";
    static constexpr int steps = 8;
    enum Param { Step1, Resonance = steps, Glide, Sync, Shape, Mix };
    StepFilter();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    void setContext(const engine::ProcessContext& context) noexcept override { transport = context; }

private:
    double sampleRate = 48000.0;
    double position = 0.0; // in steps
    float cutoff = 0.5f;   // where the filter is, 0..1
    engine::ProcessContext transport;
    std::array<dsp::Svf, 2> filters;
    dsp::Ramp mix;
};

} // namespace openrig::gear::racks
