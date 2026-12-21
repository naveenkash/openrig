#pragma once

// The looper (F21, the reference app manual §4.1.2): two synchronised stereo loop
// tracks after the rig, a metronome with count-in, and one level of undo
// and redo per track.
//
// Each track has one button that moves it through its cycle:
//   REC→OD→PLAY: record, overdub, play, overdub, play...
//   REC→PLAY→OD: record, play, overdub, play, overdub...
// The first loop recorded sets the cycle. A loop recorded on the other
// track is a whole number of cycles long, so the two stay in sync; with the
// metronome on, the first loop is a whole number of beats.
//
// Threads: the buffers are allocated on the message thread (makeStorage)
// and handed to the audio thread through a mailbox. Commands come from the
// message thread through a queue (post) or from the audio thread itself
// (apply, used by MIDI so footswitches are timed to the block). The state
// the UI shows is published in atomics.

#include "engine/LockFree.h"
#include "engine/RetireBin.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace openrig::engine {

class Looper
{
public:
    static constexpr int numTracks = 2;

    enum class State : std::uint8_t
    {
        Empty,
        CountIn,
        Recording,
        Playing,
        Overdubbing,
        Stopped
    };
    enum class Mode : std::uint8_t
    {
        RecOdPlay,
        RecPlayOd
    };
    enum class StopMode : std::uint8_t
    {
        AtEnd,
        Sudden
    };
    enum class Op : std::uint8_t
    {
        Press,    // the track's button
        Stop,     // the track's stop button
        Undo,
        Redo,
        Clear,
        ClearAll,
        PlayAll,  // start every stopped loop from the top
        StopAll,
        PlayStop  // play all if all are stopped, else stop all
    };
    struct Command
    {
        Op op = Op::Press;
        std::int8_t track = 0;
    };

    // Every buffer, allocated together: per track, the loop and its undo
    // snapshot, each stereo.
    struct Storage
    {
        double sampleRate = 48000.0;
        std::int64_t capacity = 0; // samples per channel
        std::array<std::array<std::array<std::vector<float>, 2>, 2>, numTracks> buffers;
    };

    struct TrackStatus
    {
        State state = State::Empty;
        Mode mode = Mode::RecOdPlay;
        std::int64_t length = 0;   // samples
        std::int64_t position = 0; // play position, or samples recorded
        bool canUndo = false, canRedo = false;
        bool stopPending = false;
        float peak = 0.0f;
        float volume = 1.0f;
    };
    struct Status
    {
        bool ready = false;
        double sampleRate = 48000.0;
        std::int64_t capacity = 0;
        std::int64_t cycle = 0; // the first loop's length, 0 if none
        std::array<TrackStatus, numTracks> tracks{};
        int beat = -1;           // the metronome's latest beat in the bar, 0 = downbeat
        std::uint32_t beatCount = 0; // bumps on every click, for the UI's flash
        int countInBeats = 0;    // beats left in the count-in
        bool tempoLocked = false; // the metronome follows the loop, not the tempo
        double loopBpm = 0.0;     // ...at this tempo
    };

    struct Settings
    {
        std::array<std::atomic<float>, numTracks> volume{1.0f, 1.0f};
        std::array<std::atomic<std::uint8_t>, numTracks> mode{};
        std::atomic<float> master{1.0f};
        std::atomic<std::uint8_t> stopMode{0};
        std::atomic<bool> metronome{false};
        std::atomic<bool> metronomeMute{false}; // flash only
        std::atomic<float> metronomeVolume{0.5f};
        std::atomic<int> countInBars{1};
        std::atomic<int> beatsPerBar{4};
    };

    explicit Looper(RetireBin& bin) : retireBin(bin) {}
    ~Looper();

    // ---- Message thread.
    static std::unique_ptr<Storage> makeStorage(double sampleRate, double maxSeconds);
    // Hands new buffers to the audio thread; every track starts empty.
    void install(std::unique_ptr<Storage> storage);
    bool hasStorage() const noexcept { return installed != nullptr; }
    bool post(Command c) noexcept { return commands.push(c); }
    Settings& settings() noexcept { return config; }
    Status status() const noexcept;
    // The loudest a track's playback has been since the last call.
    float takePeak(int track) noexcept { return shown[static_cast<std::size_t>(track)].peak.exchange(0.0f); }
    // A track's loop, or the mix of both (as long as both need to come
    // round together), for export. Empty while either track is recording.
    juce::AudioBuffer<float> render(int track) const;
    juce::AudioBuffer<float> renderMix() const;

    // ---- Audio thread.
    void apply(Command c) noexcept;
    // Records the buffer (the rig's output) and adds the loops and the click.
    void process(float* const* channels, int numChannels, int numSamples, double bpm) noexcept;

private:
    struct Track
    {
        State state = State::Empty;
        std::array<float*, 2> cur{}, alt{}; // the loop and its undo snapshot
        std::int64_t length = 0;
        std::int64_t start = 0;   // timeline time of the loop's first sample
        std::int64_t recorded = 0; // while recording
        std::int64_t closeAt = 0;  // while recording: close when this much is recorded
        // The overdub pass: where it began and how far it got. alt holds the
        // loop as it was before the pass; snapshot copies the untouched part.
        std::int64_t passStart = 0, passLength = 0, snapshot = 0;
        enum class Last : std::uint8_t
        {
            None,
            Record,
            Overdub
        } last = Last::None;
        bool undone = false;
        bool stopPending = false;
        float gain = 0.0f;
        float peak = 0.0f;
    };

    void takeStorage() noexcept;
    void resetTracks() noexcept;
    std::int64_t index(const Track& t) const noexcept;
    bool otherHasLoop(int track) const noexcept;
    void press(int track) noexcept;
    void stop(int track, bool sudden) noexcept;
    void startRecording(int track) noexcept;
    void close(int track) noexcept;
    void finishClose(int track) noexcept;
    void beginPass(int track) noexcept;
    void completeSnapshot(Track& t, std::int64_t budget) noexcept;
    void undo(int track) noexcept;
    void redo(int track) noexcept;
    void clear(int track) noexcept;
    void restartIfAllStopped(int track) noexcept;
    std::int64_t beatLength() const noexcept;
    void publish() noexcept;

    RetireBin& retireBin;
    Mailbox<Storage> pending;
    Storage* active = nullptr;
    Storage* retiring = nullptr;
    const Storage* installed = nullptr; // message thread's view
    SpscQueue<Command, 64> commands;
    Settings config;

    // Audio-thread state.
    std::array<Track, numTracks> tracks{};
    std::int64_t now = 0;        // the timeline, in samples
    std::int64_t cycle = 0;      // the first loop's length
    std::int64_t cycleStart = 0; // when it began
    int loopBeats = 0;           // beats in the cycle, if recorded to the metronome
    double bpmNow = 120.0;
    std::int64_t metronomeAnchor = 0;
    std::int64_t countInUntil = 0; // recording starts at this time
    int countInTrack = -1;          // counting in for this track
    bool metronomeWasOn = false;
    double clickPhase = 0.0, clickFreq = 0.0;
    float clickEnv = 0.0f;
    int lastBeat = -1;
    std::uint32_t beats = 0;

    // Published for the UI.
    struct PublishedTrack
    {
        std::atomic<std::uint8_t> state{0};
        std::atomic<std::int64_t> length{0}, position{0};
        std::atomic<bool> canUndo{false}, canRedo{false}, stopPending{false};
        std::atomic<float> peak{0.0f};
        std::array<std::atomic<float*>, 2> cur{};
    };
    std::array<PublishedTrack, numTracks> shown;
    std::atomic<std::int64_t> shownCycle{0};
    std::atomic<int> shownBeat{-1}, shownCountIn{0};
    std::atomic<std::uint32_t> shownBeats{0};
    std::atomic<bool> shownReady{false};
    std::atomic<double> shownLoopBpm{0.0};
};

const char* looperStateName(Looper::State s) noexcept;

} // namespace openrig::engine
