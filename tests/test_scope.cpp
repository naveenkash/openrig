// The scope: the waves and spectra the panel draws, lined up, still and true.
#include "app/UiController.h"
#include "engine/Scope.h"
#include "gear/Registry.h"
#include "plugin/PluginProcessor.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <limits>
#include <numbers>
#include <thread>

using namespace openrig;
using engine::Scope;
using nlohmann::json;

namespace {

using Signal = std::function<double(std::int64_t sample)>;

Signal sine(double hz, double level, double rate = 48000.0)
{
    return
        [=](std::int64_t i) { return level * std::sin(2.0 * std::numbers::pi * hz * static_cast<double>(i) / rate); };
}
const Signal silence = [](std::int64_t) { return 0.0; };

// Plays both sides of the input and output through a scope, on from where it was.
struct Player
{
    explicit Player(double rate = 48000.0)
    {
        scope.prepare(rate);
        scope.setWatched(true);
    }
    void play(int samples, const Signal& inL, const Signal& inR, const Signal& outL, const Signal& outR)
    {
        constexpr int block = 256;
        std::array<std::array<float, block>, 4> x{};
        const std::array<const Signal*, 4> signals{&inL, &inR, &outL, &outR};
        for (int done = 0; done < samples; done += block)
        {
            for (std::size_t c = 0; c < x.size(); ++c)
                for (int i = 0; i < block; ++i)
                    x[c][static_cast<std::size_t>(i)] = static_cast<float>((*signals[c])(at + i));
            scope.pushInput(x[0].data(), x[1].data(), block);
            scope.pushOutput(x[2].data(), x[3].data(), block);
            at += block;
        }
    }
    void play(int samples, const Signal& in, const Signal& out) { play(samples, in, in, out, out); }

    Scope scope;
    std::int64_t at = 0;
};

float peak(const std::vector<float>& x) { return test::peak(x.data(), static_cast<int>(x.size())); }

// The frequency and level of a spectrum's tallest point.
std::pair<double, float> tallest(const std::vector<float>& db)
{
    const auto top = std::max_element(db.begin(), db.end());
    const double place = static_cast<double>(top - db.begin()) / (Scope::spectrumPoints - 1);
    return {Scope::lowestHz * std::pow(Scope::highestHz / Scope::lowestHz, place), *top};
}

} // namespace

TEST_CASE("A held note stands still on the scope", "[scope]")
{
    const double hz = GENERATE(30.87, 82.41, 329.63, 1318.5);
    CAPTURE(hz);
    const Signal note = [=](std::int64_t i) { return sine(hz, 0.2)(i) + sine(2 * hz, 0.15)(i) + sine(3 * hz, 0.1)(i); };
    Player p;
    p.play(9600, note, note);
    const auto first = p.scope.wave(10.0, 0);
    REQUIRE(first.in.size() == 480);
    REQUIRE(peak(first.in) > 0.05f);
    // Redrawn at any moment, the curve is where it was: compared between samples, as it is drawn.
    const auto drawnAt = [](const Scope::Wave& w, double x) {
        const double i = x + w.shift;
        const auto k = static_cast<std::size_t>(i);
        return std::lerp(static_cast<double>(w.in[k]), static_cast<double>(w.in[k + 1]), i - std::floor(i));
    };
    for (int frame = 0; frame < 12; ++frame)
    {
        p.play(1792, note, note);
        const auto next = p.scope.wave(10.0, 0);
        double apart = 0.0;
        for (int x = 0; x < 470; ++x)
            apart = std::max(apart, std::abs(drawnAt(first, x) - drawnAt(next, x)));
        CHECK(apart < 0.012);
    }
}

TEST_CASE("A chord's level crests don't make the scope jump between them", "[scope]")
{
    // Two crests a period, one a little taller, then the other: as a string's harmonics drift.
    const auto shape = [](double drift) {
        return [=](std::int64_t i) {
            const double a = 2.0 * std::numbers::pi * 110.0 * static_cast<double>(i) / 48000.0;
            return 0.2 * std::sin(2.0 * a) + 0.06 * (std::cos(a) - std::sin(a)) + drift * std::sin(a);
        };
    };
    Player p;
    p.play(9600, shape(0.01), shape(0.01));
    const auto before = p.scope.wave(25.0, 0);
    REQUIRE(before.in.size() > 100);
    for (int frame = 0; frame < 12; ++frame)
    {
        const double drift = frame % 2 == 0 ? -0.01 : 0.01;
        p.play(9600, shape(drift), shape(drift));
        const auto w = p.scope.wave(25.0, 0);
        // The 110 Hz part keeps its place: against the first picture it never slips half a period (93 points).
        double same = 0.0, turned = 0.0;
        for (std::size_t i = 0; i + 100 < w.in.size(); ++i)
        {
            same += std::abs(static_cast<double>(w.in[i] - before.in[i]));
            turned += std::abs(static_cast<double>(w.in[i] - before.in[i + 93]));
        }
        CHECK(same < turned);
    }
}

TEST_CASE("The scope lines the sound up with the note that made it", "[scope]")
{
    constexpr int late = 700;
    const auto note = sine(110.0, 0.3);
    Player p;
    p.play(12000, note, [&](std::int64_t i) { return i < late ? 0.0 : note(i - late); });
    const auto w = p.scope.wave(25.0, late);
    REQUIRE(w.in.size() == w.out.size());
    REQUIRE(peak(w.in) == Catch::Approx(0.3).margin(0.01));
    for (std::size_t i = 0; i < w.in.size(); ++i)
        REQUIRE(w.out[i] == Catch::Approx(w.in[i]).margin(1.0e-5));
}

TEST_CASE("The scope misses no peak, however long the window", "[scope]")
{
    Player p(192000.0);
    // One sample out of place in an otherwise low note.
    p.play(40000, sine(100.0, 0.05, 192000.0), sine(100.0, 0.05, 192000.0));
    const auto spike = p.at + 100;
    const Signal clicked = [&](std::int64_t i) { return i == spike ? 0.9 : sine(100.0, 0.05, 192000.0)(i); };
    p.play(256, clicked, clicked);
    p.play(8192, sine(100.0, 0.05, 192000.0), sine(100.0, 0.05, 192000.0));
    const auto w = p.scope.wave(50.0, 0);
    CHECK(w.in.size() <= 512);
    CHECK(peak(w.in) == Catch::Approx(0.9).margin(1.0e-4));
}

TEST_CASE("The scope shows whichever side is playing", "[scope]")
{
    const auto note = sine(110.0, 0.3);
    Player p;
    p.play(12000, silence, note, note, [&](std::int64_t i) { return -note(i); });
    auto w = p.scope.wave(25.0, 0);
    CHECK(peak(w.in) == Catch::Approx(0.3).margin(0.01));  // plugged into the right input
    CHECK(peak(w.out) == Catch::Approx(0.3).margin(0.01)); // the sides cancel out in mono
    p.play(12000, note, silence, note, silence);
    w = p.scope.wave(25.0, 0);
    CHECK(peak(w.in) == Catch::Approx(0.3).margin(0.01));
    // Neither side of the output lost: half its power.
    CHECK(tallest(p.scope.spectrum().out).second == Catch::Approx(20.0 * std::log10(0.3) - 3.0).margin(2.0));
}

TEST_CASE("With nothing played, the scope lines up on the sound", "[scope]")
{
    const auto loop = sine(220.0, 0.4);
    Player p;
    p.play(12000, silence, loop);
    const auto w = p.scope.wave(10.0, 0);
    REQUIRE(w.out.size() > 2);
    CHECK(w.out[0] <= 0.0f);
    CHECK(w.out[1] > 0.0f);
    p.play(48000, silence, silence);
    CHECK(peak(p.scope.wave(10.0, 0).out) == 0.0f);
}

TEST_CASE("The spectrum reads each note at its pitch and level", "[scope]")
{
    const double rate = GENERATE(44100.0, 48000.0, 96000.0, 192000.0);
    const double hz = GENERATE(41.2, 110.0, 1000.0, 9000.0);
    CAPTURE(rate, hz);
    Player p(rate);
    p.play(static_cast<int>(rate * 0.4), sine(hz, 0.1, rate), sine(hz, 1.0, rate));
    const auto s = p.scope.spectrum();
    REQUIRE(s.in.size() == Scope::spectrumPoints);
    const auto [inHz, inDb] = tallest(s.in);
    const auto [outHz, outDb] = tallest(s.out);
    CHECK(std::abs(std::log2(outHz / hz)) < 1.0 / 12.0);
    CHECK(std::abs(std::log2(inHz / hz)) < 1.0 / 12.0);
    CHECK(outDb == Catch::Approx(0.0).margin(2.0));
    CHECK(inDb == Catch::Approx(-20.0).margin(2.0));
    // Two octaves away there is nothing.
    const auto away = static_cast<std::size_t>(std::log(4.0 * hz / 20.0) / std::log(1000.0) * 159.0);
    if (away < s.out.size())
        CHECK(s.out[away] < -80.0f);
}

TEST_CASE("The spectrum of a low sample rate ends where the sound does", "[scope]")
{
    Player p(22050.0);
    p.play(12000, sine(440.0, 0.5, 22050.0), sine(440.0, 0.5, 22050.0));
    const auto s = p.scope.spectrum();
    REQUIRE(s.out.size() == Scope::spectrumPoints);
    CHECK(s.out.back() == Scope::floorDb);
    CHECK(tallest(s.out).second > -9.0f);
}

TEST_CASE("The scope shows nothing it doesn't have", "[scope]")
{
    Scope unopened;
    unopened.prepare(48000.0);
    CHECK(unopened.wave(25.0, 0).in.empty());
    CHECK(unopened.spectrum().in.empty());

    Player p;
    CHECK(p.scope.wave(25.0, 0).in.empty()); // open, no audio yet
    p.play(512, sine(110.0, 0.3), sine(110.0, 0.3));
    CHECK(p.scope.wave(25.0, 0).in.empty()); // not enough
    p.play(12000, sine(110.0, 0.3), sine(110.0, 0.3));
    CHECK_FALSE(p.scope.wave(25.0, 0).in.empty());
    CHECK(p.scope.wave(25.0, 1 << 20).in.empty()); // a delay longer than what is kept

    // Closed and opened again: what was heard before doesn't come back.
    p.scope.setWatched(false);
    p.play(4096, sine(110.0, 0.3), sine(110.0, 0.3));
    p.scope.setWatched(true);
    CHECK(p.scope.wave(25.0, 0).in.empty());

    // Nor does what was recorded at another sample rate.
    p.play(12000, sine(110.0, 0.3), sine(110.0, 0.3));
    p.scope.prepare(96000.0);
    CHECK(p.scope.wave(25.0, 0).in.empty());

    // A broken signal is drawn as silence.
    Player broken;
    const Signal nan = [](std::int64_t) { return std::numeric_limits<double>::quiet_NaN(); };
    broken.play(12000, nan, nan);
    for (const float v : broken.scope.spectrum().out)
        REQUIRE(v == Scope::floorDb);
    CHECK(peak(broken.scope.wave(25.0, 0).out) == 0.0f);
}

TEST_CASE("A scope read while audio pours in never shows a torn wave", "[scope]")
{
    // A ramp that never repeats inside the buffer: any splice shows as a jump.
    Player p;
    const Signal ramp = [](std::int64_t i) { return static_cast<double>(i % 1000000) * 1.0e-6; };
    p.play(12000, ramp, ramp);
    std::atomic<bool> stop{false};
    std::thread audio([&] {
        while (!stop.load())
            p.play(4096, ramp, ramp);
    });
    int shown = 0;
    for (int i = 0; i < 3000; ++i)
    {
        const auto w = p.scope.wave(10.0, 0);
        shown += w.out.empty() ? 0 : 1;
        for (std::size_t k = 1; k < w.out.size(); ++k)
            if (std::abs(w.out[k] - w.out[k - 1]) > 1.0e-5f && w.out[k] > 1.0e-4f) // but for where the ramp starts over
            {
                stop = true;
                audio.join();
                FAIL("a jump from " << w.out[k - 1] << " to " << w.out[k]);
            }
    }
    stop = true;
    audio.join();
    CHECK(shown > 0);
}

TEST_CASE("The scope knows when audio has stopped", "[scope]")
{
    Player p;
    CHECK(p.scope.isRunning(9.0)); // just opened: too soon to say otherwise
    CHECK_FALSE(p.scope.isRunning(9.4));
    p.play(256, silence, silence);
    CHECK(p.scope.isRunning(10.0));
    CHECK(p.scope.isRunning(10.2)); // between two large blocks
    CHECK_FALSE(p.scope.isRunning(10.4));
    p.play(256, silence, silence);
    CHECK(p.scope.isRunning(10.5));
}

TEST_CASE("The window gets the scope while it is open", "[scope][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    proc.core().session().setChain({}); // an empty chain: output is the input
    const int channels = GENERATE(1, 2);
    test::TestHost host(proc);
    host.prepare(48000.0, 256, channels, 2);
    std::size_t allocs = 0;
    {
        UiController ui(proc.core());
        ui.handle("getState", json::object());
        const auto scope = [&] {
            allocs += host.runNoise(256, 60);
            for (auto& e : ui.poll())
                if (e.name == "meters")
                    return e.payload.value("scope", json());
            return json();
        };
        CHECK(scope().is_null());

        REQUIRE(ui.handle("setScope", {{"view", "wave"}, {"ms", 10}})["ok"] == true);
        auto s = scope();
        CHECK(s["view"] == "wave");
        CHECK(s["ms"] == 10.0);
        CHECK(s["running"] == true);
        REQUIRE(s["in"].size() == 480);
        CHECK(s["in"] == s["out"]);
        CHECK(std::abs(s["in"][100].get<int>()) <= 2500);

        REQUIRE(ui.handle("setScope", {{"view", "spectrum"}})["ok"] == true);
        s = scope();
        CHECK(s["view"] == "spectrum");
        REQUIRE(s["out"].size() == Scope::spectrumPoints);
        CHECK(s["out"][80].get<int>() > -900);

        CHECK(ui.handle("setScope", {{"view", "sideways"}})["ok"] == false);
        CHECK(ui.handle("setScope", {{"view", 3}})["ok"] == false);
        CHECK(ui.handle("setScope", {{"view", "wave"}, {"ms", "long"}})["ok"] == true);
        CHECK(ui.handle("setScope", {{"view", "wave"}, {"ms", 1.0e9}})["ok"] == true);
        CHECK(scope()["ms"] == 50.0);

        REQUIRE(ui.handle("setScope", {{"view", "off"}})["ok"] == true);
        CHECK(scope().is_null());
        ui.handle("setScope", {{"view", "wave"}});
    }
    // The window closed with the scope open: the audio thread stops copying.
    CHECK_FALSE(proc.core().scope().isWatched());
    CHECK(allocs == 0);
}
