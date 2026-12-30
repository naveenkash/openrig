#pragma once

#include "dsp/PitchDetector.h"

#include <juce_core/juce_core.h>
#include <nlohmann/json.hpp>

#include <array>

#include <atomic>
#include <mutex>
#include <vector>

namespace openrig::engine {

struct TunerSettings
{
    double reference = 440.0; // A4, 415-466 Hz
    int transpose = 0;        // semitones, -12..12
    int temperament = 0;      // dsp::temperamentName
    int root = 0;             // pitch class of the temperament's root, 0 = C

    nlohmann::json toJson() const;
    static TunerSettings fromJson(const nlohmann::json& j);
};

// The tuner's analysis side (F20). The audio thread copies the input into
// a ring buffer while the tuner is on (push(): no locks, no allocation); a
// background thread analyses the latest window every 20 ms and keeps the
// newest reading for the UI.
class Tuner : private juce::Thread
{
public:
    struct Reading
    {
        bool active = false;  // audio is arriving
        bool pitched = false; // a steady note was found
        double hz = 0.0;
        double clarity = 0.0;
        double level = 0.0; // RMS of the window
        // Pitched readings, in the settings' temperament and transposition:
        dsp::TemperedReading note;
        // The strobe: the latest audio folded over two periods of the
        // target note by absolute time, so it stands still when in tune and
        // drifts right when sharp, left when flat. Peak-normalised.
        std::array<float, 64> strobe{};
    };

    // Any thread.
    void setSettings(const TunerSettings& s);
    TunerSettings settings() const;

    Tuner();
    ~Tuner() override;

    // Message thread, not concurrently with push(). Starts the thread.
    void prepare(double sampleRate);

    // Audio thread: the input after the input trim. right may be null.
    void push(const float* left, const float* right, int numSamples) noexcept;

    // The editor's tuner view is open: analyse even if the tuner is off.
    void setWatched(bool watched) noexcept { watchers.store(watched, std::memory_order_relaxed); }
    bool isWatched() const noexcept { return watchers.load(std::memory_order_relaxed); }

    Reading reading() const;
    // Whether the reading covers everything pushed so far. The analysis
    // runs on its own thread, so anything that compares readings against
    // the audio it sent waits on this, not on a delay.
    bool caughtUp() const;
    int windowSize() const noexcept { return windowLength; }

private:
    void run() override;
    void analyse(double secondsSinceLast);

    mutable std::mutex mutex; // guards the detector setup and the reading
    double rate = 48000.0;
    int windowLength = 4096;
    std::vector<float> ring;
    std::size_t mask = 0;
    std::atomic<std::uint64_t> written{0};
    std::atomic<bool> watchers{false};

    std::vector<float> window;
    dsp::PitchDetector detector;
    dsp::PitchTracker tracker;
    std::uint64_t analysedAt = 0;
    std::uint64_t freshFrom = 0; // where the audio since the last pause begins
    double idleFor = 0.0;
    Reading latest;
    TunerSettings tuning;
};

} // namespace openrig::engine
