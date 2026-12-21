// M3: core stomps (F9).
#include "gear/Registry.h"
#include "gear/stomps/Stomps.h"
#include "plugin/PluginProcessor.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <numbers>
#include <random>

using namespace openrig;

namespace {

float dbOf(float g) { return g > 0.0f ? 20.0f * std::log10(g) : -200.0f; }

// Runs a block directly, the way the engine does: two channels, chunks no
// larger than the prepared block size, denormals flushed.
struct Runner
{
    explicit Runner(engine::Block& b, double sr = 48000.0, int blockSize = 256) : block(b), sampleRate(sr), maxBlock(blockSize)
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
    double sampleRate;
    int maxBlock;
};

juce::AudioBuffer<float> sine(double freq, double sr, float amp, double seconds)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(seconds * sr));
    double phase = 0.0;
    test::fillSine(b, b.getNumSamples(), freq, sr, amp, phase);
    return b;
}

juce::AudioBuffer<float> impulse(double sr, double seconds)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(seconds * sr));
    b.clear();
    b.setSample(0, 0, 1.0f);
    b.setSample(1, 0, 1.0f);
    return b;
}

juce::AudioBuffer<float> noise(double sr, double seconds, float level, unsigned seed = 1)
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

float rmsDb(const juce::AudioBuffer<float>& b, int ch, int start, int end)
{
    return dbOf(test::rms(b.getReadPointer(ch, start), end - start));
}

// Level of one frequency in a span (Goertzel), as linear amplitude.
double toneAmplitude(const float* d, int n, double freq, double sr)
{
    const double w = 2.0 * std::numbers::pi * freq / sr;
    const double coeff = 2.0 * std::cos(w);
    double s1 = 0.0, s2 = 0.0;
    for (int i = 0; i < n; ++i)
    {
        // Hann window to keep leakage out of neighbouring harmonics.
        const double win = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / (n - 1));
        const double s = d[i] * win + coeff * s1 - s2;
        s2 = s1;
        s1 = s;
    }
    const double power = s1 * s1 + s2 * s2 - coeff * s1 * s2;
    return 2.0 * std::sqrt(std::max(0.0, power)) / (n * 0.5);
}

double thd(const juce::AudioBuffer<float>& b, double f0, double sr)
{
    const int start = b.getNumSamples() / 2;
    const int n = b.getNumSamples() - start;
    const float* d = b.getReadPointer(0, start);
    const double fundamental = toneAmplitude(d, n, f0, sr);
    double harmonics = 0.0;
    for (int h = 2; h <= 9; ++h)
        harmonics += std::pow(toneAmplitude(d, n, f0 * h, sr), 2.0);
    return std::sqrt(harmonics) / std::max(1.0e-9, fundamental);
}

bool sameSamples(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < a.getNumSamples(); ++i)
            if (a.getSample(ch, i) != b.getSample(ch, i))
                return false;
    return true;
}

template <typename T>
std::shared_ptr<T> make()
{
    return std::make_shared<T>();
}

void set(engine::Block& b, const char* id, float v) { REQUIRE(b.params().set(id, v)); }

} // namespace

TEST_CASE("Every stomp runs at every rate without allocating and stays finite", "[stomps][realtime]")
{
    const auto& registry = gear::Registry::instance();
    int stomps = 0;
    for (const auto& info : registry.all())
    {
        if (info.category != gear::Category::Stomp)
            continue;
        ++stomps;
        INFO(info.type);
        for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0})
            for (const int blockSize : {16, 128, 1024})
            {
                auto block = registry.create(info.type, {});
                REQUIRE(block != nullptr);
                Runner runner(*block, sr, blockSize);
                // Defaults, then every control at its minimum, then at its maximum.
                for (int pass = 0; pass < 3; ++pass)
                {
                    auto& p = block->params();
                    for (int i = 0; i < p.size() && pass > 0; ++i)
                        p.set(i, pass == 1 ? p.spec(i).min : p.spec(i).max);
                    auto buffer = noise(sr, 0.05, 1.0f, static_cast<unsigned>(pass + 1));
                    CHECK(runner.run(buffer) == 0);
                    auto silence = juce::AudioBuffer<float>(2, static_cast<int>(sr * 0.05));
                    silence.clear();
                    CHECK(runner.run(silence) == 0);
                    for (const auto* b : {&buffer, &silence})
                        for (int ch = 0; ch < 2; ++ch)
                            for (int i = 0; i < b->getNumSamples(); ++i)
                                REQUIRE(std::isfinite(b->getSample(ch, i)));
                    CHECK(test::peak(buffer.getReadPointer(0), buffer.getNumSamples()) < 100.0f); // no blow-up
                }
            }
    }
    CHECK(stomps >= 9);
}

TEST_CASE("Bypassing any stomp is bit-exact", "[stomps]")
{
    test::ScopedJuce juce;
    for (const auto& info : gear::Registry::instance().all())
    {
        if (info.category != gear::Category::Stomp)
            continue;
        INFO(info.type);
        OpenRigProcessor proc;
        auto block = proc.createBlock(info.type);
        // Make every stomp audibly active before bypassing it.
        for (int i = 0; i < block->params().size(); ++i)
            if (block->params().spec(i).kind == engine::ParamKind::Continuous)
                block->params().set(i, block->params().spec(i).fromNormalised(0.7f));
        proc.setChain({block});
        test::TestHost host(proc);
        host.prepare(48000.0, 256);
        block->setBypassed(true);
        host.runNoise(256, 20); // past the schedule swap and the 10 ms bypass fade

        // A stomp with latency (an oversampled drive) stays that late when
        // bypassed, so nothing beside it shifts; the samples are untouched.
        const int late = block->latencySamples();
        CHECK(proc.getLatencySamples() == late);
        std::vector<float> fed, heard;
        for (int round = 0; round < 10; ++round)
        {
            host.fillNoise(256, 0.5f);
            juce::AudioBuffer<float> input(host.buffer);
            proc.processBlock(host.buffer, host.midi);
            if (late == 0)
                REQUIRE(sameSamples(input, host.buffer));
            fed.insert(fed.end(), input.getReadPointer(0), input.getReadPointer(0) + 256);
            heard.insert(heard.end(), host.buffer.getReadPointer(0), host.buffer.getReadPointer(0) + 256);
        }
        bool same = true;
        for (std::size_t i = static_cast<std::size_t>(late); i < heard.size(); ++i)
            same = same && heard[i] == fed[i - static_cast<std::size_t>(late)];
        REQUIRE(same);
    }
}

TEST_CASE("Graphic EQ and volume pedal at their defaults are bit-exact", "[stomps]")
{
    for (auto block : std::vector<std::shared_ptr<engine::Block>>{make<gear::GraphicEqBlock>(),
                                                                  make<gear::VolumePedalBlock>()})
    {
        Runner r(*block);
        auto input = noise(48000.0, 0.1, 0.5f);
        auto output = input;
        r.run(output);
        CHECK(sameSamples(input, output));
    }
}

TEST_CASE("Time effects at 0% mix are bit-exact dry", "[stomps]")
{
    for (auto block : std::vector<std::shared_ptr<engine::Block>>{make<gear::ChorusBlock>(), make<gear::DelayBlock>(),
                                                                  make<gear::ReverbBlock>()})
    {
        INFO(block->typeId());
        set(*block, "mix", 0.0f);
        Runner r(*block);
        auto input = noise(48000.0, 0.2, 0.5f);
        auto output = input;
        r.run(output);
        CHECK(sameSamples(input, output));
    }
    auto comp = make<gear::CompressorBlock>();
    set(*comp, "blend", 0.0f);
    Runner r(*comp);
    auto input = noise(48000.0, 0.1, 0.5f);
    auto output = input;
    r.run(output);
    CHECK(sameSamples(input, output));
}

TEST_CASE("Noise gate closes on hiss and passes playing untouched", "[stomps]")
{
    auto gate = make<gear::NoiseGateBlock>();
    set(*gate, "threshold", -50.0f);
    set(*gate, "release", 50.0f);
    Runner r(*gate);

    auto hiss = noise(48000.0, 0.5, juce::Decibels::decibelsToGain(-70.0f));
    const float before = rmsDb(hiss, 0, 19200, 24000);
    r.run(hiss);
    const float after = rmsDb(hiss, 0, 19200, 24000);
    CHECK(before - after > 60.0f);

    auto playing = sine(220.0, 48000.0, 0.3f, 0.5);
    auto input = playing;
    r.run(playing);
    // After a 1 ms attack the gate is fully open and transparent.
    bool exact = true;
    for (int i = 4800; i < playing.getNumSamples(); ++i)
        exact = exact && playing.getSample(0, i) == input.getSample(0, i);
    CHECK(exact);
}

TEST_CASE("Compressor narrows the dynamic range", "[stomps]")
{
    using C = gear::CompressorBlock;
    CHECK(C::gainReductionDb(-60.0f, 5.0f) == 0.0f);
    CHECK(C::gainReductionDb(-7.0f, 5.0f) == Catch::Approx((1.0f / 7.0f - 1.0f) * 20.0f));

    auto measure = [](float levelDb) {
        auto comp = make<gear::CompressorBlock>();
        set(*comp, "sustain", 8.0f);
        Runner r(*comp);
        auto s = sine(440.0, 48000.0, juce::Decibels::decibelsToGain(levelDb), 0.5);
        r.run(s);
        return rmsDb(s, 0, 12000, 24000);
    };
    const float quiet = measure(-40.0f), loud = measure(-6.0f);
    INFO("quiet " << quiet << " dB, loud " << loud << " dB");
    CHECK(loud - quiet < 15.0f); // 34 dB in
    CHECK(loud < -3.0f);
}

TEST_CASE("Overdrive adds harmonics with drive and the tone control shapes them", "[stomps]")
{
    auto run = [](float drive, float tone) {
        auto od = make<gear::OverdriveBlock>();
        set(*od, "drive", drive);
        set(*od, "tone", tone);
        Runner r(*od);
        auto s = sine(220.0, 48000.0, 0.25f, 0.5);
        r.run(s);
        return s;
    };
    const auto clean = run(0.0f, 5.0f), driven = run(10.0f, 5.0f);
    const double thdClean = thd(clean, 220.0, 48000.0), thdDriven = thd(driven, 220.0, 48000.0);
    INFO("THD at drive 0: " << thdClean << ", at drive 10: " << thdDriven);
    CHECK(thdDriven > 0.1);
    CHECK(thdDriven > thdClean * 2.0);

    const auto dark = run(10.0f, 0.0f), bright = run(10.0f, 10.0f);
    const int start = dark.getNumSamples() / 2, n = dark.getNumSamples() - start;
    const double darkHigh = toneAmplitude(dark.getReadPointer(0, start), n, 220.0 * 15, 48000.0);
    const double brightHigh = toneAmplitude(bright.getReadPointer(0, start), n, 220.0 * 15, 48000.0);
    CHECK(brightHigh > darkHigh * 4.0);
    CHECK(test::peak(driven.getReadPointer(0), driven.getNumSamples()) < 1.5f);
}

TEST_CASE("Graphic EQ bands boost and cut at their frequencies", "[stomps]")
{
    for (int band = 0; band < 5; ++band)
        for (const float gain : {12.0f, -12.0f})
        {
            auto eq = make<gear::GraphicEqBlock>();
            eq->params().set(band, gain);
            Runner r(*eq);
            const double f = gear::GraphicEqBlock::bandHz[static_cast<std::size_t>(band)];
            auto s = sine(f, 48000.0, 0.1f, 0.5);
            r.run(s);
            INFO("band " << band << " gain " << gain);
            CHECK(rmsDb(s, 0, 12000, 24000) - dbOf(0.1f / std::sqrt(2.0f)) == Catch::Approx(gain).margin(0.5));
        }
    auto eq = make<gear::GraphicEqBlock>();
    set(*eq, "level", 6.0f);
    Runner r(*eq);
    auto s = sine(1000.0, 48000.0, 0.1f, 0.2);
    r.run(s);
    CHECK(rmsDb(s, 0, 4800, 9600) - dbOf(0.1f / std::sqrt(2.0f)) == Catch::Approx(6.0f).margin(0.05));
}

TEST_CASE("Chorus is stereo and keeps its level", "[stomps]")
{
    auto chorus = make<gear::ChorusBlock>();
    Runner r(*chorus);
    auto s = sine(330.0, 48000.0, 0.25f, 1.0);
    r.run(s);
    double diff = 0.0;
    for (int i = 24000; i < 48000; ++i)
        diff = std::max(diff, static_cast<double>(std::abs(s.getSample(0, i) - s.getSample(1, i))));
    CHECK(diff > 0.01);
    const float level = rmsDb(s, 0, 24000, 48000);
    CHECK(level > dbOf(0.25f / std::sqrt(2.0f)) - 3.0f);
    CHECK(level < dbOf(0.25f / std::sqrt(2.0f)) + 7.0f);
}

TEST_CASE("Delay repeats at the set time, follows tempo and ping-pongs", "[stomps]")
{
    const double sr = 48000.0;
    auto echoPeakAt = [](const juce::AudioBuffer<float>& b, int ch, int from) {
        int best = from;
        for (int i = from; i < b.getNumSamples(); ++i)
            if (std::abs(b.getSample(ch, i)) > std::abs(b.getSample(ch, best)))
                best = i;
        return best;
    };
    {
        auto d = make<gear::DelayBlock>();
        set(*d, "mix", 100.0f);
        set(*d, "feedback", 0.0f);
        set(*d, "tone", 10.0f);
        Runner r(*d, sr);
        auto b = impulse(sr, 0.6);
        r.run(b);
        CHECK(std::abs(echoPeakAt(b, 0, 1) - static_cast<int>(0.4 * sr)) <= 1);
    }
    {
        auto d = make<gear::DelayBlock>();
        set(*d, "sync", 1.0f);
        set(*d, "division", 5.0f); // dotted eighth
        engine::ProcessContext ctx;
        ctx.bpm = 100.0;
        d->setContext(ctx);
        CHECK(d->targetMs() == Catch::Approx(450.0));
        ctx.bpm = 120.0;
        d->setContext(ctx);
        set(*d, "division", 3.0f); // quarter
        CHECK(d->targetMs() == Catch::Approx(500.0));
        CHECK(std::isfinite(d->tailSeconds()));
    }
    {
        auto d = make<gear::DelayBlock>();
        set(*d, "mix", 100.0f);
        set(*d, "feedback", 50.0f);
        set(*d, "pingPong", 1.0f);
        set(*d, "time", 100.0f);
        Runner r(*d, sr);
        auto b = impulse(sr, 0.35);
        r.run(b);
        const int t = static_cast<int>(0.1 * sr);
        auto energy = [&](int ch, int at) {
            double e = 0.0;
            for (int i = at - 50; i < at + 400; ++i)
                e += static_cast<double>(b.getSample(ch, i)) * b.getSample(ch, i);
            return e;
        };
        // First repeat on the left only, second on the right only, each quieter.
        CHECK(energy(0, t) > 100.0 * energy(1, t));
        CHECK(energy(1, 2 * t) > 100.0 * energy(0, 2 * t));
        CHECK(energy(1, 2 * t) < energy(0, t));
        CHECK(energy(1, 2 * t) > 0.1 * energy(0, t));
        CHECK(energy(0, 3 * t) < energy(1, 2 * t));
    }
}

TEST_CASE("Reverb decays at the set time, is stereo and stays stable", "[stomps]")
{
    const double sr = 48000.0;
    auto rt60 = [&](float decay) {
        auto rv = make<gear::ReverbBlock>();
        set(*rv, "decay", decay);
        set(*rv, "damping", 0.0f);
        set(*rv, "preDelay", 0.0f);
        set(*rv, "mix", 100.0f);
        Runner r(*rv, sr);
        auto b = impulse(sr, decay * 1.5);
        r.run(b);
        // Schroeder backward integration; slope between -5 and -25 dB.
        std::vector<double> edc(static_cast<std::size_t>(b.getNumSamples()));
        double acc = 0.0;
        for (int i = b.getNumSamples() - 1; i >= 0; --i)
        {
            acc += static_cast<double>(b.getSample(0, i)) * b.getSample(0, i);
            edc[static_cast<std::size_t>(i)] = acc;
        }
        int t5 = -1, t25 = -1;
        for (std::size_t i = 0; i < edc.size(); ++i)
        {
            const double db = 10.0 * std::log10(edc[i] / edc[0]);
            if (t5 < 0 && db <= -5.0)
                t5 = static_cast<int>(i);
            if (t25 < 0 && db <= -25.0)
            {
                t25 = static_cast<int>(i);
                break;
            }
        }
        REQUIRE(t25 > t5);
        return 3.0 * (t25 - t5) / sr;
    };
    for (const float decay : {1.0f, 3.0f})
    {
        const double measured = rt60(decay);
        INFO("decay " << decay << " s measured " << measured << " s");
        CHECK(measured == Catch::Approx(decay).epsilon(0.3));
    }

    auto rv = make<gear::ReverbBlock>();
    set(*rv, "mix", 100.0f);
    Runner r(*rv, sr);
    auto b = noise(sr, 1.0, 0.3f);
    r.run(b);
    double lr = 0.0, ll = 0.0, rr = 0.0;
    for (int i = 24000; i < 48000; ++i)
    {
        const double L = b.getSample(0, i), R = b.getSample(1, i);
        lr += L * R;
        ll += L * L;
        rr += R * R;
    }
    CHECK(std::abs(lr / std::sqrt(ll * rr)) < 0.5);

    // Largest room, longest decay, no damping, 20 s of loud noise: bounded.
    auto big = make<gear::ReverbBlock>();
    set(*big, "size", 10.0f);
    set(*big, "decay", 12.0f);
    set(*big, "damping", 0.0f);
    set(*big, "mix", 100.0f);
    Runner rb(*big, sr, 512);
    float maxPeak = 0.0f;
    for (int second = 0; second < 20; ++second)
    {
        auto chunk = noise(sr, 1.0, 0.5f, static_cast<unsigned>(second + 10));
        rb.run(chunk);
        maxPeak = std::max(maxPeak, test::peak(chunk.getReadPointer(0), chunk.getNumSamples()));
    }
    CHECK(maxPeak < 8.0f);
}

TEST_CASE("Volume pedal tapers", "[stomps]")
{
    gear::VolumePedalBlock v;
    v.params().set("position", 50.0f);
    CHECK(dbOf(v.targetGain()) == Catch::Approx(-18.06f).margin(0.1));
    v.params().set("taper", 1.0f);
    CHECK(v.targetGain() == Catch::Approx(0.5f));
    v.params().set("position", 0.0f);
    CHECK(v.targetGain() == 0.0f);
    v.params().set("minLevel", -20.0f);
    CHECK(v.targetGain() == Catch::Approx(0.1f));
}

TEST_CASE("Wah sweeps from heel to toe and follows the picking in Auto", "[stomps]")
{
    auto gainAt = [](float pedal, double freq, int mode = 0, float amp = 0.1f) {
        auto w = make<gear::WahBlock>();
        set(*w, "pedal", pedal);
        set(*w, "mode", static_cast<float>(mode));
        Runner r(*w);
        auto s = sine(freq, 48000.0, amp, 0.3);
        r.run(s);
        return rmsDb(s, 0, 7200, 14400) - dbOf(amp / std::sqrt(2.0f));
    };
    CHECK(gainAt(0.0f, 350.0) > gainAt(0.0f, 2200.0) + 10.0f);
    CHECK(gainAt(100.0f, 2200.0) > gainAt(100.0f, 350.0) + 10.0f);
    CHECK(gainAt(0.0f, 350.0) == Catch::Approx(7.0f).margin(1.5)); // sqrt(Q) boost at the peak
    // Auto: a hard-picked note opens the filter further than a soft one.
    CHECK(gainAt(0.0f, 2200.0, 1, 0.5f) > gainAt(0.0f, 2200.0, 1, 0.005f) + 6.0f);
}

TEST_CASE("Stomps at their defaults stay near unity level", "[stomps]")
{
    // A plucked string (Karplus-Strong) at a typical DI level: -18 dBFS RMS.
    const double sr = 48000.0;
    juce::AudioBuffer<float> pluck(2, static_cast<int>(sr * 2.0));
    {
        std::mt19937 rng(3);
        std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
        const int period = static_cast<int>(sr / 110.0);
        std::vector<float> ring(static_cast<std::size_t>(period));
        for (auto& v : ring)
            v = dist(rng);
        for (int i = 0; i < pluck.getNumSamples(); ++i)
        {
            if (i % 24000 == 0) // re-pluck twice a second
                for (auto& v : ring)
                    v = dist(rng);
            const auto k = static_cast<std::size_t>(i % period);
            const float out = ring[k];
            ring[k] = 0.996f * 0.5f * (ring[k] + ring[(k + 1) % ring.size()]);
            pluck.setSample(0, i, out);
            pluck.setSample(1, i, out);
        }
        const float scale = juce::Decibels::decibelsToGain(-18.0f) / test::rms(pluck.getReadPointer(0), pluck.getNumSamples());
        pluck.applyGain(scale);
    }
    const float inDb = rmsDb(pluck, 0, 0, pluck.getNumSamples());
    for (const auto& info : gear::Registry::instance().all())
    {
        if (info.category != gear::Category::Stomp)
            continue;
        auto block = gear::Registry::instance().create(info.type, {});
        Runner r(*block, sr);
        auto out = pluck;
        r.run(out);
        const float change = rmsDb(out, 0, 0, out.getNumSamples()) - inDb;
        INFO(info.type << ": " << change << " dB");
        CHECK(std::abs(change) < 6.0f);
    }
}
