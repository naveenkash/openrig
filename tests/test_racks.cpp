// M9: studio rack effects (F19) and the mixer's done-when (F18): a dual-mic
// + room + DI mix with rack inserts, saved in a preset and reloaded.
#include "dsp/Util.h"
#include "engine/Mixer.h"
#include "gear/Registry.h"
#include "gear/cabs/BuiltInCab.h"
#include "gear/racks/Racks.h"
#include "plugin/PluginProcessor.h"
#include "support/Env.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <numbers>
#include <random>
#include <set>
#include <thread>
#include <tuple>

using namespace openrig;
using namespace openrig::gear::racks;

namespace {

float dbOf(double g) { return g > 0.0 ? 20.0f * static_cast<float>(std::log10(g)) : -200.0f; }

// Runs a block the way the engine does: two channels, chunks no larger than
// the prepared block size, denormals flushed.
struct Runner
{
    explicit Runner(engine::Block& b, double sr = 48000.0, int blockSize = 256) : block(b), maxBlock(blockSize)
    {
        b.prepare({sr, blockSize});
    }

    // Returns the number of heap allocations made by process().
    std::size_t run(juce::AudioBuffer<float>& buffer)
    {
        juce::ScopedNoDenormals noDenormals;
        std::size_t allocs = 0;
        for (int offset = 0; offset < buffer.getNumSamples(); offset += maxBlock)
        {
            const int n = std::min(maxBlock, buffer.getNumSamples() - offset);
            std::array<float*, 2> io{buffer.getWritePointer(0, offset), buffer.getWritePointer(1, offset)};
            test::AllocationGuard guard;
            block.process(io.data(), 2, n);
            allocs += guard.allocations();
        }
        return allocs;
    }

    engine::Block& block;
    int maxBlock;
};

juce::AudioBuffer<float> sine(double freq, float amp, double seconds, double sr = 48000.0)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(seconds * sr));
    double phase = 0.0;
    test::fillSine(b, b.getNumSamples(), freq, sr, amp, phase);
    return b;
}

juce::AudioBuffer<float> impulse(double seconds, double sr = 48000.0)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(seconds * sr));
    b.clear();
    b.setSample(0, 0, 1.0f);
    b.setSample(1, 0, 1.0f);
    return b;
}

juce::AudioBuffer<float> noise(double seconds, float level, unsigned seed = 1, double sr = 48000.0)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(seconds * sr));
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> dist(-level, level);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float v = dist(rng);
        b.setSample(0, i, v);
        b.setSample(1, i, v);
    }
    return b;
}

float rmsDb(const juce::AudioBuffer<float>& b, int ch, double from, double to, double sr = 48000.0)
{
    const int start = static_cast<int>(from * sr), end = static_cast<int>(to * sr);
    return dbOf(test::rms(b.getReadPointer(ch, start), end - start));
}

// Level of one frequency over the second half (Goertzel, Hann window).
double toneAmplitude(const juce::AudioBuffer<float>& b, int ch, double freq, double sr = 48000.0)
{
    const int start = b.getNumSamples() / 2, n = b.getNumSamples() - start;
    const float* d = b.getReadPointer(ch, start);
    const double w = 2.0 * std::numbers::pi * freq / sr;
    const double coeff = 2.0 * std::cos(w);
    double s1 = 0.0, s2 = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / (n - 1));
        const double s = d[i] * win + coeff * s1 - s2;
        s2 = s1;
        s1 = s;
    }
    return 2.0 * std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2)) / (n * 0.5);
}

double thd(const juce::AudioBuffer<float>& b, double f0)
{
    double harmonics = 0.0;
    for (int h = 2; h <= 7; ++h)
        harmonics += std::pow(toneAmplitude(b, 0, f0 * h), 2.0);
    return std::sqrt(harmonics) / std::max(1.0e-9, toneAmplitude(b, 0, f0));
}

void set(engine::Block& b, const char* id, float v) { REQUIRE(b.params().set(id, v)); }

// Output level change for an input level change, in dB.
float slopeOf(engine::Block& block, float quietDb, float loudDb)
{
    const auto run = [&](float db) {
        Runner r(block);
        auto x = sine(1000.0, dsp::dbToGain(db), 1.0);
        r.run(x);
        return rmsDb(x, 0, 0.5, 1.0);
    };
    return run(loudDb) - run(quietDb);
}

float maxAbsDiff(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int offset = 0)
{
    float worst = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = offset; i < a.getNumSamples(); ++i)
            worst = std::max(worst, std::abs(a.getSample(ch, i) - b.getSample(ch, i - offset)));
    return worst;
}

float sideDb(const juce::AudioBuffer<float>& b, double from, double to)
{
    juce::AudioBuffer<float> side(1, b.getNumSamples());
    for (int i = 0; i < b.getNumSamples(); ++i)
        side.setSample(0, i, 0.5f * (b.getSample(0, i) - b.getSample(1, i)));
    return rmsDb(side, 0, from, to);
}

} // namespace

TEST_CASE("The rack has twenty-plus studio effects in the browser", "[racks]")
{
    const auto& registry = gear::Registry::instance();
    std::set<std::string> names;
    int racks = 0;
    for (const auto& info : registry.all())
        if (info.category == gear::Category::Rack)
        {
            ++racks;
            CHECK(names.insert(info.name).second);
            CHECK_FALSE(info.description.empty());
        }
    CHECK(racks >= 20);
    CHECK(racks == static_cast<int>(rackTypes().size()));
    for (const char* type : rackTypes())
    {
        INFO(type);
        const auto* info = registry.find(type);
        REQUIRE(info != nullptr);
        CHECK(info->category == gear::Category::Rack);
    }
}

TEST_CASE("Every rack runs at every rate without allocating and stays finite", "[racks][realtime]")
{
    const auto& registry = gear::Registry::instance();
    for (const char* type : rackTypes())
    {
        INFO(type);
        for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0})
            for (const int blockSize : {16, 128, 1024})
            {
                auto block = registry.create(type, {});
                REQUIRE(block != nullptr);
                Runner runner(*block, sr, blockSize);
                // Defaults, then every control at its minimum, then at its maximum.
                for (int pass = 0; pass < 3; ++pass)
                {
                    auto& p = block->params();
                    for (int i = 0; i < p.size() && pass > 0; ++i)
                        p.set(i, pass == 1 ? p.spec(i).min : p.spec(i).max);
                    auto buffer = noise(0.05, 1.0f, static_cast<unsigned>(pass + 1), sr);
                    CHECK(runner.run(buffer) == 0);
                    auto silence = juce::AudioBuffer<float>(2, static_cast<int>(sr * 0.05));
                    silence.clear();
                    CHECK(runner.run(silence) == 0);
                    for (const auto* b : {&buffer, &silence})
                        for (int ch = 0; ch < 2; ++ch)
                            for (int i = 0; i < b->getNumSamples(); ++i)
                                REQUIRE(std::isfinite(b->getSample(ch, i)));
                    CHECK(test::peak(buffer.getReadPointer(0), buffer.getNumSamples()) < 100.0f);
                }
            }
    }
}

TEST_CASE("Racks with feedback stay bounded with every control at its maximum", "[racks]")
{
    const auto& registry = gear::Registry::instance();
    for (const char* type : rackTypes())
    {
        INFO(type);
        auto block = registry.create(type, {});
        auto& p = block->params();
        for (int i = 0; i < p.size(); ++i)
            if (p.spec(i).id != "input") // a +30 dB input stage is meant to be loud
                p.set(i, p.spec(i).max);
        Runner runner(*block);
        // A burst, then 8 seconds of silence: nothing may build up.
        auto x = noise(8.0, 0.0f);
        auto burst = noise(0.2, 0.5f);
        for (int ch = 0; ch < 2; ++ch)
            x.copyFrom(ch, 0, burst, ch, 0, burst.getNumSamples());
        REQUIRE(runner.run(x) == 0);
        float late = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            late = std::max(late, test::peak(x.getReadPointer(ch, 6 * 48000), 2 * 48000));
        CHECK(late < 4.0f);
        for (int i = 0; i < x.getNumSamples(); ++i)
            REQUIRE(std::isfinite(x.getSample(0, i)));
    }
}

TEST_CASE("Racks at 0% mix, and the EQs and enhancer flat, pass the dry signal", "[racks]")
{
    const auto& registry = gear::Registry::instance();
    for (const char* type : rackTypes())
    {
        INFO(type);
        auto block = registry.create(type, {});
        const int mix = block->params().indexOf("mix");
        if (mix < 0)
            continue;
        block->params().set(mix, 0.0f);
        Runner runner(*block);
        const auto dry = noise(0.2, 0.5f, 7);
        auto x = dry;
        runner.run(x);
        CHECK(maxAbsDiff(x, dry, block->latencySamples()) < 1.0e-6f);
    }
    for (const char* type : {ParametricEq::typeName, GraphicEq10::typeName})
    {
        INFO(type);
        auto block = registry.create(type, {});
        Runner runner(*block);
        const auto dry = noise(0.2, 0.5f, 7);
        auto x = dry;
        runner.run(x);
        CHECK(maxAbsDiff(x, dry) == 0.0f); // bit-exact
    }
    StereoEnhancer enhancer;
    set(enhancer, "width", 100.0f);
    set(enhancer, "bassMono", 20.0f);
    Runner runner(enhancer);
    auto dry = noise(0.2, 0.5f, 3);
    for (int i = 0; i < dry.getNumSamples(); ++i)
        dry.setSample(1, i, -0.5f * dry.getSample(0, i));
    auto x = dry;
    runner.run(x);
    CHECK(maxAbsDiff(x, dry) < 1.0e-6f);
}

TEST_CASE("The compressors and limiter control the level", "[racks]")
{
    SECTION("FET: 4:1 above the threshold")
    {
        FetCompressor fet;
        set(fet, "input", 12.0f);
        // -28 dB (below) to +2 dB (20 over the -18 dB threshold): 10 + 20 / 4.
        CHECK(slopeOf(fet, -40.0f, -10.0f) == Catch::Approx(15.0f).margin(0.5f));
        set(fet, "ratio", 3.0f); // 20:1
        CHECK(slopeOf(fet, -40.0f, -10.0f) == Catch::Approx(11.0f).margin(0.5f));
        CHECK(slopeOf(fet, -60.0f, -50.0f) == Catch::Approx(10.0f).margin(0.2f)); // below threshold: linear
    }
    SECTION("Opto")
    {
        OptoLeveler opto;
        set(opto, "peakReduction", 80.0f);
        CHECK(slopeOf(opto, -30.0f, -6.0f) < 16.0f);
    }
    SECTION("Vari-mu")
    {
        TubeCompressor varimu;
        set(varimu, "threshold", -30.0f);
        set(varimu, "drive", 0.0f);
        CHECK(slopeOf(varimu, -24.0f, -6.0f) < 10.0f);
    }
    SECTION("Limiter: never over the ceiling, and its latency is the look-ahead")
    {
        BusLimiter limiter;
        set(limiter, "input", 18.0f);
        set(limiter, "ceiling", -1.0f);
        Runner runner(limiter);
        auto x = noise(1.0, 0.9f, 5);
        runner.run(x);
        const float ceiling = dsp::dbToGain(-1.0f);
        for (int ch = 0; ch < 2; ++ch)
            CHECK(test::peak(x.getReadPointer(ch), x.getNumSamples()) <= ceiling + 1.0e-6f);
        CHECK(limiter.latencySamples() == 72);
        // Quiet audio passes untouched, only delayed.
        BusLimiter quiet;
        Runner r2(quiet);
        const auto dry = sine(440.0, 0.1f, 0.2);
        auto y = dry;
        r2.run(y);
        CHECK(maxAbsDiff(y, dry, quiet.latencySamples()) < 1.0e-6f);
    }
}

TEST_CASE("The EQs boost and cut where they say", "[racks]")
{
    const auto gainAt = [](engine::Block& b, double hz) {
        Runner r(b);
        auto x = sine(hz, 0.1f, 0.5);
        r.run(x);
        return dbOf(toneAmplitude(x, 0, hz) / 0.1);
    };
    ParametricEq para;
    set(para, "mid1Gain", 12.0f);
    set(para, "mid1Freq", 400.0f);
    CHECK(gainAt(para, 400.0) == Catch::Approx(12.0f).margin(0.3f));
    CHECK(gainAt(para, 4000.0) == Catch::Approx(0.0f).margin(0.5f));
    set(para, "highCut", 3000.0f);
    CHECK(gainAt(para, 9000.0) < -15.0f);

    GraphicEq10 graphic;
    set(graphic, "band6", -9.0f); // 1 kHz
    CHECK(gainAt(graphic, 1000.0) == Catch::Approx(-9.0f).margin(0.5f));
    CHECK(gainAt(graphic, 125.0) == Catch::Approx(0.0f).margin(0.5f));

    ProgramEq program;
    set(program, "lowBoost", 8.0f);
    CHECK(gainAt(program, 40.0) > 6.0f);
    set(program, "lowAtten", 8.0f); // boost and cut together: deep lows up, low-mids scooped
    CHECK(gainAt(program, 30.0) > gainAt(program, 250.0) + 3.0f);

    MultiFilter filter;
    set(filter, "modulation", 0.0f);
    set(filter, "cutoff", 500.0f);
    CHECK(gainAt(filter, 5000.0) < -30.0f);
    set(filter, "type", 2.0f); // high-pass
    CHECK(gainAt(filter, 100.0) < -20.0f);
}

TEST_CASE("Modulation racks move and widen the sound without changing its level much", "[racks]")
{
    for (const char* type :
         {Phaser::typeName, Flanger::typeName, Ensemble::typeName, Rotary::typeName, AutoPan::typeName})
    {
        INFO(type);
        auto block = gear::Registry::instance().create(type, {});
        Runner runner(*block);
        const auto dry = noise(2.0, 0.25f, 9);
        auto x = dry;
        runner.run(x);
        // Stereo out of a mono in.
        CHECK(sideDb(x, 0.5, 2.0) > rmsDb(dry, 0, 0.5, 2.0) - 30.0f);
        const float change = 0.5f * (rmsDb(x, 0, 0.5, 2.0) + rmsDb(x, 1, 0.5, 2.0)) - rmsDb(dry, 0, 0.5, 2.0);
        CHECK(std::abs(change) < 6.0f);
    }

    SECTION("The rotary speeds up with inertia")
    {
        Rotary rotary;
        Runner runner(rotary);
        auto x = noise(0.5, 0.1f);
        runner.run(x);
        CHECK(rotary.hornHz() == Catch::Approx(0.8f).margin(0.01f));
        set(rotary, "speed", 1.0f);
        x = noise(0.3, 0.1f);
        runner.run(x);
        CHECK(rotary.hornHz() > 1.5f);
        CHECK(rotary.hornHz() < 6.5f); // still getting there
        x = noise(4.0, 0.1f);
        runner.run(x);
        CHECK(rotary.hornHz() == Catch::Approx(6.7f).margin(0.05f));
    }

    SECTION("The ring modulator moves a tone to its sum and difference")
    {
        RingModulator ring;
        set(ring, "frequency", 200.0f);
        Runner runner(ring);
        auto x = sine(1000.0, 0.3f, 0.5);
        runner.run(x);
        CHECK(toneAmplitude(x, 0, 800.0) > 0.1);
        CHECK(toneAmplitude(x, 0, 1200.0) > 0.1);
        CHECK(toneAmplitude(x, 0, 1000.0) < 0.003);
    }
}

TEST_CASE("The rack delays repeat at their set times", "[racks]")
{
    SECTION("Stereo delay: each side its own time")
    {
        StereoDelay delay;
        set(delay, "timeL", 100.0f);
        set(delay, "timeR", 250.0f);
        set(delay, "mix", 100.0f);
        set(delay, "modulation", 0.0f);
        set(delay, "lowCut", 20.0f);
        set(delay, "highCut", 20000.0f);
        Runner runner(delay);
        auto x = impulse(0.6);
        runner.run(x);
        const auto peakAt = [&](int ch, double from, double to) {
            int best = 0;
            float value = 0.0f;
            for (int i = static_cast<int>(from * 48000); i < static_cast<int>(to * 48000); ++i)
                if (std::abs(x.getSample(ch, i)) > value)
                {
                    value = std::abs(x.getSample(ch, i));
                    best = i;
                }
            return best;
        };
        CHECK(std::abs(peakAt(0, 0.0, 0.15) - 4800) <= 2);
        CHECK(std::abs(peakAt(1, 0.0, 0.3) - 12000) <= 2);
        CHECK(std::abs(peakAt(0, 0.15, 0.25) - 9600) <= 3); // the second repeat
    }
    SECTION("Tape echo: heads at a third, two thirds and all of the repeat time, self-oscillation bounded")
    {
        TapeEcho echo;
        set(echo, "heads", 6.0f); // all three
        set(echo, "time", 300.0f);
        set(echo, "wow", 0.0f);
        set(echo, "feedback", 0.0f);
        set(echo, "mix", 100.0f);
        Runner runner(echo);
        auto x = impulse(0.4);
        runner.run(x);
        for (const int at : {4800, 9600, 14400})
        {
            float local = 0.0f;
            for (int i = at - 60; i < at + 60; ++i)
                local = std::max(local, std::abs(x.getSample(0, i)));
            CHECK(local > 0.05f);
        }
        CHECK(test::peak(x.getReadPointer(0, 1000), 3000) < 1.0e-3f); // nothing before head 1
    }
}

TEST_CASE("The rack reverbs ring for their decay, in stereo", "[racks]")
{
    for (const char* type :
         {PlateReverb::typeName, HallReverb::typeName, RoomReverb::typeName, ShimmerReverb::typeName})
    {
        INFO(type);
        auto block = gear::Registry::instance().create(type, {});
        set(*block, "mix", 100.0f);
        set(*block, "decay", 2.0f);
        set(*block, "preDelay", 0.0f);
        if (std::string(type) == ShimmerReverb::typeName)
            set(*block, "shimmer", 0.0f);
        Runner runner(*block);
        auto x = noise(3.0, 0.0f);
        auto burst = noise(0.05, 0.5f);
        for (int ch = 0; ch < 2; ++ch)
            x.copyFrom(ch, 0, burst, ch, 0, burst.getNumSamples());
        runner.run(x);
        // 60 dB in 2 s: about 30 dB between 0.3 s and 1.3 s.
        const float drop = rmsDb(x, 0, 0.25, 0.35) - rmsDb(x, 0, 1.25, 1.35);
        CHECK(drop > 18.0f);
        CHECK(drop < 42.0f);
        CHECK(sideDb(x, 0.2, 1.0) > rmsDb(x, 0, 0.2, 1.0) - 12.0f); // decorrelated sides
    }

    SECTION("Shimmer climbs: an octave above the note builds up in the tail")
    {
        ShimmerReverb plain, shimmer;
        for (auto* s : {&plain, &shimmer})
        {
            set(*s, "mix", 100.0f);
            set(*s, "tone", 10.0f);
        }
        set(plain, "shimmer", 0.0f);
        set(shimmer, "shimmer", 100.0f);
        const auto octaveShare = [](ShimmerReverb& s) {
            Runner r(s);
            auto x = sine(330.0, 0.3f, 3.0);
            r.run(x);
            return toneAmplitude(x, 0, 660.0) / std::max(1.0e-9, toneAmplitude(x, 0, 330.0));
        };
        CHECK(octaveShare(shimmer) > 4.0 * octaveShare(plain));
    }

    SECTION("Reverse: the swell grows, then stops dead")
    {
        ReverseReverb reverse;
        set(reverse, "mix", 100.0f);
        set(reverse, "length", 500.0f);
        Runner runner(reverse);
        auto x = impulse(1.0);
        runner.run(x);
        const float early = rmsDb(x, 0, 0.02, 0.12), late = rmsDb(x, 0, 0.38, 0.48);
        CHECK(late > early + 6.0f);
        CHECK(rmsDb(x, 0, 0.55, 0.6) < late - 30.0f); // within 50 ms
        CHECK(rmsDb(x, 0, 0.75, 0.95) < late - 60.0f);
    }
}

TEST_CASE("Pitch, tape and width racks do their jobs", "[racks]")
{
    SECTION("Pitch shifter: an octave up")
    {
        PitchShift pitch;
        set(pitch, "shift", 12.0f);
        set(pitch, "mix", 100.0f);
        Runner runner(pitch);
        auto x = sine(220.0, 0.3f, 1.0);
        runner.run(x);
        // A granular shifter spreads the new note into sidebands at its
        // grain rate, so compare the bands around each note.
        const auto band = [&](double centre) {
            double e = 0.0;
            for (double f = centre - 40.0; f <= centre + 40.0; f += 2.0)
                e += std::pow(toneAmplitude(x, 0, f), 2.0);
            return e;
        };
        CHECK(10.0f * std::log10(band(440.0) / band(220.0)) > 15.0f);
    }
    SECTION("Tape machine: more drive, more harmonics; slower tape, less top")
    {
        const auto run = [](float drive, int speed, double hz) {
            TapeSaturator tape;
            set(tape, "drive", drive);
            set(tape, "speed", static_cast<float>(speed));
            Runner r(tape);
            auto x = sine(hz, 0.3f, 0.5);
            r.run(x);
            return x;
        };
        CHECK(thd(run(10.0f, 1, 200.0), 200.0) > 4.0 * thd(run(1.0f, 1, 200.0), 200.0));
        CHECK(toneAmplitude(run(0.0f, 0, 14000.0), 0, 14000.0) <
              0.5 * toneAmplitude(run(0.0f, 2, 14000.0), 0, 14000.0));
    }
    SECTION("Enhancer: width 0 is mono, Haas makes a mono source wide, lows stay mono")
    {
        StereoEnhancer enhancer;
        set(enhancer, "width", 0.0f);
        Runner runner(enhancer);
        auto x = noise(0.5, 0.3f);
        for (int i = 0; i < x.getNumSamples(); ++i)
            x.setSample(1, i, x.getSample(1, i) * 0.3f);
        runner.run(x);
        CHECK(sideDb(x, 0.1, 0.5) < -100.0f);

        StereoEnhancer haas;
        set(haas, "haas", 15.0f);
        set(haas, "bassMono", 20.0f);
        Runner r2(haas);
        auto mono = noise(0.5, 0.3f);
        r2.run(mono);
        CHECK(sideDb(mono, 0.1, 0.5) > rmsDb(mono, 0, 0.1, 0.5) - 6.0f);

        StereoEnhancer bass;
        set(bass, "haas", 15.0f);
        set(bass, "bassMono", 300.0f);
        Runner r3(bass);
        auto low = sine(60.0, 0.3f, 0.5);
        r3.run(low);
        CHECK(sideDb(low, 0.2, 0.5) < rmsDb(low, 0, 0.2, 0.5) - 20.0f);
    }
}

namespace {

// Level of one frequency between two times (Goertzel, Hann window), as the amplitude of a sine.
double toneBetween(const juce::AudioBuffer<float>& b, int ch, double freq, double from, double to, double sr = 48000.0)
{
    const int start = static_cast<int>(from * sr), n = static_cast<int>((to - from) * sr);
    const float* d = b.getReadPointer(ch, start);
    const double w = 2.0 * std::numbers::pi * freq / sr, coeff = 2.0 * std::cos(w);
    double s1 = 0.0, s2 = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / (n - 1));
        const double v = d[i] * win + coeff * s1 - s2;
        s2 = s1;
        s1 = v;
    }
    return 2.0 * std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2)) / (n * 0.5);
}

// A note: 0.2 s of silence, then a 220 Hz tone that starts from zero (its first peak is 1.1 ms in) and dies away.
juce::AudioBuffer<float> note(float level, double sr = 48000.0)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(1.6 * sr));
    b.clear();
    const int start = static_cast<int>(0.2 * sr);
    for (int i = start; i < b.getNumSamples(); ++i)
    {
        const double t = (i - start) / sr;
        const auto v = static_cast<float>(level * std::exp(-t / 0.4) * std::sin(2.0 * std::numbers::pi * 220.0 * t));
        b.setSample(0, i, v);
        b.setSample(1, i, v);
    }
    return b;
}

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

TEST_CASE("A dual-mic + room + DI mix with racks saves in a preset and comes back", "[racks][mixer][presets]")
{
    // M9's done-when.
    test::ScopedJuce juce;
    const auto dir = juce::File::createTempFile("openrig-m9");
    dir.createDirectory();
    test::setEnv("OPENRIG_PRESETS_DIR", dir.getFullPathName().toRawUTF8());

    const auto render = [](OpenRigProcessor& proc) {
        test::TestHost host(proc);
        host.prepare(48000.0, 256);
        proc.waitForLoads();
        // Until every block plays what it was asked to load (the convolvers
        // take a response on a thread of their own), however long that is.
        const auto settled = [&] {
            if (!proc.isRigSettled())
                return false;
            for (const auto& b : proc.rig().allBlocks())
                if (!b->isSettled())
                    return false;
            return true;
        };
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        bool ready = false;
        int blocks = 0;
        while (!ready && std::chrono::steady_clock::now() < deadline)
        {
            proc.serviceMessageThread();
            proc.waitForLoads();
            host.buffer.clear();
            proc.processBlock(host.buffer, host.midi);
            ++blocks;
            ready = settled();
            if (!ready)
                std::this_thread::sleep_for(std::chrono::milliseconds(1)); // the convolvers' thread gets a turn
        }
        REQUIRE(ready);
        // The reverbs and the leveler carry on from block to block (their
        // modulation, their gain), so both renders must reach the phrase
        // after the same number of blocks, however long settling took.
        constexpr int settleBlocks = 3000;
        REQUIRE(blocks <= settleBlocks);
        for (; blocks < settleBlocks; ++blocks)
        {
            host.buffer.clear();
            proc.processBlock(host.buffer, host.midi);
        }
        // Every IR built and swapped in, every tail flushed; then a fixed phrase.
        for (int i = 0; i < 600; ++i)
        {
            proc.serviceMessageThread();
            proc.waitForLoads();
            host.buffer.clear();
            proc.processBlock(host.buffer, host.midi);
        }
        std::vector<float> out;
        double phase = 0.0;
        for (int b = 0; b < 100; ++b)
        {
            for (int i = 0; i < 256; ++i)
            {
                const float s = 0.2f * static_cast<float>(std::sin(phase)) * (b < 50 ? 1.0f : 0.0f);
                phase += 2.0 * std::numbers::pi * 196.0 / 48000.0;
                host.buffer.setSample(0, i, s);
                host.buffer.setSample(1, i, s);
            }
            proc.processBlock(host.buffer, host.midi);
            for (int i = 0; i < 256; ++i)
            {
                out.push_back(host.buffer.getSample(0, i));
                out.push_back(host.buffer.getSample(1, i));
            }
        }
        return out;
    };

    nlohmann::json rig;
    std::vector<float> before;
    std::string id;
    {
        OpenRigProcessor proc;
        auto cab = proc.createBlock("cab.vintage412");
        proc.setChain({proc.createBlock("amp.clearwater"), cab});
        auto& cp = cab->params();
        cp.set("mic2.mute", 0.0f);
        cp.set("mic2.x", 0.7f);
        cp.set("mic2.distance", 0.5f);
        cp.set("mic2.level", -4.0f);
        cp.set("mic2.pan", 40.0f);
        cp.set("mic1.pan", -40.0f);
        cp.set("room.mute", 0.0f);
        cp.set("room.level", -10.0f);
        auto& mixer = *proc.rig().mixer();
        mixer.params().set("di.mute", 0.0f);
        mixer.params().set("di.level", -9.0f);
        mixer.params().set("di.invert", 1.0f);
        mixer.params().set("a.level", -2.0f);
        REQUIRE(proc.rig().insert("b0.post", -1, proc.createBlock(OptoLeveler::typeName)));
        REQUIRE(proc.rig().insert("di", -1, proc.createBlock(ParametricEq::typeName)));
        REQUIRE(proc.rig().insert("master", -1, proc.createBlock(PlateReverb::typeName)));
        REQUIRE(proc.rig().insert("master", -1, proc.createBlock(BusLimiter::typeName)));
        proc.rigChanged();
        rig = proc.captureRig();
        before = render(proc);

        presets::PresetInfo info;
        info.name = "Dual Mic Mix";
        std::string error;
        id = proc.savePreset(info, false, error);
        REQUIRE_FALSE(id.empty());
    }
    CHECK(rig["mixer"]["params"]["di.invert"] == 1.0f);

    OpenRigProcessor other;
    std::string error;
    REQUIRE(other.loadPreset(id, error));
    CHECK(other.captureRig() == rig);
    const auto after = render(other);
    REQUIRE(after.size() == before.size());
    double diff = 0.0, energy = 0.0;
    for (std::size_t i = 0; i < before.size(); ++i)
    {
        diff += std::pow(static_cast<double>(after[i] - before[i]), 2.0);
        energy += std::pow(static_cast<double>(before[i]), 2.0);
    }
    CHECK(energy > 1.0);
    CHECK(diff == 0.0); // the same rig renders the same samples

    test::unsetEnv("OPENRIG_PRESETS_DIR");
    dir.deleteRecursively();
}
