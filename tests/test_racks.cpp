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
#include <thread>
#include <numbers>
#include <random>
#include <set>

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
    for (const char* type : {Phaser::typeName, Flanger::typeName, Ensemble::typeName, Rotary::typeName, AutoPan::typeName})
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
    for (const char* type : {PlateReverb::typeName, HallReverb::typeName, RoomReverb::typeName, ShimmerReverb::typeName})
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
        CHECK(toneAmplitude(run(0.0f, 0, 14000.0), 0, 14000.0) < 0.5 * toneAmplitude(run(0.0f, 2, 14000.0), 0, 14000.0));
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
