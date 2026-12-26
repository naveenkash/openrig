#include "recorder/AudioFiles.h"

namespace openrig {

bool writeAudioFile(const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate, int bits,
                    std::string& error)
{
    const bool aiff = file.hasFileExtension("aif;aiff");
    std::unique_ptr<juce::AudioFormat> format;
    if (aiff)
        format = std::make_unique<juce::AiffAudioFormat>();
    else
        format = std::make_unique<juce::WavAudioFormat>();
    if (bits != 16 && bits != 24 && bits != 32)
        bits = 24;
    if (aiff && bits == 32)
        bits = 24; // AIFF here is integer only
    file.getParentDirectory().createDirectory();
    juce::TemporaryFile temp(file);
    {
        auto stream = temp.getFile().createOutputStream();
        if (stream == nullptr)
        {
            error = "Can't write " + file.getFullPathName().toStdString();
            return false;
        }
        const auto options =
            juce::AudioFormatWriterOptions{}
                .withSampleRate(sampleRate)
                .withNumChannels(audio.getNumChannels())
                .withBitsPerSample(bits)
                .withSampleFormat(bits == 32 ? juce::AudioFormatWriterOptions::SampleFormat::floatingPoint
                                             : juce::AudioFormatWriterOptions::SampleFormat::integral);
        std::unique_ptr<juce::OutputStream> out(stream.release());
        auto writer = format->createWriterFor(out, options);
        if (writer == nullptr)
        {
            error = "Can't encode " + file.getFileName().toStdString();
            return false;
        }
        if (!writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples()))
        {
            error = "Writing " + file.getFileName().toStdString() + " failed";
            return false;
        }
    }
    if (!temp.overwriteTargetFileWithTemporary())
    {
        error = "Can't replace " + file.getFullPathName().toStdString();
        return false;
    }
    return true;
}

juce::AudioBuffer<float> resampled(juce::AudioBuffer<float> audio, double fromRate, double toRate)
{
    if (std::abs(fromRate - toRate) < 0.5)
        return audio;
    // ResamplingAudioSource low-passes when it downsamples, so a 96 kHz
    // file doesn't alias at 48 kHz.
    const double ratio = fromRate / toRate;
    const int channels = audio.getNumChannels();
    const int outLength = static_cast<int>(std::ceil(static_cast<double>(audio.getNumSamples()) / ratio));
    juce::MemoryAudioSource source(audio, false);
    juce::ResamplingAudioSource resampler(&source, false, channels);
    resampler.setResamplingRatio(ratio);
    constexpr int chunk = 8192;
    resampler.prepareToPlay(chunk, toRate);
    juce::AudioBuffer<float> out(channels, outLength);
    for (int at = 0; at < outLength; at += chunk)
    {
        juce::AudioSourceChannelInfo info(&out, at, std::min(chunk, outLength - at));
        resampler.getNextAudioBlock(info);
    }
    return out;
}

namespace {

// name: what to call it in an error.
juce::AudioBuffer<float> readAll(std::unique_ptr<juce::AudioFormatReader> reader, const std::string& name,
                                 double sampleRate, std::string& error)
{
    if (reader == nullptr)
    {
        error = "Can't read " + name;
        return {};
    }
    const auto length = reader->lengthInSamples;
    if (length <= 0 || length > static_cast<juce::int64>(reader->sampleRate * 60.0 * 30.0))
    {
        error = name + " is empty or longer than 30 minutes";
        return {};
    }
    const int channels = static_cast<int>(std::min<unsigned int>(2, reader->numChannels));
    juce::AudioBuffer<float> raw(channels, static_cast<int>(length));
    reader->read(&raw, 0, static_cast<int>(length), 0, true, channels > 1);
    return resampled(std::move(raw), reader->sampleRate, sampleRate);
}

} // namespace

juce::AudioBuffer<float> readAudioFile(const juce::File& file, double sampleRate, std::string& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    return readAll(std::unique_ptr<juce::AudioFormatReader>(formats.createReaderFor(file)),
                   file.getFileName().toStdString(), sampleRate, error);
}

juce::AudioBuffer<float> readAudioData(const void* data, std::size_t size, double sampleRate, std::string& error)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    return readAll(std::unique_ptr<juce::AudioFormatReader>(
                       formats.createReaderFor(std::make_unique<juce::MemoryInputStream>(data, size, false))),
                   "the recording", sampleRate, error);
}

} // namespace openrig
