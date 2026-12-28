#pragma once

#include "dsp/Biquad.h"
#include "dsp/Smooth.h"
#include "dsp/ToneStack.h"
#include "dsp/Util.h"
#include "engine/Block.h"
#include "gear/amps/AmpSideChannels.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>
#include <numbers>
#include <vector>

namespace openrig::gear {

class SpringReverbPedal;

// Tone controls that aren't the classic passive stack: a shelf at each end
// and a peak between, each up or down by so many dB from noon.
struct ToneEq
{
    float lowHz, lowDb, midHz, midDb, highHz, highDb;
    float midCentreDb = 0.0f; // where Middle sits at noon
};

// A Cut knob: a capacitor and a pot in series between the two halves of the signal on its way to the
// power tubes. The more of the pot is turned out, the more treble the capacitor takes.
struct ToneCut
{
    double potOhms, acrossOhms; // the pot, and the resistor soldered across it
    double farads;
    double sourceOhms; // what the network hangs on: both plate loads beside both grid leaks
};

// A switch before the volume knob that lifts the lows and dips the mids.
struct LowSwitch
{
    float liftDb, liftHz;
    float dipDb, dipHz;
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
    float brightFarads = 0.0f;  // or the capacitor across its volume pot, where the drawing has one
    int stages;                 // preamp stages after the gain knob, 1..maxStages
    std::array<PreampStage, maxStages> preamp;
    int stackAfter;                     // how many of them the tone controls follow; 0 = they come before the gain knob
    dsp::ToneStack::Components stack{}; // the tone controls, unless there's an eq
    const ToneEq* eq = nullptr;
    const LowSwitch* lowSwitch = nullptr;           // for a panel with `lowboost`
    const ToneCut* cut = nullptr;                   // for a panel with Cut
    const SecondInput* secondInput = nullptr;       // for a panel with `volume2`: it joins before the tubes
    const SecondChannel* secondChannel = nullptr;   // for a panel with `volume2`: it joins after them
    const VibratoChannel* vibratoChannel = nullptr; // for a panel with `volume3`, `vibspeed`, `vibmode`, `vibrato`
    std::array<float, 3> midSwitchHz{};             // for a panel with a switch that moves Middle (`midfrequency`)
    float powerGainDb; // drive into the power stage: at Master 10, or always on an amp with no Master
    float sag;         // supply sag, 0..1
    float presenceHz, depthHz;
    bool singleEnded = false; // one power tube: it clips unevenly
    float outputDb;           // level trim so every amp sits at a similar level

    // The panel, left to right: the knobs this amp has, each with its printed name where that isn't
    // ours ("gain=Volume treble bass", an underscore for a space). A knob it lacks stays where its
    // circuit has it. Bright is shown only by an amp whose circuit has the capacitor; where the
    // circuit has it and the panel has no switch, it is always in.
    const char* panel = "gain bass middle treble presence depth master bright";
    int reverbInto = -1;                      // the stage its spring tank returns into, for a panel with Reverb
    float slowestHz = 0.0f, fastestHz = 0.0f; // its tremolo's range, for a panel with Speed and Intensity

    bool hasBright() const noexcept { return brightDb > 0.0f || brightFarads > 0.0f; }
};

// The volume pot of every amp here whose drawing has a capacitor across it.
inline constexpr double volumePotOhms = 1.0e6;

// An amp's bright circuit with its volume at `turned`, 0..1. Switched off, or no such circuit: flat.
inline void setBright(dsp::Biquad& filter, const AmpModel& amp, bool on, float turned, double sampleRate) noexcept
{
    const float shelfDb = amp.brightDb * (1.0f - 0.8f * turned); // it matters less as the pot opens up
    // The share of the signal the pot passes. A capacitor across its upper part lets the highs by whole.
    const double passed = dsp::dbToGain((turned - 1.0f) * (amp.gainMaxDb - amp.gainMinDb));
    if (on && amp.brightFarads > 0.0f && passed < 0.999)
    {
        const double zeroHz = 1.0 / (2.0 * std::numbers::pi * (1.0 - passed) * volumePotOhms * amp.brightFarads);
        filter.setStep(sampleRate, zeroHz, zeroHz / passed);
    }
    else if (on && amp.brightFarads == 0.0f && shelfDb > 0.05f)
        filter.set(dsp::Biquad::Type::HighShelf, sampleRate, brightHz, brightQ, shelfDb);
    else
        filter.setBypass();
}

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
    // Every knob an amp can have. Which ones it has, and in what order, is its model's.
    enum Param {
        Gain,
        Bass,
        Middle,
        Treble,
        Presence,
        Depth,
        Master,
        Bright,
        Reverb,
        Speed,
        Intensity,
        Cut,
        MidFrequency,
        LowBoost,
        Volume2,
        Volume3,
        VibSpeed,
        VibMode,
        Vibrato,
        Treble2,
        Bass2,
        Middle2,
        Bright2,
        Input,
        numParams
    };

    explicit AmpBlock(const AmpModel& model);
    ~AmpBlock() override;

    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return latency; }
    double tailSeconds() const noexcept override;
    void describe(nlohmann::json& j) const override;

    const AmpModel& model() const noexcept { return amp; }

    static constexpr int oversamplingFactor = 4;

private:
    struct Channel;
    void updateFilters() noexcept;
    void setLowSwitch(Channel& ch) noexcept;
    // A knob's position, 0..1, or `without` on an amp that hasn't got it.
    float knob(Param p, float without = 0.0f) const noexcept;
    void springs(const float* dry, int numSamples) noexcept;
    // The input stage, at the base rate: input high-pass, volume knobs, bright capacitor.
    void inputs(float* const* io, int numChannels, int numSamples) noexcept;
    // The other channels, from the guitar as it came in, brought up to the tubes' rate.
    void otherChannels(float* const* io, int numChannels, int numSamples) noexcept;
    float sideVolume(Param p) const noexcept;
    float plugged(bool normalChannel) const noexcept;
    void tubes(Channel& ch, float* d, const float* joining, int n, bool last) noexcept;

    const AmpModel& amp;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling, sideOversampling;
    std::unique_ptr<SideChannels> side;
    std::array<const float*, 2> joining{};
    double sampleRate = 48000.0, osRate = 192000.0;
    int latency = 0;

    struct Channel
    {
        dsp::OnePole inputHighPass;
        dsp::Biquad bright;
        std::array<dsp::Biquad, 3> second;
        std::array<dsp::Biquad, 2> lowSwitch;
        std::array<dsp::OnePole, AmpModel::maxStages> shelf, coupling, dark;
        dsp::ToneStack stack;
        std::array<dsp::Biquad, 3> eq;
        dsp::Biquad presence, depth;
        dsp::OnePole cut;
        dsp::OnePole outputDc;
        dsp::EnvelopeFollower sagEnvelope;
    };
    std::array<Channel, 2> channels;
    std::array<float, AmpModel::maxStages> stageGain{}, shelfCut{}, stageOffset{};
    dsp::Ramp preGain, secondGain, powerGain, outputGain, reverbGain, swayDepth;
    float stackRecovery = 1.0f, pastCut = 1.0f; // how much of the treble gets past Cut
    std::array<int, numParams> at{};
    std::array<float, numParams> lastKnobs{};

    // The tank is fed at the base rate and heard a sample late, so its return
    // can be drawn between two samples at the tubes' rate.
    std::unique_ptr<SpringReverbPedal> tank;
    std::vector<float> wet, wetRight;
    float wetBefore = 0.0f;
    // The tremolo's oscillator: a point going round a circle.
    float swayCos = 1.0f, swaySin = 0.0f, swayStepCos = 1.0f, swayStepSin = 0.0f;
};

} // namespace openrig::gear
