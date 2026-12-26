#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <string>

namespace openrig {

// Writes a buffer as WAV or AIFF (chosen by the file's extension) at 16,
// 24 or 32-bit (32 is float in WAV). Message thread or a worker.
bool writeAudioFile(const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate, int bits,
                    std::string& error);

// The audio at another rate, unchanged in pitch and length.
juce::AudioBuffer<float> resampled(juce::AudioBuffer<float> audio, double fromRate, double toRate);

// Reads a whole audio file (any format JUCE knows), resampled to the given
// rate if it differs. Returns an empty buffer and sets the error on failure.
juce::AudioBuffer<float> readAudioFile(const juce::File& file, double sampleRate, std::string& error);
// The same from a file held in memory.
juce::AudioBuffer<float> readAudioData(const void* data, std::size_t size, double sampleRate, std::string& error);

} // namespace openrig
