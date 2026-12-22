#include "engine/Looper.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>

namespace openrig::engine {

namespace {
constexpr std::int64_t snapshotBudget = 65536; // samples per track per block
} // namespace

const char* looperStateName(Looper::State s) noexcept
{
    switch (s)
    {
    case Looper::State::Empty:
        return "empty";
    case Looper::State::CountIn:
        return "countIn";
    case Looper::State::Recording:
        return "recording";
    case Looper::State::Playing:
        return "playing";
    case Looper::State::Overdubbing:
        return "overdubbing";
    case Looper::State::Stopped:
        return "stopped";
    }
    return "empty";
}

Looper::~Looper()
{
    delete active;
    delete retiring;
}

// ------------------------------------------------------------ message thread

std::unique_ptr<Looper::Storage> Looper::makeStorage(double sampleRate, double maxSeconds)
{
    auto s = std::make_unique<Storage>();
    s->sampleRate = sampleRate;
    s->capacity = static_cast<std::int64_t>(std::ceil(std::clamp(maxSeconds, 5.0, 600.0) * sampleRate));
    for (auto& track : s->buffers)
        for (auto& which : track)
            for (auto& channel : which)
                channel.assign(static_cast<std::size_t>(s->capacity), 0.0f);
    return s;
}

void Looper::install(std::unique_ptr<Storage> storage)
{
    installed = storage.get();
    delete pending.publish(storage.release());
}

Looper::Status Looper::status() const noexcept
{
    Status s;
    s.ready = shownReady.load(std::memory_order_acquire);
    if (installed != nullptr)
    {
        s.sampleRate = installed->sampleRate;
        s.capacity = installed->capacity;
    }
    s.cycle = shownCycle.load(std::memory_order_relaxed);
    s.beat = shownBeat.load(std::memory_order_relaxed);
    s.beatCount = shownBeats.load(std::memory_order_relaxed);
    s.countInBeats = shownCountIn.load(std::memory_order_relaxed);
    s.loopBpm = shownLoopBpm.load(std::memory_order_relaxed);
    s.tempoLocked = s.loopBpm > 0.0;
    for (int k = 0; k < numTracks; ++k)
    {
        auto& out = s.tracks[static_cast<std::size_t>(k)];
        const auto& in = shown[static_cast<std::size_t>(k)];
        out.state = static_cast<State>(in.state.load(std::memory_order_relaxed));
        out.mode = static_cast<Mode>(config.mode[static_cast<std::size_t>(k)].load(std::memory_order_relaxed));
        out.length = in.length.load(std::memory_order_relaxed);
        out.position = in.position.load(std::memory_order_relaxed);
        out.canUndo = in.canUndo.load(std::memory_order_relaxed);
        out.canRedo = in.canRedo.load(std::memory_order_relaxed);
        out.stopPending = in.stopPending.load(std::memory_order_relaxed);
        out.peak = in.peak.load(std::memory_order_relaxed);
        out.volume = config.volume[static_cast<std::size_t>(k)].load(std::memory_order_relaxed);
    }
    return s;
}

juce::AudioBuffer<float> Looper::render(int track) const
{
    const auto s = status();
    if (track < 0 || track >= numTracks)
        return {};
    const auto& t = s.tracks[static_cast<std::size_t>(track)];
    const auto& p = shown[static_cast<std::size_t>(track)];
    const bool hasLoop = t.state == State::Playing || t.state == State::Stopped || t.state == State::Overdubbing;
    if (!hasLoop || t.length <= 0 || s.tracks[0].state == State::Recording || s.tracks[1].state == State::Recording)
        return {};
    juce::AudioBuffer<float> out(2, static_cast<int>(t.length));
    for (int ch = 0; ch < 2; ++ch)
        if (const float* src = p.cur[static_cast<std::size_t>(ch)].load(std::memory_order_acquire))
            out.copyFrom(ch, 0, src, static_cast<int>(t.length));
    return out;
}

juce::AudioBuffer<float> Looper::renderMix() const
{
    const auto s = status();
    std::int64_t length = 0, longest = 0;
    std::array<juce::AudioBuffer<float>, numTracks> loops;
    for (int k = 0; k < numTracks; ++k)
    {
        loops[static_cast<std::size_t>(k)] = render(k);
        const auto n = static_cast<std::int64_t>(loops[static_cast<std::size_t>(k)].getNumSamples());
        if (n == 0)
            continue;
        length = length == 0 ? n : std::lcm(length, n);
        longest = std::max(longest, n);
    }
    if (length == 0)
        return {};
    // Both loops come round together after the least common multiple of
    // their lengths (lengths are whole cycles, so it's short in practice).
    length = std::min(length, longest * 8);
    juce::AudioBuffer<float> mix(2, static_cast<int>(length));
    mix.clear();
    const float master = config.master.load(std::memory_order_relaxed);
    for (int k = 0; k < numTracks; ++k)
    {
        const auto& loop = loops[static_cast<std::size_t>(k)];
        const int n = loop.getNumSamples();
        if (n == 0)
            continue;
        const float gain = master * config.volume[static_cast<std::size_t>(k)].load(std::memory_order_relaxed);
        for (int at = 0; at < static_cast<int>(length); at += n)
            for (int ch = 0; ch < 2; ++ch)
                mix.addFrom(ch, at, loop, ch, 0, std::min(n, static_cast<int>(length) - at), gain);
    }
    return mix;
}

// ------------------------------------------------------------ audio thread

void Looper::takeStorage() noexcept
{
    if (retiring != nullptr && retireBin.retire(retiring))
        retiring = nullptr;
    if (retiring != nullptr || !pending.hasPending())
        return;
    if (auto* next = pending.take())
    {
        if (!retireBin.retire(active))
            retiring = active;
        active = next;
        resetTracks();
    }
}

void Looper::resetTracks() noexcept
{
    for (std::size_t k = 0; k < tracks.size(); ++k)
    {
        auto& t = tracks[k];
        t = Track{};
        for (std::size_t ch = 0; ch < 2; ++ch)
        {
            t.cur[ch] = active->buffers[k][0][ch].data();
            t.alt[ch] = active->buffers[k][1][ch].data();
        }
    }
    now = cycle = cycleStart = 0;
    loopBeats = 0;
    countInUntil = 0;
    countInTrack = -1;
}

std::int64_t Looper::index(const Track& t) const noexcept
{
    if (t.length <= 0)
        return 0;
    const auto i = (now - t.start) % t.length;
    return i < 0 ? i + t.length : i;
}

bool Looper::otherHasLoop(int track) const noexcept
{
    for (int k = 0; k < numTracks; ++k)
    {
        const auto& t = tracks[static_cast<std::size_t>(k)];
        if (k != track && t.length > 0 &&
            (t.state == State::Playing || t.state == State::Overdubbing || t.state == State::Stopped))
            return true;
    }
    return false;
}

std::int64_t Looper::beatLength() const noexcept
{
    if (cycle > 0 && loopBeats > 0)
        return cycle / loopBeats;
    const double sr = active != nullptr ? active->sampleRate : 48000.0;
    return std::max<std::int64_t>(1,
                                  static_cast<std::int64_t>(std::llround(60.0 / std::clamp(bpmNow, 20.0, 400.0) * sr)));
}

void Looper::apply(Command c) noexcept
{
    if (active == nullptr)
        return;
    const int k = std::clamp<int>(c.track, 0, numTracks - 1);
    const bool sudden = config.stopMode.load(std::memory_order_relaxed) == static_cast<std::uint8_t>(StopMode::Sudden);
    switch (c.op)
    {
    case Op::Press:
        press(k);
        break;
    case Op::Stop:
        stop(k, sudden);
        break;
    case Op::Undo:
        undo(k);
        break;
    case Op::Redo:
        redo(k);
        break;
    case Op::Clear:
        clear(k);
        break;
    case Op::ClearAll:
        for (int i = 0; i < numTracks; ++i)
            clear(i);
        break;
    case Op::PlayAll:
    {
        int first = -1;
        for (int i = 0; i < numTracks; ++i)
            if (tracks[static_cast<std::size_t>(i)].state == State::Stopped && first < 0)
                first = i;
        if (first < 0)
            break;
        restartIfAllStopped(first);
        for (auto& t : tracks)
            if (t.state == State::Stopped)
            {
                t.state = State::Playing;
                t.stopPending = false;
            }
        break;
    }
    case Op::StopAll:
        for (int i = 0; i < numTracks; ++i)
            stop(i, sudden);
        break;
    case Op::PlayStop:
    {
        bool running = countInTrack >= 0;
        for (const auto& t : tracks)
            running =
                running || t.state == State::Playing || t.state == State::Overdubbing || t.state == State::Recording;
        apply({running ? Op::StopAll : Op::PlayAll, 0});
        break;
    }
    }
}

void Looper::press(int k) noexcept
{
    auto& t = tracks[static_cast<std::size_t>(k)];
    switch (t.state)
    {
    case State::Empty:
    {
        const bool metronome = config.metronome.load(std::memory_order_relaxed);
        const int bars = config.countInBars.load(std::memory_order_relaxed);
        if (cycle == 0 && !otherHasLoop(k) && metronome && bars > 0 && countInTrack < 0)
        {
            // Count in from a downbeat, then record on the next one.
            metronomeAnchor = now;
            countInUntil = now + static_cast<std::int64_t>(bars) *
                                     std::max(1, config.beatsPerBar.load(std::memory_order_relaxed)) * beatLength();
            countInTrack = k;
            t.state = State::CountIn;
        }
        else
        {
            startRecording(k);
        }
        break;
    }
    case State::CountIn:
        countInTrack = -1;
        t.state = State::Empty;
        break;
    case State::Recording:
        if (t.closeAt == 0)
            close(k);
        break;
    case State::Overdubbing:
        t.state = State::Playing;
        break;
    case State::Playing:
        t.stopPending = false;
        beginPass(k);
        break;
    case State::Stopped:
        restartIfAllStopped(k);
        t.state = State::Playing;
        t.stopPending = false;
        break;
    }
}

void Looper::stop(int k, bool sudden) noexcept
{
    auto& t = tracks[static_cast<std::size_t>(k)];
    switch (t.state)
    {
    case State::Empty:
    case State::Stopped:
        break;
    case State::CountIn:
        press(k); // cancels
        break;
    case State::Recording:
        // Close the loop, then stop once it's closed.
        t.stopPending = true;
        if (t.closeAt == 0)
            close(k);
        break;
    case State::Overdubbing:
        t.state = State::Playing;
        [[fallthrough]];
    case State::Playing:
        if (sudden)
        {
            t.state = State::Stopped;
            t.stopPending = false;
        }
        else
        {
            t.stopPending = true;
        }
        break;
    }
}

void Looper::startRecording(int k) noexcept
{
    auto& t = tracks[static_cast<std::size_t>(k)];
    t.state = State::Recording;
    t.recorded = 0;
    t.closeAt = 0;
    t.length = 0;
    t.start = now;
    t.last = Track::Last::None;
    t.undone = false;
    t.stopPending = false;
    // A new recording ends any chance of bringing back an undone one.
    for (auto& other : tracks)
        if (other.undone && other.last == Track::Last::Record)
        {
            other.undone = false;
            other.last = Track::Last::None;
            other.length = 0;
        }
}

void Looper::close(int k) noexcept
{
    auto& t = tracks[static_cast<std::size_t>(k)];
    const auto rec = t.recorded;
    if (rec <= 0)
    {
        t.state = State::Empty;
        return;
    }
    const bool second = otherHasLoop(k) && cycle > 0;
    const bool toBeats = !second && config.metronome.load(std::memory_order_relaxed);
    const std::int64_t unit = second ? cycle : toBeats ? beatLength() : 0;
    std::int64_t target = rec;
    if (unit > 0)
    {
        const auto below = (rec / unit) * unit;
        const auto above = below + unit;
        if (second) // a late press folds back; anything else waits for the next cycle
            target = below > 0 && rec - below < unit / 8 ? below : above;
        else // the nearest beat
            target = below > 0 && rec - below < above - rec ? below : above;
        if (target > active->capacity)
            target = below > 0 ? below : rec;
        if (toBeats && cycle == 0)
            loopBeats = static_cast<int>(target / unit);
    }
    if (target <= rec)
    {
        // Pressed just after the end: what was played past it goes on top of
        // the loop's start, as on a hardware looper.
        for (std::size_t ch = 0; ch < 2; ++ch)
            for (auto j = target; j < rec; ++j)
                t.cur[ch][j - target] += t.cur[ch][j];
        t.closeAt = target;
        finishClose(k);
    }
    else
    {
        t.closeAt = target; // keep recording until then
    }
}

void Looper::finishClose(int k) noexcept
{
    auto& t = tracks[static_cast<std::size_t>(k)];
    t.length = t.closeAt;
    t.closeAt = 0;
    if (cycle == 0)
    {
        cycle = t.length;
        cycleStart = t.start;
        shownLoopBpm.store(loopBeats > 0 ? bpmNow : 0.0, std::memory_order_relaxed);
    }
    t.last = Track::Last::Record;
    t.undone = false;
    if (t.stopPending)
    {
        t.state = State::Stopped;
        t.stopPending = false;
    }
    else if (config.mode[static_cast<std::size_t>(k)].load(std::memory_order_relaxed) ==
             static_cast<std::uint8_t>(Mode::RecOdPlay))
    {
        beginPass(k);
    }
    else
    {
        t.state = State::Playing;
    }
}

void Looper::beginPass(int k) noexcept
{
    auto& t = tracks[static_cast<std::size_t>(k)];
    t.state = State::Overdubbing;
    t.passStart = 0; // set by the pass's first sample
    t.passLength = 0;
    t.snapshot = 0;
    t.last = Track::Last::Overdub;
    t.undone = false;
}

void Looper::completeSnapshot(Track& t, std::int64_t budget) noexcept
{
    // Copies the loop into the undo snapshot wherever this pass hasn't been
    // yet (where it has, the overdub saved the old samples itself).
    if (t.passLength >= t.length)
    {
        t.snapshot = t.length;
        return;
    }
    const auto end = std::min(t.length, t.snapshot + budget);
    for (auto j = t.snapshot; j < end; ++j)
    {
        auto offset = (j - t.passStart) % t.length;
        if (offset < 0)
            offset += t.length;
        if (offset < t.passLength)
            continue;
        t.alt[0][j] = t.cur[0][j];
        t.alt[1][j] = t.cur[1][j];
    }
    t.snapshot = end;
}

void Looper::undo(int k) noexcept
{
    auto& t = tracks[static_cast<std::size_t>(k)];
    if (t.state == State::CountIn || t.state == State::Recording)
    {
        // Undo while recording the loop abandons it.
        if (t.state == State::CountIn)
            countInTrack = -1;
        t.state = State::Empty;
        t.length = 0;
        t.closeAt = 0;
        t.last = Track::Last::None;
        return;
    }
    if (t.undone || t.last == Track::Last::None)
        return;
    if (t.last == Track::Last::Overdub)
    {
        if (t.state == State::Overdubbing)
            t.state = State::Playing;
        completeSnapshot(t, t.length);
        std::swap(t.cur, t.alt);
        t.undone = true;
        return;
    }
    // The loop itself: the track empties, but redo can bring it back.
    t.state = State::Empty;
    t.stopPending = false;
    t.undone = true;
    if (!otherHasLoop(k))
    {
        cycle = 0;
        loopBeats = 0;
        shownLoopBpm.store(0.0, std::memory_order_relaxed);
    }
}

void Looper::redo(int k) noexcept
{
    auto& t = tracks[static_cast<std::size_t>(k)];
    if (!t.undone)
        return;
    t.undone = false;
    if (t.last == Track::Last::Overdub)
    {
        std::swap(t.cur, t.alt);
        return;
    }
    if (cycle == 0)
    {
        cycle = t.length;
        cycleStart = t.start;
    }
    restartIfAllStopped(k);
    t.state = State::Playing;
}

void Looper::clear(int k) noexcept
{
    auto& t = tracks[static_cast<std::size_t>(k)];
    if (countInTrack == k)
        countInTrack = -1;
    t.state = State::Empty;
    t.length = 0;
    t.closeAt = 0;
    t.last = Track::Last::None;
    t.undone = false;
    t.stopPending = false;
    if (!otherHasLoop(k))
    {
        cycle = 0;
        loopBeats = 0;
        shownLoopBpm.store(0.0, std::memory_order_relaxed);
    }
}

void Looper::restartIfAllStopped(int k) noexcept
{
    for (const auto& t : tracks)
        if (t.state == State::Playing || t.state == State::Overdubbing || t.state == State::Recording)
            return; // join in, in time
    // Nothing is running: start this loop from its top. Every loop and the
    // metronome shift together, so they stay in time with each other.
    const auto d = index(tracks[static_cast<std::size_t>(k)]);
    for (auto& t : tracks)
        t.start += d;
    cycleStart += d;
}

void Looper::process(float* const* channels, int numChannels, int numSamples, double bpm) noexcept
{
    takeStorage();
    if (active == nullptr || numSamples <= 0 || numChannels <= 0)
        return;
    shownReady.store(true, std::memory_order_release);
    bpmNow = bpm > 0.0 ? bpm : 120.0;
    Command c;
    while (commands.pop(c))
        apply(c);

    const bool metronome = config.metronome.load(std::memory_order_relaxed);
    if (metronome && !metronomeWasOn && cycle == 0 && countInTrack < 0)
        metronomeAnchor = now; // start counting from the switch
    metronomeWasOn = metronome;
    const bool clickHeard = !config.metronomeMute.load(std::memory_order_relaxed);
    const float clickLevel = config.metronomeVolume.load(std::memory_order_relaxed) * 0.5f;
    const int beatsPerBar = std::max(1, config.beatsPerBar.load(std::memory_order_relaxed));
    const float master = config.master.load(std::memory_order_relaxed);
    const double sr = active->sampleRate;
    // Starts, stops and volume changes ramp linearly over 5 ms, landing
    // exactly on the level.
    const float step = 1.0f / static_cast<float>(0.005 * sr);
    const float clickDecay = std::exp(-1.0f / static_cast<float>(0.012 * sr));
    std::array<float, numTracks> targetGain{};
    for (std::size_t k = 0; k < tracks.size(); ++k)
        targetGain[k] = master * config.volume[k].load(std::memory_order_relaxed);

    float* left = channels[0];
    float* right = numChannels > 1 ? channels[1] : channels[0];
    for (auto& t : tracks)
        t.peak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i], inR = right[i];
        float outL = inL, outR = inR;

        if (countInTrack >= 0 && now >= countInUntil)
        {
            startRecording(countInTrack); // on the downbeat
            countInTrack = -1;
        }

        for (std::size_t k = 0; k < tracks.size(); ++k)
        {
            auto& t = tracks[k];
            float pl = 0.0f, pr = 0.0f;
            bool audible = false;
            switch (t.state)
            {
            case State::Recording:
                if (t.recorded < active->capacity)
                {
                    t.cur[0][t.recorded] = inL;
                    t.cur[1][t.recorded] = inR;
                    ++t.recorded;
                }
                if (t.closeAt == 0 && t.recorded >= active->capacity)
                    close(static_cast<int>(k)); // full: close it here
                if (t.closeAt > 0 && t.recorded >= t.closeAt)
                    finishClose(static_cast<int>(k));
                break;
            case State::Overdubbing:
            {
                const auto j = index(t);
                pl = t.cur[0][j];
                pr = t.cur[1][j];
                if (t.passLength == 0)
                    t.passStart = j;
                if (t.passLength < t.length)
                {
                    t.alt[0][j] = pl; // the first time over this sample in this pass
                    t.alt[1][j] = pr;
                }
                t.cur[0][j] = pl + inL;
                t.cur[1][j] = pr + inR;
                ++t.passLength;
                audible = true;
                break;
            }
            case State::Playing:
            case State::Stopped:
            {
                const auto j = index(t);
                if (t.state == State::Playing && t.stopPending && j == 0)
                {
                    t.state = State::Stopped;
                    t.stopPending = false;
                }
                pl = t.cur[0][j];
                pr = t.cur[1][j];
                audible = t.state == State::Playing;
                break;
            }
            case State::Empty:
            case State::CountIn:
                break;
            }
            const float target = audible ? targetGain[k] : 0.0f;
            t.gain = std::abs(target - t.gain) <= step ? target : t.gain + (target > t.gain ? step : -step);
            if (t.gain > 1.0e-6f)
            {
                outL += pl * t.gain;
                outR += pr * t.gain;
                t.peak = std::max(t.peak, std::max(std::abs(pl), std::abs(pr)) * t.gain);
            }
        }

        // The metronome: a click on every beat, higher on the downbeat.
        if (metronome)
        {
            const auto beat = beatLength();
            const auto anchor = cycle > 0 ? cycleStart : metronomeAnchor;
            const auto pos = now - anchor;
            if (pos >= 0 && pos % beat == 0)
            {
                lastBeat = static_cast<int>((pos / beat) % beatsPerBar);
                ++beats;
                clickEnv = 1.0f;
                clickPhase = 0.0;
                clickFreq = lastBeat == 0 ? 1760.0 : 1320.0;
            }
        }
        if (clickEnv > 1.0e-4f)
        {
            const float s = static_cast<float>(std::sin(2.0 * std::numbers::pi * clickPhase)) * clickEnv * clickLevel;
            clickPhase += clickFreq / sr;
            clickPhase -= std::floor(clickPhase);
            clickEnv *= clickDecay;
            if (clickHeard)
            {
                outL += s;
                outR += s;
            }
        }

        left[i] = outL;
        if (numChannels > 1)
            right[i] = outR;
        ++now;
    }

    // Fill the undo snapshots a little at a time.
    for (auto& t : tracks)
        if (t.last == Track::Last::Overdub && !t.undone && t.snapshot < t.length)
            completeSnapshot(t, snapshotBudget);
    publish();
}

void Looper::publish() noexcept
{
    for (std::size_t k = 0; k < tracks.size(); ++k)
    {
        const auto& t = tracks[k];
        auto& p = shown[k];
        p.state.store(static_cast<std::uint8_t>(t.state), std::memory_order_relaxed);
        p.length.store(t.state == State::Recording ? t.recorded : t.length, std::memory_order_relaxed);
        p.position.store(t.state == State::Recording ? t.recorded : index(t), std::memory_order_relaxed);
        p.canUndo.store(t.state == State::Recording ||
                            (!t.undone && t.last != Track::Last::None && t.state != State::Empty),
                        std::memory_order_relaxed);
        p.canRedo.store(t.undone, std::memory_order_relaxed);
        p.stopPending.store(t.stopPending, std::memory_order_relaxed);
        if (t.peak > p.peak.load(std::memory_order_relaxed))
            p.peak.store(t.peak, std::memory_order_relaxed);
        p.cur[0].store(t.cur[0], std::memory_order_release);
        p.cur[1].store(t.cur[1], std::memory_order_release);
    }
    shownCycle.store(cycle, std::memory_order_relaxed);
    shownBeat.store(config.metronome.load(std::memory_order_relaxed) ? lastBeat : -1, std::memory_order_relaxed);
    shownBeats.store(beats, std::memory_order_relaxed);
    const auto beat = beatLength();
    shownCountIn.store(countInTrack >= 0 ? static_cast<int>((countInUntil - now + beat - 1) / beat) : 0,
                       std::memory_order_relaxed);
}

} // namespace openrig::engine
