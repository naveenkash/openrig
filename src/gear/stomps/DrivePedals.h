#pragma once

// Boosts, distortions and fuzzes: one circuit, described by a table.

#include "dsp/Biquad.h"
#include "dsp/Smooth.h"
#include "engine/Block.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>
#include <string_view>
#include <vector>

namespace openrig::gear {

// How a pedal's clipping stage bends the wave.
enum class Clip {
    Soft,   // rounded and even on both sides
    Hard,   // flat-topped, like diodes to ground
    Uneven, // one side squashed earlier: the asymmetry of an old transistor
    Gated,  // a starved circuit: quiet parts drop out and notes splutter
    Octave  // folded over, so the note an octave up comes through
};

// A tone circuit's fixed peak after the clipping; 0 dB = none.
struct DrivePeak
{
    float hz = 1000.0f, db = 0.0f, q = 0.7f;
};

// The circuit traits of one drive pedal. SOURCES.md has the circuits, and
// which numbers are estimates.
struct DriveModel
{
    const char* type;
    const char* name;
    const char* description;
    Clip clip;
    float highPassHz;           // lows held back before the clipping, once Drive is up full
    float midHz, midDb;         // a push into the clipping
    float gainMinDb, gainMaxDb; // the Drive knob's range
    float secondStageDb;        // gain into a second clipper; 0 = one stage
    float headroom;             // the level it clips at
    float clean;                // unclipped signal mixed under the drive
    float scoopHz, scoopDb;     // a dip or lift after the clipping
    float fizzHz;               // the top end's limit
    float bodyHz;               // where the Body knob works
    float outputDb;             // trim that keeps the default near unity
    // Most pedals don't cut the lows, they only amplify them less: this much
    // of them (0..1 of the gain) comes through, and in some the cut starts
    // as low as this and rises with Drive. 0 = it stays put.
    float lowsKept = 0.0f;
    float highPassAtZeroHz = 0.0f;
    float darkHz = 20000.0f; // the top end's limit before the clipping
    float thinHz = 0.0f;     // lows cut after it
    DrivePeak low{}, high{};
    float midQ = 0.7f;
    float cleanMinDb = 0.0f, cleanMaxDb = 0.0f; // how the clean signal moves with Drive off and full; 0 at noon
};

const std::vector<DriveModel>& driveModels();

// Whether a gear type is one of these, or the Overdrive: they share Drive, Tone and Level.
bool isDrivePedal(std::string_view type);

// The clipping stages run at 4x oversampling.
class DrivePedal final : public engine::Block
{
public:
    enum Param { Drive, Tone, Body, Level };

    explicit DrivePedal(const DriveModel& model);
    ~DrivePedal() override;
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return latency; }

private:
    void updateFilters() noexcept;
    void clipSamples(float* d, int n, std::size_t ch, dsp::Ramp& gain, dsp::Ramp& clean) noexcept;
    float driveGain() const noexcept;
    float levelGain() const noexcept;
    float cleanGain() const noexcept;

    const DriveModel& pedal;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    double sampleRate = 48000.0;
    int latency = 0;

    struct Channel
    {
        dsp::OnePole highPass, dark, between, tone, dcBlock;
        dsp::Biquad push, scoop, low, high, body, fizz;
    };
    std::array<Channel, 2> channels;
    dsp::Ramp gainRamp, cleanRamp, level;
    float lastTone = -1.0f, lastBody = -1.0f, lastDrive = -1.0f;
};

} // namespace openrig::gear
