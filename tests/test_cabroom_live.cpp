// The cab room while it plays.
#include "app/UiController.h"
#include "dsp/Biquad.h"
#include "dsp/CabSynth.h"
#include "gear/cabs/BuiltInCab.h"
#include "plugin/PluginProcessor.h"
#include "support/CabRoomFixtures.h"
#include "support/Realtime.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <complex>
#include <nlohmann/json.hpp>
#include <numbers>
#include <thread>

using namespace openrig;
using namespace openrig::test;

namespace {

// Clicks and zipper noise in a 500 Hz tone: the peak of everything above
// 4 kHz (fourth-order high-pass) against the tone's peak, in dB, from
// sample `from` on. A clean tone measures about -72 dB (the filter's floor).
double residualDb(const std::vector<float>& x, std::size_t from, double rate = 48000.0)
{
    dsp::Biquad a, b;
    a.set(dsp::Biquad::Type::HighPass, rate, 4000.0, 0.707);
    b.set(dsp::Biquad::Type::HighPass, rate, 4000.0, 0.707);
    const std::size_t warm = std::min<std::size_t>(from, 2400);
    std::vector<float> y(x.begin() + static_cast<std::ptrdiff_t>(from - warm), x.end());
    a.process(y.data(), static_cast<int>(y.size()));
    b.process(y.data(), static_cast<int>(y.size()));
    float peak = 0.0f, hf = 0.0f;
    for (std::size_t i = warm; i < y.size(); ++i) // past the filters' start-up
    {
        peak = std::max(peak, std::abs(x[from - warm + i]));
        hf = std::max(hf, std::abs(y[i]));
    }
    return 20.0 * std::log10(std::max(hf, 1.0e-12f) / std::max(peak, 1.0e-12f));
}

} // namespace

// [clock]: paced by the wall clock, so ctest runs it with nothing beside it
// (tests/CMakeLists.txt). Among seven other tests its sleeps overrun, the
// rebuilds bunch up and the residual it measures rises by a few dB.
TEST_CASE("Moving a mic sweeps smoothly with no zipper noise", "[cabroom][realtime][clock]")
{
    // M8's "done when". A 500 Hz tone plays while mic 1 sweeps across the
    // cone and back from the grille in real time. The cab is linear, so the
    // output should be that tone with a slowly changing level and phase.
    // Clicks or zipper noise would show up as energy far above it.
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    auto cab = std::dynamic_pointer_cast<gear::BuiltInCabBlock>(session.createBlock("cab.vintage412"));
    REQUIRE(cab != nullptr);
    session.setChain({cab});
    test::TestHost host(proc);
    constexpr int block = 256;
    constexpr double rate = 48000.0;
    host.prepare(rate, block);

    double phase = 0.0;
    std::vector<float> out;
    std::size_t allocs = 0;
    auto run = [&](int blocks, auto&& each) {
        for (int b = 0; b < blocks; ++b)
        {
            each(b);
            proc.core().service();
            for (int i = 0; i < block; ++i)
            {
                const float s = 0.25f * static_cast<float>(std::sin(phase));
                phase += 2.0 * std::numbers::pi * 500.0 / rate;
                host.buffer.setSample(0, i, s);
                host.buffer.setSample(1, i, s);
            }
            test::AllocationGuard guard;
            test::processRealtime(proc, host.buffer, host.midi);
            allocs += guard.allocations();
            for (int i = 0; i < block; ++i)
                out.push_back(host.buffer.getSample(0, i));
            // Real time, so the 25 per second rebuild limit behaves as live.
            std::this_thread::sleep_for(std::chrono::microseconds(5333));
        }
    };
    run(60, [](int) {}); // settle
    // Until its first IR is running (slow under sanitizers).
    for (int i = 0; i < 1000 && cab->activeIrLength() == 0; ++i)
    {
        session.waitForLoads();
        run(1, [](int) {});
    }
    REQUIRE(cab->activeIrLength() > 0);
    run(20, [](int) {});
    const std::size_t sweepStart = out.size();
    constexpr int sweep = 300; // 1.6 s
    run(sweep, [&](int b) {
        const float t = b / float(sweep - 1);
        cab->params().set("mic1.x", -10.0f + 20.0f * t);
        cab->params().set("mic1.distance", 10.0f * t);
    });
    // The tone's level and phase over the last 0.1 s.
    auto tone = [&](std::size_t from) {
        std::complex<double> z;
        for (std::size_t i = from; i < from + 4800; ++i)
            z += static_cast<double>(out[i]) * std::polar(1.0, -2.0 * std::numbers::pi * 500.0 * i / rate);
        return z;
    };
    const auto before = tone(sweepStart - 4800);
    // Let the last IR land; under load the builds can trail the sweep.
    for (int i = 0; i < 20 && std::abs(tone(out.size() - 4800) / before - 1.0) < 0.1; ++i)
    {
        session.waitForLoads();
        run(40, [](int) {});
    }
    CHECK(allocs == 0);
    CHECK(std::abs(tone(out.size() - 4800) / before - 1.0) > 0.1); // the sweep did change the sound

    const double sweepNoise = residualDb(out, sweepStart);
    INFO("high-frequency residual during the sweep: " << sweepNoise << " dB");
    // A release build finishes every rebuild the sweep asks for (25 a second)
    // and measures about -48 dB; a debug build falls behind, crossfades less
    // often and measures about -62 dB. A click measures above -40 dB. It
    // grows with how much each step changes the sound: this cab measured -54
    // until its speakers got the stronger peak real ones have. The fade itself
    // is JUCE's, 50 ms and straight.
    CHECK(sweepNoise < -46.0);

    // The measure does catch a click: the same tone with a phase jump.
    std::vector<float> clicked(out.size());
    for (std::size_t i = 0; i < clicked.size(); ++i)
        clicked[i] = static_cast<float>(
            std::sin(2.0 * std::numbers::pi * 500.0 * i / rate + (i > clicked.size() / 2 ? 1.5 : 0.0)));
    CHECK(residualDb(clicked, sweepStart) > -40.0);
}

TEST_CASE("Dragging a mic is one undo step", "[cabroom][ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc.core());
    ui.handle("getState", nlohmann::json::object());
    const int cab = session.rig().zone("b0.cab").at(0)->nodeId;
    const auto original = session.captureRig();

    // The view sends the cone, offset and height as the mic moves.
    for (float v : {1.0f, 2.0f, 3.0f, 4.0f})
    {
        REQUIRE(ui.handle("setParam", {{"node", cab}, {"param", "mic1.x"}, {"value", v}})["ok"] == true);
        REQUIRE(ui.handle("setParam", {{"node", cab}, {"param", "mic1.y"}, {"value", -v}})["ok"] == true);
    }
    REQUIRE(ui.handle("setParam", {{"node", cab}, {"param", "mic1.cone"}, {"value", 2}})["ok"] == true);
    CHECK(session.history().undoLabel() == "Mic 1 Position");
    REQUIRE(ui.handle("undo", nlohmann::json::object())["ok"] == true);
    CHECK(session.captureRig() == original);
    CHECK_FALSE(session.history().canUndo());
}

TEST_CASE("A cab fades in when its first IR arrives", "[cabroom][realtime]")
{
    // Until its first IR is built the cab is silent (an amp without its cab
    // would blare); then the cab sound must fade in, not jump (a click on
    // adding a cab).
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    constexpr int block = 256;
    host.prepare(48000.0, block);
    session.setChain({});
    for (int i = 0; i < 20; ++i)
        proc.processBlock(host.buffer, host.midi);
    auto cab = std::dynamic_pointer_cast<gear::BuiltInCabBlock>(session.createBlock("cab.studio212"));
    session.setChain({cab});

    double phase = 0.0;
    std::vector<float> out;
    int after = -1;
    for (int b = 0; b < 4000 && after < 40; ++b)
    {
        proc.core().service();
        for (int i = 0; i < block; ++i)
        {
            const float s = 0.25f * static_cast<float>(std::sin(phase));
            phase += 2.0 * std::numbers::pi * 500.0 / 48000.0;
            host.buffer.setSample(0, i, s);
            host.buffer.setSample(1, i, s);
        }
        proc.processBlock(host.buffer, host.midi);
        for (int i = 0; i < block; ++i)
            out.push_back(host.buffer.getSample(0, i));
        if (after >= 0 || cab->activeIrLength() > 0)
            ++after;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(after >= 40);
    // From once the rig has swapped in (its own short duck) to the end.
    CHECK(residualDb(out, 8 * block) < -55.0);
}
