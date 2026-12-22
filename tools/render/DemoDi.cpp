#include "DemoDi.h"

#include "dsp/Biquad.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>
#include <vector>

namespace openrig::demo {

namespace {

struct Note
{
    double start; // seconds
    int midi;
    double length; // seconds held before the string is damped
    float velocity = 0.8f;
    bool palmMute = false;
    double bendCents = 0.0; // bends up this far, starting bendAt seconds in
    double bendAt = 0.0;
    double vibrato = 0.0; // depth in cents
};

struct Instrument
{
    double t60Low;     // sustain of the low E (82 Hz), seconds
    double pickPos;    // where it's picked, as a fraction of the string from the bridge
    double pickupPos;  // where the pickup is
    double brightness; // 0..1, how hard and bright the pick is
};

double hzOf(int midi) { return 440.0 * std::pow(2.0, (midi - 69) / 12.0); }

// One string, plucked: Karplus-Strong with a two-point loss filter, a
// fractional (and bendable) loop length, a pick-position comb on the
// excitation, a pickup-position comb on the output, and an extra loop
// low-pass for palm muting.
void pluck(std::vector<float>& out, double sr, const Note& n, const Instrument& ins, std::mt19937& rng)
{
    const double hz = hzOf(n.midi);
    const double period = sr / hz;
    const auto start = static_cast<std::size_t>(n.start * sr);
    const auto held = static_cast<std::size_t>(n.length * sr);
    const auto total = held + static_cast<std::size_t>(0.15 * sr);
    if (start >= out.size())
        return;

    std::size_t size = 1;
    while (size < static_cast<std::size_t>(period * 1.1) + 8)
        size <<= 1;
    std::vector<float> line(size, 0.0f);
    const std::size_t mask = size - 1;

    // Excitation: a period of noise, darker for a softer or muted pick,
    // then combed by the pick position.
    const auto length = static_cast<std::size_t>(std::lround(period));
    std::vector<float> exc(length);
    std::uniform_real_distribution<float> noise(-1.0f, 1.0f);
    double soft = 1.0 - (0.25 + 0.7 * ins.brightness * n.velocity);
    if (n.palmMute)
        soft = std::max(soft, 0.8);
    float lp = 0.0f;
    for (auto& v : exc)
    {
        lp += static_cast<float>(1.0 - soft) * (noise(rng) - lp);
        v = lp;
    }
    const auto pick = std::max<std::size_t>(1, static_cast<std::size_t>(std::lround(ins.pickPos * period)));
    for (std::size_t i = length; i-- > pick;)
        exc[i] -= exc[i - pick];
    float mean = 0.0f, peak = 1.0e-6f;
    for (float v : exc)
        mean += v / static_cast<float>(length);
    for (auto& v : exc)
    {
        v -= mean;
        peak = std::max(peak, std::abs(v));
    }
    for (std::size_t i = 0; i < length; ++i)
        line[i] = exc[i] / peak * n.velocity;
    std::size_t w = length;

    // Loss per trip round the loop, from the sustain time: high notes and
    // palm mutes die sooner; releasing the note damps it in 70 ms.
    const double t60 = n.palmMute ? 0.2 : ins.t60Low * std::pow(82.4 / hz, 0.35);
    const double gHeld = std::pow(10.0, -3.0 / (hz * t60));
    const double gRelease = std::pow(10.0, -3.0 / (hz * 0.07));
    const double mute = n.palmMute ? 0.5 : 0.0;
    const auto pickup = std::max<std::size_t>(1, static_cast<std::size_t>(std::lround(ins.pickupPos * period)));
    const auto fade = static_cast<std::size_t>(0.005 * sr);
    // The pick pushes the string aside before letting go: no instant edge.
    const auto attack = static_cast<std::size_t>(0.0015 * sr);

    float prev = 0.0f, muted = 0.0f;
    for (std::size_t k = 0; k < total && start + k < out.size(); ++k)
    {
        const double t = static_cast<double>(k) / sr;
        double cents = 0.0;
        if (n.bendCents != 0.0 && t > n.bendAt)
        {
            const double x = std::min(1.0, (t - n.bendAt) / 0.14);
            cents += n.bendCents * x * x * (3.0 - 2.0 * x);
        }
        if (n.vibrato > 0.0 && t > 0.25)
            cents += n.vibrato * std::min(1.0, (t - 0.25) / 0.3) * std::sin(2.0 * std::numbers::pi * 5.5 * (t - 0.25));
        // The two-point average adds half a sample to the loop.
        const double loop = period * std::pow(2.0, -cents / 1200.0) - 0.5;
        const double readPos = static_cast<double>(w) - loop;
        const double floorPos = std::floor(readPos);
        const auto i0 = static_cast<std::size_t>(floorPos);
        const auto frac = static_cast<float>(readPos - floorPos);
        const float a = line[i0 & mask];
        const float b = line[(i0 + 1) & mask];
        const float x = a + frac * (b - a);

        const double g = k < held ? gHeld : gRelease;
        auto y = static_cast<float>(g * 0.5 * (x + prev));
        prev = x;
        if (mute > 0.0)
        {
            muted += static_cast<float>(1.0 - mute) * (y - muted);
            y = muted;
        }
        line[w & mask] = y;
        float o = y - line[(w - pickup) & mask];
        if (k < attack)
            o *= static_cast<float>(k) / static_cast<float>(attack);
        if (total - k < fade)
            o *= static_cast<float>(total - k) / static_cast<float>(fade);
        out[start + k] += o;
        ++w;
    }
}

struct Score
{
    std::vector<Note> notes;
    double end = 0.0;

    void add(const Note& n)
    {
        notes.push_back(n);
        end = std::max(end, n.start + n.length);
    }

    // A downstroke: low string first, a few milliseconds apart.
    void strum(double t, std::initializer_list<int> chord, double length, float velocity, bool palmMute = false,
               double spread = 0.007)
    {
        double offset = 0.0;
        for (int midi : chord)
        {
            add({t + offset, midi, length - offset, velocity, palmMute});
            offset += spread;
        }
    }
};

Score rock()
{
    Score s;
    const double beat = 60.0 / 112.0, eighth = beat / 2.0;
    const auto e5 = {40, 47, 52}, g5 = {43, 50, 55}, a5 = {45, 52, 57}, d5 = {50, 57, 62}, c5 = {48, 55, 60};
    double t = 0.1;
    std::mt19937 rng(11);
    std::uniform_real_distribution<float> humanise(-0.06f, 0.06f);
    auto chug = [&](int count) {
        for (int i = 0; i < count; ++i, t += eighth)
            s.strum(t, {40, 47}, eighth * 0.92, (i % 2 == 0 ? 0.9f : 0.72f) + humanise(rng), true, 0.004);
    };
    auto hit = [&](std::initializer_list<int> chord, double beats) {
        s.strum(t, chord, beats * beat * 0.96, 0.95f);
        t += beats * beat;
    };
    chug(6), hit(g5, 0.5), hit(a5, 0.5);
    chug(4), hit(d5, 1), hit(c5, 1);
    chug(6), hit(g5, 0.5), hit(a5, 0.5);
    chug(4), hit(g5, 1), hit(a5, 1);
    hit(e5, 4);
    return s;
}

Score clean()
{
    Score s;
    const double beat = 60.0 / 88.0, eighth = beat / 2.0, bar = 4.0 * beat;
    const std::vector<std::vector<int>> chords{
        {40, 47, 50, 55, 59, 64}, // Em7
        {48, 52, 55, 59, 64},     // Cmaj7
        {43, 47, 50, 55, 59, 67}, // G
        {50, 57, 62, 64, 66},     // D add9
    };
    const int pattern[] = {0, 2, 3, 4, 5, 4, 3, 2};
    double t = 0.1;
    for (const auto& chord : chords)
    {
        for (int i = 0; i < 8; ++i)
        {
            const int index = std::min<int>(pattern[i], static_cast<int>(chord.size()) - 1);
            const double start = t + i * eighth;
            // Each note rings until the chord changes.
            s.add({start, chord[static_cast<std::size_t>(index)], t + bar - start + 0.05, i == 0 ? 0.85f : 0.65f});
        }
        t += bar;
    }
    s.strum(t, {40, 47, 52, 55, 59, 64}, 3.5, 0.8f, false, 0.018);
    return s;
}

Score lead()
{
    Score s;
    const double beat = 60.0 / 92.0;
    double b = 0.0;
    auto play = [&](int midi, double beats, float velocity = 0.85f, double vibrato = 0.0, double bend = 0.0) {
        s.add({0.1 + b * beat, midi, beats * beat * 0.97, velocity, false, bend, 0.06, vibrato});
        b += beats;
    };
    play(74, 1.0, 0.9f, 18.0, 200.0); // D bent up to E
    play(72, 0.5);
    play(69, 1.5, 0.85f, 25.0);
    play(67, 0.5), play(69, 0.5), play(72, 0.5), play(74, 0.5);
    play(76, 2.0, 0.9f, 30.0);
    play(81, 0.25, 0.8f), play(79, 0.25, 0.75f), play(76, 0.25, 0.75f), play(74, 0.25, 0.75f);
    play(72, 0.5), play(74, 0.5, 0.85f, 0.0, 100.0);
    play(69, 3.5, 0.9f, 30.0);
    return s;
}

Score bass()
{
    Score s;
    const double beat = 60.0 / 100.0, eighth = beat / 2.0;
    double t = 0.1;
    auto line = [&](std::initializer_list<int> notes) {
        for (int midi : notes)
        {
            if (midi > 0)
                s.add({t, midi, eighth * 0.9, 0.85f});
            t += eighth;
        }
    };
    for (int i = 0; i < 2; ++i)
    {
        line({28, 28, 0, 40, 38, 35, 33, 31});
        line({33, 33, 0, 45, 43, 40, 38, 35});
    }
    s.add({t, 28, 2.5, 0.9f});
    return s;
}

} // namespace

const char* nameOf(Style style)
{
    switch (style)
    {
    case Style::Rock:
        return "rock";
    case Style::Clean:
        return "clean";
    case Style::Lead:
        return "lead";
    case Style::Bass:
        return "bass";
    }
    return "rock";
}

Style styleFor(const presets::PresetInfo& info)
{
    auto has = [&](const char* tag) {
        return std::find(info.characters.begin(), info.characters.end(), tag) != info.characters.end();
    };
    if (info.instrument == "Bass")
        return Style::Bass;
    if (has("Lead"))
        return Style::Lead;
    if (has("Clean") || has("Ambient"))
        return Style::Clean;
    return Style::Rock;
}

juce::AudioBuffer<float> performance(Style style, double sr)
{
    Score score;
    Instrument ins{4.0, 0.14, 0.09, 0.8}; // bridge pickup, picked near the bridge
    switch (style)
    {
    case Style::Rock:
        score = rock();
        break;
    case Style::Clean:
        score = clean();
        ins = {4.5, 0.18, 0.22, 0.6}; // neck pickup, softer pick
        break;
    case Style::Lead:
        score = lead();
        ins = {4.5, 0.13, 0.08, 0.85};
        break;
    case Style::Bass:
        score = bass();
        ins = {5.0, 0.25, 0.15, 0.35}; // fingers over the neck pickup
        break;
    }

    std::vector<float> out(static_cast<std::size_t>((score.end + 0.5) * sr), 0.0f);
    std::mt19937 rng(5);
    for (const auto& n : score.notes)
        pluck(out, sr, n, ins, rng);

    // The pickup and cable: a resonant low-pass with a steeper roll-off
    // above it, and no rumble.
    dsp::Biquad resonance, rolloff, highPass;
    const bool isBass = style == Style::Bass;
    resonance.set(dsp::Biquad::Type::LowPass, sr, isBass ? 2400.0 : 3600.0, isBass ? 0.9 : 1.5);
    rolloff.set(dsp::Biquad::Type::LowPass, sr, isBass ? 5000.0 : 7000.0, 0.6);
    highPass.set(dsp::Biquad::Type::HighPass, sr, isBass ? 30.0 : 60.0, 0.707);
    for (auto* f : {&resonance, &rolloff, &highPass})
        f->process(out.data(), static_cast<int>(out.size()));

    // A DI at about -18 dBFS RMS, like a guitar into an interface.
    double energy = 0.0;
    for (float v : out)
        energy += static_cast<double>(v) * v;
    const double rms = std::sqrt(energy / static_cast<double>(std::max<std::size_t>(1, out.size())));
    const auto gain = static_cast<float>(juce::Decibels::decibelsToGain(-18.0) / std::max(rms, 1.0e-9));
    // Pick attacks above -6 dBFS are rounded off softly (to at most -0.5
    // dBFS), the way a pickup and an interface's input stage soften them,
    // instead of clipping.
    auto soften = [](float x) {
        const float a = std::abs(x);
        if (a <= 0.5f)
            return x;
        return std::copysign(0.5f + 0.44f * std::tanh((a - 0.5f) / 0.44f), x);
    };
    juce::AudioBuffer<float> buffer(1, static_cast<int>(out.size()));
    for (std::size_t i = 0; i < out.size(); ++i)
        buffer.setSample(0, static_cast<int>(i), soften(out[i] * gain));
    return buffer;
}

} // namespace openrig::demo
