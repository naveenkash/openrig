#pragma once

// The other input channels of an amp that has more than one. The guitar is in all of them at once, as
// with a lead looped from one input to the next, and each has its own volume. They are plain enough
// to run at the base rate; what they make joins the main channel where the real ones meet, on the
// way into the power stage.

#include "dsp/Biquad.h"
#include "dsp/Smooth.h"
#include "dsp/ToneStack.h"

#include <array>
#include <vector>

namespace openrig::gear {

// Where a bright capacitor lifts the treble from.
inline constexpr double brightHz = 1200.0, brightQ = 0.6;

// A second input channel that meets the first one before the tubes they share, so both overdrive
// together: what it is against the first, both volumes at noon, as two shelves. `keepsBright` where
// the first channel's brightness isn't a capacitor on its own volume knob but is in these figures.
struct SecondInput
{
    float levelDb;
    float lowHz, lowDb;
    float highHz, highDb;
    bool keepsBright = false;
};

// A channel that joins the main one on the way into the power stage: a volume knob, and its own
// tone controls and bright capacitor if it has them.
struct SecondChannel
{
    float levelDb;                                     // against the main channel with every knob alike, at 1 kHz
    const dsp::ToneStack::Components* stack = nullptr; // its tone controls
    float darkHz = 0.0f; // the low-pass after each of its two tubes, as the main channel's have
};

// One of a vibrato unit's two networks. A tube sends the note out twice, right way up and upside
// down; the first goes through a resistor and capacitor side by side, the second through a capacitor
// and resistor end to end, and they meet at a resistor and capacitor to ground. How far the note is
// turned then depends on its pitch.
struct PhaseNetwork
{
    double straightOhms, straightFarads;
    double crossFarads, crossOhms;
    double groundOhms, groundFarads;
};

// A channel that goes through a vibrato unit: two such networks that turn the note by different
// amounts, and a pair of tubes an oscillator rocks between them, so the pitch sways. With one
// network shorted out, only the loudness does.
struct VibratoChannel
{
    float levelDb; // against the main channel with both knobs alike, at 1 kHz, the oscillator stopped
    PhaseNetwork first, second;
    std::array<float, 3> speedHz;  // the speed switch's three positions
    float swing;                   // how far the oscillator rocks the pair, 0..1
    float liftHz, liftDb;          // the treble lift after the pair
    std::array<float, 3> lowCutHz; // the capacitors that follow, as three corners
};

class SideChannels
{
public:
    struct Settings
    {
        float second = 0.0f, vibrato = 0.0f; // each channel's volume, as a gain
        int speed = 1;
        bool tremolo = false;                           // the loudness sways, not the pitch
        bool running = false;                           // the foot switch
        double bass = 0.25, middle = 0.5, treble = 0.5; // the second channel's tone controls, 0..1
        float brightTurned = -1.0f;                     // its volume, if its bright switch is on
        dsp::Biquad bright;                             // and what the switch does there
    };

    // What feeds and loads the second channel's tone controls, and where their pots stand at noon.
    struct StackFeed
    {
        double sourceOhms = 0.0, loadOhms = 0.0, bassAtNoon = 0.25, middleAtNoon = 0.5, trebleAtNoon = 0.5;
    };

    SideChannels(const SecondChannel* second, const VibratoChannel* vibrato);
    void prepare(double sampleRate, int maxBlockSize, const StackFeed& feed);
    void reset() noexcept;
    void set(const Settings& now) noexcept;
    // From the guitar as it came in; what the channels make is then in heard().
    void process(const float* const* in, int numChannels, int numSamples) noexcept;
    float* const* heard() noexcept { return pointers.data(); }

private:
    // A network as a filter: two poles and two zeros.
    struct TwoPole
    {
        void set(const PhaseNetwork& parts, double sampleRate) noexcept;
        double process(double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0, z1 = 0.0, z2 = 0.0;
    };
    struct Voice
    {
        TwoPole first, second;
        dsp::OnePole lift;
        std::array<dsp::OnePole, 3> lowCut;
        dsp::ToneStack stack;
        dsp::Biquad bright;
        std::array<TwoPole, 2> dark;
    };
    void setTone(const Settings& now) noexcept;
    float throughVibrato(Voice& v, float x, float rock, float both) noexcept;

    const SecondChannel* plain;
    const VibratoChannel* unit;
    double sampleRate = 48000.0, phase = 0.0, step = 0.0;
    double bass = -1.0, middle = -1.0, treble = -1.0; // as last set
    float brightTurned = -2.0f, stackRecovery = 1.0f;
    dsp::ToneStack::Components stack{};
    std::array<Voice, 2> voices;
    dsp::Ramp secondGain, vibratoGain, swing, both;
    std::array<std::vector<float>, 2> made;
    std::array<float*, 2> pointers{};
};

} // namespace openrig::gear
