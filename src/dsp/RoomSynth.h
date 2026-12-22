#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <string>
#include <vector>

namespace openrig::dsp {

// A room for the cab's overhead mics (F8b), described by its shape and how
// long it rings in three bands. OpenRig's rooms are generated from these,
// not recorded.
struct RoomInfo
{
    std::string name;
    std::string description;
    double width = 6.0, length = 8.0, height = 3.0;       // metres
    double rt60Low = 0.6, rt60Mid = 0.5, rt60High = 0.35; // seconds, below 250 Hz / 250 Hz-3 kHz / above
};
const std::vector<RoomInfo>& rooms();

// The longest room IR, in seconds.
constexpr double maxRoomSeconds = 3.0;

// What a spaced overhead pair hears from a point source at the cab
// position: the direct sound, early reflections from an image-source model
// of the room's walls, and a late tail in three bands. Stereo, at
// sampleRate. The late tail's level follows the room's critical distance,
// so the balance of direct and reverberant sound is physical. Not
// normalised.
juce::AudioBuffer<float> synthesiseRoom(int room, double sampleRate = 48000.0);

// a convolved with b (FFT), channel by channel; b may be mono.
juce::AudioBuffer<float> convolve(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b);

} // namespace openrig::dsp
