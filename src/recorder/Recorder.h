#pragma once

// The recorder's audio-thread half (F22): the transport, recording, and
// playing the tracks back through their EQ, pan and volume.
//
// Each block runs in three steps, around the live rig:
//   beginBlock  records the input (after the input level, before the rig)
//   afterRig    records the rig's output, so a new take plays back with its
//               tone straight away
//   endBlock    adds the tracks and the metronome
//
// Recording writes into fixed-size chunks the message thread keeps in a
// pool and collects as they fill, so recording is as long as memory allows
// without the audio thread allocating. Takes are put together on the
// message thread (recorder::Session).
//
// With the speed or pitch changed (practice), the tracks go through a time
// stretcher and recording is off.

#include "dsp/Biquad.h"
#include "engine/LockFree.h"
#include "engine/Midi.h"
#include "engine/RetireBin.h"
#include "recorder/Project.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace openrig::recorder {

class Stretcher;

// What the audio thread plays: each track's clips with the audio they read.
struct PlayClip
{
    const float* left = nullptr;
    const float* right = nullptr;
    std::int64_t start = 0, length = 0, offset = 0;
    float gain = 1.0f;
    std::int64_t fadeIn = 0, fadeOut = 0;
    FadeCurve curve = FadeCurve::Smooth;
};
struct Playback
{
    std::array<std::vector<PlayClip>, numTracks> tracks;
    std::vector<Audio> keep; // the audio the clips read, kept alive while they play
};

// Adds a track's clips over [t, t + n) to l and r.
void renderClips(const std::vector<PlayClip>& clips, std::int64_t t, int n, float* l, float* r) noexcept;

// A track's mix settings, written by the message thread.
struct TrackMix
{
    std::atomic<float> gain{1.0f};
    std::atomic<float> pan{0.0f};
    std::array<std::atomic<float>, 3> eq{};
    std::atomic<bool> mute{false}, solo{false}, arm{false};
    std::atomic<std::uint8_t> input{0}; // recorder::Input
};

// A track's EQ, pan and volume, in place on a stereo block. One per track per
// path (live playback, a bounce).
class TrackStrip
{
public:
    void prepare(double sampleRate) noexcept;
    // Returns the block's peak after the strip. Silent if not audible
    // (ramping down, not cut).
    float process(float* l, float* r, int n, const TrackMix& mix, bool audible) noexcept;

private:
    std::array<std::array<dsp::Biquad, 2>, 3> bands{};
    std::array<float, 3> bandDb{99.0f, 99.0f, 99.0f};
    double rate = 48000.0;
    float gainL = 0.0f, gainR = 0.0f;
};

// The metronome's click: a short sine burst, higher on the downbeat.
class Click
{
public:
    void prepare(double sampleRate) noexcept;
    void trigger(bool downbeat) noexcept;
    float next() noexcept;

private:
    double rate = 48000.0, phase = 0.0, step = 0.0;
    float env = 0.0f, decay = 0.0f;
};

class Recorder final : public engine::TransportControl
{
public:
    static constexpr int chunkFrames = 32768;
    static constexpr int numStreams = numTracks + 1; // each track's input, and the rig's output
    static constexpr int wetStream = numTracks;

    enum class Op : std::uint8_t {
        Play,
        Stop,   // stopped already: back to the start
        Record, // stopped: record (after the count-in); playing: punch in or out
        PlayStop,
        Rewind, // to the loop's start, or the start
        Locate  // to position
    };
    struct Command
    {
        Op op = Op::Play;
        std::int64_t position = 0;
    };

    enum class Transport : std::uint8_t { Stopped, CountIn, Playing };

    struct Chunk
    {
        std::array<std::vector<float>, 2> data;
        int frames = 0;
    };
    // What recording sends the message thread, in order, in one queue (so a
    // take's last chunk always arrives before its end).
    enum class EventType : std::uint8_t {
        TakeStart,    // armed: the tracks recording; inputs: 2 bits each
        SegmentStart, // recording into the timeline from here (frame: the take's frame)
        SegmentEnd,
        TakeEnd, // frame: the take's length
        Chunk,   // a stream's chunk, full (or the take's last, part full)
        Lost     // the pool ran dry: a stream lost this many frames (silence)
    };
    struct Event
    {
        EventType type = EventType::TakeStart;
        std::int64_t timeline = 0, frame = 0;
        std::uint16_t armed = 0;
        std::uint32_t inputs = 0;
        Chunk* chunk = nullptr;
        std::uint8_t stream = 0;
        int frames = 0;
    };

    struct Settings
    {
        std::atomic<bool> active{false}; // the project matches the sample rate
        std::atomic<double> tempo{120.0};
        std::atomic<int> beatsPerBar{4};
        std::atomic<bool> metronome{false};
        std::atomic<float> metronomeVolume{0.5f};
        std::atomic<int> countInBars{0};
        std::atomic<float> speed{1.0f};
        std::atomic<float> pitch{0.0f};
        std::atomic<float> master{1.0f};
        std::atomic<bool> returnToStart{false};
        std::atomic<std::int64_t> loopStart{0}, loopEnd{0};
        std::atomic<bool> loopOn{false};
        std::atomic<std::int64_t> punchIn{0}, punchOut{0};
        std::atomic<bool> punchOn{false};
        std::atomic<bool> monitorDry{false}; // skip the live rig (the selected track's rig is off)
    };

    struct Status
    {
        Transport transport = Transport::Stopped;
        bool recording = false;
        bool practice = false;
        std::int64_t position = 0;
        int countIn = 0; // beats left
        int beat = -1;   // the latest click's beat in the bar
        std::uint32_t beatCount = 0;
        std::uint32_t dropouts = 0; // recording chunks the pool couldn't supply
    };

    explicit Recorder(engine::RetireBin& bin);
    ~Recorder();

    // ---- Message thread.
    // Allocates for the rate and block size; call from prepareToPlay.
    void prepare(double sampleRate, int maxBlock);
    // Starts keeping a pool of recording chunks.
    void enable();
    bool enabled() const noexcept { return isEnabled.load(std::memory_order_acquire); }
    void install(std::unique_ptr<Playback> playback);
    bool post(Command c) noexcept { return commands.push(c); }
    Settings& settings() noexcept { return config; }
    TrackMix& mix(int track) noexcept { return mixes[static_cast<std::size_t>(track)]; }
    Status status() const noexcept;
    float takePeak(int track) noexcept { return peaks[static_cast<std::size_t>(track)].exchange(0.0f); }
    // Hands over what was recorded since the last call, then tops up the
    // pool. Give the chunks back with recycle().
    void service(std::vector<Event>& events);
    void recycle(Chunk* chunk);

    // ---- Audio thread.
    void apply(Command c) noexcept;
    void control(engine::TransportControl::Op op) noexcept override; // from a MIDI pedal
    bool monitorDry() const noexcept
    {
        return isEnabled.load(std::memory_order_relaxed) && config.monitorDry.load(std::memory_order_relaxed);
    }
    void beginBlock(const float* const* in, int numIn, int n) noexcept;
    void afterRig(const float* const* out, int numChannels, int n) noexcept;
    void endBlock(float* const* out, int numChannels, int n) noexcept;

private:
    struct Piece
    {
        int offset = 0, length = 0;
        std::int64_t position = 0;
        bool capture = false;
    };

    void takePlayback() noexcept;
    void startTake() noexcept;
    void endTake() noexcept;
    void send(const Event& e) noexcept;
    void write(int stream, const float* l, const float* r, int n) noexcept;
    void flush(int stream) noexcept;
    void buildPieces(int from, int to, bool allowCapture) noexcept;
    void renderPieces(float* l, float* r, int outOffset, bool practice, float* peakOut) noexcept;
    void clicks(float* l, float* r, int offset, std::int64_t position, int n, float level) noexcept;
    std::int64_t beatLength() const noexcept;
    bool anySolo() const noexcept;

    engine::RetireBin& retireBin;
    Settings config;
    std::array<TrackMix, numTracks> mixes;
    std::atomic<bool> isEnabled{false};
    engine::SpscQueue<Command, 64> commands;

    // Playback compiled by the message thread.
    engine::Mailbox<Playback> pending;
    Playback* active = nullptr;
    Playback* retiring = nullptr;

    // The chunk pool. The message thread owns every chunk (allChunks) and
    // lends them out.
    engine::SpscQueue<Chunk*, 512> freeChunks;
    engine::SpscQueue<Event, 4096> events;
    std::vector<std::unique_ptr<Chunk>> allChunks;
    int chunksOut = 0; // lent to the audio thread or queued for it

    // Audio-thread state.
    double rate = 48000.0;
    int capacity = 0; // block size the scratch fits
    Transport transport = Transport::Stopped;
    bool recording = false;
    bool capturing = false;
    std::int64_t position = 0, playStart = 0, nextPosition = 0;
    std::int64_t captureFrames = 0, expected = 0;
    std::int64_t countInLeft = 0, countInDone = 0;
    std::uint16_t armedMask = 0;
    std::uint32_t armedInputs = 0;
    std::array<Chunk*, numStreams> current{};
    std::array<Piece, 16> pieces{};
    int pieceCount = 0;
    int countInSamples = 0; // this block's count-in, at its start
    bool practice = false;
    bool stretchReset = true;
    double stretchCarry = 0.0;
    std::array<TrackStrip, numTracks> strips;
    Click click;
    int lastBeat = -1;
    std::uint32_t beats = 0;
    std::uint32_t lost = 0;
    std::vector<float> scratchL, scratchR, sumL, sumR, outL, outR;
    std::unique_ptr<Stretcher> stretcher;

    // Published for the UI.
    std::array<std::atomic<float>, numTracks> peaks{};
    std::atomic<std::uint8_t> shownTransport{0};
    std::atomic<bool> shownRecording{false}, shownPractice{false};
    std::atomic<std::int64_t> shownPosition{0};
    std::atomic<int> shownCountIn{0}, shownBeat{-1};
    std::atomic<std::uint32_t> shownBeats{0}, shownLost{0};
};

const char* transportName(Recorder::Transport t) noexcept;

} // namespace openrig::recorder
