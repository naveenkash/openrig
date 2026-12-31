// An amp whose real panel isn't the usual seven knobs has its own: which knobs
// it shows, and that each one does what the real one does.
#include "gear/amps/AmpBlock.h"
#include "support/AmpFixtures.h"
#include "support/RackFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>

using namespace openrig;
using namespace openrig::gear;
using namespace openrig::test;

namespace {

// A second of A (220 Hz) at a guitar's level and then silence, through the amp.
juce::AudioBuffer<float> played(AmpBlock& amp, double sr, double seconds = 3.0)
{
    Runner r(amp, sr);
    juce::AudioBuffer<float> x(2, static_cast<int>(seconds * sr));
    x.clear();
    const auto a = sine(220.0, 0.05f, 1.0, sr);
    for (int ch = 0; ch < 2; ++ch)
        x.copyFrom(ch, 0, a, ch, 0, a.getNumSamples());
    CHECK(r.run(x) == 0);
    return x;
}

// How often, and by how many dB, the note's level rises and falls over two seconds.
std::pair<double, float> sway(AmpBlock& amp, double sr)
{
    Runner r(amp, sr);
    auto x = sine(200.0, 0.05f, 3.0, sr);
    r.run(x);
    // The level in windows of 10 ms, two whole cycles of the note, from one second in.
    std::vector<float> level;
    for (double t = 1.0; t + 0.01 <= 3.0; t += 0.01)
        level.push_back(rmsDb(x, 0, t, t + 0.01, sr));
    const auto [low, high] = std::ranges::minmax(level);
    const float middle = 0.5f * (low + high);
    int rises = 0;
    for (std::size_t i = 1; i < level.size(); ++i)
        rises += level[i - 1] < middle && level[i] >= middle;
    return {rises / 2.0, high - low};
}

} // namespace

TEST_CASE("Lamplight has the sockets and six knobs of the amp it follows, in its order", "[amps][panel]")
{
    AmpBlock amp(ampNamed("amp.lamplight"));
    std::vector<std::string> ids, names;
    for (const auto& spec : amp.params().allSpecs())
    {
        ids.push_back(spec.id);
        names.push_back(spec.name);
    }
    CHECK(ids == std::vector<std::string>{"input", "gain", "treble", "bass", "reverb", "speed", "intensity"});
    CHECK(names == std::vector<std::string>{"Input", "Volume", "Treble", "Bass", "Reverb", "Speed", "Intensity"});

    // An amp of our own design keeps the usual ones.
    AmpBlock other(ampNamed("amp.clearwater"));
    for (const char* id : {"gain", "bass", "middle", "treble", "presence", "depth", "master"})
        CHECK(other.params().indexOf(id) >= 0);
    CHECK(other.params().indexOf("reverb") < 0);
    CHECK(other.tailSeconds() == 0.0);
}

TEST_CASE("An amp's Reverb rings on after the note, and at 0 there is none", "[amps][panel]")
{
    const char* type = GENERATE("amp.lamplight", "amp.porchlight", "amp.silverbell");
    INFO(type);
    for (const double sr : {44100.0, 48000.0, 96000.0})
    {
        INFO(sr);
        const auto tail = [&](float reverb) {
            AmpBlock amp(ampNamed(type));
            set(amp, "gain", 2.0f); // clean, as the real ones are there
            set(amp, "reverb", reverb);
            const auto x = played(amp, sr);
            const float note = rmsDb(x, 0, 0.5, 1.0, sr), after = rmsDb(x, 0, 1.3, 1.8, sr);
            CHECK(note > -50.0f); // a note, not silence
            CHECK(std::isfinite(after));
            // Both sides get the same springs.
            CHECK(rmsDb(x, 1, 1.3, 1.8, sr) == Catch::Approx(after).margin(0.01));
            return std::pair{after, after - note};
        };
        CHECK(tail(0.0f).second < -90.0f);
        // The springs alone, and the springs against the note (which they also add to while it sounds).
        const auto [some, someToNote] = tail(3.0f);
        const auto [all, allToNote] = tail(10.0f);
        CHECK(someToNote > -60.0f); // heard
        CHECK(someToNote < -20.0f); // behind the note
        CHECK(all > some + 6.0f);
        CHECK(allToNote < 0.0f);
    }
    AmpBlock amp(ampNamed(type));
    CHECK(amp.tailSeconds() > 1.0);
}

TEST_CASE("An amp's Intensity sways the level and Speed sets how fast", "[amps][panel]")
{
    const char* type = GENERATE("amp.lamplight", "amp.porchlight", "amp.silverbell");
    INFO(type);
    for (const double sr : {44100.0, 48000.0, 96000.0})
    {
        INFO(sr);
        const auto swaying = [&](float speed, float intensity) {
            AmpBlock amp(ampNamed(type));
            set(amp, "gain", 2.0f); // clean: a power stage that is clipping can't sway
            set(amp, "reverb", 0.0f);
            set(amp, "speed", speed);
            set(amp, "intensity", intensity);
            return sway(amp, sr);
        };
        CHECK(swaying(5.0f, 0.0f).second < 0.2f); // steady
        const auto slow = swaying(0.0f, 10.0f), fast = swaying(10.0f, 10.0f), half = swaying(10.0f, 5.0f);
        // The oscillator's range, from the drawing's parts.
        const AmpModel& model = ampNamed(type);
        REQUIRE(model.speeds != nullptr);
        CHECK(slow.first == Catch::Approx(model.speeds->at.front().hz).margin(0.5));
        CHECK(fast.first == Catch::Approx(model.speeds->at.back().hz).margin(0.5));
        // Half-way round a pot that is a tenth of itself there: the oscillator with 300k of the 3M left in.
        CHECK(swaying(5.0f, 10.0f).first == Catch::Approx(model.speeds->at[4].hz).margin(0.5));
        if (model.biasTremolo != nullptr)
        {
            // Swaying the power tubes' bias moves a quiet note less than a lamp does, and less the faster
            // it goes: the oscillator's swing has two capacitors to get past on its way to the grids.
            CHECK(slow.second > 4.0f);
            CHECK(fast.second > 1.5f);
            CHECK(fast.second < slow.second - 2.0f);
            CHECK(half.second > 0.5f);
            // Intensity is a linear pot (250K-L on the layout): at 5 it passes half the oscillator's swing.
            CHECK(half.second < 0.8f * fast.second);
            continue;
        }
        CHECK(slow.second > 6.0f);
        CHECK(fast.second > 6.0f);
        CHECK(half.second > 1.0f);
        CHECK(half.second < fast.second - 2.0f);
    }
}

TEST_CASE("An amp with its own panel plays with every knob at both end stops", "[amps][panel]")
{
    const char* type = GENERATE("amp.lamplight", "amp.porchlight", "amp.silverbell", "amp.chimewood", "amp.littleember",
                                "amp.haystack", "amp.amberline", "amp.groundswell", "amp.rustwater", "amp.dustbowl",
                                "amp.stormglass", "amp.bramble", "amp.foxglove", "amp.tarpit", "amp.highmoor");
    INFO(type);
    AmpBlock probe(ampNamed(type));
    for (const auto& spec : probe.params().allSpecs())
        for (const float stop : {0.0f, 10.0f})
        {
            INFO(spec.id << " at " << stop);
            AmpBlock amp(ampNamed(type));
            set(amp, spec.id.c_str(), stop);
            // A lead in a Normal socket is heard through the Normal volume, which starts shut.
            if (spec.id == "input" && ampNamed(type).secondChannel != nullptr)
                set(amp, "volume2", 5.0f);
            const auto x = played(amp, 48000.0, 1.5);
            const float level = rmsDb(x, 0, 0.5, 1.0);
            CHECK(std::isfinite(level));
            CHECK(level < 6.0f);
            // Volume at 0 is nearly off, as on the amp; every other knob leaves the note there.
            // Beside other channels a volume closes all the way (test_amp_channels.cpp).
            // So does a volume pot drawn from its maker's curve, which reads nothing for the first seventh.
            // And a Master that is a pot after the tone controls, as Tarpit's and Highmoor's are drawn, shuts all
            // the way.
            const bool shutMaster = spec.id == "master" && stop == 0.0f && ampNamed(type).masterPotOhms > 0.0;
            if (shutMaster)
                continue;
            if (spec.id != "gain" || stop > 0.0f ||
                (ampNamed(type).secondChannel == nullptr && ampNamed(type).secondInput == nullptr &&
                 !ampNamed(type).drawn()))
                CHECK(level > (spec.id == "gain" ? -80.0f : -50.0f));
        }
}

TEST_CASE("A bright capacitor with no switch on the real panel is always in", "[amps][panel]")
{
    int fixed = 0;
    for (const auto& real : ampModels())
    {
        if (!real.hasBright() || AmpBlock(real).params().indexOf("bright") >= 0)
            continue;
        INFO(real.name);
        ++fixed;
        // The same amp with the switch added to its panel.
        const std::string withSwitch = std::string(real.panel) + " bright";
        AmpModel switched = real;
        switched.panel = withSwitch.c_str();
        const auto treble = [](const AmpModel& m, float bright) {
            AmpBlock amp(m);
            amp.params().set("bright", bright);
            set(amp, "gain", 2.0f);
            Runner r(amp);
            auto x = sine(3000.0, 0.01f, 1.0);
            r.run(x);
            return dbOf(toneBetween(x, 0, 3000.0, 0.5, 1.0));
        };
        const float is = treble(real, 0.0f);
        CHECK(is > -80.0f); // a note, not silence
        CHECK(is == Catch::Approx(treble(switched, 1.0f)).margin(0.05));
        CHECK(is > treble(switched, 0.0f) + 1.0f);
    }
    CHECK(fixed >= 4);
}

TEST_CASE("Every amp's panel has only knobs that amp has, each named", "[amps][panel]")
{
    for (const auto& m : ampModels())
    {
        INFO(m.name);
        AmpBlock amp(m);
        CHECK(amp.params().indexOf("gain") >= 0);
        CHECK((amp.params().indexOf("speed") >= 0) == (amp.params().indexOf("intensity") >= 0));
        if (amp.params().indexOf("speed") >= 0)
            CHECK(m.speeds != nullptr);
        if (amp.params().indexOf("reverb") >= 0)
            CHECK((m.reverbInto >= 0 && m.reverbInto < m.stages + (m.power.driver != nullptr ? 1 : 0)));
        for (const auto& spec : amp.params().allSpecs())
        {
            CHECK_FALSE(spec.name.empty());
            CHECK(spec.name.find('_') == std::string::npos);
        }
    }
    // Printed names, in the real order.
    AmpBlock head(ampNamed("amp.thornback"));
    std::vector<std::string> names;
    for (const auto& spec : head.params().allSpecs())
        names.push_back(spec.name);
    CHECK(names == std::vector<std::string>{"Pre Gain", "Low", "Mid", "High", "Post Gain", "Resonance", "Presence"});
}

TEST_CASE("An amp with no master volume, or one knob, has just the knobs of the amp it follows", "[amps][panel]")
{
    const auto knobs = [](const char* type) {
        AmpBlock amp(ampNamed(type));
        std::vector<std::string> names;
        for (const auto& spec : amp.params().allSpecs())
            names.push_back(spec.name);
        return names;
    };
    using Names = std::vector<std::string>;
    CHECK(knobs("amp.littleember") == Names{"Input", "Volume"});
    CHECK(knobs("amp.hearthlight") == Names{"Input", "Tone", "Volume"});
    CHECK(knobs("amp.haystack") == Names{"Tone", "Volume 1", "Volume 2"});
    CHECK(knobs("amp.amberline") == Names{"Presence", "Bass", "Middle", "Treble", "Loudness 1", "Loudness 2"});
    CHECK(knobs("amp.foxglove") == Names{"Presence", "Bass", "Middle", "Treble", "Loudness 1", "Loudness 2"});
    CHECK(knobs("amp.bramble") == Names{"Presence", "Middle", "Bass", "Treble", "Vol. Bright", "Vol. Normal"});
    CHECK(knobs("amp.highmoor") ==
          Names{"Normal Vol", "Brill Vol", "Bass", "Treble", "Middle", "Presence", "Master Vol"});
    CHECK(knobs("amp.tarpit") ==
          Names{"Brite Volume", "Normal Volume", "Bass", "Mid Range", "Treble", "Presence", "Master Volume"});
    CHECK(knobs("amp.blackthorn") == Names{"Master", "Presence", "Bass", "Mid", "Treble", "Gain"});
    CHECK(knobs("amp.chimewood") == Names{"Speed", "Vib-Trem", "Vib-Trem Volume", "Normal Volume", "Brilliant Volume",
                                          "Treble", "Bass", "Cut", "Foot Switch"});
    // As a 1974 head's panel has them, left to right (SOURCES.md, Panels): the switch, then the two small knobs
    // under "EQ", then the two large ones.
    CHECK(knobs("amp.rustwater") == Names{"F.A.C.", "Hz", "Khz", "H.F. Drive", "Gain"});
    CHECK(knobs("amp.dustbowl") == Names{"Volume", "Tone"});
    CHECK(knobs("amp.stormglass") == Names{"Treble", "Bass", "Middle", "Lead Drive", "Lead Master", "Presence"});
    CHECK(knobs("amp.porchlight") == Names{"Input", "Normal Volume", "Normal Treble", "Normal Bass", "Vibrato Volume",
                                           "Treble", "Bass", "Reverb", "Speed", "Intensity"});
    CHECK(knobs("amp.silverbell") ==
          Names{"Input", "Normal Bright", "Normal Volume", "Normal Treble", "Normal Middle", "Normal Bass",
                "Vibrato Bright", "Vibrato Volume", "Treble", "Middle", "Bass", "Reverb", "Speed", "Intensity"});
}

TEST_CASE("A midrange switch moves where Middle works", "[amps][panel]")
{
    // Middle at 10 against Middle at 5, at each of the switch's three frequencies.
    const auto lift = [](int position, double hz) {
        const auto level = [&](float middle) {
            AmpBlock amp(ampNamed("amp.groundswell"));
            set(amp, "gain", 2.0f);
            set(amp, "middle", middle);
            set(amp, "midfrequency", static_cast<float>(position));
            Runner r(amp);
            auto x = sine(hz, 0.005f, 1.0);
            r.run(x);
            const float is = dbOf(toneBetween(x, 0, hz, 0.5, 1.0));
            CHECK(is > -90.0f); // a note, not silence
            return is;
        };
        return level(10.0f) - level(5.0f);
    };
    const std::array<double, 3> hz{220.0, 800.0, 3000.0};
    for (int position = 0; position < 3; ++position)
        for (int at = 0; at < 3; ++at)
        {
            INFO("switch at " << position << ", heard at " << hz[static_cast<std::size_t>(at)]);
            const float up = lift(position, hz[static_cast<std::size_t>(at)]);
            if (at == position)
                CHECK(up > 12.0f); // the manual's 20 dB, less what the tubes take back
            else
                CHECK(up < 9.0f);
        }
}

TEST_CASE("The low switch lifts the lows and dips the mids by the maker's figures", "[amps][panel]")
{
    const auto change = [](double hz) {
        const auto level = [&](bool on) {
            AmpBlock amp(ampNamed("amp.groundswell"));
            set(amp, "gain", 2.0f);
            set(amp, "lowboost", on ? 1.0f : 0.0f);
            Runner r(amp);
            auto x = sine(hz, 0.005f, 1.5);
            r.run(x);
            const float is = dbOf(toneBetween(x, 0, hz, 0.75, 1.5));
            CHECK(is > -90.0f);
            return is;
        };
        return level(true) - level(false);
    };
    CHECK(change(40.0) == Catch::Approx(2.0).margin(0.7));
    CHECK(change(500.0) == Catch::Approx(-10.0).margin(0.7));
}

TEST_CASE("Cut takes the treble off and leaves the lows", "[amps][panel]")
{
    const auto level = [](float cut, double hz) {
        AmpBlock amp(ampNamed("amp.chimewood"));
        set(amp, "gain", 2.0f);
        set(amp, "cut", cut);
        Runner r(amp);
        auto x = sine(hz, 0.001f, 1.0);
        r.run(x);
        return dbOf(toneBetween(x, 0, hz, 0.5, 1.0));
    };
    // The maker's sheet solved as one circuit: 4.7 nF and a 250k pot from one power tube's grid lead to the
    // other's, which are 70k apart. With the pot turned out 4 kHz is 16.3 dB under where it is with it all in.
    // (The reissue's 500k with 470k across it, against 137.5k, gave 20.3.)
    const float open = level(0.0f, 4000.0), half = level(5.0f, 4000.0), shut = level(10.0f, 4000.0);
    CHECK(shut > -90.0f); // still a note
    CHECK(open - shut == Catch::Approx(16.3).margin(0.7));
    CHECK(half < open - 1.0f);
    CHECK(half > shut + 3.0f);
    CHECK(level(0.0f, 40.0) - level(10.0f, 40.0) == Catch::Approx(0.0).margin(0.5));
}
