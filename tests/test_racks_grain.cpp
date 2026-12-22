// Creative racks that replay what was just played.
#include "gear/Registry.h"
#include "gear/cabs/BuiltInCab.h"
#include "gear/racks/Racks.h"
#include "support/RackFixtures.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <numbers>
#include <random>

using namespace openrig;
using namespace openrig::gear::racks;
using namespace openrig::test;

namespace {

// Noise that is different in each side, so a test also shows that left stays left.
juce::AudioBuffer<float> stereoNoise(double seconds, float level, unsigned seed = 3, double sr = 48000.0)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(seconds * sr));
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> dist(-level, level);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        b.setSample(0, i, dist(rng));
        b.setSample(1, i, dist(rng));
    }
    return b;
}

// Runs `x` through a block in two goes, calling `between` after the first `at` samples (a whole number of blocks).
template <typename Fn> void runWithChange(Runner& runner, juce::AudioBuffer<float>& x, int at, Fn&& between)
{
    REQUIRE(at % runner.maxBlock == 0);
    juce::AudioBuffer<float> first(x.getArrayOfWritePointers(), 2, 0, at),
        rest(x.getArrayOfWritePointers(), 2, at, x.getNumSamples() - at);
    REQUIRE(runner.run(first) == 0);
    between();
    REQUIRE(runner.run(rest) == 0);
}

// The note heard, in Hz, from how often the wave crosses zero going up. Grains played at another pitch start
// each at its own point in the wave, so their energy sits beside the new note, not on one exact frequency.
double pitchBetween(const juce::AudioBuffer<float>& b, double from, double to, double sr = 48000.0)
{
    int crossings = 0;
    for (int i = static_cast<int>(from * sr) + 1; i < static_cast<int>(to * sr); ++i)
        crossings += b.getSample(0, i - 1) < 0.0f && b.getSample(0, i) >= 0.0f ? 1 : 0;
    return crossings / (to - from);
}

} // namespace

TEST_CASE("The grain delay repeats the sound after its time, in grains that can be pitched, reversed and frozen",
          "[racks][creative]")
{
    // Time is the delay: with nothing else changed, what comes out is what went in that long ago, both sides.
    for (const double sr : {44100.0, 48000.0, 96000.0})
        for (const float ms : {100.0f, 250.0f, 1000.0f})
        {
            INFO(sr << " Hz, " << ms << " ms");
            GrainDelay delay;
            set(delay, "time", ms);
            set(delay, "feedback", 0.0f);
            set(delay, "mix", 100.0f);
            Runner runner(delay, sr);
            const auto dry = stereoNoise(2.0, 0.5f, 3, sr);
            auto x = dry;
            REQUIRE(runner.run(x) == 0);
            const int d = static_cast<int>(std::lround(ms * 0.001 * sr));
            float worst = 0.0f, loudest = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = d + static_cast<int>(0.1 * sr); i < x.getNumSamples(); ++i)
                {
                    worst = std::max(worst, std::abs(x.getSample(ch, i) - dry.getSample(ch, i - d)));
                    loudest = std::max(loudest, std::abs(x.getSample(ch, i)));
                }
            CHECK(worst < 1.0e-5f);
            CHECK(loudest > 0.4f);
        }
    // Pitch: an octave up is twice the frequency, an octave down half.
    for (const auto& [semitones, heard] :
         {std::pair{12.0f, 440.0}, std::pair{-12.0f, 110.0}, std::pair{7.0f, 220.0 * std::exp2(7.0 / 12.0)}})
    {
        INFO(semitones);
        GrainDelay delay;
        set(delay, "pitch", semitones);
        set(delay, "size",
            250.0f); // long grains: each holds many cycles of the note, so the joins between them count for little
        set(delay, "feedback", 0.0f);
        set(delay, "mix", 100.0f);
        Runner runner(delay);
        auto x = sine(220.0, 0.5f, 3.0);
        runner.run(x);
        CHECK(pitchBetween(x, 1.0, 3.0) == Catch::Approx(heard).epsilon(0.06));
        CHECK(rmsDb(x, 0, 1.0, 3.0) > -16.0f); // and it is there to be heard
    }
    // Reverse: each grain plays backwards. At the middle of a grain it alone is heard, at full level, and it has
    // by then gone back half a grain from where it started.
    {
        GrainDelay delay;
        set(delay, "time", 250.0f);
        set(delay, "size", 80.0f);
        set(delay, "reverse", 1.0f);
        set(delay, "feedback", 0.0f);
        set(delay, "mix", 100.0f);
        Runner runner(delay);
        const auto dry = stereoNoise(2.0, 0.5f);
        auto x = dry;
        runner.run(x);
        const int size = 3840, d = 12000; // 80 ms and 250 ms
        int checked = 0;
        for (int start = 10 * size / 2; start + size < x.getNumSamples();
             start += size / 2) // a grain starts every half grain
            for (int a = size / 2 - 3; a <= size / 2 + 3; ++a)
            {
                const float window = 0.5f - 0.5f * std::cos(2.0f * std::numbers::pi_v<float> * static_cast<float>(a) /
                                                            static_cast<float>(size));
                const float other = 1.0f - window; // the grain before or after it, which is at most this loud here
                CHECK(std::abs(x.getSample(0, start + a) - window * dry.getSample(0, start - d - a)) <=
                      other * 0.5f + 1.0e-5f);
                ++checked;
            }
        CHECK(checked > 100);
        CHECK(x.getSample(0, 20 * size / 2 + size / 2) ==
              Catch::Approx(dry.getSample(0, 20 * size / 2 - d - size / 2)).margin(1.0e-5));
    }
    // Feedback: each repeat is that share of the one before (50% is 6 dB down).
    {
        GrainDelay delay;
        set(delay, "time", 200.0f);
        set(delay, "feedback", 50.0f);
        set(delay, "mix", 100.0f);
        Runner runner(delay);
        juce::AudioBuffer<float> x(2, 48000);
        x.clear();
        const auto burst = noise(0.05, 0.1f, 6);
        for (int ch = 0; ch < 2; ++ch)
            x.copyFrom(ch, 0, burst, ch, 0, burst.getNumSamples());
        runner.run(x);
        const float first = rmsDb(x, 0, 0.2, 0.25), second = rmsDb(x, 0, 0.4, 0.45), third = rmsDb(x, 0, 0.6, 0.65);
        CHECK(first == Catch::Approx(rmsDb(burst, 0, 0.0, 0.05)).margin(0.1));
        CHECK(first - second == Catch::Approx(6.02).margin(0.2));
        CHECK(second - third == Catch::Approx(6.02).margin(0.2));
    }
    // Freeze: what is on the tape keeps playing, and nothing new gets onto it.
    {
        GrainDelay delay;
        set(delay, "mix", 100.0f);
        Runner runner(delay);
        juce::AudioBuffer<float> x(2, 5 * 48000);
        x.clear();
        const auto before = noise(1.0, 0.3f, 8);
        const auto after = sine(1000.0, 0.5f, 4.0);
        for (int ch = 0; ch < 2; ++ch)
        {
            x.copyFrom(ch, 0, before, ch, 0, 48000);
            x.copyFrom(ch, 48000, after, ch, 0, 4 * 48000);
        }
        runWithChange(runner, x, 48128, [&] { set(delay, "freeze", 1.0f); });
        CHECK(rmsDb(x, 0, 4.0, 5.0) > rmsDb(before, 0, 0.0, 1.0) - 8.0f); // still sounding four seconds on
        CHECK(dbOf(toneBetween(x, 0, 1000.0, 3.0, 5.0)) <
              rmsDb(x, 0, 3.0, 5.0) - 20.0f); // and none of it is the new note
    }
    // Spray scatters the grains in time: no longer a plain copy of the past, but no louder and not gone.
    {
        GrainDelay delay;
        set(delay, "spray", 300.0f);
        set(delay, "feedback", 0.0f);
        set(delay, "mix", 100.0f);
        Runner runner(delay);
        const auto dry = stereoNoise(3.0, 0.5f);
        auto x = dry;
        runner.run(x);
        CHECK(maxAbsDiff(x, dry, 12000) > 0.2f);
        CHECK(rmsDb(x, 0, 1.0, 3.0) == Catch::Approx(rmsDb(dry, 0, 1.0, 3.0)).margin(4.0));
    }
}

TEST_CASE("The grain scrub holds the last moment and plays it backwards or forwards", "[racks][creative]")
{
    const int at = 48128; // just over a second in
    const auto run = [&](float speed, float pitch, float length, const juce::AudioBuffer<float>& dry) {
        GrainScrub scrub;
        set(scrub, "speed", speed);
        set(scrub, "pitch", pitch);
        set(scrub, "length", length);
        Runner runner(scrub);
        auto x = dry;
        runWithChange(runner, x, at, [&] { set(scrub, "hold", 1.0f); });
        return x;
    };
    const auto dry = stereoNoise(4.0, 0.5f);
    const int fade = 480; // 10 ms: by then the held sound is all there is
    // Until Hold is on, nothing is changed.
    {
        const auto x = run(-100.0f, 0.0f, 1.0f, dry);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < at; ++i)
                REQUIRE(x.getSample(ch, i) == dry.getSample(ch, i));
    }
    // Backwards at full speed: the last second, exactly, from its end to its start, and then again.
    {
        const auto x = run(-100.0f, 0.0f, 1.0f, dry);
        float worst = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int j = fade; j < 2 * 48000 + 20000; ++j)
                worst = std::max(worst, std::abs(x.getSample(ch, at + j) - dry.getSample(ch, at - 1 - (j % 48000))));
        CHECK(worst < 1.0e-5f);
    }
    // Forwards at full speed: the last half second (Length), from its start, round and round.
    {
        const auto x = run(100.0f, 0.0f, 0.5f, dry);
        float worst = 0.0f;
        for (int j = fade; j < 3 * 24000; ++j)
            worst = std::max(worst, std::abs(x.getSample(0, at + j) - dry.getSample(0, at - 24000 + (j % 24000))));
        CHECK(worst < 1.0e-5f);
    }
    // Pitch moves the note without changing how fast the held sound is gone through; at no speed it stays on one spot.
    {
        const auto tone = sine(220.0, 0.5f, 4.0);
        const auto up = run(100.0f, 12.0f, 1.0f, tone);
        CHECK(pitchBetween(up, 1.5, 4.0) == Catch::Approx(440.0).epsilon(0.06));
        CHECK(rmsDb(up, 0, 1.5, 4.0) > -16.0f);
        const auto still = run(0.0f, 0.0f, 1.0f, tone);
        CHECK(rmsDb(still, 0, 3.0, 4.0) == Catch::Approx(rmsDb(tone, 0, 3.0, 4.0)).margin(3.0));
    }
    // Let go, and it is the playing again, untouched.
    {
        GrainScrub scrub;
        Runner runner(scrub);
        auto x = dry;
        juce::AudioBuffer<float> first(x.getArrayOfWritePointers(), 2, 0, at),
            second(x.getArrayOfWritePointers(), 2, at, 48128),
            third(x.getArrayOfWritePointers(), 2, at + 48128, x.getNumSamples() - at - 48128);
        runner.run(first);
        set(scrub, "hold", 1.0f);
        runner.run(second);
        set(scrub, "hold", 0.0f);
        REQUIRE(runner.run(third) == 0);
        CHECK(maxAbsDiff(second, juce::AudioBuffer<float>(const_cast<float* const*>(dry.getArrayOfReadPointers()), 2,
                                                          at, 48128)) > 0.2f); // it was held
        for (int i = at + 48128 + fade; i < x.getNumSamples(); ++i)
            REQUIRE(x.getSample(0, i) == dry.getSample(0, i));
    }
}

TEST_CASE("The slicer plays each bar's steps in its pattern's order, in time with the tempo", "[racks][creative]")
{
    CHECK(Slicer::stepSamples(0, 120.0, 48000.0) == 12000); // an eighth at 120
    CHECK(Slicer::stepSamples(2, 90.0, 48000.0) == 8000);   // a sixteenth at 90
    CHECK(Slicer::stepSamples(1, 120.0, 48000.0) == 8000);  // an eighth triplet at 120
    CHECK(Slicer::stepSamples(0, 30.0, 48000.0) == 24000);  // never longer than half a second
    const auto dry = stereoNoise(6.0, 0.5f);
    // Every pattern, at two step lengths and two tempos: each step is the step the pattern names, sample for sample.
    for (int pattern = 0; pattern < Slicer::patternCount; ++pattern)
        for (const auto& [choice, bpm] : {std::pair{0, 120.0}, std::pair{2, 97.0}, std::pair{4, 140.0}})
        {
            INFO("pattern " << pattern << ", step " << choice << ", " << bpm << " BPM");
            Slicer slicer;
            set(slicer, "pattern", static_cast<float>(pattern));
            set(slicer, "step", static_cast<float>(choice));
            slicer.setContext({bpm, 0.0, true});
            Runner runner(slicer);
            auto x = dry;
            REQUIRE(runner.run(x) == 0);
            const int length = Slicer::stepSamples(choice, bpm, 48000.0), edge = std::max(160, length / 4);
            bool moved = false;
            float worst = 0.0f;
            for (int n = Slicer::steps * length; n + length <= x.getNumSamples(); n += length) // from the second bar on
            {
                const int step = (n / length) % Slicer::steps, from = Slicer::source(pattern, step);
                const int back = (from == step ? 0 : from < step ? step - from : Slicer::steps + step - from) * length;
                moved = moved || back != 0;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = n + edge; i < n + length; ++i)
                        worst = std::max(worst, std::abs(x.getSample(ch, i) - dry.getSample(ch, i - back)));
            }
            CHECK(worst == 0.0f);
            CHECK(moved == (pattern != 0));
            if (pattern == 0)
                CHECK(maxAbsDiff(x, dry) == 0.0f); // Straight is the playing itself
        }
    // Gate: only that share of each step is heard.
    {
        Slicer slicer;
        set(slicer, "gate", 50.0f);
        slicer.setContext({120.0, 0.0, true});
        Runner runner(slicer);
        auto x = dry;
        runner.run(x);
        for (int n = 8 * 12000; n + 12000 <= x.getNumSamples(); n += 12000)
        {
            REQUIRE(dbOf(test::rms(x.getReadPointer(0, n + 1200), 4200)) > -20.0f);
            REQUIRE(dbOf(test::rms(x.getReadPointer(0, n + 6600), 5400)) < -80.0f);
        }
    }
    // One step joins the next without a click: on a low note no sample is far from the one before.
    {
        Slicer slicer;
        set(slicer, "pattern", 6.0f);
        slicer.setContext({120.0, 0.0, true});
        Runner runner(slicer);
        auto x = sine(50.0, 0.5f, 6.0);
        runner.run(x);
        float jump = 0.0f, swing = 0.0f;
        for (int i = 1; i < x.getNumSamples(); ++i)
        {
            jump = std::max(jump, std::abs(x.getSample(0, i) - x.getSample(0, i - 1)));
            swing = std::max(swing, std::abs(x.getSample(0, i)));
        }
        CHECK(jump < 0.02f);
        CHECK(swing > 0.45f);
    }
}

TEST_CASE("The stutter catches the next beat and repeats it until it is switched off", "[racks][creative]")
{
    CHECK(Stutter::repeatSamples(1, 120.0, 48000.0) == 12000); // an eighth at 120
    CHECK(Stutter::repeatSamples(3, 100.0, 48000.0) == 7200);  // a sixteenth at 100
    CHECK(Stutter::repeatSamples(0, 20.0, 48000.0) == 96000);  // never longer than two seconds
    const auto dry = stereoNoise(4.0, 0.5f);
    const int at = 48128;
    struct Setup
    {
        float length, bpm, reverse, gate, mix;
    };
    const auto run = [&](const Setup& setup) {
        Stutter stutter;
        set(stutter, "length", setup.length);
        set(stutter, "reverse", setup.reverse);
        set(stutter, "gate", setup.gate);
        set(stutter, "mix", setup.mix);
        stutter.setContext({setup.bpm, 0.0, true});
        Runner runner(stutter);
        auto x = dry;
        runWithChange(runner, x, at, [&] { set(stutter, "on", 1.0f); });
        return x;
    };
    for (const auto& setup : {Setup{1.0f, 120.0f, 0.0f, 100.0f, 100.0f}, Setup{3.0f, 100.0f, 0.0f, 100.0f, 100.0f},
                              Setup{1.0f, 120.0f, 1.0f, 100.0f, 100.0f}, Setup{1.0f, 120.0f, 0.0f, 50.0f, 100.0f},
                              Setup{1.0f, 120.0f, 0.0f, 100.0f, 50.0f}})
    {
        INFO("length " << setup.length << ", " << setup.bpm << " BPM, reverse " << setup.reverse << ", gate "
                       << setup.gate << ", mix " << setup.mix);
        const auto x = run(setup);
        const int length = Stutter::repeatSamples(static_cast<int>(setup.length), setup.bpm, 48000.0), edge = 200;
        const int open = static_cast<int>(setup.gate * 0.01f * static_cast<float>(length));
        const float mix = setup.mix * 0.01f;
        // Off, it is the playing, untouched.
        for (int i = 0; i < at; ++i)
            REQUIRE(x.getSample(0, i) == dry.getSample(0, i));
        float worst = 0.0f, loudest = 0.0f;
        int repeats = 0;
        for (int n = at; n + length <= x.getNumSamples(); n += length, ++repeats)
            for (int ch = 0; ch < 2; ++ch)
                for (int i = edge; i < length - edge; ++i)
                {
                    if (i > open - edge && i < open + edge)
                        continue; // the gate's own edge
                    // The first time through is the playing; every one after it is that same stretch again.
                    const float caught =
                        i >= open ? 0.0f
                                  : dry.getSample(ch, at + (repeats > 0 && setup.reverse > 0.5f ? length - 1 - i : i));
                    worst = std::max(worst, std::abs(x.getSample(ch, n + i) -
                                                     (mix * caught + (1.0f - mix) * dry.getSample(ch, n + i))));
                    loudest = std::max(loudest, std::abs(x.getSample(ch, n + i)));
                }
        CHECK(repeats >= 10);
        CHECK(worst < 1.0e-6f);
        CHECK(loudest > 0.4f);
    }
    // Switched off, it is the playing again; switched on again, it catches what is being played then.
    {
        Stutter stutter;
        stutter.setContext({120.0, 0.0, true});
        Runner runner(stutter);
        auto x = dry;
        juce::AudioBuffer<float> first(x.getArrayOfWritePointers(), 2, 0, at),
            second(x.getArrayOfWritePointers(), 2, at, 48128), third(x.getArrayOfWritePointers(), 2, at + 48128, 24064),
            fourth(x.getArrayOfWritePointers(), 2, at + 72192, x.getNumSamples() - at - 72192);
        runner.run(first);
        set(stutter, "on", 1.0f);
        runner.run(second);
        set(stutter, "on", 0.0f);
        REQUIRE(runner.run(third) == 0);
        set(stutter, "on", 1.0f);
        REQUIRE(runner.run(fourth) == 0);
        for (int i = 480; i < 24064; ++i)
            REQUIRE(x.getSample(0, at + 48128 + i) == dry.getSample(0, at + 48128 + i));
        const int again = at + 72192;
        for (int i = 200; i < 11800; ++i)
            REQUIRE(x.getSample(1, again + 2 * 12000 + i) == dry.getSample(1, again + i));
    }
}
