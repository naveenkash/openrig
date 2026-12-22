// The table-driven and voice pedals: what each one does to a note.
#include "dsp/NoteFollower.h"
#include "gear/stomps/DrivePedals.h"
#include "gear/stomps/EchoPedals.h"
#include "gear/stomps/ModPedals.h"
#include "gear/stomps/VoicePedals.h"
#include "support/RackFixtures.h"
#include "support/Signals.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string_view>

using namespace openrig;
using namespace openrig::gear;
using namespace openrig::test;

namespace {

template <typename Model> const Model& modelNamed(const std::vector<Model>& models, std::string_view type)
{
    for (const auto& m : models)
        if (type == m.type)
            return m;
    FAIL("no model " << type);
    return models.front();
}

// Harmonics 2..12 of a tone against its fundamental, in dB.
double harmonicsDb(const juce::AudioBuffer<float>& b, double freq)
{
    double sum = 0.0;
    for (int h = 2; h <= 12; ++h)
        sum += std::pow(toneBetween(b, 0, freq * h, 0.3, 0.9), 2.0);
    return 10.0 * std::log10(sum / std::pow(toneBetween(b, 0, freq, 0.3, 0.9), 2.0));
}

} // namespace

TEST_CASE("Every drive pedal distorts more as Drive comes up, and stays audible at both ends", "[stomps][drive]")
{
    for (const auto& m : driveModels())
    {
        INFO(m.type);
        const bool clean = std::string_view(m.type) == "boost.clean";
        auto play = [&](float drive, float loudness = 0.25f) {
            DrivePedal pedal(m);
            set(pedal, "drive", drive);
            Runner r(pedal);
            auto x = sine(220.0, loudness, 1.0);
            CHECK(r.run(x) == 0);
            return x;
        };
        const auto low = play(0.0f), high = play(10.0f);
        CHECK(rmsDb(low, 0, 0.3, 0.9) > -50.0f);
        CHECK(rmsDb(high, 0, 0.3, 0.9) > -30.0f);
        if (clean)
        {
            CHECK(harmonicsDb(high, 220.0) < -30.0); // louder, not dirtier
            CHECK(rmsDb(high, 0, 0.3, 0.9) > rmsDb(low, 0, 0.3, 0.9) + 8.0f);
        }
        else
            CHECK(harmonicsDb(high, 220.0) > -30.0);
        if (m.clip != Clip::Octave && !clean) // the octave fuzz is all harmonics at any setting
        {
            // A hard-picked note is already flat out in the heavy ones at
            // any setting; on a quiet one the knob's whole travel shows.
            const float quiet = m.clip == Clip::Gated ? 0.04f : 0.01f; // the torn one plays nothing at 0.01
            CHECK(harmonicsDb(play(10.0f, quiet), 220.0) > harmonicsDb(play(0.0f, quiet), 220.0) + 3.0);
        }
    }
}

TEST_CASE("The special fuzzes do what their names say", "[stomps][drive]")
{
    SECTION("the octave fuzz is loudest an octave up")
    {
        DrivePedal pedal(modelNamed(driveModels(), "fuzz.octave"));
        Runner r(pedal);
        auto x = sine(440.0, 0.25f, 1.0);
        r.run(x);
        CHECK(toneBetween(x, 0, 880.0, 0.3, 0.9) > toneBetween(x, 0, 440.0, 0.3, 0.9));
    }
    SECTION("the torn fuzz shuts off when the note gets quiet; the others don't")
    {
        auto drop = [](const char* type) {
            DrivePedal pedal(modelNamed(driveModels(), type));
            Runner r(pedal);
            auto loud = sine(220.0, 0.2f, 0.5);
            r.run(loud);
            auto quiet = sine(220.0, 0.002f, 0.5); // 40 dB down
            r.run(quiet);
            return rmsDb(loud, 0, 0.2, 0.5) - rmsDb(quiet, 0, 0.3, 0.5);
        };
        CHECK(drop("fuzz.torn") > 60.0f);
        CHECK(drop("fuzz.wall") < 25.0f);
    }
    SECTION("the bass drive keeps the low string's own level")
    {
        DrivePedal pedal(modelNamed(driveModels(), "dist.bass"));
        set(pedal, "drive", 10.0f);
        Runner r(pedal);
        auto x = sine(45.0, 0.25f, 1.0);
        const auto dry = x;
        r.run(x);
        CHECK(20.0 * std::log10(toneBetween(x, 0, 45.0, 0.3, 0.9) / toneBetween(dry, 0, 45.0, 0.3, 0.9)) > -10.0);
    }
}

TEST_CASE("The tremolo moves the level at its rate, free or in time", "[stomps][modulation]")
{
    // The level's own spectrum: the envelope's strength at a rate.
    auto wobble = [](TremoloPedal& t, double hz) {
        Runner r(t);
        auto x = sine(1000.0, 0.5f, 4.0);
        r.run(x);
        double re = 0.0, im = 0.0;
        int k = 0;
        for (int at = 48000; at + 480 <= x.getNumSamples(); at += 480, ++k)
        {
            const double level = test::rms(x.getReadPointer(0, at), 480), t0 = k * 0.01;
            re += level * std::cos(2.0 * std::numbers::pi * hz * t0);
            im += level * std::sin(2.0 * std::numbers::pi * hz * t0);
        }
        return std::hypot(re, im) / k;
    };
    TremoloPedal free;
    set(free, "rate", 5.0f);
    set(free, "depth", 10.0f);
    CHECK(wobble(free, 5.0) > 0.05);
    CHECK(wobble(free, 5.0) > 10.0 * wobble(free, 3.0));

    TremoloPedal synced;
    set(synced, "sync", 3.0f); // eighths at 90 bpm: 3 a second
    engine::ProcessContext context;
    context.bpm = 90.0;
    synced.setContext(context);
    CHECK(wobble(synced, 3.0) > 10.0 * wobble(synced, 5.0));

    TremoloPedal still;
    set(still, "depth", 0.0f);
    Runner r(still);
    auto x = sine(220.0, 0.5f, 0.2);
    const auto dry = x;
    r.run(x);
    CHECK(maxAbsDiff(x, dry) < 1.0e-6f);
}

TEST_CASE("The phasers sweep notches through the sound, and Vibrato removes the dry signal", "[stomps][modulation]")
{
    for (const auto& m : phaserModels())
    {
        INFO(m.type);
        // A steady tone rises and falls as the notches pass it; in Vibrato
        // the level hardly moves.
        auto swing = [&](float mode) {
            PhaserPedal p(m);
            set(p, "speed", 1.0f);
            set(p, "depth", 10.0f);
            p.params().set("feedback", 0.0f); // if it has one
            set(p, "mode", mode);
            Runner r(p);
            auto x = sine(600.0, 0.3f, 3.0);
            r.run(x);
            float lowest = 100.0f, highest = -200.0f;
            for (double t = 1.0; t < 2.95; t += 0.02)
            {
                const float db = rmsDb(x, 0, t, t + 0.02);
                lowest = std::min(lowest, db);
                highest = std::max(highest, db);
            }
            return highest - lowest;
        };
        CHECK(swing(0.0f) > 6.0f);
        CHECK(swing(1.0f) < 2.0f);
    }
}

TEST_CASE("Swept delays: the vibrato bends the pitch, the flanger combs, the chorus thickens", "[stomps][modulation]")
{
    auto play = [](const char* type, const char* knob, float value) {
        SweptDelayPedal p(modelNamed(sweptDelayModels(), type));
        set(p, knob, value);
        Runner r(p);
        auto x = sine(1000.0, 0.3f, 2.0);
        r.run(x);
        return x;
    };
    // Energy off the tone itself is the pitch moving.
    auto carrier = [](const juce::AudioBuffer<float>& x) {
        return toneBetween(x, 0, 1000.0, 1.0, 2.0) / (std::numbers::sqrt2 * rms(x.getReadPointer(0, 48000), 47000));
    };
    CHECK(carrier(play("vibrato", "depth", 0.0f)) > 0.98);
    CHECK(carrier(play("vibrato", "depth", 10.0f)) < 0.8);
    CHECK(rmsDb(play("vibrato", "depth", 10.0f), 0, 1.0, 2.0) ==
          Catch::Approx(rmsDb(sine(1000.0, 0.3f, 2.0), 0, 1.0, 2.0)).margin(1.0));

    auto swing = [&](const juce::AudioBuffer<float>& x) {
        float lowest = 100.0f, highest = -200.0f;
        for (double t = 0.2; t < 1.95; t += 0.02)
        {
            lowest = std::min(lowest, rmsDb(x, 0, t, t + 0.02));
            highest = std::max(highest, rmsDb(x, 0, t, t + 0.02));
        }
        return highest - lowest;
    };
    CHECK(swing(play("flanger", "depth", 8.0f)) > 10.0f);
    CHECK(swing(play("chorus.analog", "depth", 8.0f)) > 6.0f);
}

TEST_CASE("The envelope filter opens with harder picking", "[stomps][filter]")
{
    auto topAgainstLow = [](float level, float direction) {
        EnvelopeFilterPedal p;
        set(p, "direction", direction);
        Runner r(p);
        auto x = sine(150.0, level, 1.0);
        const auto high = sine(1500.0, level * 0.3f, 1.0);
        for (int ch = 0; ch < 2; ++ch)
            x.addFrom(ch, 0, high, ch, 0, x.getNumSamples());
        r.run(x);
        return dbOf(toneBetween(x, 0, 1500.0, 0.4, 0.9) / toneBetween(x, 0, 150.0, 0.4, 0.9));
    };
    CHECK(topAgainstLow(0.4f, 0.0f) > topAgainstLow(0.01f, 0.0f) + 12.0f);
    CHECK(topAgainstLow(0.01f, 1.0f) > topAgainstLow(0.4f, 1.0f) + 12.0f); // Down goes the other way
}

TEST_CASE("The note follower names every note from the low E up", "[stomps][pitch]")
{
    for (const double sr : {44100.0, 48000.0, 96000.0})
        for (int midi = 40; midi <= 84; ++midi)
        {
            INFO(midi << " at " << sr);
            const double hz = 440.0 * std::exp2((midi - 69) / 12.0);
            dsp::NoteFollower f;
            f.prepare(sr);
            // A string: overtones as strong as the note itself.
            float heard = 0.0f;
            for (int i = 0; i < static_cast<int>(0.15 * sr); ++i)
            {
                const double w = 2.0 * std::numbers::pi * hz * i / sr;
                heard =
                    f.process(static_cast<float>(0.1 * (std::sin(w) + std::sin(2 * w + 0.4) + 0.6 * std::sin(3 * w))));
            }
            CHECK(heard == Catch::Approx(midi).margin(0.4));
            // Silence keeps the last note.
            for (int i = 0; i < 9600; ++i)
                heard = f.process(0.0f);
            CHECK(heard == Catch::Approx(midi).margin(0.4));
        }
}

TEST_CASE("The octaver plays the note one and two octaves down", "[stomps][pitch]")
{
    for (const double hz : {110.0, 196.0, 330.0})
    {
        INFO(hz);
        auto play = [&](const char* on) {
            OctaverPedal p;
            for (const char* id : {"down1", "down2", "up", "dry"})
                set(p, id, 0.0f);
            set(p, on, 10.0f);
            Runner r(p);
            auto x = sine(hz, 0.3f, 1.0);
            r.run(x);
            return x;
        };
        const auto one = play("down1"), two = play("down2"), up = play("up");
        CHECK(toneBetween(one, 0, hz / 2, 0.3, 0.9) > 0.05);
        CHECK(toneBetween(one, 0, hz / 2, 0.3, 0.9) > 4.0 * toneBetween(one, 0, hz, 0.3, 0.9));
        CHECK(toneBetween(two, 0, hz / 4, 0.3, 0.9) > 0.02);
        CHECK(toneBetween(up, 0, hz * 2, 0.3, 0.9) > 4.0 * toneBetween(up, 0, hz, 0.3, 0.9));
    }
}

TEST_CASE("Pitch Bend: heel down is the guitar itself, toe down is the chosen interval", "[stomps][pitch]")
{
    const auto dry = sine(330.0, 0.3f, 1.0);
    PitchBendPedal heel;
    Runner atHeel(heel);
    auto x = dry;
    atHeel.run(x);
    CHECK(maxAbsDiff(x, dry) == 0.0f);

    for (int interval = 0; interval < 10; ++interval)
    {
        INFO(interval);
        PitchBendPedal toe;
        set(toe, "position", 100.0f);
        set(toe, "interval", static_cast<float>(interval));
        Runner r(toe);
        x = dry;
        r.run(x);
        const double to = 330.0 * std::exp2(PitchBendPedal::toeSemitones(interval) / 12.0);
        // The shifter's crossfades spread the tone over lines a grain rate
        // apart (|1 - ratio| / 35 ms), so the strongest is within half of that.
        const double spread = std::max(0.04 * to, 0.5 * std::abs(1.0 - to / 330.0) / 0.035);
        double near = 0.0;
        for (double hz = to - spread; hz <= to + spread; hz += 1.0)
            near = std::max(near, toneBetween(x, 0, hz, 0.3, 0.9));
        CHECK(near > 0.08);
        CHECK(near > 3.0 * toneBetween(x, 0, 330.0, 0.3, 0.9));
    }
}

TEST_CASE("The harmony stays in the key", "[stomps][pitch]")
{
    enum { ThirdUp = 6, FifthUp = 8, OctaveUp = 10, ThirdDown = 5, SixthDown = 2, OctaveDown = 1 };
    const int c = 0, a = 9, major = 0, minor = 1;
    // C major: a third over C is E, over D is F, over A is C.
    CHECK(HarmonyPedal::shiftFor(ThirdUp, 60, c, major) == 4);
    CHECK(HarmonyPedal::shiftFor(ThirdUp, 62, c, major) == 3);
    CHECK(HarmonyPedal::shiftFor(ThirdUp, 69, c, major) == 3);
    CHECK(HarmonyPedal::shiftFor(FifthUp, 71, c, major) == 6); // B to F
    CHECK(HarmonyPedal::shiftFor(ThirdDown, 60, c, major) == -3);
    CHECK(HarmonyPedal::shiftFor(SixthDown, 60, c, major) == -8);
    CHECK(HarmonyPedal::shiftFor(ThirdUp, 69, a, minor) == 3);
    for (int note = 40; note < 88; ++note)
        for (int key = 0; key < 12; ++key)
            for (int scale = 0; scale < 5; ++scale)
            {
                CHECK(HarmonyPedal::shiftFor(OctaveUp, note, key, scale) == 12);
                CHECK(HarmonyPedal::shiftFor(OctaveDown, note, key, scale) == -12);
                CHECK(HarmonyPedal::shiftFor(0, note, key, scale) == 0);
            }

    // And as it sounds: A played in C major, a third up, is C.
    HarmonyPedal p;
    set(p, "dry", 0.0f);
    set(p, "level1", 100.0f);
    Runner r(p);
    auto x = sine(440.0, 0.3f, 1.5);
    CHECK(r.run(x) == 0);
    double third = 0.0;
    for (double hz = 515.0; hz <= 531.0; hz += 2.0)
        third = std::max(third, toneBetween(x, 0, hz, 0.5, 1.4));
    CHECK(third > 0.1);
    CHECK(third > 4.0 * toneBetween(x, 0, 440.0, 0.5, 1.4));
}

TEST_CASE("The acoustic body lifts the lows and thins the pickup's midrange", "[stomps][filter]")
{
    auto level = [](double hz, float body) {
        AcousticPedal p;
        set(p, "body", body);
        Runner r(p);
        auto x = sine(hz, 0.1f, 1.0);
        r.run(x);
        return rmsDb(x, 0, 0.4, 0.9);
    };
    CHECK(level(105.0, 10.0f) > level(105.0, 0.0f) + 6.0f);
    CHECK(level(750.0, 5.0f) < level(105.0, 5.0f) - 8.0f);
    CHECK(level(750.0, 5.0f) > -50.0f);
}

TEST_CASE("Swell fades every note in", "[stomps][dynamics]")
{
    SwellPedal p;
    set(p, "attack", 200.0f);
    Runner r(p);
    // Two notes, half a second apart.
    auto x = noise(1.2, 0.0f);
    for (int i = 0; i < x.getNumSamples(); ++i)
    {
        const double t = std::fmod(i / 48000.0, 0.6);
        const auto v = static_cast<float>(0.4 * std::exp(-t / 0.5) * std::sin(2.0 * std::numbers::pi * 220.0 * t));
        x.setSample(0, i, v);
        x.setSample(1, i, v);
    }
    const auto dry = x;
    r.run(x);
    for (const double start : {0.0, 0.6})
    {
        INFO(start);
        CHECK(rmsDb(x, 0, start + 0.012, start + 0.03) < rmsDb(dry, 0, start + 0.012, start + 0.03) - 12.0f);
        CHECK(rmsDb(x, 0, start + 0.3, start + 0.5) ==
              Catch::Approx(rmsDb(dry, 0, start + 0.3, start + 0.5)).margin(1.0));
    }
}

TEST_CASE("Echo pedals repeat at their time and never run away", "[stomps][delay]")
{
    for (const auto& m : echoModels())
    {
        INFO(m.type);
        EchoPedal p(m);
        set(p, "time", 250.0f);
        set(p, "wobble", 0.0f);
        set(p, "mix", 100.0f);
        set(p, "repeats", 6.0f);
        Runner r(p);
        auto x = noise(1.5, 0.0f);
        for (int i = 0; i < 960; ++i) // a 20 ms burst
            for (int ch = 0; ch < 2; ++ch)
                x.setSample(ch, i, 0.4f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 600.0 * i / 48000.0)));
        CHECK(r.run(x) == 0);
        const float first = rmsDb(x, 0, 0.25, 0.30), second = rmsDb(x, 0, 0.50, 0.55), third = rmsDb(x, 0, 0.75, 0.80);
        CHECK(first > -30.0f);
        CHECK(rmsDb(x, 0, 0.05, 0.24) < first - 40.0f); // nothing before the first repeat
        CHECK(second < first);
        CHECK(third < second);
        CHECK(third > -70.0f);

        // Repeats at full feeds itself, but stays at a level the ears survive.
        EchoPedal wild(m);
        set(wild, "repeats", 10.0f);
        set(wild, "time", 60.0f);
        Runner w(wild);
        auto loud = noise(1.0, 0.9f);
        w.run(loud);
        auto silence = noise(8.0, 0.0f);
        w.run(silence);
        CHECK(test::peak(silence.getReadPointer(0), silence.getNumSamples()) < 1.5f);
    }
    // In time: dotted eighths at 120 bpm are 375 ms.
    EchoPedal p(modelNamed(echoModels(), "echo.analog"));
    set(p, "sync", 2.0f);
    set(p, "mix", 100.0f);
    engine::ProcessContext context;
    context.bpm = 120.0;
    p.setContext(context);
    Runner r(p);
    auto x = noise(0.6, 0.0f);
    x.setSample(0, 0, 1.0f);
    r.run(x);
    CHECK(rmsDb(x, 0, 0.375, 0.39) > rmsDb(x, 0, 0.1, 0.37) + 20.0f);
}

TEST_CASE("The spring reverb rings, drips and dies away at every rate", "[stomps][reverb]")
{
    for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0})
    {
        INFO(sr);
        SpringReverbPedal p;
        set(p, "mix", 100.0f);
        set(p, "decay", 1.5f);
        Runner r(p, sr);
        juce::AudioBuffer<float> x(2, static_cast<int>(2.6 * sr));
        x.clear();
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < static_cast<int>(0.002 * sr); ++i)
                x.setSample(ch, i, 0.7f);
        CHECK(r.run(x) == 0);
        const float early = rmsDb(x, 0, 0.05, 0.25, sr), late = rmsDb(x, 0, 1.55, 1.75, sr);
        CHECK(early > -50.0f);
        CHECK(late < early - 25.0f); // Decay is the time to fall 60 dB; the filters only shorten it
        CHECK(late > early - 110.0f);
        // Left and right are different springs.
        CHECK(maxAbsDiff(x, [&] {
                  auto swapped = x;
                  swapped.copyFrom(0, 0, x, 1, 0, x.getNumSamples());
                  swapped.copyFrom(1, 0, x, 0, 0, x.getNumSamples());
                  return swapped;
              }()) > 0.001f);
    }
}
