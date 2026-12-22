// Tuner (F20 Easy mode, M6): pitch detection accuracy, note naming, and the
// processor's tuner tap, mute and readings.
#include "app/UiController.h"
#include "dsp/PitchDetector.h"
#include "plugin/PluginProcessor.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>
#include <numbers>
#include <random>
#include <thread>
#include <vector>

using namespace openrig;

namespace {

double centsBetween(double hz, double reference) { return 1200.0 * std::log2(hz / reference); }

// A tone with the given harmonic amplitudes (1 = fundamental).
std::vector<float> tone(double hz, double sr, int n, std::initializer_list<double> harmonics, double noise = 0.0,
                        double phase = 0.3)
{
    std::vector<float> x(static_cast<std::size_t>(n));
    std::mt19937 rng(7);
    std::normal_distribution<double> gauss(0.0, 1.0);
    for (int i = 0; i < n; ++i)
    {
        double v = 0.0;
        int h = 1;
        for (double a : harmonics)
        {
            v += a * std::sin(2.0 * std::numbers::pi * hz * h * i / sr + phase * h);
            ++h;
        }
        x[static_cast<std::size_t>(i)] = static_cast<float>(0.25 * v + noise * gauss(rng));
    }
    return x;
}

} // namespace

TEST_CASE("Note names follow scientific pitch notation", "[tuner]")
{
    auto a = dsp::noteFor(440.0);
    CHECK(a.name == "A");
    CHECK(a.octave == 4);
    CHECK(a.midi == 69);
    CHECK(a.cents == Catch::Approx(0.0).margin(1e-9));

    auto lowE = dsp::noteFor(82.4069);
    CHECK(lowE.name == "E");
    CHECK(lowE.octave == 2);
    CHECK(lowE.cents == Catch::Approx(0.0).margin(0.01));

    auto c = dsp::noteFor(261.6256 * std::pow(2.0, 0.3 / 12.0)); // middle C, 30 cents sharp
    CHECK(c.name == "C");
    CHECK(c.octave == 4);
    CHECK(c.cents == Catch::Approx(30.0).margin(0.01));

    auto b = dsp::noteFor(246.9417 * std::pow(2.0, 0.49 / 12.0)); // B3 + 49 cents stays B3
    CHECK(b.name == "B");
    CHECK(b.octave == 3);

    CHECK(dsp::noteFor(432.0, 432.0).cents == Catch::Approx(0.0).margin(1e-9)); // reference pitch
    CHECK(dsp::noteFor(0.0).name.empty());
}

TEST_CASE("The pitch detector is accurate across the guitar and bass range", "[tuner]")
{
    constexpr double sr = 48000.0;
    dsp::PitchDetector d;
    d.prepare(sr, 4096);

    double worst = 0.0;
    // Low B on a five-string bass up to the 24th fret of the high E string,
    // detuned by odd amounts.
    for (double hz : {30.87, 41.2, 55.0, 82.41, 110.0, 146.83, 196.0, 246.94, 329.63, 440.0, 659.26, 987.77, 1318.5})
        for (double detune : {-23.7, 0.0, 11.3})
        {
            const double f = hz * std::pow(2.0, detune / 1200.0);
            // Bright, guitar-like: a strong second harmonic.
            const auto x = tone(f, sr, 4096, {1.0, 1.4, 0.6, 0.5, 0.3, 0.2});
            const auto r = d.analyse(x.data());
            INFO(f << " Hz -> " << r.hz << " Hz, clarity " << r.clarity);
            REQUIRE(r.hz > 0.0);
            const double err = std::abs(centsBetween(r.hz, f));
            worst = std::max(worst, err);
            CHECK(err < 0.5);
            CHECK(r.clarity > 0.9);
        }
    std::printf("pitch detector: worst error %.3f cents\n", worst);
}

TEST_CASE("The pitch detector finds the fundamental, not an octave", "[tuner]")
{
    constexpr double sr = 44100.0;
    dsp::PitchDetector d;
    d.prepare(sr, 4096);

    // A weak fundamental under loud harmonics: still the fundamental.
    auto weak = tone(98.0, sr, 4096, {0.3, 1.0, 0.8, 0.4});
    CHECK(dsp::noteFor(d.analyse(weak.data()).hz).name == "G");
    CHECK(dsp::noteFor(d.analyse(weak.data()).hz).octave == 2);

    // A plucked string, a few hundred milliseconds after the attack.
    const auto pluck = test::pluckedString(sr, 1.0, 110.0);
    // This Karplus-Strong loop averages each sample with the next one, so
    // its period is the delay length minus half a sample: 399.5 samples.
    const double pluckHz = sr / (static_cast<int>(sr / 110.0) - 0.5);
    for (int offset : {0, 8000, 16000}) // from the attack into the decay
    {
        const auto r = d.analyse(pluck.getReadPointer(0) + offset);
        CHECK(std::abs(centsBetween(r.hz, pluckHz)) < 0.5);
    }
    const auto r = d.analyse(pluck.getReadPointer(0) + 8000);
    CHECK(dsp::noteFor(r.hz).name == "A");
    CHECK(dsp::noteFor(r.hz).octave == 2);

    // Noise at -30 dB under the tone still reads.
    auto noisy = tone(196.0, sr, 4096, {1.0, 0.5, 0.3}, 0.008);
    const auto n = d.analyse(noisy.data());
    CHECK(std::abs(centsBetween(n.hz, 196.0)) < 2.0);
}

TEST_CASE("The pitch detector rejects silence and noise", "[tuner]")
{
    dsp::PitchDetector d;
    d.prepare(48000.0, 4096);
    std::vector<float> silence(4096, 0.0f);
    CHECK(d.analyse(silence.data()).hz == 0.0);

    std::vector<float> noise(4096);
    std::mt19937 rng(1);
    std::uniform_real_distribution<float> u(-0.3f, 0.3f);
    for (auto& v : noise)
        v = u(rng);
    CHECK(d.analyse(noise.data()).clarity < 0.6);
}

TEST_CASE("The tracker ignores a stray octave and holds the note briefly", "[tuner]")
{
    dsp::PitchTracker t;
    auto frame = [](double hz, double clarity = 0.97) { return dsp::PitchDetector::Result{hz, clarity, 0.05}; };
    constexpr double dt = 0.02;

    auto r = t.update(frame(110.0), dt);
    REQUIRE(r.pitched);
    CHECK(r.hz == Catch::Approx(110.0));
    for (int i = 0; i < 20; ++i)
        r = t.update(frame(110.0 * std::pow(2.0, 3.0 / 1200.0)), dt);    // 3 cents sharp
    CHECK(centsBetween(r.hz, 110.0) == Catch::Approx(3.0).margin(0.05)); // settled

    // One frame an octave up: ignored.
    r = t.update(frame(220.0), dt);
    CHECK(centsBetween(r.hz, 110.0) == Catch::Approx(3.0).margin(0.05));
    r = t.update(frame(110.0), dt);
    CHECK(std::abs(centsBetween(r.hz, 110.0)) < 3.0);

    // A real change of note: two frames in agreement.
    t.update(frame(146.8), dt);
    r = t.update(frame(146.8), dt);
    CHECK(r.hz == Catch::Approx(146.8));

    // Unclear frames and silence: the note holds for half a second.
    r = t.update(frame(300.0, 0.5), dt);
    CHECK(r.pitched);
    CHECK(r.hz == Catch::Approx(146.8));
    for (int i = 0; i < 30; ++i)
        r = t.update(dsp::PitchDetector::Result{}, dt);
    CHECK_FALSE(r.pitched);
}

// ---- the processor's tuner

namespace {

void setParam(OpenRigProcessor& proc, const char* id, float value)
{
    auto* p = proc.getParameters().getParameter(id);
    p->setValueNotifyingHost(p->convertTo0to1(value));
}

// Feeds `seconds` of a sine through processBlock (under the allocation
// guard) and returns the output's RMS over the last block.
// Audio goes in faster than real time, so it pauses every 50 ms of audio
// to let the tuner thread see each step, as it would live.
float playSine(OpenRigProcessor& proc, test::TestHost& host, double hz, double seconds, std::size_t& allocs)
{
    const int block = host.maxBlock;
    const int blocks = static_cast<int>(seconds * 48000.0 / block);
    const int blocksPerPause = static_cast<int>(0.05 * 48000.0 / block);
    float level = 0.0f;
    for (int b = 0; b < blocks; ++b)
    {
        if (b > 0 && b % blocksPerPause == 0)
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
        for (int i = 0; i < block; ++i)
        {
            const auto v = static_cast<float>(0.1 * std::sin(2.0 * std::numbers::pi * hz * (b * block + i) / 48000.0));
            host.buffer.setSample(0, i, v);
            host.buffer.setSample(1, i, v);
        }
        test::AllocationGuard guard;
        test::processRealtime(proc, host.buffer, host.midi);
        allocs += guard.allocations();
        level = test::rms(host.buffer.getReadPointer(0), block);
    }
    return level;
}

// Waits for the tuner thread to analyse what was played: until the reading
// meets `done`, or two seconds pass on a loaded machine. Then waits 150 ms
// more for the smoothing to finish.
template <typename Done> engine::Tuner::Reading settle(OpenRigProcessor& proc, Done done)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (!done(proc.core().tuner().reading()) && std::chrono::steady_clock::now() < deadline)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    return proc.core().tuner().reading();
}

engine::Tuner::Reading settle(OpenRigProcessor& proc)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(120));
    return proc.core().tuner().reading();
}

auto reads(const char* name)
{
    return [name](const engine::Tuner::Reading& r) { return r.pitched && dsp::noteFor(r.hz).name == name; };
}

} // namespace

TEST_CASE("The processor's tuner reads the input and mutes the output", "[tuner][processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.core().session().setChain({}); // an empty chain: output is the input
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    std::size_t allocs = 0;

    // Off: nothing is analysed and nothing is muted.
    const float off = playSine(proc, host, 110.0, 0.3, allocs);
    CHECK(off > 0.05f);
    CHECK_FALSE(settle(proc).active);

    // On, muted (the default): the output fades out in 5 ms, and the input
    // is read: A2, and how far off it is.
    setParam(proc, "global.tuner", 1.0f);
    const double flat = 110.0 * std::pow(2.0, -12.0 / 1200.0);
    const float muted = playSine(proc, host, flat, 0.3, allocs);
    CHECK(muted == 0.0f);
    auto r = settle(proc, reads("A"));
    REQUIRE(r.active);
    REQUIRE(r.pitched);
    const auto note = dsp::noteFor(r.hz);
    CHECK(note.name == "A");
    CHECK(note.octave == 2);
    CHECK(note.cents == Catch::Approx(-12.0).margin(0.5));

    // Mute off: the tuner still reads, and the guitar is heard.
    setParam(proc, "global.tunerMute", 0.0f);
    CHECK(playSine(proc, host, 82.41, 0.3, allocs) > 0.05f);
    r = settle(proc, reads("E"));
    CHECK(dsp::noteFor(r.hz).name == "E");

    // Off again: the reading goes inactive once audio stops arriving.
    setParam(proc, "global.tuner", 0.0f);
    setParam(proc, "global.tunerMute", 1.0f);
    CHECK(playSine(proc, host, 110.0, 0.1, allocs) > 0.05f); // mute applies only while tuning
    CHECK_FALSE(settle(proc, [](const auto& reading) { return !reading.active; }).active);

    CHECK(allocs == 0);
}

TEST_CASE("The UI gets tuner readings while the tuner is on or its view is open", "[tuner][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.core().session().setChain({});
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc.core());
    ui.handle("getState", nlohmann::json::object());
    std::size_t allocs = 0;

    auto meters = [&] {
        for (auto& e : ui.poll())
            if (e.name == "meters")
                return e.payload;
        return nlohmann::json();
    };
    CHECK_FALSE(meters().contains("tuner"));

    // The view open with the tuner off: live readings, no mute.
    REQUIRE(ui.handle("setTunerView", {{"open", true}})["ok"] == true);
    CHECK(playSine(proc, host, 196.0, 0.3, allocs) > 0.05f);
    settle(proc);
    auto m = meters();
    REQUIRE(m.contains("tuner"));
    CHECK(m["tuner"]["on"] == false);
    CHECK(m["tuner"]["pitched"] == true);
    CHECK(m["tuner"]["note"] == "G");
    CHECK(m["tuner"]["octave"] == 3);
    CHECK(std::abs(m["tuner"]["cents"].get<double>()) < 0.5);

    ui.handle("setTunerView", {{"open", false}});
    CHECK_FALSE(meters().contains("tuner"));

    // The tuner switch is a global parameter the UI can set.
    REQUIRE(ui.handle("setGlobal", {{"id", "global.tuner"}, {"value", 1}})["ok"] == true);
    CHECK(proc.core().tunerOn());
    CHECK(meters()["tuner"]["on"] == true);
}

// ---- Advanced mode (M10): reference, transposition, temperaments, strobe

TEST_CASE("Temperaments, reference pitch and transposition change the reading", "[tuner]")
{
    // A is always at the reference, in every temperament and root.
    for (int t = 0; t < dsp::temperamentCount; ++t)
        for (int root = 0; root < 12; ++root)
            CHECK(dsp::temperamentOffset(t, root, 9) == Catch::Approx(0.0).margin(1e-9));
    CHECK(std::string(dsp::temperamentName(2)) == "Just Major");

    // Equal temperament matches noteFor.
    auto r = dsp::temperedNoteFor(82.4069, 440.0, 0, 0, 0);
    CHECK(r.name == "E");
    CHECK(r.octave == 2);
    CHECK(r.cents == Catch::Approx(0.0).margin(0.01));
    CHECK(r.targetHz == Catch::Approx(82.4069).margin(0.001));

    // Just major on C: E is 1.9 cents above its equal-tempered place
    // (relative to A), so an equal E reads 1.9 cents flat.
    r = dsp::temperedNoteFor(329.628, 440.0, 2, 0, 0);
    CHECK(r.name == "E");
    CHECK(r.cents == Catch::Approx(-1.9).margin(0.05));
    // Rotated to D, D sits 2 cents below equal.
    CHECK(dsp::temperamentOffset(2, 2, 2) == Catch::Approx(-2.0).margin(1e-9));

    // A4 = 432: 432 Hz is an A in tune.
    r = dsp::temperedNoteFor(432.0, 432.0, 0, 0, 0);
    CHECK(r.name == "A");
    CHECK(r.cents == Catch::Approx(0.0).margin(1e-6));

    // Tuned a half step down: the low string sounds E flat and reads E.
    r = dsp::temperedNoteFor(77.7817, 440.0, 0, 0, -1);
    CHECK(r.name == "E");
    CHECK(r.octave == 2);
    CHECK(r.concertMidi == 39);
    CHECK(r.cents == Catch::Approx(0.0).margin(0.01));

    // Settings are clamped.
    const auto s =
        engine::TunerSettings::fromJson({{"reference", 300}, {"transpose", 40}, {"temperament", 99}, {"root", -3}});
    CHECK(s.reference == 415.0);
    CHECK(s.transpose == 12);
    CHECK(s.temperament == dsp::temperamentCount - 1);
    CHECK(s.root == 0);
}

namespace {

// A continuous sine across calls (the strobe folds by absolute time).
struct Sine
{
    double hz;
    std::int64_t n = 0;
    void play(OpenRigProcessor& proc, test::TestHost& host, double seconds, bool pause = true)
    {
        const int block = host.maxBlock;
        const int blocks = static_cast<int>(seconds * 48000.0 / block);
        for (int b = 0; b < blocks; ++b)
        {
            if (pause && b > 0 && b % 9 == 0)
                std::this_thread::sleep_for(std::chrono::milliseconds(30));
            for (int i = 0; i < block; ++i, ++n)
            {
                const auto v =
                    static_cast<float>(0.1 * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(n) / 48000.0));
                host.buffer.setSample(0, i, v);
                host.buffer.setSample(1, i, v);
            }
            test::processRealtime(proc, host.buffer, host.midi);
        }
    }
};

// How far (in bins, circular) the strobe pattern moved from a to b.
int strobeShift(const std::array<float, 64>& a, const std::array<float, 64>& b)
{
    int best = 0;
    double bestScore = -1e9;
    for (int s = -16; s <= 16; ++s)
    {
        double score = 0.0;
        for (int i = 0; i < 64; ++i)
            score += b[static_cast<std::size_t>(i)] * a[static_cast<std::size_t>(((i - s) % 64 + 64) % 64)];
        if (score > bestScore)
        {
            bestScore = score;
            best = s;
        }
    }
    return best;
}

} // namespace

TEST_CASE("The strobe stands still in tune and drifts right when sharp", "[tuner][processor]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.core().session().setChain({});
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    setParam(proc, "global.tuner", 1.0f);

    // The shift over 0.1 s of audio: 32 bins per period of difference.
    const auto drift = [&](double cents) {
        Sine sine{110.0 * std::pow(2.0, cents / 1200.0)};
        sine.play(proc, host, 0.5);
        const auto a = settle(proc, reads("A"));
        REQUIRE(a.pitched);
        sine.play(proc, host, 0.1, false);
        // Until the analysis thread has read that last tenth of a second:
        // a fixed sleep measured the old strobe on a slow machine.
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!proc.core().tuner().caughtUp() && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        REQUIRE(proc.core().tuner().caughtUp());
        const auto b = proc.core().tuner().reading();
        REQUIRE(b.pitched);
        CHECK(b.note.targetHz == Catch::Approx(110.0).margin(1e-6));
        return strobeShift(a.strobe, b.strobe);
    };
    const double perSecond = 32.0 * 110.0 * (std::pow(2.0, 25.0 / 1200.0) - 1.0); // bins/s at 25 cents
    CHECK(std::abs(drift(0.0)) <= 1);
    const int sharp = drift(25.0);
    const int flat = drift(-25.0);
    CHECK(sharp == Catch::Approx(perSecond * 0.1).margin(1.5));
    CHECK(flat < -2);

    // The UI gets the tempered, transposed note and the strobe.
    UiController ui(proc.core());
    ui.handle("getState", nlohmann::json::object());
    REQUIRE(ui.handle("setTunerSettings", {{"transpose", -1}, {"reference", 440}})["ok"] == true);
    Sine eb{77.7817};
    eb.play(proc, host, 0.6);
    settle(proc, [](const auto& reading) { return reading.pitched && reading.note.name == "E"; });
    nlohmann::json m;
    for (auto& e : ui.poll())
        if (e.name == "meters")
            m = e.payload;
    REQUIRE(m.contains("tuner"));
    CHECK(m["tuner"]["note"] == "E");
    CHECK(m["tuner"]["strobe"].size() == 64);
    CHECK(m["tuner"]["target"].get<double>() == Catch::Approx(77.7817).margin(0.01));
    CHECK(ui.handle("getTunerSettings", nlohmann::json::object())["settings"]["transpose"] == -1);
}
