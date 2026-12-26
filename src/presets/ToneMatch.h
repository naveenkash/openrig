#pragma once

#include <nlohmann/json.hpp>

#include <array>
#include <atomic>
#include <optional>
#include <string>
#include <vector>

namespace openrig::presets {

// Song tone match: finds the amp, cab and settings that make a dry guitar
// sound most like a recording of one. Off the audio thread, all on this
// computer.
//
// The recording is boiled down to its average spectrum in third octaves,
// how filled in the spectrum is between the harmonics (distortion fills it)
// and how much the level moves (distortion evens it out). Dry playing goes
// through every guitar amp at several gains, and each result is compared
// with every cab and mic position. Notes are weighed by pitch, so that a low
// riff in the recording is compared with low playing.

// Mono audio at this rate.
constexpr double toneMatchRate = 48000.0;

struct ToneMatch
{
    std::string amp, cab;
    float gain = 5.0f;
    float micOffset = 3.0f; // the cab's mic1.x
    float volumeDb = 0.0f;  // the cab's volume: as loud as the default rig
    // Graphic EQ for what the amp and cab left over. Only set when the same
    // part was played: otherwise the difference may be the notes.
    std::optional<std::array<float, 10>> eq;

    // Third octaves from 100 Hz to 10 kHz, in dB around their own mean.
    std::vector<float> recording, rig;
    float differenceDb = 0.0f; // between those two, root mean square

    nlohmann::json toRig() const; // as a preset's "rig"
};

struct ToneMatchJob
{
    std::vector<float> recording;
    std::vector<std::vector<float>> playing; // dry guitar to try the amps with
    bool samePart = false;                   // the playing is the part in the recording
};

// Nothing if it was cancelled or there is too little to hear in the
// recording (then error says so). progress runs from 0 to 1.
std::optional<ToneMatch> matchTone(const ToneMatchJob& job, std::string& error, std::atomic<float>& progress,
                                   const std::atomic<bool>& cancelled);

} // namespace openrig::presets
