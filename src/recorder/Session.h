#pragma once

// The recorder on the message thread (F22): the open project, takes coming
// in from the audio thread, frozen rigs, files, and compiling what plays.
//
// Tracks play frozen (decision D5): each track's clips are rendered through
// the track's rig by the freezer, in the background, and the audio thread
// plays the result. A new take plays at once from the rig's output recorded
// alongside it. When a rig changes, the track keeps playing the old render
// until the new one is ready.
//
// The selected track's rig is the live rig: selecting a track loads its rig,
// and turning a knob changes the track's rig (and, a moment later, its
// frozen render).

#include "recorder/Freezer.h"
#include "recorder/Host.h"
#include "recorder/Project.h"
#include "recorder/Recorder.h"
#include "recorder/TakeMemory.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace openrig::recorder {

class Session
{
public:
    Session(std::unique_ptr<Host> host, Recorder& engine);
    ~Session();

    Project& project() noexcept { return doc; }
    const Project& project() const noexcept { return doc; }
    // Bumps on every change the UI shows.
    int revision() const noexcept { return rev; }
    bool modified() const noexcept { return dirty; }
    // The project's folder, if it has been saved.
    const juce::File& folder() const noexcept { return projectFolder; }
    // The project's rate is the device's: otherwise it can't play.
    bool rateMatches() const noexcept;

    // After changing the project: recompile what plays and pass the settings
    // on. edit: it changes what's saved.
    void changed(bool edit = true);
    void service();
    void rateChanged();
    void setViewOpen(bool open);

    void selectTrack(int track);
    void newProject();
    bool save(const juce::File& folder, std::string& error);
    bool open(const juce::File& projectFile, std::string& error);
    bool import(const juce::File& file, int track, std::int64_t at, std::string& error);
    // Puts what was just played after everything else, on the first empty
    // track with this rig (or, with none empty, on the selected track with
    // its own), selects it and moves there. Returns the clip.
    std::uint32_t keep(KeptTake take, double rate, const nlohmann::json& trackRig);
    // The mix as it plays (no speed or pitch, no metronome), over the loop
    // if it's on, otherwise the whole project. Fails while tracks freeze.
    juce::AudioBuffer<float> bounce(std::string& error);

    // How much of a track is frozen with its current rig (1: all of it).
    float frozen(int track) const;
    // Overview of a source for drawing: the peak of each step of samples,
    // 0 to 255.
    static constexpr int peakStep = 256;
    const std::vector<std::uint8_t>* peaks(const std::string& source);
    // A message for the UI (a take lost audio, a file failed); cleared by
    // reading.
    std::string takeMessage();

    // How long the selected track's rig must stay still before it's frozen.
    void setFreezeDelay(double ms) noexcept { freezeDelayMs = ms; }

    static std::size_t rigHash(const Track& t);
    static juce::File defaultFolder();

private:
    struct Wet
    {
        Audio audio;
        std::uint64_t made = 0; // newest wins as a stand-in
    };
    struct Take
    {
        bool open = false;
        std::uint16_t armed = 0;
        std::uint32_t inputs = 0;
        std::size_t rig = 0; // the live rig's hash when it began
        std::array<std::array<std::vector<float>, 2>, Recorder::numStreams> streams;
        struct Segment
        {
            std::int64_t timeline = 0, from = 0, to = -1;
        };
        std::vector<Segment> segments;
    };

    void push();
    void compile();
    void followLiveRig();
    void collectTakes();
    void finishTake(std::int64_t frames);
    void runFreezer();
    const Wet* wetFor(const std::string& source, std::size_t rig) const;
    void pruneWet();
    void resetAudioState();

    std::unique_ptr<Host> host;
    Recorder& engine;
    Project doc;
    juce::File projectFolder;
    int rev = 1;
    bool dirty = false;
    bool viewOpen = false;
    int takeCount = 0;
    Take take;
    std::vector<Recorder::Event> events;
    std::map<std::pair<std::string, std::size_t>, Wet> wet;
    std::uint64_t wetCounter = 0;
    std::unique_ptr<Freezer> freezer;
    std::map<std::string, std::vector<std::uint8_t>> peakCache;
    std::string liveRigDump;
    double liveRigChangedAt = 0.0;
    double freezeDelayMs = 800.0;
    int ticks = 0;
    std::string message;
};

} // namespace openrig::recorder
