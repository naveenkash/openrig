#include "plugin/PluginProcessor.h"
#include "support/TestHost.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <memory>
#include <vector>

using namespace openrig;
using openrig::test::AllocationGuard;
using openrig::test::TestHost;

TEST_CASE("Allocation guard detects heap use", "[realtime]")
{
    AllocationGuard guard;
    auto v = std::make_unique<std::vector<int>>(16, 1);
    REQUIRE(v->size() == 16);
    CHECK(guard.allocations() >= 2);
}

TEST_CASE("Allocation guard ignores other threads' state", "[realtime]")
{
    AllocationGuard guard;
    CHECK(guard.allocations() == 0);
}

TEST_CASE("processBlock never allocates", "[realtime]")
{
    test::ScopedJuce juce;
    const double rate = GENERATE(44100.0, 48000.0, 96000.0, 192000.0);
    const int block = GENERATE(16, 64, 128, 512, 4096);

    OpenRigProcessor proc;
    TestHost host(proc);
    host.prepare(rate, block);
    host.runNoise(block, 4); // warm-up

    INFO("rate " << rate << " block " << block);
    CHECK(host.runNoise(block, 32) == 0);
    // Hosts may send blocks smaller than the prepared maximum.
    CHECK(host.runNoise(std::max(1, block / 3), 8) == 0);
}

TEST_CASE("processBlock with parameter changes never allocates", "[realtime]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    TestHost host(proc);
    host.prepare(48000.0, 256);

    auto& params = proc.getParameters();
    std::size_t allocs = 0;
    for (int i = 0; i < 64; ++i)
    {
        params.getParameter("global.inputTrim")->setValueNotifyingHost(static_cast<float>(i % 8) / 8.0f);
        allocs += host.runNoise(256, 1);
    }
    CHECK(allocs == 0);
}
