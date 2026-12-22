// The synthesiser and tone racks: what each one does to a note.
#include "gear/racks/RackSynth.h"
#include "gear/racks/RackTone.h"
#include "support/RackFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace openrig;
using namespace openrig::gear::racks;
using namespace openrig::test;

TEST_CASE("The audio modulator puts sidebands either side of the note", "[racks][tone]")
{
    for (const float type : {0.0f, 1.0f})
    {
        INFO((type == 0.0f ? "AM" : "FM"));
        AudioModulator m;
        set(m, "type", type);
        set(m, "frequency", 100.0f);
        set(m, "amount", type == 0.0f ? 80.0f : 40.0f);
        Runner r(m);
        auto x = sine(1000.0, 0.3f, 1.0);
        r.run(x);
        CHECK(toneBetween(x, 0, 900.0, 0.3, 0.9) > 0.05);
        CHECK(toneBetween(x, 0, 1100.0, 0.3, 0.9) > 0.05);
        CHECK(toneBetween(x, 0, 950.0, 0.3, 0.9) < 0.005);
        // Only FM reaches the second pair.
        CHECK((toneBetween(x, 0, 1200.0, 0.3, 0.9) > 0.01) == (type == 1.0f));
    }
}

TEST_CASE("The formant filter's vowels each have their own peaks", "[racks][tone]")
{
    auto level = [](float vowel, double hz) {
        FormantFilter f;
        set(f, "from", vowel);
        set(f, "to", vowel);
        set(f, "move", 0.0f);
        Runner r(f);
        auto x = sine(hz, 0.1f, 0.6);
        r.run(x);
        return rmsDb(x, 0, 0.3, 0.6);
    };
    const float a = 0.0f, i = 2.0f;
    CHECK(level(a, 730.0) > level(a, 300.0) + 8.0f);
    CHECK(level(i, 300.0) > level(i, 730.0) + 8.0f);
    CHECK(level(i, 2290.0) > level(a, 1700.0) + 3.0f);
    CHECK(level(a, 730.0) > -30.0f);
}

TEST_CASE("The step filter holds each step for its note length", "[racks][tone]")
{
    StepFilter f;
    for (int s = 1; s <= StepFilter::steps; ++s)
        set(f, ("step" + std::to_string(s)).c_str(), s % 2 == 1 ? 0.0f : 100.0f);
    set(f, "glide", 0.0f);
    set(f, "resonance", 0.0f);
    set(f, "sync", 1.0f); // eighths at 120 bpm: a quarter of a second
    engine::ProcessContext context;
    context.bpm = 120.0;
    f.setContext(context);
    Runner r(f);
    auto x = sine(2000.0, 0.3f, 2.0);
    r.run(x);
    for (int s = 0; s < 8; ++s)
    {
        INFO(s);
        const float db = rmsDb(x, 0, s * 0.25 + 0.05, s * 0.25 + 0.2);
        if (s % 2 == 0)
            CHECK(db < -45.0f);
        else
            CHECK(db > -20.0f);
    }
}

TEST_CASE("The console EQ is flat until a band is turned, then gives what its knob says", "[racks][tone]")
{
    ConsoleEq flat;
    Runner f(flat);
    auto x = noise(0.3, 0.3f);
    const auto dry = x;
    f.run(x);
    CHECK(maxAbsDiff(x, dry) == 0.0f);

    auto change = [](const char* knob, float value, double hz) {
        ConsoleEq eq;
        set(eq, knob, value);
        Runner r(eq);
        auto y = sine(hz, 0.05f, 1.0);
        r.run(y);
        return rmsDb(y, 0, 0.4, 0.9) - rmsDb(sine(hz, 0.05f, 1.0), 0, 0.4, 0.9);
    };
    CHECK(change("lowGain", 12.0f, 30.0) == Catch::Approx(12.0).margin(1.5));
    CHECK(change("lowMidGain", -12.0f, 360.0) == Catch::Approx(-12.0).margin(0.5));
    CHECK(change("highMidGain", 12.0f, 3300.0) == Catch::Approx(12.0).margin(0.5));
    CHECK(change("highGain", 12.0f, 18000.0) == Catch::Approx(12.0).margin(1.5));
    CHECK(change("lowCut", 4.0f, 75.0) < -20.0f);
    CHECK(change("lowCut", 4.0f, 3000.0) == Catch::Approx(0.0).margin(0.5));
}

TEST_CASE("The saturator adds harmonics with drive, its own set for each type", "[racks][tone]")
{
    auto harmonic = [](float type, float drive, int h) {
        Saturator s;
        set(s, "type", type);
        set(s, "drive", drive);
        Runner r(s);
        auto x = sine(300.0, 0.3f, 1.0);
        r.run(x);
        return dbOf(toneBetween(x, 0, 300.0 * h, 0.3, 0.9) / toneBetween(x, 0, 300.0, 0.3, 0.9));
    };
    for (const float type : {0.0f, 1.0f, 2.0f, 3.0f})
    {
        INFO(type);
        CHECK(harmonic(type, 30.0f, 3) > harmonic(type, 0.0f, 3) + 10.0f);
    }
    CHECK(harmonic(0.0f, 18.0f, 2) > -35.0f); // a tube is lopsided: even harmonics
    CHECK(harmonic(1.0f, 18.0f, 2) < -70.0f); // the others are not
}

TEST_CASE("The cassette deck ages: darker, hissing, wavering", "[racks][tone]")
{
    auto quiet = [](float hiss) {
        CassetteDeck c;
        set(c, "hiss", hiss);
        Runner r(c);
        auto x = noise(1.0, 0.0f);
        r.run(x);
        return rmsDb(x, 0, 0.2, 1.0);
    };
    CHECK(quiet(0.0f) < -150.0f);
    CHECK(quiet(10.0f) > -70.0f);
    CHECK(quiet(10.0f) < -40.0f);

    auto top = [](float age) {
        CassetteDeck c;
        set(c, "age", age);
        for (const char* id : {"wow", "flutter", "hiss", "dropouts"})
            set(c, id, 0.0f);
        Runner r(c);
        auto x = sine(8000.0, 0.05f, 1.0);
        r.run(x);
        return rmsDb(x, 0, 0.3, 0.9);
    };
    CHECK(top(0.0f) > top(10.0f) + 12.0f);

    auto steadiness = [](float wow) {
        CassetteDeck c;
        for (const char* id : {"flutter", "hiss", "dropouts"})
            set(c, id, 0.0f);
        set(c, "wow", wow);
        Runner r(c);
        auto x = sine(3000.0, 0.2f, 3.0);
        r.run(x);
        return toneBetween(x, 0, 3000.0, 1.0, 3.0) / (std::numbers::sqrt2 * rms(x.getReadPointer(0, 48000), 96000));
    };
    CHECK(steadiness(0.0f) > 0.98);
    CHECK(steadiness(10.0f) < 0.9);
}
