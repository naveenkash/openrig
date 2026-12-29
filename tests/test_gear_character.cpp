// Every model on a list has to earn its place: in each family, no two may
// sound alike, and every pedal sits near the level of the guitar going in.
#include "dsp/Fft.h"
#include "gear/amps/AmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "gear/stomps/DrivePedals.h"
#include "gear/stomps/ModPedals.h"
#include "support/RackFixtures.h"
#include "support/Signals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <complex>

using namespace openrig;
using namespace openrig::gear;
using namespace openrig::test;

namespace {

using Fingerprint = std::vector<double>;

// The level of each third of an octave from 50 Hz to 10 kHz, in dB.
Fingerprint spectrumOf(const juce::AudioBuffer<float>& b, int start, int length)
{
    std::vector<std::complex<double>> bins(32768);
    for (int i = 0; i < std::min(length, 32768); ++i)
        bins[static_cast<std::size_t>(i)] =
            b.getSample(0, start + i) * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / length));
    dsp::fft(bins);
    Fingerprint bands;
    for (double hz = 50.0; hz < 10000.0; hz *= std::exp2(1.0 / 3.0))
    {
        double e = 1.0e-12;
        for (auto k = static_cast<std::size_t>(hz * 32768.0 / 48000.0);
             k < static_cast<std::size_t>(hz * std::exp2(1.0 / 3.0) * 32768.0 / 48000.0); ++k)
            e += std::norm(bins[k]);
        bands.push_back(10.0 * std::log10(e));
    }
    return bands;
}

// How far apart two sounds are, whatever their levels: the spread of the
// difference between their bands, in dB.
double distance(const Fingerprint& a, const Fingerprint& b)
{
    double mean = 0.0, sum = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i)
        mean += (a[i] - b[i]) / static_cast<double>(a.size());
    for (std::size_t i = 0; i < a.size(); ++i)
        sum += std::pow(a[i] - b[i] - mean, 2.0);
    return std::sqrt(sum / static_cast<double>(a.size()));
}

// A plucked string through the block with its gain knob low, then high.
Fingerprint played(engine::Block& block, const char* knob)
{
    Fingerprint all;
    for (const float gain : {3.0f, 8.0f})
    {
        set(block, knob, gain);
        Runner r(block);
        auto x = pluckedString(48000.0, 0.8);
        r.run(x);
        const auto one = spectrumOf(x, 2400, 32768);
        all.insert(all.end(), one.begin(), one.end());
    }
    return all;
}

void checkAllDiffer(const std::vector<std::pair<std::string, Fingerprint>>& sounds, double atLeastDb)
{
    for (std::size_t i = 0; i < sounds.size(); ++i)
        for (std::size_t j = i + 1; j < sounds.size(); ++j)
        {
            const double d = distance(sounds[i].second, sounds[j].second);
            INFO(sounds[i].first << " and " << sounds[j].first << " are " << d << " dB apart");
            CHECK(d > atLeastDb);
        }
}

} // namespace

TEST_CASE("No two amps sound alike", "[amps][character]")
{
    std::vector<std::pair<std::string, Fingerprint>> sounds;
    for (const auto& m : ampModels())
    {
        AmpBlock amp(m);
        sounds.emplace_back(m.name, played(amp, "gain"));
    }
    checkAllDiffer(sounds, 1.0);
}

// The two small sixties combos share a preamp. What a player notices between them
// is in the drawings and in captures of a real one (SOURCES.md).
TEST_CASE("Lamplight is fuller and breaks up sooner than Porchlight, and has no Bright switch", "[amps][character]")
{
    const auto model = [](std::string_view type) -> const AmpModel& {
        return *std::ranges::find(ampModels(), type, [](const AmpModel& m) { return std::string_view(m.type); });
    };
    // A steady note through the amp: its level, and its third harmonic beside it, in dB.
    // Lamplight isn't worked out from its drawing yet, so its power stage has no speaker on it. Porchlight's
    // has, which lifts its lows by itself: for a like comparison it plays into a plain resistor here too.
    AmpModel porchlight = model("amp.porchlight");
    porchlight.power.speaker = {};
    const auto played = [&](std::string_view type, float gain, double hz, float level) {
        AmpBlock amp(type == "amp.porchlight" ? porchlight : model(type));
        set(amp, "gain", gain);
        // The circuits alone: no springs, and no lift from a Depth knob the real amps haven't got.
        amp.params().set("reverb", 0.0f);
        amp.params().set("depth", 0.0f);
        Runner r(amp);
        auto x = sine(hz, level, 1.0);
        r.run(x);
        const double note = toneBetween(x, 0, hz, 0.5, 1.0);
        return std::pair{20.0 * std::log10(note), 20.0 * std::log10(toneBetween(x, 0, 3.0 * hz, 0.5, 1.0) / note)};
    };
    CHECK_FALSE(model("amp.lamplight").hasBright());
    CHECK(model("amp.porchlight").hasBright());

    // Played quietly, so both are clean: low E against the A two octaves up.
    const auto lows = [&](std::string_view type) {
        const double lowE = played(type, 3.0f, 82.5, 0.01f).first, a = played(type, 3.0f, 440.0, 0.01f).first;
        CHECK(lowE > -80.0); // a note, not silence
        return lowE - a;
    };
    CHECK(lows("amp.lamplight") > lows("amp.porchlight") + 1.0);

    // A real one is clean at 3 and breaking up at 5; this one is by 7.
    const float guitar = 0.1f;
    CHECK(played("amp.lamplight", 3.0f, 220.0, guitar).second < -40.0);
    CHECK(played("amp.lamplight", 7.0f, 220.0, guitar).second > -30.0);
}

TEST_CASE("No two drive pedals sound alike, and each sits near the guitar's own level", "[stomps][drive][character]")
{
    std::vector<std::pair<std::string, Fingerprint>> sounds;
    for (const auto& m : driveModels())
    {
        DrivePedal pedal(m);
        sounds.emplace_back(m.name, played(pedal, "drive"));

        DrivePedal fresh(m);
        Runner r(fresh);
        auto x = pluckedString(48000.0, 1.0);
        const float dry = rmsDb(x, 0, 0.0, 1.0);
        r.run(x);
        INFO(m.name << " comes out " << rmsDb(x, 0, 0.0, 1.0) - dry << " dB from the guitar");
        CHECK(std::abs(rmsDb(x, 0, 0.0, 1.0) - dry) < 8.0f);
    }
    checkAllDiffer(sounds, 1.0);
}

TEST_CASE("No two cabs sound alike", "[amps][cab][character]")
{
    std::vector<std::pair<std::string, Fingerprint>> sounds;
    dsp::MicSetup mic;
    for (const auto& c : builtInCabs())
    {
        const auto ir = dsp::synthesiseCab(c.design, mic, 48000.0);
        juce::AudioBuffer<float> padded(1, 65536);
        padded.clear();
        padded.copyFrom(0, 16384, ir, 0, 0, std::min(ir.getNumSamples(), 16384)); // in the window's middle
        sounds.emplace_back(c.name, spectrumOf(padded, 0, 32768));
    }
    checkAllDiffer(sounds, 1.0);
}

TEST_CASE("A phaser has a notch for every two stages", "[stomps][modulation][character]")
{
    for (const auto& m : phaserModels())
    {
        INFO(m.name);
        PhaserPedal p(m);
        set(p, "depth", 0.0f);            // the notches stand still
        p.params().set("feedback", 0.0f); // if it has one
        Runner r(p);
        juce::AudioBuffer<float> x(2, 65536);
        x.clear();
        r.run(x); // past any fade at the start
        x.clear();
        x.setSample(0, 16384, 1.0f);
        r.run(x);
        std::vector<std::complex<double>> bins(65536);
        for (std::size_t i = 0; i < bins.size(); ++i)
            bins[i] = x.getSample(0, static_cast<int>(i));
        dsp::fft(bins);
        std::size_t notches = 0;
        for (std::size_t k = 15; k < 30000; ++k) // 11 Hz up
            if (std::abs(bins[k]) < std::abs(bins[k - 1]) && std::abs(bins[k]) <= std::abs(bins[k + 1]) &&
                std::abs(bins[k]) < 0.1)
                ++notches;
        CHECK(notches == m.stages / 2);
    }
}
