#include "recorder/Recorder.h"

#include <signalsmith-stretch/signalsmith-stretch.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace openrig::recorder {

class Stretcher
{
public:
    signalsmith::stretch::SignalsmithStretch<float> stretch{12345};
    float semitones = 0.0f;
};

namespace {
// Every clip edge ramps over at least this many samples, so a cut doesn't click.
constexpr std::int64_t edgeFade = 96;
// Recording chunks kept ready: about 11 s of all eight tracks at 48 kHz.
constexpr int poolTarget = 48;
} // namespace

const char* transportName(Recorder::Transport t) noexcept
{
    switch (t)
    {
    case Recorder::Transport::Stopped:
        return "stopped";
    case Recorder::Transport::CountIn:
        return "countIn";
    case Recorder::Transport::Playing:
        return "playing";
    }
    return "stopped";
}

void renderClips(const std::vector<PlayClip>& clips, std::int64_t t, int n, float* l, float* r) noexcept
{
    const auto end = t + n;
    for (const auto& c : clips)
    {
        if (c.start >= end)
            break; // clips are in order
        const auto clipEnd = c.start + c.length;
        if (clipEnd <= t || c.left == nullptr)
            continue;
        const auto from = std::max(t, c.start);
        const auto to = std::min(end, clipEnd);
        const auto fadeIn = std::max(c.fadeIn, std::min(edgeFade, c.length / 2));
        const auto fadeOut = std::max(c.fadeOut, std::min(edgeFade, c.length / 2));
        const float* right = c.right != nullptr ? c.right : c.left;
        for (auto x = from; x < to; ++x)
        {
            const auto in = x - c.start;
            const auto left = clipEnd - x;
            float g = c.gain;
            if (in < fadeIn)
                g *= fadeGain(c.curve, static_cast<float>(in) / static_cast<float>(fadeIn));
            if (left <= fadeOut)
                g *= fadeGain(c.curve, static_cast<float>(left - 1) / static_cast<float>(fadeOut));
            const auto i = static_cast<std::size_t>(c.offset + in);
            l[x - t] += c.left[i] * g;
            r[x - t] += right[i] * g;
        }
    }
}

// ---------------------------------------------------------------- strip

void TrackStrip::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    for (auto& band : bands)
        for (auto& f : band)
        {
            f.setBypass();
            f.reset();
        }
    bandDb = {99.0f, 99.0f, 99.0f};
    gainL = gainR = 0.0f;
}

float TrackStrip::process(float* l, float* r, int n, const TrackMix& mix, bool audible) noexcept
{
    static constexpr std::array<dsp::Biquad::Type, 3> types{
        dsp::Biquad::Type::LowShelf, dsp::Biquad::Type::Peak, dsp::Biquad::Type::HighShelf};
    static constexpr std::array<double, 3> freqs{120.0, 1000.0, 6000.0};
    static constexpr std::array<double, 3> qs{0.707, 0.8, 0.707};
    for (std::size_t b = 0; b < 3; ++b)
    {
        const float db = mix.eq[b].load(std::memory_order_relaxed);
        if (db != bandDb[b])
        {
            bandDb[b] = db;
            for (auto& f : bands[b])
                f.set(types[b], rate, freqs[b], qs[b], db);
        }
        if (std::abs(db) > 0.01f)
        {
            bands[b][0].process(l, n);
            bands[b][1].process(r, n);
        }
    }
    const float gain = audible ? mix.gain.load(std::memory_order_relaxed) : 0.0f;
    const float pan = mix.pan.load(std::memory_order_relaxed);
    const float targetL = gain * std::min(1.0f, 1.0f - pan);
    const float targetR = gain * std::min(1.0f, 1.0f + pan);
    const float stepL = (targetL - gainL) / static_cast<float>(std::max(1, n));
    const float stepR = (targetR - gainR) / static_cast<float>(std::max(1, n));
    float peak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        gainL += stepL;
        gainR += stepR;
        l[i] *= gainL;
        r[i] *= gainR;
        peak = std::max(peak, std::max(std::abs(l[i]), std::abs(r[i])));
    }
    gainL = targetL;
    gainR = targetR;
    return peak;
}

// ---------------------------------------------------------------- click

void Click::prepare(double sampleRate) noexcept
{
    rate = sampleRate;
    decay = static_cast<float>(std::exp(-1.0 / (0.003 * sampleRate)));
    env = 0.0f;
}

void Click::trigger(bool downbeat) noexcept
{
    step = 2.0 * std::numbers::pi * (downbeat ? 1760.0 : 1320.0) / rate;
    phase = 0.0;
    env = 1.0f;
}

float Click::next() noexcept
{
    if (env < 1e-4f)
        return 0.0f;
    const float v = static_cast<float>(std::sin(phase)) * env;
    phase += step;
    env *= decay;
    return v;
}

// ---------------------------------------------------------------- recorder

Recorder::Recorder(engine::RetireBin& bin) : retireBin(bin), stretcher(std::make_unique<Stretcher>()) {}

Recorder::~Recorder()
{
    delete pending.take();
    delete active;
    delete retiring;
}

void Recorder::prepare(double sampleRate, int maxBlock)
{
    rate = sampleRate;
    capacity = std::max(maxBlock, 512);
    for (auto* v : {&scratchL, &scratchR, &outL, &outR})
        v->assign(static_cast<std::size_t>(capacity), 0.0f);
    for (auto* v : {&sumL, &sumR})
        v->assign(static_cast<std::size_t>(capacity * 2 + 16), 0.0f);
    stretcher->stretch.presetDefault(2, static_cast<float>(sampleRate));
    stretcher->stretch.setTransposeSemitones(stretcher->semitones);
    for (auto& s : strips)
        s.prepare(sampleRate);
    click.prepare(sampleRate);
    stretchReset = true;
}

void Recorder::enable() { isEnabled.store(true, std::memory_order_release); }

void Recorder::install(std::unique_ptr<Playback> playback)
{
    // One the audio thread never took is still ours to delete.
    delete pending.publish(playback.release());
}

void Recorder::takePlayback() noexcept
{
    if (retiring != nullptr && retireBin.retire(retiring))
        retiring = nullptr;
    if (retiring != nullptr)
        return; // the bin is full; try again next block
    if (auto* next = pending.take())
    {
        retiring = active;
        active = next;
        if (retiring != nullptr && retireBin.retire(retiring))
            retiring = nullptr;
    }
}

Recorder::Status Recorder::status() const noexcept
{
    Status s;
    s.transport = static_cast<Transport>(shownTransport.load(std::memory_order_relaxed));
    s.recording = shownRecording.load(std::memory_order_relaxed);
    s.practice = shownPractice.load(std::memory_order_relaxed);
    s.position = shownPosition.load(std::memory_order_relaxed);
    s.countIn = shownCountIn.load(std::memory_order_relaxed);
    s.beat = shownBeat.load(std::memory_order_relaxed);
    s.beatCount = shownBeats.load(std::memory_order_relaxed);
    s.dropouts = shownLost.load(std::memory_order_relaxed);
    return s;
}

void Recorder::service(std::vector<Event>& out)
{
    if (!enabled())
        return;
    Event e;
    while (events.pop(e))
    {
        if (e.type == EventType::Chunk)
            --chunksOut;
        out.push_back(e);
    }
    while (chunksOut < poolTarget)
    {
        auto chunk = std::make_unique<Chunk>();
        for (auto& d : chunk->data)
            d.assign(chunkFrames, 0.0f);
        if (!freeChunks.push(chunk.get()))
            break;
        allChunks.push_back(std::move(chunk));
        ++chunksOut;
    }
}

void Recorder::send(const Event& e) noexcept
{
    if (!events.push(e))
        ++lost; // the message thread has stalled for seconds
}

void Recorder::recycle(Chunk* chunk)
{
    if (chunk == nullptr)
        return;
    chunk->frames = 0;
    if (freeChunks.push(chunk))
        ++chunksOut;
    // Otherwise it stays in allChunks, unused.
}

std::int64_t Recorder::beatLength() const noexcept
{
    const double bpm = std::clamp(config.tempo.load(std::memory_order_relaxed), 20.0, 400.0);
    return std::max<std::int64_t>(1, static_cast<std::int64_t>(rate * 60.0 / bpm + 0.5));
}

bool Recorder::anySolo() const noexcept
{
    for (const auto& m : mixes)
        if (m.solo.load(std::memory_order_relaxed))
            return true;
    return false;
}

void Recorder::control(engine::TransportControl::Op op) noexcept
{
    using T = engine::TransportControl::Op;
    switch (op)
    {
    case T::PlayStop:
        return apply({Op::PlayStop, 0});
    case T::Record:
        return apply({Op::Record, 0});
    case T::Stop:
        return apply({Op::Stop, 0});
    case T::Rewind:
        return apply({Op::Rewind, 0});
    }
}

void Recorder::apply(Command c) noexcept
{
    if (!config.active.load(std::memory_order_relaxed))
        return;
    switch (c.op)
    {
    case Op::Play:
        if (transport == Transport::Stopped)
        {
            transport = Transport::Playing;
            playStart = position;
            stretchReset = true;
        }
        break;
    case Op::Stop:
        if (transport == Transport::CountIn)
        {
            transport = Transport::Stopped;
            countInLeft = 0;
        }
        else if (transport == Transport::Playing)
        {
            endTake();
            transport = Transport::Stopped;
            if (config.returnToStart.load(std::memory_order_relaxed))
                position = playStart;
        }
        else
            position = 0;
        break;
    case Op::Record:
        if (transport == Transport::Stopped)
        {
            if (practice)
                break;
            const int bars = config.countInBars.load(std::memory_order_relaxed);
            if (bars > 0)
            {
                transport = Transport::CountIn;
                countInLeft = bars * std::max(1, config.beatsPerBar.load(std::memory_order_relaxed)) * beatLength();
                countInDone = 0;
            }
            else
            {
                transport = Transport::Playing;
                playStart = position;
                startTake();
            }
        }
        else if (transport == Transport::CountIn)
        {
            transport = Transport::Stopped;
            countInLeft = 0;
        }
        else if (recording)
            endTake(); // punch out, still playing
        else if (!practice)
            startTake(); // punch in
        break;
    case Op::PlayStop:
        apply({transport == Transport::Stopped ? Op::Play : Op::Stop, 0});
        break;
    case Op::Rewind:
    {
        const auto loopStart = config.loopStart.load(std::memory_order_relaxed);
        const bool loop =
            config.loopOn.load(std::memory_order_relaxed) && config.loopEnd.load(std::memory_order_relaxed) > loopStart;
        position = loop && position != loopStart ? loopStart : 0;
        stretchReset = true;
        break;
    }
    case Op::Locate:
        position = std::max<std::int64_t>(0, c.position);
        stretchReset = true;
        break;
    }
}

void Recorder::startTake() noexcept
{
    armedMask = 0;
    armedInputs = 0;
    for (int k = 0; k < numTracks; ++k)
        if (mixes[static_cast<std::size_t>(k)].arm.load(std::memory_order_relaxed))
        {
            armedMask = static_cast<std::uint16_t>(armedMask | (1u << k));
            armedInputs |=
                (static_cast<std::uint32_t>(mixes[static_cast<std::size_t>(k)].input.load(std::memory_order_relaxed)) &
                 3u)
                << (2 * k);
        }
    if (armedMask == 0)
        return; // nothing armed: just play
    recording = true;
    capturing = false;
    captureFrames = 0;
    Event e;
    e.type = EventType::TakeStart;
    e.armed = armedMask;
    e.inputs = armedInputs;
    e.timeline = position;
    send(e);
}

void Recorder::endTake() noexcept
{
    if (!recording)
        return;
    if (capturing)
    {
        Event e;
        e.type = EventType::SegmentEnd;
        e.frame = captureFrames;
        send(e);
        capturing = false;
    }
    for (int s = 0; s < numStreams; ++s)
        flush(s);
    Event e;
    e.type = EventType::TakeEnd;
    e.frame = captureFrames;
    send(e);
    recording = false;
}

void Recorder::write(int stream, const float* l, const float* r, int n) noexcept
{
    auto& chunk = current[static_cast<std::size_t>(stream)];
    Event e;
    e.stream = static_cast<std::uint8_t>(stream);
    while (n > 0)
    {
        if (chunk == nullptr && !freeChunks.pop(chunk))
        {
            chunk = nullptr;
            e.type = EventType::Lost;
            e.frames = n;
            send(e);
            ++lost;
            return;
        }
        const int m = std::min(n, chunkFrames - chunk->frames);
        std::copy(l, l + m, chunk->data[0].data() + chunk->frames);
        if (r != nullptr)
            std::copy(r, r + m, chunk->data[1].data() + chunk->frames);
        chunk->frames += m;
        l += m;
        if (r != nullptr)
            r += m;
        n -= m;
        if (chunk->frames == chunkFrames)
            flush(stream);
    }
}

void Recorder::flush(int stream) noexcept
{
    auto& chunk = current[static_cast<std::size_t>(stream)];
    if (chunk == nullptr || chunk->frames == 0)
        return;
    Event e;
    e.type = EventType::Chunk;
    e.stream = static_cast<std::uint8_t>(stream);
    e.chunk = chunk;
    e.frames = chunk->frames;
    if (events.push(e))
    {
        chunk = nullptr;
        return;
    }
    // The queue is full: keep the chunk, losing what it held.
    e.type = EventType::Lost;
    e.chunk = nullptr;
    chunk->frames = 0;
    ++lost;
}

void Recorder::buildPieces(int from, int to, bool allowCapture) noexcept
{
    pieceCount = 0;
    auto pos = position;
    const auto loopStart = config.loopStart.load(std::memory_order_relaxed);
    const auto loopEnd = config.loopEnd.load(std::memory_order_relaxed);
    const bool loop = config.loopOn.load(std::memory_order_relaxed) && loopEnd > loopStart;
    const auto punchIn = config.punchIn.load(std::memory_order_relaxed);
    const auto punchOut = config.punchOut.load(std::memory_order_relaxed);
    const bool punch = config.punchOn.load(std::memory_order_relaxed) && punchOut > punchIn;
    int i = from;
    while (i < to)
    {
        auto len = static_cast<std::int64_t>(to - i);
        const bool last = pieceCount == static_cast<int>(pieces.size()) - 1;
        if (loop && pos < loopEnd && !last)
            len = std::min(len, loopEnd - pos);
        bool capture = false;
        if (allowCapture && recording)
        {
            if (!punch)
                capture = true;
            else if (pos < punchIn)
                len = last ? len : std::min(len, punchIn - pos);
            else if (pos < punchOut)
            {
                capture = true;
                len = last ? len : std::min(len, punchOut - pos);
            }
        }
        const int n = static_cast<int>(len);
        pieces[static_cast<std::size_t>(pieceCount++)] = {i, n, pos, capture};
        pos += n;
        i += n;
        if (loop && pos == loopEnd)
            pos = loopStart;
    }
    nextPosition = pos;
}

void Recorder::beginBlock(const float* const* in, int numIn, int n) noexcept
{
    takePlayback();
    Command c;
    while (commands.pop(c))
        apply(c);
    pieceCount = 0;
    countInSamples = 0;
    if (!isEnabled.load(std::memory_order_relaxed) || !config.active.load(std::memory_order_relaxed) || n > capacity)
        return;

    const float speed = config.speed.load(std::memory_order_relaxed);
    const float pitch = config.pitch.load(std::memory_order_relaxed);
    const bool nowPractice = std::abs(speed - 1.0f) > 0.001f || std::abs(pitch) > 0.01f;
    if (nowPractice && !practice)
        stretchReset = true;
    practice = nowPractice;
    if (practice)
        endTake();

    if (transport == Transport::CountIn)
    {
        countInSamples = static_cast<int>(std::min<std::int64_t>(n, countInLeft));
        countInLeft -= countInSamples;
        if (countInLeft == 0)
        {
            transport = Transport::Playing;
            playStart = position;
            startTake();
        }
    }
    if (transport != Transport::Playing)
        return;

    if (practice)
    {
        // Pull speed × n samples of the timeline for the stretcher.
        const double want = static_cast<double>(n) * speed + stretchCarry;
        const int inLength = std::clamp(static_cast<int>(want), 0, capacity * 2);
        stretchCarry = want - static_cast<double>(inLength);
        buildPieces(0, inLength, false);
        return;
    }

    buildPieces(countInSamples, n, true);
    const int inR = numIn > 1 ? 1 : 0;
    for (int p = 0; p < pieceCount; ++p)
    {
        const auto& piece = pieces[static_cast<std::size_t>(p)];
        if (!piece.capture)
        {
            if (capturing)
            {
                Event e;
                e.type = EventType::SegmentEnd;
                e.frame = captureFrames;
                send(e);
                capturing = false;
            }
            continue;
        }
        if (!capturing || piece.position != expected)
        {
            if (capturing)
            {
                Event e;
                e.type = EventType::SegmentEnd;
                e.frame = captureFrames;
                send(e);
            }
            Event e;
            e.type = EventType::SegmentStart;
            e.timeline = piece.position;
            e.frame = captureFrames;
            send(e);
            capturing = true;
        }
        for (int k = 0; k < numTracks; ++k)
        {
            if ((armedMask & (1u << k)) == 0)
                continue;
            const auto input = static_cast<Input>((armedInputs >> (2 * k)) & 3u);
            const float* a = in[input == Input::Right ? inR : 0] + piece.offset;
            const float* b = input == Input::Stereo ? in[inR] + piece.offset : nullptr;
            write(k, a, b, piece.length);
        }
        captureFrames += piece.length;
        expected = piece.position + piece.length;
    }
}

void Recorder::afterRig(const float* const* out, int numChannels, int /*n*/) noexcept
{
    if (!recording || practice)
        return;
    const int r = numChannels > 1 ? 1 : 0;
    for (int p = 0; p < pieceCount; ++p)
    {
        const auto& piece = pieces[static_cast<std::size_t>(p)];
        if (piece.capture)
            write(wetStream, out[0] + piece.offset, out[r] + piece.offset, piece.length);
    }
}

void Recorder::clicks(float* l, float* r, int offset, std::int64_t from, int n, float level) noexcept
{
    const auto beat = beatLength();
    const int perBar = std::max(1, config.beatsPerBar.load(std::memory_order_relaxed));
    for (int j = 0; j < n; ++j)
    {
        const auto t = from + j;
        if (t % beat == 0)
        {
            const auto index = static_cast<int>((t / beat) % perBar);
            click.trigger(index == 0);
            lastBeat = index;
            ++beats;
        }
        const float v = click.next() * level;
        l[offset + j] += v;
        r[offset + j] += v;
    }
}

void Recorder::renderPieces(float* l, float* r, int outOffset, bool inPractice, float* peakOut) noexcept
{
    const bool solo = anySolo();
    for (int p = 0; p < pieceCount; ++p)
    {
        const auto& piece = pieces[static_cast<std::size_t>(p)];
        for (int k = 0; k < numTracks; ++k)
        {
            const auto& clips = active->tracks[static_cast<std::size_t>(k)];
            if (clips.empty())
                continue;
            auto& mix = mixes[static_cast<std::size_t>(k)];
            std::fill(scratchL.begin(), scratchL.begin() + piece.length, 0.0f);
            std::fill(scratchR.begin(), scratchR.begin() + piece.length, 0.0f);
            renderClips(clips, piece.position, piece.length, scratchL.data(), scratchR.data());
            // A track being recorded is replaced, not heard.
            const bool replaced = !inPractice && piece.capture && (armedMask & (1u << k)) != 0;
            const bool audible = !mix.mute.load(std::memory_order_relaxed) &&
                                 (!solo || mix.solo.load(std::memory_order_relaxed)) && !replaced;
            const float peak = strips[static_cast<std::size_t>(k)].process(
                scratchL.data(), scratchR.data(), piece.length, mix, audible);
            peakOut[k] = std::max(peakOut[k], peak);
            float* dl = l + outOffset + piece.offset;
            float* dr = r + outOffset + piece.offset;
            for (int i = 0; i < piece.length; ++i)
            {
                dl[i] += scratchL[static_cast<std::size_t>(i)];
                dr[i] += scratchR[static_cast<std::size_t>(i)];
            }
        }
    }
}

void Recorder::endBlock(float* const* out, int numChannels, int n) noexcept
{
    const bool running =
        isEnabled.load(std::memory_order_relaxed) && config.active.load(std::memory_order_relaxed) && n <= capacity;
    if (running)
    {
        // Mix into our own stereo buffers, then onto the output.
        std::fill(outL.begin(), outL.begin() + n, 0.0f);
        std::fill(outR.begin(), outR.begin() + n, 0.0f);
        const float clickLevel = config.metronomeVolume.load(std::memory_order_relaxed) * 0.5f;
        if (countInSamples > 0)
        {
            clicks(outL.data(), outR.data(), 0, countInDone, countInSamples, clickLevel);
            countInDone += countInSamples;
        }
        std::array<float, numTracks> blockPeaks{};
        const bool metronome = config.metronome.load(std::memory_order_relaxed);
        if (transport == Transport::Playing && pieceCount > 0)
        {
            if (!practice)
            {
                if (active != nullptr)
                    renderPieces(outL.data(), outR.data(), 0, false, blockPeaks.data());
                if (metronome)
                    for (int p = 0; p < pieceCount; ++p)
                    {
                        const auto& piece = pieces[static_cast<std::size_t>(p)];
                        clicks(outL.data(), outR.data(), piece.offset, piece.position, piece.length, clickLevel);
                    }
            }
            else
            {
                const auto& lastPiece = pieces[static_cast<std::size_t>(pieceCount - 1)];
                const int inLength = lastPiece.offset + lastPiece.length;
                std::fill(sumL.begin(), sumL.begin() + inLength, 0.0f);
                std::fill(sumR.begin(), sumR.begin() + inLength, 0.0f);
                if (active != nullptr)
                    renderPieces(sumL.data(), sumR.data(), 0, true, blockPeaks.data());
                if (metronome)
                    for (int p = 0; p < pieceCount; ++p)
                    {
                        const auto& piece = pieces[static_cast<std::size_t>(p)];
                        clicks(sumL.data(), sumR.data(), piece.offset, piece.position, piece.length, clickLevel);
                    }
                auto& s = *stretcher;
                if (stretchReset)
                {
                    s.stretch.reset();
                    stretchReset = false;
                }
                const float pitch = config.pitch.load(std::memory_order_relaxed);
                if (pitch != s.semitones)
                {
                    s.semitones = pitch;
                    s.stretch.setTransposeSemitones(pitch);
                }
                float* ins[] = {sumL.data(), sumR.data()};
                float* outs[] = {scratchL.data(), scratchR.data()};
                s.stretch.process(ins, inLength, outs, n);
                for (int i = 0; i < n; ++i)
                {
                    outL[static_cast<std::size_t>(i)] += scratchL[static_cast<std::size_t>(i)];
                    outR[static_cast<std::size_t>(i)] += scratchR[static_cast<std::size_t>(i)];
                }
            }
            position = nextPosition;
        }

        const float master = config.master.load(std::memory_order_relaxed);
        if (numChannels > 1)
            for (int i = 0; i < n; ++i)
            {
                out[0][i] += outL[static_cast<std::size_t>(i)] * master;
                out[1][i] += outR[static_cast<std::size_t>(i)] * master;
            }
        else if (numChannels == 1)
            for (int i = 0; i < n; ++i)
                out[0][i] += 0.5f * (outL[static_cast<std::size_t>(i)] + outR[static_cast<std::size_t>(i)]) * master;
        for (int k = 0; k < numTracks; ++k)
        {
            auto& shown = peaks[static_cast<std::size_t>(k)];
            if (blockPeaks[static_cast<std::size_t>(k)] > shown.load(std::memory_order_relaxed))
                shown.store(blockPeaks[static_cast<std::size_t>(k)], std::memory_order_relaxed);
        }
    }
    shownTransport.store(static_cast<std::uint8_t>(transport), std::memory_order_relaxed);
    shownRecording.store(recording, std::memory_order_relaxed);
    shownPractice.store(practice, std::memory_order_relaxed);
    shownPosition.store(position, std::memory_order_relaxed);
    const auto beat = beatLength();
    shownCountIn.store(transport == Transport::CountIn ? static_cast<int>((countInLeft + beat - 1) / beat) : 0,
                       std::memory_order_relaxed);
    shownBeat.store(lastBeat, std::memory_order_relaxed);
    shownBeats.store(beats, std::memory_order_relaxed);
    shownLost.store(lost, std::memory_order_relaxed);
}

} // namespace openrig::recorder
