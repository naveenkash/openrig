#pragma once

// Pedals that change a guitar's voice: filters, octaves, harmonies, pitch
// bends, an acoustic body, and swells.

#include "dsp/Biquad.h"
#include "dsp/NoteFollower.h"
#include "dsp/PitchShift.h"
#include "dsp/Smooth.h"
#include "engine/Block.h"

#include <array>

namespace openrig::gear {

// A filter that opens or closes with how hard you pick.
class EnvelopeFilterPedal final : public engine::Block
{
public:
    static constexpr const char* typeName = "envfilter";
    enum Param { Sensitivity, Peak, Range, Direction, Shape, Mix };

    EnvelopeFilterPedal();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0;
    std::array<dsp::Svf, 2> filters;
    dsp::EnvelopeFollower envelope;
    dsp::Ramp mix;
};

// Octaves below from a divider that flips on each cycle, and one above
// from a folded wave: the glitchy, single-note kind.
class OctaverPedal final : public engine::Block
{
public:
    static constexpr const char* typeName = "octaver";
    enum Param { Down1, Down2, Up, Dry };

    OctaverPedal();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    struct Voice
    {
        std::array<dsp::OnePole, 2> track;
        // What takes the edges off each octave down: a one-pole into a resonant pair.
        std::array<dsp::OnePole, 2> smooth;
        std::array<dsp::Biquad, 2> round;
        dsp::OnePole upDc;
        dsp::EnvelopeFollower envelope;
        bool high = false;
        int divider = 0; // counts cycles: its bits are the octaves below
        float one = 1.0f, two = 1.0f;
    };
    double sampleRate = 48000.0;
    float edge = 1.0f;
    std::array<Voice, 2> voices;
    std::array<dsp::Ramp, 4> levels;
};

// Bends the pitch between two notes under the foot.
class PitchBendPedal final : public engine::Block
{
public:
    static constexpr const char* typeName = "bend";
    enum Param { Position, Interval, Mix };

    PitchBendPedal();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

    // Semitones at the toe for each Interval choice.
    static float toeSemitones(int interval) noexcept;

private:
    double sampleRate = 48000.0;
    std::array<dsp::PitchShifter, 2> shifters;
    dsp::Ramp position, engaged, mix;
};

// Two harmony voices that stay in a key: each follows the note being
// played and moves by steps of the scale.
class HarmonyPedal final : public engine::Block
{
public:
    static constexpr const char* typeName = "harmony";
    enum Param { Voice1, Voice2, Key, Scale, Level1, Level2, Dry };

    HarmonyPedal();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

    // How far a voice is from a MIDI note, in semitones: `choice` is the
    // Voice knob, `key` 0 = C.
    static int shiftFor(int choice, int midiNote, int key, int scale) noexcept;

private:
    double sampleRate = 48000.0;
    float glide = 1.0f;
    dsp::NoteFollower follower;
    std::array<std::array<dsp::PitchShifter, 2>, 2> shifters; // voice, channel
    std::array<float, 2> semitones{};
    int lastNote = 0;
    std::array<dsp::Ramp, 3> levels;
};

// Makes an electric guitar's pickup sound like a wooden body.
class AcousticPedal final : public engine::Block
{
public:
    static constexpr const char* typeName = "acoustic";
    enum Param { Size, Body, Top, Level };

    AcousticPedal();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    void updateFilters() noexcept;

    static constexpr std::size_t filterCount = 6;
    double sampleRate = 48000.0;
    std::array<std::array<dsp::Biquad, filterCount>, 2> filters;
    std::array<float, 3> lastKnobs{};
    dsp::Ramp level;
};

// Fades each note in, so the pick can't be heard: violin-like swells.
class SwellPedal final : public engine::Block
{
public:
    static constexpr const char* typeName = "swell";
    enum Param { Attack, Sensitivity, Level };

    SwellPedal();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0;
    dsp::EnvelopeFollower fast, slow;
    float rise = 0.0f, gain = 0.0f;
    int wait = 0; // samples before another pick counts
    dsp::Ramp level;
};

} // namespace openrig::gear
