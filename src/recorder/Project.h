#pragma once

// The recorder's project (F22, the reference app manual §4.1.1): eight stereo
// tracks of clips on a timeline, each track with its own rig, a 3-band EQ,
// pan, volume, mute, solo, record arm and input; loop and punch regions; the
// tempo and time signature.
//
// Audio lives in sources: a take or an imported file, at the project's
// sample rate, never changed once made. Clips are windows onto a source, so
// editing (move, trim, split, copy, fades, gain) never touches audio. On a
// track, clips never overlap: placing one carves away whatever it covers,
// as a newer take covers an older one.
//
// Message thread only. The audio thread plays a compiled copy
// (recorder::Recorder).

#include <juce_audio_basics/juce_audio_basics.h>
#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace openrig::recorder {

constexpr int numTracks = 8;

using Audio = std::shared_ptr<const juce::AudioBuffer<float>>;

enum class Input : std::uint8_t {
    Left,  // input 1, mono
    Right, // input 2, mono
    Stereo
};

struct Source
{
    std::string id;            // "s1", "s2"...
    std::string name;          // "Take 3", or the imported file's name
    Audio audio;               // 1 or 2 channels at the project's rate
    std::string file;          // in the project folder, once saved ("audio/s1.wav")
    Input input = Input::Left; // where a take came in (how its rig heard it)
    std::int64_t length() const noexcept { return audio != nullptr ? audio->getNumSamples() : 0; }
};

enum class FadeCurve : std::uint8_t { Linear, Smooth, Fast, Slow };

struct Clip
{
    std::uint32_t id = 0;
    std::string source;
    std::int64_t start = 0;  // on the timeline, samples
    std::int64_t offset = 0; // into the source
    std::int64_t length = 0;
    float gainDb = 0.0f;
    std::int64_t fadeIn = 0, fadeOut = 0;
    FadeCurve curve = FadeCurve::Smooth;

    std::int64_t end() const noexcept { return start + length; }
    bool operator==(const Clip&) const = default;
};

struct Track
{
    std::string name;
    float volumeDb = 0.0f;
    float pan = 0.0f; // -1 to 1
    bool mute = false, solo = false, arm = false;
    Input input = Input::Left;
    std::array<float, 3> eq{}; // low shelf, mid peak, high shelf, dB
    bool rigBypass = false;    // play the clips as they are, as for a backing track
    // The track's rig, as {"rig": captureRig(), "preset": {...}}; null until
    // the track is first selected, when it takes the live rig.
    nlohmann::json rig;
    std::vector<Clip> clips; // by start, not overlapping
};

struct Region
{
    std::int64_t start = 0, end = 0;
    bool on = false;
    bool valid() const noexcept { return end > start; }
    bool operator==(const Region&) const = default;
};

struct Settings
{
    bool metronome = false;
    float metronomeVolume = 0.5f;
    int countInBars = 0; // before recording from a stop
    float speed = 1.0f;  // 0.5 to 2, keeping the pitch
    float pitch = 0.0f;  // semitones, -12 to 12, keeping the speed
    float masterDb = 0.0f;
    bool returnToStart = false; // stop goes back to where play began
    bool snap = true;           // edits snap to the beat grid
};

class Project
{
public:
    Project();

    std::string name = "Untitled";
    double sampleRate = 48000.0;
    double tempo = 120.0;
    int beatsPerBar = 4;
    std::array<Track, numTracks> tracks;
    Region loop, punch;
    Settings settings;
    int selected = 0;

    // ---- Sources
    const Source* source(const std::string& id) const;
    // Adds audio as a new source and returns its id.
    std::string addSource(std::string name, Audio audio, Input input = Input::Left);
    const std::map<std::string, Source>& sources() const noexcept { return pool; }
    void markSaved(const std::string& id, const std::string& file);
    // Sources a clip uses.
    std::vector<std::string> usedSources() const;

    // ---- Clips. Each returns false (changing nothing) if it can't.
    Clip* findClip(std::uint32_t id, int* track = nullptr);
    // Puts a clip on a track, carving away what it covers. Gives it a new id
    // if it has none, and returns the id.
    std::uint32_t place(int track, Clip clip);
    // Removes [from, to) from a track's clips (splitting one that spans it).
    void carve(int track, std::int64_t from, std::int64_t to);
    bool move(std::uint32_t id, int toTrack, std::int64_t start);
    bool trim(std::uint32_t id, std::optional<std::int64_t> start, std::optional<std::int64_t> end);
    bool split(std::uint32_t id, std::int64_t at, std::uint32_t* right = nullptr);
    bool remove(std::uint32_t id);
    bool setGain(std::uint32_t id, float db);
    bool setFades(std::uint32_t id, std::optional<std::int64_t> in, std::optional<std::int64_t> out,
                  std::optional<FadeCurve> curve);
    std::uint32_t duplicate(std::uint32_t id);
    // The clipboard holds clips relative to the first one's start.
    bool copy(const std::vector<std::uint32_t>& ids);
    bool cut(const std::vector<std::uint32_t>& ids);
    std::vector<std::uint32_t> paste(int track, std::int64_t at);
    bool hasClipboard() const noexcept { return !clipboard.empty(); }

    // The end of the last clip.
    std::int64_t length() const noexcept;
    std::int64_t beatLength() const noexcept { return static_cast<std::int64_t>(sampleRate * 60.0 / tempo + 0.5); }
    std::int64_t snapToGrid(std::int64_t t) const noexcept;

    // ---- Undo, for clip edits: a copy of every track's clips.
    struct Snapshot
    {
        std::array<std::vector<Clip>, numTracks> clips;
        std::uint32_t nextClip = 1;
    };
    void checkpoint(const std::string& label); // call before an edit
    void discardCheckpoint();                  // the edit didn't happen
    bool undo();
    bool redo();
    bool canUndo() const noexcept { return !undoStack.empty(); }
    bool canRedo() const noexcept { return !redoStack.empty(); }
    std::string undoLabel() const { return undoStack.empty() ? std::string() : undoStack.back().second; }
    std::string redoLabel() const { return redoStack.empty() ? std::string() : redoStack.back().second; }

    // ---- JSON. The project file holds everything but the audio, which is
    // saved beside it (sources' file fields).
    nlohmann::json toJson() const;
    // Loads a project file; audio is read by the caller through the sources'
    // file fields and attached with attachAudio.
    static std::optional<Project> fromJson(const nlohmann::json& j, std::string& error);
    void attachAudio(const std::string& id, Audio audio);
    // Drops clips whose audio is missing; returns the sources that were.
    std::vector<std::string> pruneMissing();
    static const char* inputName(Input i) noexcept;
    static Input inputFromName(const std::string& s) noexcept;

    static nlohmann::json clipJson(const Clip& c);
    static const char* curveName(FadeCurve c) noexcept;
    static FadeCurve curveFromName(const std::string& s) noexcept;

private:
    Snapshot snapshot() const;
    void restore(const Snapshot& s);
    void sortTrack(int track);
    std::int64_t clampStart(std::int64_t t) const noexcept { return std::max<std::int64_t>(0, t); }

    std::map<std::string, Source> pool;
    std::uint32_t nextClip = 1;
    std::uint32_t nextSource = 1;
    std::vector<Clip> clipboard;
    std::vector<std::pair<Snapshot, std::string>> undoStack, redoStack;
};

// The gain of a fade at x in [0, 1] (0 silent, 1 full). Linear; Smooth is
// an S-curve; Fast rises quickly (equal power); Slow rises late.
float fadeGain(FadeCurve curve, float x) noexcept;

} // namespace openrig::recorder
