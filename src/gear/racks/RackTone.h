#pragma once

// Racks that colour a finished sound: a console channel's EQ, a saturator
// and a worn cassette.

#include "dsp/Biquad.h"
#include "dsp/DelayLine.h"
#include "dsp/Smooth.h"
#include "engine/Block.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <cstdint>
#include <memory>

namespace openrig::gear::racks {

// A mixing desk's channel: stepped frequencies, broad curves and the
// desk's own warmth.
class ConsoleEq final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.console";
    enum Param { LowCut, LowFreq, LowGain, LowMidFreq, LowMidGain, HighMidFreq, HighMidGain, HighGain, Drive, Output };
    ConsoleEq();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    void updateFilters() noexcept;

    static constexpr std::size_t bands = 5, eqKnobs = 8;
    double sampleRate = 48000.0;
    std::array<std::array<dsp::Biquad, bands>, 2> filters;
    std::array<dsp::OnePole, 2> steeper;
    std::array<bool, bands> active{};
    std::array<float, eqKnobs> lastKnobs{};
    dsp::Ramp drive, output;
};

// Harmonics to taste, from a hint of tube to folded metal.
class Saturator final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.saturator";
    enum Param { Type, Drive, Tilt, Output, Mix };
    Saturator();
    ~Saturator() override;
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return latency; }

private:
    double sampleRate = 48000.0;
    int latency = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    std::array<dsp::DelayLine, 2> dry;
    std::array<dsp::OnePole, 2> dcBlock, tilt;
    dsp::Ramp drive, output, mix;
};

// A cheap cassette deck: narrow, wavering, hissing, and now and then the
// tape lifts off the head.
class CassetteDeck final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.cassette";
    enum Param { Age, Wow, Flutter, Hiss, Dropouts, Mix };
    CassetteDeck();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    float random() noexcept; // -1..1

    double sampleRate = 48000.0, wowPhase = 0.0, flutterPhase = 0.0;
    std::uint32_t seed = 1;
    std::array<dsp::DelayLine, 2> lines;
    std::array<dsp::Biquad, 2> top, bump;
    std::array<dsp::OnePole, 2> low, hissTone;
    float drift = 0.0f, driftTo = 0.0f, contact = 1.0f, contactTo = 1.0f;
    int untilDrift = 0, untilDropout = 0;
    float lastAge = -1.0f;
    dsp::Ramp mix;
};

} // namespace openrig::gear::racks
