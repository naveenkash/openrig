#include "dsp/Util.h"
#include "gear/racks/Racks.h"

#include <cmath>
#include <numbers>

namespace openrig::gear::racks {

using engine::choice;
using engine::continuous;
using engine::PrepareSpec;
using engine::toggle;

namespace {
constexpr double twoPi = 2.0 * std::numbers::pi;

// The coefficient of a one-pole smoother that covers 63% of a step in `seconds`.
float onePole(double sampleRate, double seconds) noexcept { return dsp::onePoleCoefficient(sampleRate, seconds); }
} // namespace

// ----------------------------------------------------------- bit crusher

BitCrusher::BitCrusher()
    : Block(typeName, {continuous("rate", "Sample Rate", 500.0f, 48000.0f, 12000.0f, "Hz", 6000.0f),
                       continuous("bits", "Bits", 2.0f, 16.0f, 12.0f, "bit"),
                       continuous("smooth", "Smooth", 0.0f, 100.0f, 0.0f, "%"),
                       continuous("mix", "Mix", 0.0f, 100.0f, 100.0f, "%")})
{
}

void BitCrusher::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    mix.prepare(sampleRate, 0.02);
    reset();
}

void BitCrusher::reset() noexcept
{
    phase = 1.0; // take a sample straight away
    held.fill(0.0f);
    smoothed.fill(0.0f);
    mix.reset(params().get(Mix) * 0.01f);
}

void BitCrusher::process(float* const* io, int numChannels, int numSamples) noexcept
{
    // A new sample is taken `rate` times a second and held in between. At or
    // above the rate the rig runs at, every sample is new.
    const double rate = std::min<double>(params().get(Rate), sampleRate);
    const double increment = rate / sampleRate;
    // Half the number of steps: the signal runs from -1 to 1.
    const float steps = std::exp2(params().get(Bits) - 1.0f);
    // Smooth rounds the stairs off with a low-pass at half the new rate.
    const float smooth = params().get(Smooth) * 0.01f;
    const float coef = static_cast<float>(1.0 - std::exp(-twoPi * 0.5 * rate / sampleRate));
    mix.setTarget(params().get(Mix) * 0.01f);
    const int chans = std::min(numChannels, 2);
    for (int i = 0; i < numSamples; ++i)
    {
        phase += increment;
        const bool take = phase >= 1.0;
        if (take)
            phase -= std::floor(phase);
        const float m = mix.next();
        for (int ch = 0; ch < chans; ++ch)
        {
            const auto c = static_cast<std::size_t>(ch);
            const float in = io[ch][i];
            if (take)
                held[c] = std::round(std::clamp(in, -1.0f, 1.0f) * steps) / steps;
            smoothed[c] += coef * (held[c] - smoothed[c]);
            const float wet = held[c] + smooth * (smoothed[c] - held[c]);
            // Not "in + m * (wet - in)": at full mix that is only nearly the held value, and changes with every sample.
            io[ch][i] = m * wet + (1.0f - m) * in;
        }
    }
}

// ------------------------------------------------------ transient shaper

TransientShaper::TransientShaper()
    : Block(typeName, {continuous("attack", "Attack", -100.0f, 100.0f, 0.0f, "%"),
                       continuous("sustain", "Sustain", -100.0f, 100.0f, 0.0f, "%"),
                       continuous("output", "Output", -12.0f, 12.0f, 0.0f, "dB")})
{
}

void TransientShaper::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    // The level of the note is followed (up at once, down over 100 ms), and a
    // second follower takes 20 ms to catch the first one up: while it is
    // behind, a note is starting. For the tail the pair is one that falls
    // with the note and one that falls much later: while they differ, a note
    // is dying away. There is no look-ahead, so no latency: an edge sharper
    // than about a millisecond is through before the gain has moved.
    fastDown = onePole(sampleRate, 0.1);
    slowUp = onePole(sampleRate, 0.02);
    bodyDown = onePole(sampleRate, 0.06);
    tailDown = onePole(sampleRate, 0.6);
    gainCoef = onePole(sampleRate, 0.0004);
    output.prepare(sampleRate, 0.02);
    reset();
}

void TransientShaper::reset() noexcept
{
    fast = slow = body = tail = 0.0f;
    gainDb = 0.0f;
    output.reset(dsp::dbToGain(params().get(Output)));
}

void TransientShaper::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const float attack = params().get(Attack) * 0.01f, sustain = params().get(Sustain) * 0.01f;
    output.setTarget(dsp::dbToGain(params().get(Output)));
    const int chans = std::min(numChannels, 2);
    constexpr float floor = 1.0e-5f; // -100 dB: below it nothing is a note
    for (int i = 0; i < numSamples; ++i)
    {
        float level = 0.0f;
        for (int ch = 0; ch < chans; ++ch)
            level = std::max(level, std::abs(io[ch][i]));
        fast = level > fast ? level : fast + fastDown * (level - fast);
        slow = fast > slow ? slow + slowUp * (fast - slow) : fast;
        body = level > body ? level : body + bodyDown * (level - body);
        tail = level > tail ? level : tail + tailDown * (level - tail);
        // How far apart each pair is, in dB, up to the range of the control.
        // A held note keeps each pair a little apart (the followers sag
        // between one peak of the wave and the next): that much is ignored.
        const float starting = std::clamp(dsp::gainToDb((fast + floor) / (slow + floor)) - 1.0f, 0.0f, rangeDb);
        const float dying = std::clamp(dsp::gainToDb((tail + floor) / (body + floor)) - 1.5f, 0.0f, rangeDb);
        const float wanted = attack * starting + sustain * dying;
        gainDb += gainCoef * (wanted - gainDb);
        const float out = output.next();
        // With both controls at zero the gain is exactly 0 dB, so exactly 1.
        const float g = (attack == 0.0f && sustain == 0.0f ? 1.0f : std::pow(10.0f, gainDb * 0.05f)) * out;
        for (int ch = 0; ch < chans; ++ch)
            io[ch][i] *= g;
    }
}

// ----------------------------------------------------------- rhythm gate

RhythmGate::RhythmGate()
    : Block(typeName, {continuous("rate", "Rate", 0.5f, 30.0f, 8.0f, "Hz", 6.0f),
                       choice("sync", "Sync", {"Free", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"}, 4),
                       continuous("gate", "Gate", 5.0f, 95.0f, 50.0f, "%"),
                       continuous("shape", "Soften", 0.0f, 100.0f, 10.0f, "%"),
                       continuous("depth", "Depth", 0.0f, 100.0f, 100.0f, "%")})
{
}

void RhythmGate::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    depth.prepare(sampleRate, 0.02);
    reset();
}

void RhythmGate::reset() noexcept
{
    phase = 0.0;
    level = 1.0f;
    depth.reset(params().get(Depth) * 0.01f);
}

void RhythmGate::process(float* const* io, int numChannels, int numSamples) noexcept
{
    // Beats per step for each sync choice.
    static constexpr std::array<double, 7> beats{0.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125};
    const int sync = std::clamp(params().getInt(Sync), 0, 6);
    const double hz = sync == 0 ? params().get(Rate) : std::max(1.0, bpm) / 60.0 / beats[static_cast<std::size_t>(sync)];
    const double increment = hz / sampleRate;
    const double open = params().get(Gate) * 0.01;
    // Each edge takes up to a quarter of a step. Never less than a
    // millisecond, so an edge is not a click.
    const double edgeSeconds = std::max(0.001, params().get(Shape) * 0.01 * 0.25 / hz);
    const float coef = onePole(sampleRate, edgeSeconds / 3.0);
    depth.setTarget(params().get(Depth) * 0.01f);
    const int chans = std::min(numChannels, 2);
    for (int i = 0; i < numSamples; ++i)
    {
        level += coef * ((phase < open ? 1.0f : 0.0f) - level);
        phase += increment;
        if (phase >= 1.0)
            phase -= std::floor(phase);
        const float d = depth.next();
        const float g = 1.0f - d * (1.0f - level);
        for (int ch = 0; ch < chans; ++ch)
            io[ch][i] *= g;
    }
}

// ----------------------------------------------------------- noise floor

float NoiseFloor::Voice::next(int colour, float coef) noexcept
{
    // xorshift: a new number without touching anything shared.
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    const float white = static_cast<float>(seed) * (2.0f / 4294967296.0f) - 1.0f;
    if (colour == 0)
        return white;
    if (colour == 1)
    {
        // Three one-poles whose sum falls about 3 dB an octave (pink).
        pink[0] = 0.99765f * pink[0] + white * 0.0990460f;
        pink[1] = 0.96300f * pink[1] + white * 0.2965164f;
        pink[2] = 0.57000f * pink[2] + white * 1.0526913f;
        return pink[0] + pink[1] + pink[2] + white * 0.1848f;
    }
    dark += coef * (white - dark); // 6 dB an octave above 1 kHz
    return dark;
}

NoiseFloor::NoiseFloor()
    : Block(typeName, {toggle("hissOn", "Hiss", true), continuous("hiss", "Hiss Level", -90.0f, -30.0f, -60.0f, "dB"),
                       choice("colour", "Colour", {"White", "Pink", "Dark"}, 1), toggle("humOn", "Hum", false),
                       continuous("hum", "Hum Level", -90.0f, -30.0f, -60.0f, "dB"), choice("mains", "Mains", {"50 Hz", "60 Hz"}, 0)})
{
}

void NoiseFloor::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    darkCoef = static_cast<float>(1.0 - std::exp(-twoPi * 1000.0 / sampleRate));
    // The level knob is the RMS level of the hiss, so each colour's own
    // level at this sample rate is measured here, once, and divided out.
    for (int colour = 0; colour < 3; ++colour)
    {
        Voice v;
        v.seed = 0x9e3779b9u;
        const int warm = static_cast<int>(sampleRate * 0.2), count = static_cast<int>(sampleRate * 2.0);
        for (int i = 0; i < warm; ++i)
            v.next(colour, darkCoef);
        double sum = 0.0;
        for (int i = 0; i < count; ++i)
        {
            const double x = v.next(colour, darkCoef);
            sum += x * x;
        }
        colourGain[static_cast<std::size_t>(colour)] = static_cast<float>(1.0 / std::sqrt(sum / count));
    }
    hiss.prepare(sampleRate, 0.02);
    hum.prepare(sampleRate, 0.02);
    reset();
}

void NoiseFloor::reset() noexcept
{
    voices[0] = {};
    voices[1] = {};
    voices[0].seed = 0x1234abcdu;
    voices[1].seed = 0x7f4a7c15u;
    humPhase = 0.0;
    hiss.reset(params().get(HissOn) >= 0.5f ? dsp::dbToGain(params().get(Hiss)) : 0.0f);
    hum.reset(params().get(HumOn) >= 0.5f ? dsp::dbToGain(params().get(Hum)) : 0.0f);
}

void NoiseFloor::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const int colour = std::clamp(params().getInt(Colour), 0, 2);
    const float colourScale = colourGain[static_cast<std::size_t>(colour)];
    hiss.setTarget(params().get(HissOn) >= 0.5f ? dsp::dbToGain(params().get(Hiss)) : 0.0f);
    hum.setTarget(params().get(HumOn) >= 0.5f ? dsp::dbToGain(params().get(Hum)) : 0.0f);
    const double increment = twoPi * (params().getInt(Mains) == 1 ? 60.0 : 50.0) / sampleRate;
    // Mains hum: the fundamental with its second and third harmonics, scaled
    // so the three together have an RMS of 1.
    static const float humScale = static_cast<float>(1.0 / std::sqrt(0.5 * (1.0 + 0.25 + 0.0625)));
    const int chans = std::min(numChannels, 2);
    for (int i = 0; i < numSamples; ++i)
    {
        const float h = hiss.next(), m = hum.next();
        const float tone = m == 0.0f ? 0.0f
                                     : m * humScale *
                                           static_cast<float>(std::sin(humPhase) + 0.5 * std::sin(2.0 * humPhase) + 0.25 * std::sin(3.0 * humPhase));
        humPhase += increment;
        if (humPhase >= twoPi)
            humPhase -= twoPi;
        for (int ch = 0; ch < chans; ++ch)
        {
            // Each side has its own hiss; the hum is the same in both.
            const float noise = voices[static_cast<std::size_t>(ch)].next(colour, darkCoef);
            io[ch][i] += h * colourScale * noise + tone;
        }
    }
}

// ------------------------------------------------------------- resonator

double Resonator::voiceHz(int key, int octave, int chord, int voice) noexcept
{
    // Semitones above the root for each of the six voices.
    static constexpr std::array<std::array<int, voiceCount>, 8> chords{{
        {0, 12, 24, 0, 12, 24},  // Octaves
        {0, 7, 12, 19, 24, 31},  // Fifths
        {0, 4, 7, 12, 16, 19},   // Major
        {0, 3, 7, 12, 15, 19},   // Minor
        {0, 5, 7, 12, 17, 19},   // Sus4
        {0, 4, 7, 11, 12, 16},   // Maj7
        {0, 3, 7, 10, 12, 15},   // Min7
        {0, 4, 7, 10, 12, 16},   // Dom7
    }};
    const auto& notes = chords[static_cast<std::size_t>(std::clamp(chord, 0, 7))];
    // Octave 0 starts at C2 (MIDI note 36).
    const int note = 36 + 12 * std::clamp(octave, 0, 2) + std::clamp(key, 0, 11) + notes[static_cast<std::size_t>(std::clamp(voice, 0, voiceCount - 1))];
    return 440.0 * std::exp2((note - 69) / 12.0);
}

Resonator::Resonator()
    : Block(typeName, {choice("key", "Key", {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"}, 4),
                       choice("octave", "Octave", {"Low", "Mid", "High"}, 1),
                       choice("chord", "Chord", {"Octaves", "Fifths", "Major", "Minor", "Sus4", "Maj7", "Min7", "Dom7"}, 1),
                       continuous("decay", "Decay", 0.05f, 8.0f, 1.5f, "s", 1.0f), continuous("bright", "Bright", 500.0f, 16000.0f, 6000.0f, "Hz", 3000.0f),
                       continuous("spread", "Spread", 0.0f, 100.0f, 70.0f, "%"), continuous("mix", "Mix", 0.0f, 100.0f, 30.0f, "%")})
{
}

void Resonator::prepare(const PrepareSpec& spec)
{
    sampleRate = spec.sampleRate;
    // Room for the lowest note there is (C2, 65.4 Hz).
    for (auto& line : lines)
        line.prepare(static_cast<int>(sampleRate / 60.0) + 8);
    mix.prepare(sampleRate, 0.02);
    reset();
}

void Resonator::reset() noexcept
{
    for (auto& line : lines)
        line.reset();
    damp.fill(0.0f);
    blockIn = blockOut = 0.0f;
    mix.reset(params().get(Mix) * 0.01f);
}

void Resonator::process(float* const* io, int numChannels, int numSamples) noexcept
{
    if (numChannels < 2)
        return;
    const int key = params().getInt(Key), octave = params().getInt(Octave), chord = params().getInt(Chord);
    const double decay = params().get(Decay);
    const float dampCoef = static_cast<float>(1.0 - std::exp(-twoPi * std::min<double>(params().get(Bright), sampleRate * 0.45) / sampleRate));
    const float spread = params().get(Spread) * 0.01f;
    const float blockCoef = static_cast<float>(std::exp(-twoPi * 20.0 / sampleRate));
    std::array<float, voiceCount> delay{}, feedback{}, drive{}, left{}, right{};
    for (int v = 0; v < voiceCount; ++v)
    {
        const auto n = static_cast<std::size_t>(v);
        const double hz = std::min(voiceHz(key, octave, chord, v), sampleRate * 0.45);
        // The low-pass in the loop (Bright) holds the note back a little and
        // takes off a little of its level. Both are worked out here and
        // allowed for, so the voice rings at its note, and for the time Decay
        // says. The loop also rings at 0 Hz, where the low-pass takes nothing
        // off, so its gain has to stay under 1: when Bright is set far below
        // a note, that note dies sooner than Decay says, as a damped string's
        // would.
        const double w = twoPi * hz / sampleRate, c = dampCoef;
        const double lowDelay = std::atan2((1.0 - c) * std::sin(w), 1.0 - (1.0 - c) * std::cos(w)) / w;
        // The loop is also one sample longer than the delay read from it.
        delay[n] = static_cast<float>(std::max(0.0, sampleRate / hz - 1.0 - lowDelay));
        const double lowGain = c / std::sqrt(1.0 - 2.0 * (1.0 - c) * std::cos(w) + (1.0 - c) * (1.0 - c));
        // Each trip round the loop loses what makes the note 60 dB quieter after `decay` seconds.
        const double perTrip = std::pow(10.0, -3.0 / (decay * hz));
        feedback[n] = static_cast<float>(std::min(0.9999, perTrip / lowGain));
        // Fed this much, a voice puts out noise at about the level of the noise it is given, however long it rings.
        drive[n] = static_cast<float>(std::sqrt(1.0 - perTrip * perTrip));
        // Voices alternate left and right of centre.
        const float pan = 0.5f + (v % 2 == 0 ? -0.5f : 0.5f) * spread;
        left[n] = std::cos(pan * dsp::halfPi);
        right[n] = std::sin(pan * dsp::halfPi);
    }
    static const float voiceScale = 1.0f / std::sqrt(static_cast<float>(voiceCount) * 0.5f);
    mix.setTarget(params().get(Mix) * 0.01f);
    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = io[0][i], inR = io[1][i];
        // What goes to the voices has nothing below 20 Hz in it: nothing to set the loops ringing at 0 Hz.
        const float mid = 0.5f * (inL + inR);
        const float in = mid - blockIn + blockCoef * blockOut;
        blockIn = mid;
        blockOut = in;
        float wetL = 0.0f, wetR = 0.0f;
        for (int v = 0; v < voiceCount; ++v)
        {
            const auto n = static_cast<std::size_t>(v);
            // The top of what comes round is taken off a little each trip, as a string's is.
            damp[n] += dampCoef * (lines[n].read(delay[n]) - damp[n]);
            const float y = drive[n] * in + feedback[n] * damp[n];
            lines[n].push(y);
            wetL += left[n] * y;
            wetR += right[n] * y;
        }
        float d = 1.0f, w = 0.0f;
        dsp::mixGains(mix.next(), d, w);
        // A note held on one of the chord's own notes rings far louder than noise does: keep that in bounds.
        io[0][i] = d * inL + w * 2.0f * dsp::softClip(0.5f * voiceScale * wetL);
        io[1][i] = d * inR + w * 2.0f * dsp::softClip(0.5f * voiceScale * wetR);
    }
}

} // namespace openrig::gear::racks
