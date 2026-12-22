// Creative racks: bits, transients, rhythm, noise and resonance.
#include "gear/Registry.h"
#include "gear/cabs/BuiltInCab.h"
#include "gear/racks/Racks.h"
#include "support/RackFixtures.h"
#include "support/Signals.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <set>
#include <tuple>

using namespace openrig;
using namespace openrig::gear::racks;
using namespace openrig::test;

namespace {

float peakDb(const juce::AudioBuffer<float>& b, double from, double to, double sr = 48000.0)
{
    return dbOf(test::peak(b.getReadPointer(0, static_cast<int>(from * sr)), static_cast<int>((to - from) * sr)));
}

} // namespace

TEST_CASE("The bit crusher holds samples at its rate and rounds them to its bits", "[racks][creative]")
{
    // Sample Rate is how often the output takes a new value: count the changes in one second.
    for (const float rate : {1000.0f, 4000.0f, 12000.0f})
    {
        INFO(rate);
        BitCrusher crusher;
        set(crusher, "rate", rate);
        set(crusher, "bits", 16.0f);
        Runner runner(crusher);
        auto x = sine(333.0, 0.5f, 1.0);
        runner.run(x);
        int changes = 0;
        for (int i = 1; i < x.getNumSamples(); ++i)
            changes += x.getSample(0, i) != x.getSample(0, i - 1) ? 1 : 0;
        CHECK(changes <= static_cast<int>(rate) + 1);
        CHECK(changes >= static_cast<int>(rate * 0.97f)); // a few samples land on the value already held
        CHECK(rmsDb(x, 0, 0.1, 1.0) ==
              Catch::Approx(rmsDb(sine(333.0, 0.5f, 1.0), 0, 0.1, 1.0)).margin(1.5)); // and it is still the note
    }
    // Bits is the word length: at 4 bits every sample is a whole number of sixteenths of the full swing.
    {
        BitCrusher crusher;
        set(crusher, "rate", 48000.0f);
        set(crusher, "bits", 4.0f);
        Runner runner(crusher);
        auto x = sine(333.0, 0.9f, 0.5);
        runner.run(x);
        std::set<float> levels;
        for (int i = 0; i < x.getNumSamples(); ++i)
        {
            const float steps = x.getSample(0, i) * 8.0f;
            REQUIRE(steps == std::round(steps));
            levels.insert(steps);
        }
        CHECK(levels.size() <= 17);
        CHECK(levels.size() >= 13); // a 0.9 sine reaches most of them
    }
    // At the rig's own rate and 16 bits nothing is lost that a 16-bit file would keep.
    {
        BitCrusher crusher;
        set(crusher, "rate", 48000.0f);
        set(crusher, "bits", 16.0f);
        Runner runner(crusher);
        const auto dry = sine(333.0, 0.5f, 0.5);
        auto x = dry;
        runner.run(x);
        CHECK(maxAbsDiff(x, dry) <= 0.5f / 32768.0f + 1.0e-7f);
    }
    // Smooth rounds the stairs off: less of what the crushing added above the note.
    {
        const auto fizz = [](float smooth) {
            BitCrusher crusher;
            set(crusher, "rate", 3000.0f);
            set(crusher, "bits", 16.0f);
            set(crusher, "smooth", smooth);
            Runner runner(crusher);
            auto x = sine(200.0, 0.5f, 1.0);
            runner.run(x);
            return dbOf(toneBetween(x, 0, 2800.0, 0.2, 1.0)); // the first image of a 200 Hz note sampled at 3 kHz
        };
        CHECK(fizz(0.0f) > -45.0f);
        CHECK(fizz(100.0f) < fizz(0.0f) - 4.0f);
    }
}

TEST_CASE("The transient shaper changes a note's start and its tail, at any level", "[racks][creative]")
{
    struct Shape
    {
        float start, body, tail;
    };
    const auto shapeOf = [](float attack, float sustain, float level) {
        TransientShaper shaper;
        set(shaper, "attack", attack);
        set(shaper, "sustain", sustain);
        Runner runner(shaper);
        auto x = note(level);
        REQUIRE(runner.run(x) == 0);
        // The first 15 ms, a stretch soon after, and a stretch well into the tail.
        return Shape{peakDb(x, 0.2, 0.215), rmsDb(x, 0, 0.32, 0.40), rmsDb(x, 0, 0.9, 1.2)};
    };
    for (const float level : {0.5f, 0.016f}) // -6 and -36 dBFS: the same change at both
    {
        INFO(level);
        const auto plain = shapeOf(0.0f, 0.0f, level);
        REQUIRE(plain.start > -45.0f); // there is a note to shape
        REQUIRE(plain.tail > -75.0f);

        const auto sharper = shapeOf(100.0f, 0.0f, level), softer = shapeOf(-100.0f, 0.0f, level);
        CHECK(sharper.start > plain.start + 4.0f);
        CHECK(sharper.start < plain.start + TransientShaper::rangeDb + 0.5f);
        CHECK(softer.start < plain.start - 4.0f);
        CHECK(softer.start > plain.start - TransientShaper::rangeDb - 0.5f);
        // Attack leaves the rest of the note alone.
        CHECK(sharper.tail == Catch::Approx(plain.tail).margin(1.0));
        CHECK(softer.tail == Catch::Approx(plain.tail).margin(1.0));

        const auto longer = shapeOf(0.0f, 100.0f, level), shorter = shapeOf(0.0f, -100.0f, level);
        CHECK(longer.tail > plain.tail + 3.0f);
        CHECK(longer.tail < plain.tail + TransientShaper::rangeDb + 0.5f);
        CHECK(shorter.tail < plain.tail - 3.0f);
        CHECK(shorter.tail > plain.tail - TransientShaper::rangeDb - 0.5f); // quieter, not gone
        // Sustain leaves the start alone.
        CHECK(longer.start == Catch::Approx(plain.start).margin(1.0));
        CHECK(shorter.start == Catch::Approx(plain.start).margin(1.0));
    }
    // With both at zero nothing is changed at all.
    TransientShaper shaper;
    Runner runner(shaper);
    const auto dry = note(0.5f);
    auto x = dry;
    runner.run(x);
    CHECK(maxAbsDiff(x, dry) == 0.0f);
}

TEST_CASE("The rhythm gate opens for its share of each step, at its rate or the tempo's", "[racks][creative]")
{
    struct Seen
    {
        int steps;
        double open;
        float lowest;
    };
    const auto run = [](RhythmGate& gate, double bpm) {
        gate.setContext({bpm, 0.0, true});
        Runner runner(gate);
        juce::AudioBuffer<float> x(2, 4 * 48000);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < x.getNumSamples(); ++i)
                x.setSample(ch, i, 0.5f);
        REQUIRE(runner.run(x) == 0);
        Seen seen{0, 0.0, 1.0f};
        const int from = 48000; // after the first second
        for (int i = from; i < x.getNumSamples(); ++i)
        {
            const bool open = x.getSample(0, i) > 0.25f;
            seen.steps += open && x.getSample(0, i - 1) <= 0.25f ? 1 : 0;
            seen.open += open ? 1.0 : 0.0;
            seen.lowest = std::min(seen.lowest, x.getSample(0, i) / 0.5f);
        }
        seen.open /= x.getNumSamples() - from;
        return seen;
    };
    // Free: 4 steps a second, open for a quarter of each.
    {
        RhythmGate gate;
        set(gate, "sync", 0.0f);
        set(gate, "rate", 4.0f);
        set(gate, "gate", 25.0f);
        set(gate, "shape", 0.0f);
        const auto seen = run(gate, 120.0);
        CHECK(seen.steps == 12); // three seconds
        CHECK(seen.open == Catch::Approx(0.25).margin(0.01));
        CHECK(seen.lowest < 0.001f); // shut is shut
    }
    // To the tempo: sixteenths at 120 are 8 a second, at 90 they are 6; eighth triplets at 120 are 6.
    for (const auto& [sync, bpm, perSecond] : {std::tuple{4.0f, 120.0, 8}, std::tuple{4.0f, 90.0, 6},
                                               std::tuple{3.0f, 120.0, 6}, std::tuple{1.0f, 120.0, 2}})
    {
        INFO(sync << " at " << bpm);
        RhythmGate gate;
        set(gate, "sync", sync);
        set(gate, "rate", 23.0f); // ignored while synced
        const auto seen = run(gate, bpm);
        CHECK(seen.steps == perSecond * 3);
        CHECK(seen.open == Catch::Approx(0.5).margin(0.02));
    }
    // Depth is how far it shuts; at none the sound is untouched.
    {
        RhythmGate gate;
        set(gate, "depth", 50.0f);
        CHECK(run(gate, 120.0).lowest == Catch::Approx(0.5f).margin(0.01f));
        RhythmGate off;
        set(off, "depth", 0.0f);
        Runner runner(off);
        const auto dry = noise(0.5, 0.5f, 4);
        auto x = dry;
        runner.run(x);
        CHECK(maxAbsDiff(x, dry) == 0.0f);
    }
}

TEST_CASE("The noise floor adds hiss and hum at the levels on its knobs", "[racks][creative]")
{
    for (const double sr : {44100.0, 48000.0, 96000.0})
        for (const float colour : {0.0f, 1.0f, 2.0f})
        {
            INFO(sr << " Hz, colour " << colour);
            NoiseFloor floor;
            set(floor, "hiss", -40.0f);
            set(floor, "colour", colour);
            Runner runner(floor, sr);
            juce::AudioBuffer<float> x(2, static_cast<int>(5.0 * sr));
            x.clear();
            REQUIRE(runner.run(x) == 0);
            CHECK(rmsDb(x, 0, 0.5, 5.0, sr) == Catch::Approx(-40.0).margin(0.5));
            CHECK(rmsDb(x, 1, 0.5, 5.0, sr) == Catch::Approx(-40.0).margin(0.5));
            // Each side has its own hiss: it is wide, not a point in the middle.
            double both = 0.0, left = 0.0, right = 0.0;
            for (int i = static_cast<int>(0.5 * sr); i < x.getNumSamples(); ++i)
            {
                both += x.getSample(0, i) * x.getSample(1, i);
                left += x.getSample(0, i) * x.getSample(0, i);
                right += x.getSample(1, i) * x.getSample(1, i);
            }
            CHECK(std::abs(both / std::sqrt(left * right)) < 0.1);
        }
    // Hum: the level is the level of all of it, and it sits on the mains frequency chosen.
    for (const float mains : {0.0f, 1.0f})
    {
        INFO(mains);
        NoiseFloor floor;
        set(floor, "hissOn", 0.0f);
        set(floor, "humOn", 1.0f);
        set(floor, "hum", -50.0f);
        set(floor, "mains", mains);
        Runner runner(floor);
        juce::AudioBuffer<float> x(2, 3 * 48000);
        x.clear();
        runner.run(x);
        CHECK(rmsDb(x, 0, 1.0, 3.0) == Catch::Approx(-50.0).margin(0.2));
        const double hz = mains == 0.0f ? 50.0 : 60.0, other = mains == 0.0f ? 60.0 : 50.0;
        CHECK(toneBetween(x, 0, hz, 1.0, 3.0) > 50.0 * toneBetween(x, 0, other, 1.0, 3.0));
        CHECK(toneBetween(x, 0, 2.0 * hz, 1.0, 3.0) ==
              Catch::Approx(0.5 * toneBetween(x, 0, hz, 1.0, 3.0)).epsilon(0.03));
        CHECK(maxAbsDiff(x, x) == 0.0f);
        for (int i = 0; i < x.getNumSamples(); ++i)
            REQUIRE(x.getSample(0, i) == x.getSample(1, i)); // the same hum in both sides
    }
    // It is added under the signal, which goes through as it was; with both switches off nothing is added.
    {
        NoiseFloor floor;
        set(floor, "hiss", -40.0f);
        Runner runner(floor);
        const auto dry = sine(440.0, 0.5f, 3.0);
        auto x = dry;
        runner.run(x);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < x.getNumSamples(); ++i)
                x.setSample(ch, i, x.getSample(ch, i) - dry.getSample(ch, i));
        CHECK(rmsDb(x, 0, 0.5, 3.0) == Catch::Approx(-40.0).margin(0.5));

        NoiseFloor off;
        set(off, "hissOn", 0.0f);
        Runner offRunner(off);
        auto y = dry;
        offRunner.run(y);
        CHECK(maxAbsDiff(y, dry) == 0.0f);
    }
}

TEST_CASE("The resonator rings at the notes of its chord for as long as its decay says", "[racks][creative]")
{
    CHECK(Resonator::voiceHz(9, 1, 0, 0) == Catch::Approx(220.0));                // A, middle octave
    CHECK(Resonator::voiceHz(0, 0, 0, 0) == Catch::Approx(65.406).margin(0.001)); // the lowest note there is
    const auto ring = [](float key, float octave, float chord, float decay, float bright, double seconds,
                         double sr = 48000.0) {
        Resonator resonator;
        set(resonator, "key", key);
        set(resonator, "octave", octave);
        set(resonator, "chord", chord);
        set(resonator, "decay", decay);
        set(resonator, "bright", bright);
        set(resonator, "mix", 100.0f);
        Runner runner(resonator, sr);
        // Struck: a tenth of a second of noise, then left to ring.
        juce::AudioBuffer<float> x(2, static_cast<int>(seconds * sr));
        x.clear();
        const auto strike = noise(0.1, 0.5f, 9, sr);
        for (int ch = 0; ch < 2; ++ch)
            x.copyFrom(ch, 0, strike, ch, 0, strike.getNumSamples());
        REQUIRE(runner.run(x) == 0);
        return x;
    };
    // In tune: struck once, the loudest frequency near each voice is that voice's note, within 5 cents, at a dark
    // setting too (the filter in the loop would pull it flat if it weren't allowed for) and at any sample rate.
    for (const double sr : {44100.0, 48000.0, 96000.0})
        for (const float bright : {16000.0f, 3000.0f})
            for (const auto& [key, octave] : {std::pair{9.0f, 1.0f}, std::pair{0.0f, 0.0f}, std::pair{11.0f, 2.0f}})
            {
                if (bright < 16000.0f && octave == 2.0f)
                    continue; // that dark, a note this high is damped out before it can be measured (see below)
                INFO(sr << " Hz, bright " << bright << ", key " << key << ", octave " << octave);
                const auto x = ring(key, octave, 0.0f, 6.0f, bright, 3.0, sr);
                const double want = Resonator::voiceHz(static_cast<int>(key), static_cast<int>(octave), 0, 0);
                double best = 0.0, bestCents = 0.0;
                for (double cents = -40.0; cents <= 40.0; cents += 1.0)
                    if (const double a = toneBetween(x, 0, want * std::exp2(cents / 1200.0), 0.5, 3.0, sr); a > best)
                    {
                        best = a;
                        bestCents = cents;
                    }
                CHECK(std::abs(bestCents) <= 5.0);
                CHECK(dbOf(best) > -70.0f); // and it is there to be heard
            }
    // Decay is the time the note takes to fall 60 dB: half of it is 30 dB. True of the note itself at a darker setting
    // too, where the filter would otherwise shorten it.
    for (const float bright : {16000.0f, 2500.0f})
        for (const float decay : {1.0f, 3.0f})
        {
            INFO("bright " << bright << ", decay " << decay);
            const auto x = ring(9.0f, 1.0f, 0.0f, decay, bright, decay + 0.6);
            const double early = toneBetween(x, 0, 220.0, 0.2, 0.5),
                         late = toneBetween(x, 0, 220.0, 0.2 + decay * 0.5, 0.5 + decay * 0.5);
            REQUIRE(dbOf(early) > -80.0f);
            CHECK(dbOf(early) - dbOf(late) == Catch::Approx(30.0).margin(2.0));
        }
    // The chord: on C, a major chord rings at E and a minor one at E flat.
    {
        const double e = Resonator::voiceHz(0, 1, 2, 1), eFlat = Resonator::voiceHz(0, 1, 3, 1);
        CHECK(e == Catch::Approx(130.813 * std::exp2(4.0 / 12.0)).margin(0.01));
        const auto major = ring(0.0f, 1.0f, 2.0f, 4.0f, 16000.0f, 2.0),
                   minor = ring(0.0f, 1.0f, 3.0f, 4.0f, 16000.0f, 2.0);
        CHECK(dbOf(toneBetween(major, 0, e, 0.5, 2.0)) > dbOf(toneBetween(major, 0, eFlat, 0.5, 2.0)) + 20.0f);
        CHECK(dbOf(toneBetween(minor, 0, eFlat, 0.5, 2.0)) > dbOf(toneBetween(minor, 0, e, 0.5, 2.0)) + 20.0f);
    }
    // Spread puts the voices left and right; at none both sides are the same.
    {
        Resonator narrow;
        set(narrow, "spread", 0.0f);
        set(narrow, "mix", 100.0f);
        Runner runner(narrow);
        auto x = noise(1.0, 0.3f, 5);
        runner.run(x);
        CHECK(sideDb(x, 0.2, 1.0) < -100.0f);
        Resonator wide;
        set(wide, "spread", 100.0f);
        set(wide, "mix", 100.0f);
        Runner wideRunner(wide);
        auto y = noise(1.0, 0.3f, 5);
        wideRunner.run(y);
        CHECK(sideDb(y, 0.2, 1.0) > rmsDb(y, 0, 0.2, 1.0) - 12.0f);
        // Noise comes out near the level it went in (lower, as Bright takes the top off each voice), not far above
        // or far below it, however long the ring.
        for (const float decay : {0.05f, 8.0f})
        {
            INFO(decay);
            Resonator level;
            set(level, "decay", decay);
            set(level, "mix", 100.0f);
            Runner levelRunner(level);
            auto z = noise(3.0, 0.3f, 5);
            levelRunner.run(z);
            const float in = rmsDb(noise(3.0, 0.3f, 5), 0, 2.0, 3.0), out = rmsDb(z, 0, 2.0, 3.0);
            CHECK(out < in + 6.0f); // at the shortest ring the six voices are six copies of the input, which add up
            CHECK(out > in - 12.0f);
        }
        // Bright set far below a note damps that note, as it would a string: it dies sooner than Decay says, never
        // later.
        {
            const auto dark = ring(11.0f, 2.0f, 0.0f, 6.0f, 500.0f, 3.5),
                       open = ring(11.0f, 2.0f, 0.0f, 6.0f, 16000.0f, 3.5);
            const double hz = Resonator::voiceHz(11, 2, 0, 0);
            CHECK(dbOf(toneBetween(open, 0, hz, 2.5, 3.5)) > -75.0f);
            CHECK(dbOf(toneBetween(dark, 0, hz, 2.5, 3.5)) < dbOf(toneBetween(open, 0, hz, 2.5, 3.5)) - 30.0f);
        }
    }
    // A note held on one of its own notes rings loud, but not without limit.
    {
        Resonator resonator;
        set(resonator, "key", 9.0f);
        set(resonator, "octave", 1.0f);
        set(resonator, "chord", 0.0f);
        set(resonator, "decay", 8.0f);
        set(resonator, "mix", 100.0f);
        Runner runner(resonator);
        auto x = sine(220.0, 1.0f, 6.0);
        runner.run(x);
        CHECK(test::peak(x.getReadPointer(0), x.getNumSamples()) <= 2.001f);
        CHECK(rmsDb(x, 0, 5.0, 6.0) > -6.0f); // loud, as it should be
    }
}
