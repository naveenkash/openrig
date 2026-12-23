#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <numbers>
#include <random>
#include <vector>

namespace openrig::test {

inline void fillSine(juce::AudioBuffer<float>& b, int numSamples, double freq, double sampleRate, float amp,
                     double& phase)
{
    const double inc = 2.0 * std::numbers::pi * freq / sampleRate;
    for (int i = 0; i < numSamples; ++i)
    {
        const float v = amp * static_cast<float>(std::sin(phase));
        phase += inc;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            b.setSample(ch, i, v);
    }
    phase = std::fmod(phase, 2.0 * std::numbers::pi);
}

inline float rms(const float* d, int n)
{
    double s = 0.0;
    for (int i = 0; i < n; ++i)
        s += static_cast<double>(d[i]) * d[i];
    return static_cast<float>(std::sqrt(s / std::max(1, n)));
}

inline float peak(const float* d, int n)
{
    float p = 0.0f;
    for (int i = 0; i < n; ++i)
        p = std::max(p, std::abs(d[i]));
    return p;
}

inline juce::File writeWav(const juce::String& name, const juce::AudioBuffer<float>& buffer, double sampleRate)
{
    auto file =
        juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("openrig-tests").getChildFile(name);
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
    auto writer = wav.createWriterFor(
        stream, juce::AudioFormatWriterOptions{}
                    .withSampleRate(sampleRate)
                    .withNumChannels(buffer.getNumChannels())
                    .withBitsPerSample(32)
                    .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
    if (writer != nullptr)
        writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
    return file;
}

inline juce::File exampleModel(const char* name)
{
    return juce::File(OPENRIG_SOURCE_DIR)
        .getChildFile("external/NeuralAmpModelerCore/example_models")
        .getChildFile(name);
}

// A plucked string (Karplus-Strong), re-plucked every half second, at
// -18 dBFS RMS: a stand-in for a guitar DI.
inline juce::AudioBuffer<float> pluckedString(double sr, double seconds, double hz = 110.0, unsigned seed = 3)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(sr * seconds));
    std::mt19937 rng(seed);
    // Not std::uniform_real_distribution: each standard library has its own,
    // and the note would differ between Mac, Linux and Windows.
    const auto noise = [&] { return static_cast<float>(rng()) * 0x1p-31f - 1.0f; };
    const int period = static_cast<int>(sr / hz);
    std::vector<float> ring(static_cast<std::size_t>(period));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        if (i % static_cast<int>(sr / 2) == 0)
            for (auto& v : ring)
                v = noise();
        const auto k = static_cast<std::size_t>(i % period);
        const float out = ring[k];
        ring[k] = 0.996f * 0.5f * (ring[k] + ring[(k + 1) % ring.size()]);
        b.setSample(0, i, out);
        b.setSample(1, i, out);
    }
    b.applyGain(juce::Decibels::decibelsToGain(-18.0f) / rms(b.getReadPointer(0), b.getNumSamples()));
    return b;
}

} // namespace openrig::test
