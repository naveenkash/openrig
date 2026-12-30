// The tuner after a pause: what it held from before must not be read as a note.
#include "engine/Tuner.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <thread>

using namespace openrig;

TEST_CASE("The tuner switched back on shows nothing until a note is played", "[tuner]")
{
    engine::Tuner tuner;
    tuner.prepare(48000.0);
    const auto waitFor = [&](auto done) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (!done(tuner.reading()) && std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        return done(tuner.reading());
    };
    // A block every few milliseconds, as a device sends them: `level` 0 is a silent input.
    std::uint64_t at = 0;
    const auto feed = [&](float level, double seconds, auto eachBlock) {
        std::array<float, 256> block{};
        for (int b = 0; b < static_cast<int>(seconds * 48000.0 / 256.0); ++b)
        {
            for (float& v : block)
                v = level *
                    static_cast<float>(std::sin(2.0 * std::numbers::pi * 146.83 * static_cast<double>(at++) / 48000.0));
            tuner.push(block.data(), nullptr, 256);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            eachBlock();
        }
    };
    feed(0.1f, 0.5, [] {});
    REQUIRE(waitFor([](const auto& r) { return r.pitched; }));
    // Switched off: nothing arrives, and the reading goes dark.
    REQUIRE(waitFor([](const auto& r) { return !r.active; }));
    // Switched on again with nobody playing: the note from before must not come back.
    bool shown = false;
    feed(0.0f, 0.4, [&] { shown = shown || tuner.reading().pitched; });
    CHECK_FALSE(shown);
    // And it still reads once a full window of new audio is in.
    feed(0.1f, 0.5, [] {});
    CHECK(waitFor([](const auto& r) { return r.pitched; }));
}
