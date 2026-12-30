// An amp fed the same guitar on its left and right works its tubes out once. What comes out has to be what
// each side would have given alone, and stay so when the two sides stop carrying the same thing.
#include "gear/amps/AmpBlock.h"
#include "support/AllocationGuard.h"
#include "support/AmpFixtures.h"
#include "support/Signals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

using namespace openrig;

namespace {

constexpr double rate = 48000.0;
constexpr int block = 128;

// One side alone through its own amp.
juce::AudioBuffer<float> alone(const char* type, const juce::AudioBuffer<float>& in, int side)
{
    gear::AmpBlock amp(test::ampNamed(type));
    amp.prepare({rate, block});
    amp.reset();
    juce::AudioBuffer<float> out(1, in.getNumSamples());
    out.copyFrom(0, 0, in, side, 0, in.getNumSamples());
    for (int offset = 0; offset < out.getNumSamples(); offset += block)
    {
        std::array<float*, 1> io{out.getWritePointer(0, offset)};
        amp.process(io.data(), 1, std::min(block, out.getNumSamples() - offset));
    }
    return out;
}

float furthestApart(const juce::AudioBuffer<float>& a, int sideA, const juce::AudioBuffer<float>& b, int sideB)
{
    float apart = 0.0f;
    for (int i = 0; i < a.getNumSamples(); ++i)
        apart = std::max(apart, std::abs(a.getSample(sideA, i) - b.getSample(sideB, i)));
    return apart;
}

} // namespace

TEST_CASE("An amp gives each side what that side alone would get, alike or not", "[amps][sides]")
{
    const char* type = GENERATE("amp.amberline", "amp.silverbell", "amp.porchlight", "amp.chimewood", "amp.foxglove");
    CAPTURE(type);
    // Three seconds: alike, then the right side on a different note, then alike again for long enough
    // that the amp goes back to working one side out for both.
    const int second = static_cast<int>(rate);
    auto in = test::pluckedString(rate, 4.5, 110.0);
    in.applyGain(2.0f);
    const auto other = test::pluckedString(rate, 1.0, 147.0, 5);
    in.copyFrom(1, 0, in, 0, 0, in.getNumSamples());
    in.copyFrom(1, second, other, 0, 0, second);

    gear::AmpBlock amp(test::ampNamed(type));
    amp.prepare({rate, block});
    amp.reset();
    auto out = in;
    std::size_t allocations = 0;
    for (int offset = 0; offset < out.getNumSamples(); offset += block)
    {
        std::array<float*, 2> io{out.getWritePointer(0, offset), out.getWritePointer(1, offset)};
        test::AllocationGuard guard;
        amp.process(io.data(), 2, std::min(block, out.getNumSamples() - offset));
        allocations += guard.allocations();
    }
    CHECK(allocations == 0);

    const auto left = alone(type, in, 0), right = alone(type, in, 1);
    float loudest = 0.0f;
    for (int i = 0; i < left.getNumSamples(); ++i)
        loudest = std::max(loudest, std::abs(left.getSample(0, i)));
    REQUIRE(loudest > 0.01f);
    CHECK(furthestApart(out, 0, left, 0) < 1.0e-5f * loudest);
    // An amp's springs hear the left side only, so with them the right side is not what it would be alone.
    const std::string_view named(type);
    if (named != "amp.silverbell" && named != "amp.porchlight")
        CHECK(furthestApart(out, 1, right, 0) < 1.0e-5f * loudest);
    float apartWhileAlike = 0.0f;
    for (int i = 0; i < second; ++i)
        apartWhileAlike = std::max(apartWhileAlike, std::abs(out.getSample(0, i) - out.getSample(1, i)));
    CHECK(apartWhileAlike == 0.0f);
}
