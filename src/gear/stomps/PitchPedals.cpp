// The octaver, the pitch bend and the harmony pedal.
#include "dsp/Util.h"
#include "gear/stomps/VoicePedals.h"

namespace openrig::gear {

using namespace engine;

// ---------------------------------------------------------------- octaver

OctaverPedal::OctaverPedal()
    : Block(typeName, {continuous("down1", "Oct 1", 0.0f, 10.0f, 7.0f), continuous("down2", "Oct 2", 0.0f, 10.0f, 0.0f),
                       continuous("up", "Up", 0.0f, 10.0f, 0.0f), continuous("dry", "Dry", 0.0f, 10.0f, 7.0f)})
{}

void OctaverPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    edge = dsp::onePoleCoefficient(sampleRate, 0.0004);
    for (auto& v : voices)
    {
        for (auto& f : v.track)
            f.setLowPass(sampleRate, 280.0);
        // From the parts: 3 dB down at 568 Hz for one octave, at 181 for two.
        v.smooth[0].setLowPass(sampleRate, 329.0);
        v.round[0].set(dsp::Biquad::Type::LowPass, sampleRate, 474.0, 2.31);
        v.smooth[1].setLowPass(sampleRate, 154.0);
        v.round[1].set(dsp::Biquad::Type::LowPass, sampleRate, 152.5, 1.58);
        v.upDc.setLowPass(sampleRate, 60.0);
        v.envelope.prepare(sampleRate, 0.002, 0.03);
    }
    for (auto& l : levels)
        l.prepare(sampleRate, 0.02);
    reset();
}

void OctaverPedal::reset() noexcept
{
    for (auto& v : voices)
    {
        for (auto* set : {&v.track, &v.smooth})
            for (auto& f : *set)
                f.reset();
        for (auto& f : v.round)
            f.reset();
        v.upDc.reset();
        v.envelope.reset();
        v.high = false;
        v.divider = 0;
        v.one = v.two = 1.0f;
    }
    for (int k = 0; k < 4; ++k)
        levels[static_cast<std::size_t>(k)].reset(params().get(k) * 0.1f);
}

void OctaverPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    for (int k = 0; k < 4; ++k)
        levels[static_cast<std::size_t>(k)].setTarget(params().get(k) * 0.1f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float down1 = levels[Down1].next(), down2 = levels[Down2].next(), up = levels[Up].next(),
                    dry = levels[Dry].next();
        for (int c = 0; c < std::min(numChannels, 2); ++c)
        {
            auto& v = voices[static_cast<std::size_t>(c)];
            const float x = io[c][i];
            const float low = v.track[1].lowPass(v.track[0].lowPass(x));
            // One flip a cycle: the wave has to swing well past the middle
            // both ways, so overtones and hiss don't count.
            const float threshold = 0.3f * v.envelope.process(low) + 1.0e-5f;
            if (!v.high && low > threshold)
            {
                v.high = true;
                ++v.divider;
            }
            else if (v.high && low < -threshold)
                v.high = false;
            v.one += edge * (((v.divider & 1) != 0 ? 1.0f : -1.0f) - v.one);
            v.two += edge * (((v.divider & 2) != 0 ? 1.0f : -1.0f) - v.two);
            // The signal itself, turned over every cycle; and that turned
            // over again, every other one.
            const float octave = v.round[0].process(v.smooth[0].lowPass(x * v.one));
            const float below =
                0.55f * down1 * octave + 0.9f * down2 * v.round[1].process(v.smooth[1].lowPass(octave * v.two));
            const float above = v.upDc.highPass(std::abs(x));
            io[c][i] = dry * x + 1.8f * below + 1.6f * up * above;
        }
    }
}

// ------------------------------------------------------------- pitch bend

float PitchBendPedal::toeSemitones(int interval) noexcept
{
    static constexpr std::array<float, 10> toes{24.0f, 12.0f, 7.0f, 5.0f, 2.0f, -2.0f, -5.0f, -7.0f, -12.0f, -24.0f};
    return toes[static_cast<std::size_t>(std::clamp(interval, 0, 9))];
}

PitchBendPedal::PitchBendPedal()
    : Block(typeName, {continuous("position", "Pedal", 0.0f, 100.0f, 0.0f, "%"),
                       choice("interval", "Toe",
                              {"2 Oct up", "1 Oct up", "5th up", "4th up", "Tone up", "Tone down", "4th down",
                               "5th down", "1 Oct down", "2 Oct down"},
                              1),
                       continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{}

void PitchBendPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    for (auto& s : shifters)
        s.prepare(sampleRate, 35.0);
    position.prepare(sampleRate, 0.02);
    engaged.prepare(sampleRate, 0.01);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void PitchBendPedal::reset() noexcept
{
    for (auto& s : shifters)
        s.reset();
    position.reset(params().get(Position) * 0.01f);
    engaged.reset(params().get(Position) > 0.0f ? 1.0f : 0.0f);
    mix.reset(params().get(Mix) * 0.01f);
}

void PitchBendPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const float toe = toeSemitones(params().getInt(Interval));
    position.setTarget(params().get(Position) * 0.01f);
    // With the heel down the guitar itself plays: a shifter standing still
    // would only hollow it out.
    engaged.setTarget(params().get(Position) > 0.0f ? 1.0f : 0.0f);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float ratio = dsp::PitchShifter::ratioFor(toe * position.next());
        const float wet = engaged.next() * mix.next();
        for (int c = 0; c < std::min(numChannels, 2); ++c)
        {
            auto& s = shifters[static_cast<std::size_t>(c)];
            s.setRatio(ratio);
            const float x = io[c][i];
            io[c][i] = x + wet * (s.process(x) - x);
        }
    }
}

// ---------------------------------------------------------------- harmony

namespace {
const std::vector<std::string> harmonyVoices{"Off",    "Oct down", "6th down", "5th down", "4th down", "3rd down",
                                             "3rd up", "4th up",   "5th up",   "6th up",   "Oct up"};
constexpr std::array<int, 11> harmonySteps{0, -7, -5, -4, -3, -2, 2, 3, 4, 5, 7}; // scale steps for each

constexpr std::array<std::array<int, 7>, 5> scales{
    {{0, 2, 4, 5, 7, 9, 11},   // major
     {0, 2, 3, 5, 7, 8, 10},   // minor
     {0, 2, 3, 5, 7, 8, 11},   // harmonic minor
     {0, 2, 3, 5, 7, 9, 10},   // dorian
     {0, 2, 4, 5, 7, 9, 10}}}; // mixolydian
} // namespace

int HarmonyPedal::shiftFor(int choice, int midiNote, int key, int scale) noexcept
{
    const int steps = harmonySteps[static_cast<std::size_t>(std::clamp(choice, 0, 10))];
    const auto& notes = scales[static_cast<std::size_t>(std::clamp(scale, 0, 4))];
    const int above = ((midiNote - key) % 12 + 12) % 12;
    // A note outside the scale counts as the scale's note below it.
    int degree = 0;
    for (int i = 0; i < 7; ++i)
        if (notes[static_cast<std::size_t>(i)] <= above)
            degree = i;
    const int to = degree + steps;
    const int octave = (to + 14) / 7 - 2;
    return notes[static_cast<std::size_t>(to - 7 * octave)] + 12 * octave - notes[static_cast<std::size_t>(degree)];
}

HarmonyPedal::HarmonyPedal()
    : Block(typeName, {choice("voice1", "Voice 1", harmonyVoices, 6), choice("voice2", "Voice 2", harmonyVoices, 0),
                       choice("key", "Key", {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"}, 0),
                       choice("scale", "Scale", {"Major", "Minor", "Harmonic Minor", "Dorian", "Mixolydian"}, 0),
                       continuous("level1", "Level 1", 0.0f, 100.0f, 70.0f, "%"),
                       continuous("level2", "Level 2", 0.0f, 100.0f, 70.0f, "%"),
                       continuous("dry", "Dry", 0.0f, 100.0f, 100.0f, "%")})
{}

void HarmonyPedal::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    glide = dsp::onePoleCoefficient(sampleRate, 0.006);
    follower.prepare(sampleRate);
    for (auto& voice : shifters)
        for (auto& s : voice)
            s.prepare(sampleRate, 35.0);
    for (auto& l : levels)
        l.prepare(sampleRate, 0.02);
    reset();
}

void HarmonyPedal::reset() noexcept
{
    follower.reset();
    for (auto& voice : shifters)
        for (auto& s : voice)
            s.reset();
    semitones.fill(0.0f);
    lastNote = 0;
    for (int k = 0; k < 3; ++k)
        levels[static_cast<std::size_t>(k)].reset(
            k < 2 && params().getInt(k) == 0 ? 0.0f : params().get(Level1 + k) * 0.01f);
}

void HarmonyPedal::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const int key = params().getInt(Key), scale = params().getInt(Scale);
    const std::array<int, 2> choices{params().getInt(Voice1), params().getInt(Voice2)};
    for (int k = 0; k < 3; ++k)
        levels[static_cast<std::size_t>(k)].setTarget(
            k < 2 && choices[static_cast<std::size_t>(k)] == 0 ? 0.0f : params().get(Level1 + k) * 0.01f);
    const int chans = std::min(numChannels, 2);
    for (int i = 0; i < numSamples; ++i)
    {
        const float heard = follower.process(chans > 1 ? 0.5f * (io[0][i] + io[1][i]) : io[0][i]);
        // A new note has to be clearly nearer than the last one, so a bend
        // or a wide vibrato doesn't flicker between two harmonies.
        if (heard > 0.0f && std::abs(heard - static_cast<float>(lastNote)) > 0.6f)
            lastNote = static_cast<int>(std::lround(heard));
        const float l1 = levels[0].next(), l2 = levels[1].next(), dry = levels[2].next();
        for (std::size_t v = 0; v < 2; ++v)
        {
            const float target = lastNote > 0 ? static_cast<float>(shiftFor(choices[v], lastNote, key, scale)) : 0.0f;
            semitones[v] += glide * (target - semitones[v]);
            const float ratio = dsp::PitchShifter::ratioFor(semitones[v]);
            for (auto& s : shifters[v])
                s.setRatio(ratio);
        }
        for (int c = 0; c < chans; ++c)
        {
            const auto ch = static_cast<std::size_t>(c);
            const float x = io[c][i];
            io[c][i] = dry * x + l1 * shifters[0][ch].process(x) + l2 * shifters[1][ch].process(x);
        }
    }
}

} // namespace openrig::gear
