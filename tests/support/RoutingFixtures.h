#pragma once

// Blocks and rigs that show where a signal went.

#include "plugin/PluginProcessor.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>

namespace openrig::test {

using engine::ChainType;

// Multiplies the signal: tells the branches apart in a mix.
struct GainBlock final : engine::Block
{
    explicit GainBlock(float g) : Block("test.gain", {}), gain(g) {}
    void prepare(const engine::PrepareSpec&) override {}
    void reset() noexcept override {}
    void process(float* const* io, int chans, int n) noexcept override
    {
        for (int ch = 0; ch < chans; ++ch)
            juce::FloatVectorOperations::multiply(io[ch], gain, n);
    }
    float gain;
};

// Delays the signal and reports it as latency, like an oversampled or
// resampled block. The delay can change while running.
struct LatencyBlock final : engine::Block
{
    explicit LatencyBlock(int samples) : Block("test.latency", {}), delay(samples) {}
    void prepare(const engine::PrepareSpec&) override
    {
        for (auto& l : line)
            l.assign(mask + 1, 0.0f);
        write = 0;
    }
    void reset() noexcept override {}
    int latencySamples() const noexcept override { return delay.load(); }
    void process(float* const* io, int chans, int n) noexcept override
    {
        const int d = delay.load();
        for (int ch = 0; ch < chans; ++ch)
        {
            auto w = write;
            for (int i = 0; i < n; ++i, ++w)
            {
                line[ch][w & mask] = io[ch][i];
                io[ch][i] = line[ch][(w - static_cast<std::size_t>(d)) & mask];
            }
        }
        write += static_cast<std::size_t>(n);
    }
    static constexpr std::size_t mask = 8191;
    std::atomic<int> delay;
    std::vector<float> line[2];
    std::size_t write = 0;
};

// A processor (at 48 kHz unless told otherwise) with an empty rig of the
// given chain type.
struct Rigged
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    test::TestHost host{proc};
    std::size_t allocs = 0;

    explicit Rigged(ChainType type, int block = 256, double sampleRate = 48000.0)
    {
        proc.core().session().setChain({});
        host.prepare(sampleRate, block);
        if (type != ChainType::Single)
            REQUIRE(proc.core().session().setChainType(type));
        settle();
    }

    engine::MixerBlock& mixer() { return *proc.core().session().rig().mixer(); }

    void place(const std::string& zone, std::shared_ptr<engine::Block> block)
    {
        REQUIRE(proc.core().session().rig().insert(zone, -1, std::move(block)));
    }

    // Compiles the rig and waits until it plays, with every delay flushed.
    void compile()
    {
        proc.core().session().rigChanged();
        settle();
    }

    void settle()
    {
        for (int i = 0; i < 400; ++i)
        {
            proc.core().service();
            silence(host.maxBlock);
            if (proc.core().session().isRigSettled() && !proc.core().session().engine().alignmentStale())
                break;
        }
        silence(16384);
    }

    void silence(int samples)
    {
        std::vector<float> zeros(static_cast<std::size_t>(samples), 0.0f);
        play(zeros, zeros);
    }

    // Plays left and right inputs through, returning both outputs.
    std::array<std::vector<float>, 2> play(const std::vector<float>& l, const std::vector<float>& r)
    {
        const int total = static_cast<int>(l.size());
        std::array<std::vector<float>, 2> out{std::vector<float>(l.size()), std::vector<float>(l.size())};
        for (int pos = 0; pos < total; pos += host.maxBlock)
        {
            const int n = std::min(host.maxBlock, total - pos);
            for (int i = 0; i < n; ++i)
            {
                host.buffer.setSample(0, i, l[static_cast<std::size_t>(pos + i)]);
                host.buffer.setSample(1, i, r[static_cast<std::size_t>(pos + i)]);
            }
            juce::AudioBuffer<float> view(host.buffer.getArrayOfWritePointers(), 2, n);
            {
                test::AllocationGuard guard;
                test::processRealtime(proc, view, host.midi);
                allocs += guard.allocations();
            }
            for (int ch = 0; ch < 2; ++ch)
                std::copy_n(host.buffer.getReadPointer(ch), n, out[static_cast<std::size_t>(ch)].begin() + pos);
        }
        return out;
    }

    std::array<std::vector<float>, 2> playMono(const std::vector<float>& x) { return play(x, x); }

    // The impulse response, after silence has flushed every delay.
    std::array<std::vector<float>, 2> impulse(int length = 4096)
    {
        silence(8192);
        std::vector<float> x(static_cast<std::size_t>(length), 0.0f);
        x[0] = 0.5f;
        return playMono(x);
    }
};

inline std::vector<float> sine(double hz, int n, float amp = 0.25f)
{
    std::vector<float> x(static_cast<std::size_t>(n));
    for (int i = 0; i < n; ++i)
        x[static_cast<std::size_t>(i)] = amp * static_cast<float>(std::sin(2.0 * std::numbers::pi * hz * i / 48000.0));
    return x;
}

// out / in, measured as RMS over the second half (after any ramp).
inline float ratio(const std::vector<float>& out, const std::vector<float>& in)
{
    const auto half = static_cast<int>(in.size() / 2);
    return test::rms(out.data() + half, half) / test::rms(in.data() + half, half);
}

// Where the impulse response's samples are non-zero.
inline std::vector<int> taps(const std::vector<float>& y)
{
    std::vector<int> at;
    for (std::size_t i = 0; i < y.size(); ++i)
        if (std::abs(y[i]) > 1.0e-6f)
            at.push_back(static_cast<int>(i));
    return at;
}

inline void setMixer(Rigged& r, const char* id, float value) { REQUIRE(r.mixer().params().set(id, value)); }

} // namespace openrig::test
