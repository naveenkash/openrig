#pragma once

// A processor with its recorder on.

#include "plugin/PluginProcessor.h"
#include "recorder/Project.h"
#include "recorder/Session.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <thread>

namespace openrig::test {

using recorder::Clip;
using recorder::Project;
using Op = recorder::Recorder::Op;
using Spans = std::vector<std::pair<std::int64_t, std::int64_t>>;

inline Clip clip(std::string source, std::int64_t start, std::int64_t length, std::int64_t offset = 0)
{
    Clip c;
    c.source = std::move(source);
    c.start = start;
    c.length = length;
    c.offset = offset;
    return c;
}

inline recorder::Audio silence(int length, int channels = 1)
{
    auto a = std::make_shared<juce::AudioBuffer<float>>(channels, length);
    a->clear();
    return a;
}

// Where each clip on a track starts and ends, for compact checks.
inline std::vector<std::pair<std::int64_t, std::int64_t>> spans(const Project& p, int track)
{
    std::vector<std::pair<std::int64_t, std::int64_t>> out;
    for (const auto& c : p.tracks[static_cast<std::size_t>(track)].clips)
        out.emplace_back(c.start, c.end());
    return out;
}

using Spans = std::vector<std::pair<std::int64_t, std::int64_t>>;

// The processor in the standalone app's place, with the recorder on and a
// signal of absolute sample time on the left input (the right silent, as
// with a guitar in input 1).
struct Studio
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host{proc};
    recorder::Session* session = nullptr;
    std::int64_t t = 0;
    std::vector<float> outL, outR;
    std::size_t allocs = 0;
    static constexpr int block = 256;

    explicit Studio(std::vector<std::shared_ptr<engine::Block>> chain = {})
    {
        proc.core().session().setChain(std::move(chain));
        host.prepare(48000.0, block);
        session = &proc.core().enableRecorder();
        session->setFreezeDelay(0.0);
        silence(4);
        outL.clear();
        outR.clear();
    }

    template <typename Signal> void run(int blocks, Signal signal)
    {
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < block; ++i)
            {
                host.buffer.setSample(0, i, signal(t + i));
                host.buffer.setSample(1, i, 0.0f);
            }
            {
                test::AllocationGuard guard;
                test::processRealtime(proc, host.buffer, host.midi);
                allocs += guard.allocations();
            }
            for (int i = 0; i < block; ++i)
            {
                outL.push_back(host.buffer.getSample(0, i));
                outR.push_back(host.buffer.getSample(1, i));
            }
            t += block;
            proc.core().service();
        }
    }
    void silence(int blocks)
    {
        run(blocks, [](std::int64_t) { return 0.0f; });
    }
    void command(Op op, std::int64_t position = 0) { REQUIRE(proc.core().recorder().post({op, position})); }
    Project& doc() { return session->project(); }
    recorder::Recorder::Status status() { return proc.core().recorder().status(); }
    // The audio a clip plays from its source (left channel).
    float sourceAt(const Clip& c, std::int64_t i)
    {
        return doc().source(c.source)->audio->getSample(0, static_cast<int>(c.offset + i));
    }
    // Waits (servicing) until the freezer has caught up on every track.
    bool waitFrozen()
    {
        for (int i = 0; i < 1000; ++i)
        {
            proc.core().service();
            bool all = true;
            for (int k = 0; k < recorder::numTracks; ++k)
                all = all && session->frozen(k) >= 1.0f;
            if (all)
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return false;
    }
};

inline float ramp(std::int64_t t) { return static_cast<float>((t % 113) + 1) * 0.002f; }

} // namespace openrig::test
