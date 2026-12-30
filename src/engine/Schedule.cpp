#include "engine/Schedule.h"

#include "dsp/DelayLine.h"
#include "engine/Mixer.h"

#include <cmath>

namespace openrig::engine {

std::shared_ptr<Schedule> Schedule::serial(std::vector<std::shared_ptr<Block>> chain)
{
    auto s = std::make_shared<Schedule>();
    for (auto& b : chain)
    {
        Op op;
        op.kind = OpKind::Block;
        op.block = b.get();
        op.bus = 0;
        s->ops.push_back(op);
        s->tail.push_back(b.get());
    }
    s->blocks = std::move(chain);
    return s;
}

int Schedule::pathLatency(const Path& path) const
{
    int total = path.after >= 0 ? groupLatency(path.after) : 0;
    for (const auto* b : path.blocks)
        total += b->latencySamples();
    return total;
}

int Schedule::groupLatency(int group) const
{
    int most = 0;
    for (const auto& p : groups[static_cast<std::size_t>(group)].paths)
        most = std::max(most, pathLatency(p));
    return most;
}

int Schedule::latency() const
{
    int total = lastGroup >= 0 ? groupLatency(lastGroup) : 0;
    for (const auto* b : tail)
        total += b->latencySamples();
    return total;
}

bool Schedule::stale() const
{
    if (!allocated)
        return false;
    if (mixer != nullptr && compiledDiTap >= 0 && compiledDiTap != static_cast<int>(mixer->diTap()))
        return true;
    std::size_t i = 0;
    for (const auto& g : groups)
        for (const auto& p : g.paths)
        {
            if (i >= alignedLatencies.size() || alignedLatencies[i] != pathLatency(p))
                return true;
            ++i;
        }
    // A block whose latency changed since its bypass line was made (a
    // capture that finished loading, say), on any path, grouped or not.
    for (const auto& op : ops)
        if (op.kind == OpKind::Block && op.block != nullptr)
        {
            const int line = op.delayIndex >= 0 ? delays[static_cast<std::size_t>(op.delayIndex)].length : 0;
            if (line != std::max(0, op.block->latencySamples()))
                return true;
        }
    return false;
}

void Schedule::allocate(const PrepareSpec& spec)
{
    const int n = std::max(1, spec.maxBlockSize);
    storage.setSize(numBuses * 2, n, false, true, false);
    storage.clear();
    dryStorage.setSize(2, n, false, true, false);
    buses.assign(static_cast<std::size_t>(numBuses), Bus{});
    for (int b = 0; b < numBuses; ++b)
    {
        auto& bus = buses[static_cast<std::size_t>(b)];
        bus.ch[0] = storage.getWritePointer(b * 2);
        bus.ch[1] = storage.getWritePointer(b * 2 + 1);
    }

    // Pad every path that meets others to the slowest one's latency.
    alignedLatencies.clear();
    for (std::size_t g = 0; g < groups.size(); ++g)
    {
        const int most = groupLatency(static_cast<int>(g));
        for (const auto& p : groups[g].paths)
        {
            const int own = pathLatency(p);
            alignedLatencies.push_back(own);
            if (p.delayIndex >= 0)
                delayLengths[static_cast<std::size_t>(p.delayIndex)] = most - own;
        }
    }
    delays.assign(delayLengths.size(), DelayState{});
    for (std::size_t i = 0; i < delayLengths.size(); ++i)
    {
        auto& d = delays[i];
        d.length = delayLengths[i];
        for (auto& ch : d.buffer)
            ch.assign(static_cast<std::size_t>(std::max(1, d.length)), 0.0f);
    }
    // A block with latency keeps it while bypassed: its dry signal runs
    // through a line as long, so the paths beside it stay lined up and the
    // latency the host was told stays true.
    for (auto& op : ops)
    {
        if (op.kind != OpKind::Block || op.block == nullptr)
            continue;
        op.delayIndex = -1;
        const int latency = op.block->latencySamples();
        if (latency <= 0)
            continue;
        op.delayIndex = static_cast<int>(delays.size());
        DelayState d;
        d.length = latency;
        for (auto& ch : d.buffer)
            ch.assign(static_cast<std::size_t>(latency), 0.0f);
        delays.push_back(std::move(d));
    }

    ramps.assign(static_cast<std::size_t>(numRamps), RampState{});
    for (auto& r : ramps)
    {
        r.left.prepare(spec.sampleRate, mixFadeSeconds);
        r.right.prepare(spec.sampleRate, mixFadeSeconds);
    }
    allocated = true;

    diDelay = FracDelay{};
    diDelay.sampleRate = spec.sampleRate;
    if (mixer != nullptr)
    {
        const auto longest = static_cast<int>(std::ceil(MixerBlock::maxDiDelayMs * 0.001 * spec.sampleRate));
        for (auto& ch : diDelay.buffer)
            ch.assign(static_cast<std::size_t>(longest + n + 4 + dsp::LagrangeTaps::most / 2), 0.0f);
    }
}

} // namespace openrig::engine
