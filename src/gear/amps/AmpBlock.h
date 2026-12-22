#pragma once

#include "dsp/Biquad.h"
#include "dsp/Smooth.h"
#include "dsp/ToneStack.h"
#include "engine/Block.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>

namespace openrig::gear {

// Tone controls that aren't the classic passive stack: a shelf at each end
// and a peak between, each up or down by so many dB from noon.
struct ToneEq
{
    float lowHz, lowDb, midHz, midDb, highHz, highDb;
    float midCentreDb = 0.0f; // where Middle sits at noon
};

// One gain stage of a preamp.
struct PreampStage
{
    float gainDb = 0.0f;
    float bias = 0.0f;       // operating point: sets asymmetry; well below 0 is a "cold" stage
    float couplingHz = 0.0f; // high-pass after it
    float darkHz = 20000.0f; // low-pass after it
    // Lows it amplifies less, below this: a small cathode capacitor, or a
    // bright capacitor across the resistor that feeds it.
    float shelfHz = 1000.0f, shelfDb = 0.0f;
    bool hard = false; // transistors or diodes: clips hard and evenly
};

// The circuit traits of one of OpenRig's amps.
struct AmpModel
{
    static constexpr std::size_t maxStages = 4;

    const char* type;
    const char* name;
    const char* group;
    const char* description;
    const char* defaultCab;

    float gainMinDb, gainMaxDb; // gain knob range before the first stage
    float inputHighPassHz;      // tightens the lows into the preamp
    float brightDb;             // bright switch boost (0 = the amp has no bright switch)
    int stages;                 // preamp stages after the gain knob, 1..maxStages
    std::array<PreampStage, maxStages> preamp;
    int stackAfter;                     // how many of them the tone controls follow; 0 = they come before the gain knob
    dsp::ToneStack::Components stack{}; // the tone controls, unless there's an eq
    const ToneEq* eq = nullptr;
    float powerGainDb; // drive into the power stage at master 10
    float sag;         // supply sag, 0..1
    float presenceHz, depthHz;
    bool singleEnded = false; // one power tube: it clips unevenly
    float outputDb;           // level trim so every amp sits at a similar level

    bool hasBright() const noexcept { return brightDb > 0.0f; }
};

const std::vector<AmpModel>& ampModels(); // all of them, in browser order
const std::vector<AmpModel>& cleanAmps();
const std::vector<AmpModel>& crunchAmps();
const std::vector<AmpModel>& leadAmps();
const std::vector<AmpModel>& bassAmps();

// A parametric amp: input filter and bright switch, 1-4 preamp stages (tubes, or
// hard, even transistors), the tone controls wherever the circuit has them,
// presence/depth, and a power stage with sag. The non-linear part runs at 4x
// oversampling.
class AmpBlock final : public engine::Block
{
public:
    enum Param { Gain, Bass, Middle, Treble, Presence, Depth, Master, Bright }; // Bright last: not every amp has it

    explicit AmpBlock(const AmpModel& model);
    ~AmpBlock() override;

    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return latency; }
    void describe(nlohmann::json& j) const override;

    const AmpModel& model() const noexcept { return amp; }

    static constexpr int oversamplingFactor = 4;

private:
    void updateFilters() noexcept;

    const AmpModel& amp;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    double sampleRate = 48000.0, osRate = 192000.0;
    int latency = 0;

    struct Channel
    {
        dsp::OnePole inputHighPass;
        dsp::Biquad bright;
        std::array<dsp::OnePole, AmpModel::maxStages> shelf, coupling, dark;
        dsp::ToneStack stack;
        std::array<dsp::Biquad, 3> eq;
        dsp::Biquad presence, depth;
        dsp::OnePole outputDc;
        dsp::EnvelopeFollower sagEnvelope;
    };
    std::array<Channel, 2> channels;
    std::array<float, AmpModel::maxStages> stageGain{}, shelfCut{}, stageOffset{};
    dsp::Ramp preGain, powerGain, outputGain;
    float stackRecovery = 1.0f;
    std::array<float, 8> lastKnobs{};
};

} // namespace openrig::gear
