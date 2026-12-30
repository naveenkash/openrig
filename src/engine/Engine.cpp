#include "engine/Engine.h"

#include "engine/Mixer.h"
#include "engine/RetireBin.h"

namespace openrig::engine {

namespace {
constexpr double bypassFadeSeconds = 0.01;
}

Engine::Engine(Services s) : services(s) {}

Engine::~Engine() { std::unique_ptr<Holder> a(active), b(retiring); }

void Engine::prepare(const PrepareSpec& spec)
{
    currentSpec = spec;
    prepared = true;
    // Audio is stopped: settle any pending swap right away.
    if (auto* pending = mailbox.take())
    {
        std::unique_ptr<Holder> old(active);
        active = pending;
    }
    std::unique_ptr<Holder> oldRetiring(retiring);
    retiring = nullptr;
    duckState = 0;
    swapping = false;

    if (active != nullptr)
    {
        for (auto& b : active->schedule->blocks)
        {
            b->prepare(spec);
            b->preparedFor = spec;
        }
        active->schedule->allocate(spec);
    }
}

void Engine::reset() noexcept
{
    if (active != nullptr)
        for (auto& b : active->schedule->blocks)
            b->reset();
}

void Engine::setSchedule(std::shared_ptr<Schedule> schedule)
{
    if (prepared)
    {
        // Only the blocks that are new. The rest are in the schedule the
        // audio thread is running now, and prepare() would free the memory
        // it is reading.
        for (auto& b : schedule->blocks)
            if (b->preparedFor != currentSpec)
            {
                b->prepare(currentSpec);
                b->preparedFor = currentSpec;
            }
        schedule->allocate(currentSpec);
    }
    latest = schedule;
    auto holder = std::make_unique<Holder>();
    holder->schedule = std::move(schedule);
    swapping = true;
    std::unique_ptr<Holder> superseded(mailbox.publish(holder.release()));
}

void Engine::serviceMessageThread()
{
    if (services.retireBin != nullptr)
        services.retireBin->collect();
    if (latest != nullptr)
        for (auto& b : latest->blocks)
            b->serviceMessageThread();
}

int Engine::latencySamples() const { return latest != nullptr ? latest->latency() : 0; }

bool Engine::alignmentStale() const { return latest != nullptr && latest->stale(); }

double Engine::tailSeconds() const
{
    double tail = 0.0;
    if (latest != nullptr)
        for (auto& b : latest->blocks)
            tail = std::max(tail, b->tailSeconds());
    return tail;
}

void Engine::process(juce::AudioBuffer<float>& buffer, int numInputChannels, const ProcessContext& ctx) noexcept
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = std::min(2, buffer.getNumChannels());
    if (numSamples == 0 || numChannels == 0)
        return;
    context = ctx;

    if (retiring != nullptr && services.retireBin != nullptr && services.retireBin->retire(retiring))
        retiring = nullptr;

    if (active == nullptr)
    {
        active = mailbox.take(); // the first schedule needs no fade
        swapping = false;
    }
    else if (duckState == 0 && retiring == nullptr && mailbox.hasPending())
    {
        duckState = 1;
    }

    if (active == nullptr || !prepared)
    {
        if (numChannels == 2 && numInputChannels == 1)
            buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
        return;
    }

    Schedule& s = *active->schedule;
    for (auto& b : s.blocks)
        b->setContext(context);

    bool stereo = numInputChannels > 1 && numChannels > 1;
    const int maxChunk = std::max(1, currentSpec.maxBlockSize);
    for (int offset = 0; offset < numSamples; offset += maxChunk)
    {
        const int n = std::min(maxChunk, numSamples - offset);
        float* io[2] = {buffer.getWritePointer(0, offset),
                        numChannels > 1 ? buffer.getWritePointer(1, offset) : nullptr};
        runChunk(s, io, numChannels, stereo, n);
    }

    if (duckState == 1)
    {
        buffer.applyGainRamp(0, numSamples, 1.0f, 0.0f);
        if (auto* pending = mailbox.take())
        {
            retiring = active;
            active = pending;
            if (services.retireBin != nullptr && services.retireBin->retire(retiring))
                retiring = nullptr;
        }
        duckState = 2;
    }
    else if (duckState == 2)
    {
        buffer.applyGainRamp(0, numSamples, 0.0f, 1.0f);
        duckState = 0;
        swapping = mailbox.hasPending();
    }
}

void Engine::runChunk(Schedule& s, float* const* io, int numChannels, bool& inputStereo, int n) noexcept
{
    Bus& in = s.bus(0);
    juce::FloatVectorOperations::copy(in.ch[0], io[0], n);
    in.stereo = inputStereo;
    if (inputStereo)
        juce::FloatVectorOperations::copy(in.ch[1], io[1], n);

    runOps(s, n);

    Bus& out = s.bus(s.outputBus);
    juce::FloatVectorOperations::copy(io[0], out.ch[0], n);
    if (numChannels > 1)
        juce::FloatVectorOperations::copy(io[1], out.stereo ? out.ch[1] : out.ch[0], n);
}

namespace {

// One channel of a bus as mono: channel 1 of a mono bus is channel 0.
const float* channelOf(const Bus& b, int ch) noexcept { return b.stereo && ch == 1 ? b.ch[1] : b.ch[0]; }

// A bus as mono into dst: stereo is summed as 0.5 (L + R), like a Mono block.
void monoInto(float* dst, const Bus& b, int n) noexcept
{
    if (!b.stereo)
    {
        if (dst != b.ch[0])
            juce::FloatVectorOperations::copy(dst, b.ch[0], n);
        return;
    }
    juce::FloatVectorOperations::add(dst, b.ch[0], b.ch[1], n);
    juce::FloatVectorOperations::multiply(dst, 0.5f, n);
}

// dst += src * gain, the gain moving on along its fade. Returns the peak of
// what was added.
float addFaded(float* dst, const float* src, dsp::Ramp& gain, int n) noexcept
{
    float peak = 0.0f;
    int i = 0;
    for (; i < n && gain.isSmoothing(); ++i)
    {
        const float added = src[i] * gain.next();
        dst[i] += added;
        peak = std::max(peak, std::abs(added));
    }
    if (i < n && gain.value() != 0.0f)
    {
        const auto range = juce::FloatVectorOperations::findMinAndMax(src + i, n - i);
        peak = std::max(peak, std::abs(gain.value()) * std::max(-range.getStart(), range.getEnd()));
        juce::FloatVectorOperations::addWithMultiply(dst + i, src + i, gain.value(), n - i);
    }
    return peak;
}

} // namespace

void Engine::runOps(Schedule& s, int n) noexcept
{
    for (const auto& op : s.ops)
    {
        switch (op.kind)
        {
        case OpKind::Block:
            runBlockOp(s, op, n);
            break;
        case OpKind::Clear:
        {
            Bus& b = s.bus(op.bus);
            juce::FloatVectorOperations::clear(b.ch[0], n);
            b.stereo = false;
            break;
        }
        case OpKind::Copy:
        {
            Bus& d = s.bus(op.bus);
            Bus& src = s.bus(op.src);
            juce::FloatVectorOperations::copy(d.ch[0], src.ch[0], n);
            if (src.stereo)
                juce::FloatVectorOperations::copy(d.ch[1], src.ch[1], n);
            d.stereo = src.stereo;
            break;
        }
        case OpKind::CopyChannel:
        {
            Bus& d = s.bus(op.bus);
            const Bus& src = s.bus(op.src);
            juce::FloatVectorOperations::copy(d.ch[0], channelOf(src, op.channel), n);
            d.stereo = false;
            break;
        }
        case OpKind::Join:
        {
            Bus& d = s.bus(op.bus);
            monoInto(d.ch[0], s.bus(op.src), n);
            monoInto(d.ch[1], s.bus(op.src2), n);
            d.stereo = true;
            break;
        }
        case OpKind::MixInto:
        {
            Bus& d = s.bus(op.bus);
            Bus& src = s.bus(op.src);
            const float g = op.gain != nullptr ? op.gain->load(std::memory_order_relaxed) : 1.0f;
            const float p = op.pan != nullptr ? op.pan->load(std::memory_order_relaxed) : 0.0f;
            const bool panned = p != 0.0f;
            if (!d.stereo && (src.stereo || panned))
            {
                juce::FloatVectorOperations::copy(d.ch[1], d.ch[0], n);
                d.stereo = true;
            }
            if (!d.stereo)
            {
                juce::FloatVectorOperations::addWithMultiply(d.ch[0], src.ch[0], g, n);
                break;
            }
            // Balance pan (constant at centre, so unpanned mixes are unity).
            const float gl = g * std::min(1.0f, 1.0f - p);
            const float gr = g * std::min(1.0f, 1.0f + p);
            juce::FloatVectorOperations::addWithMultiply(d.ch[0], src.ch[0], gl, n);
            juce::FloatVectorOperations::addWithMultiply(d.ch[1], src.stereo ? src.ch[1] : src.ch[0], gr, n);
            break;
        }
        case OpKind::Mix:
            runMixOp(s, op, n);
            break;
        case OpKind::Gain:
        {
            Bus& b = s.bus(op.bus);
            const float g = op.gain != nullptr ? op.gain->load(std::memory_order_relaxed) : 1.0f;
            juce::FloatVectorOperations::multiply(b.ch[0], g, n);
            if (b.stereo)
                juce::FloatVectorOperations::multiply(b.ch[1], g, n);
            break;
        }
        case OpKind::Delay:
        {
            Bus& b = s.bus(op.bus);
            auto& d = s.delays[static_cast<std::size_t>(op.delayIndex)];
            if (d.length <= 0)
                break;
            // Both lines advance (a mono bus feeds both), so the bus turning
            // stereo later stays aligned. Channel 1 goes first: a mono bus is
            // delayed in place in channel 0.
            for (int ch = 1; ch >= 0; --ch)
            {
                auto& line = d.buffer[ch];
                float* x = b.ch[b.stereo ? ch : 0];
                const bool out = b.stereo || ch == 0;
                int w = d.write;
                for (int i = 0; i < n; ++i)
                {
                    const float y = line[static_cast<std::size_t>(w)];
                    line[static_cast<std::size_t>(w)] = x[i];
                    if (out)
                        x[i] = y;
                    if (++w == d.length)
                        w = 0;
                }
            }
            d.write = (d.write + n) % d.length;
            break;
        }
        case OpKind::DiDelay:
            runDiDelayOp(s, op, n);
            break;
        case OpKind::Custom:
            s.customSteps[static_cast<std::size_t>(op.customIndex)]->run(s, n);
            break;
        }
    }
}

void Engine::runMixOp(Schedule& s, const Op& op, int n) noexcept
{
    auto& mixer = static_cast<MixerBlock&>(*op.block);
    Bus& d = s.bus(op.bus);
    const Bus& src = s.bus(op.src);
    auto& ramp = s.ramps[static_cast<std::size_t>(op.rampIndex)];

    // Balance pan: unity on both sides at the centre, so a centred mono
    // branch at 0 dB passes through exactly.
    const float g = mixer.gainOf(op.channel);
    const float p = std::clamp(mixer.panOf(op.channel), -1.0f, 1.0f);
    const float left = g * std::min(1.0f, 1.0f - p);
    const float right = g * std::min(1.0f, 1.0f + p);
    if (!ramp.started)
    {
        ramp.left.reset(left);
        ramp.right.reset(right);
        ramp.started = true;
    }
    const bool wasSided = ramp.left.value() != ramp.right.value();
    const bool wasSilent = ramp.left.value() == 0.0f && ramp.right.value() == 0.0f;
    ramp.left.setTarget(left);
    ramp.right.setTarget(right);
    if (wasSilent && left == 0.0f && right == 0.0f)
        return; // muted: nothing to add

    const bool sided = src.stereo || wasSided || left != right;
    if (sided && !d.stereo)
    {
        juce::FloatVectorOperations::copy(d.ch[1], d.ch[0], n);
        d.stereo = true;
    }
    // The strip's meter is the peak of what it adds to the mix, on the
    // louder side: a measurement of its output, not its source and fader.
    if (!d.stereo)
    {
        // Both sides hold the same gain: the right one keeps step unheard.
        mixer.notePeak(op.channel, addFaded(d.ch[0], src.ch[0], ramp.left, n));
        ramp.right = ramp.left;
        return;
    }
    const float peakLeft = addFaded(d.ch[0], src.ch[0], ramp.left, n);
    const float peakRight = addFaded(d.ch[1], src.stereo ? src.ch[1] : src.ch[0], ramp.right, n);
    mixer.notePeak(op.channel, std::max(peakLeft, peakRight));
}

void Engine::runDiDelayOp(Schedule& s, const Op& op, int n) noexcept
{
    const auto& mixer = static_cast<const MixerBlock&>(*op.block);
    auto& dl = s.diDelay;
    const auto size = static_cast<int>(dl.buffer[0].size());
    if (size == 0)
        return;
    const auto target = static_cast<float>(std::clamp(
        static_cast<double>(mixer.diDelayMs()) * 0.001 * dl.sampleRate, 0.0, static_cast<double>(size - n - 2)));
    if (dl.current < 0.0f)
        dl.current = target;
    Bus& b = s.bus(op.bus);
    if (dl.current == 0.0f && target == 0.0f)
    {
        // No delay: keep the line filled so turning it up starts cleanly.
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* x = channelOf(b, ch);
            auto& line = dl.buffer[ch];
            int w = dl.write;
            for (int i = 0; i < n; ++i)
            {
                line[static_cast<std::size_t>(w)] = x[i];
                if (++w == size)
                    w = 0;
            }
        }
        dl.write = (dl.write + n) % size;
        return;
    }
    // The delay glides to a new setting over the block, read with linear
    // interpolation, so turning the knob doesn't click. Channel 1 goes
    // first: a mono bus is delayed in place in channel 0.
    const float step = (target - dl.current) / static_cast<float>(n);
    for (int ch = 1; ch >= 0; --ch)
    {
        auto& line = dl.buffer[ch];
        float* x = b.ch[b.stereo ? ch : 0];
        const bool out = b.stereo || ch == 0;
        int w = dl.write;
        float delay = dl.current;
        for (int i = 0; i < n; ++i)
        {
            line[static_cast<std::size_t>(w)] = x[i];
            delay += step;
            float readPos = static_cast<float>(w) - delay;
            if (readPos < 0.0f)
                readPos += static_cast<float>(size);
            const int i0 = std::min(static_cast<int>(readPos), size - 1);
            const float frac = readPos - static_cast<float>(i0);
            const int i1 = i0 + 1 == size ? 0 : i0 + 1;
            const float a = line[static_cast<std::size_t>(i0)];
            const float c = line[static_cast<std::size_t>(i1)];
            if (out)
                x[i] = a + (c - a) * frac;
            if (++w == size)
                w = 0;
        }
    }
    dl.current = target;
    dl.write = (dl.write + n) % size;
}

void Engine::runBlockOp(Schedule& s, const Op& op, int n) noexcept
{
    Block& block = *op.block;
    Bus& bus = s.bus(op.bus);
    const float target = block.isSilenced() ? 0.0f : 1.0f;
    auto* line = op.delayIndex >= 0 ? &s.delays[static_cast<std::size_t>(op.delayIndex)] : nullptr;
    if (target == 0.0f && block.bypassMix == 0.0f)
    {
        if (line == nullptr)
            return; // bypassed: costs nothing, output is bit-exact input
        // A block with latency: the input, as late as the block would be.
        // Both lines advance, as in the Delay op.
        for (int ch = 1; ch >= 0; --ch)
        {
            auto& buffer = line->buffer[ch];
            float* x = bus.ch[bus.stereo ? ch : 0];
            const bool out = bus.stereo || ch == 0;
            int w = line->write;
            for (int i = 0; i < n; ++i)
            {
                const float delayed = buffer[static_cast<std::size_t>(w)];
                buffer[static_cast<std::size_t>(w)] = x[i];
                if (out)
                    x[i] = delayed;
                if (++w == line->length)
                    w = 0;
            }
        }
        line->write = (line->write + n) % line->length;
        return;
    }

    int chans = 1;
    switch (block.channelMode())
    {
    case ChannelMode::Mono:
        if (bus.stereo)
        {
            for (int i = 0; i < n; ++i)
                bus.ch[0][i] = 0.5f * (bus.ch[0][i] + bus.ch[1][i]);
            bus.stereo = false;
        }
        chans = 1;
        break;
    case ChannelMode::MonoToStereo:
        if (bus.stereo)
        {
            for (int i = 0; i < n; ++i)
                bus.ch[0][i] = 0.5f * (bus.ch[0][i] + bus.ch[1][i]);
            bus.stereo = false;
        }
        chans = 2;
        break;
    case ChannelMode::Stereo:
        if (!bus.stereo)
            juce::FloatVectorOperations::copy(bus.ch[1], bus.ch[0], n);
        chans = 2;
        break;
    case ChannelMode::Any:
        chans = bus.stereo ? 2 : 1;
        break;
    }

    const bool ramping = block.bypassMix != target;
    const bool wasStereo = bus.stereo;
    if (line != nullptr && !ramping && n >= line->length)
    {
        // Playing, not fading: the line only has to remember the end of
        // this block, for when the block is next switched off.
        const int length = line->length;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* x = ch == 1 && wasStereo ? bus.ch[1] : bus.ch[0];
            juce::FloatVectorOperations::copy(line->buffer[ch].data(), x + (n - length), length);
        }
        line->write = 0;
    }
    else if (line != nullptr)
    {
        // Keep the bypass line fed, so switching off has the right past,
        // and fade against the delayed input.
        for (int ch = 0; ch < 2; ++ch)
        {
            auto& buffer = line->buffer[ch];
            const float* x = ch == 1 && wasStereo ? bus.ch[1] : bus.ch[0];
            float* dry = s.dry(ch);
            int w = line->write;
            for (int i = 0; i < n; ++i)
            {
                dry[i] = buffer[static_cast<std::size_t>(w)];
                buffer[static_cast<std::size_t>(w)] = x[i];
                if (++w == line->length)
                    w = 0;
            }
        }
        line->write = (line->write + n) % line->length;
    }
    else if (ramping)
    {
        juce::FloatVectorOperations::copy(s.dry(0), bus.ch[0], n);
        juce::FloatVectorOperations::copy(s.dry(1), wasStereo ? bus.ch[1] : bus.ch[0], n);
    }

    block.process(bus.ch, chans, n);
    if (chans == 2)
        bus.stereo = true;

    if (ramping)
    {
        const float step = 1.0f / static_cast<float>(std::max(1.0, bypassFadeSeconds * currentSpec.sampleRate));
        float mix = block.bypassMix;
        for (int i = 0; i < n; ++i)
        {
            mix = target > mix ? std::min(target, mix + step) : std::max(target, mix - step);
            for (int ch = 0; ch < chans; ++ch)
            {
                const float dry = s.dry(ch)[i];
                bus.ch[ch][i] = dry + (bus.ch[ch][i] - dry) * mix;
            }
        }
        block.bypassMix = mix;
    }
}

} // namespace openrig::engine
