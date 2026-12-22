// openrig_render: plays a DI recording (or a synthesised demo performance)
// through an OpenRig preset, offline, and writes the result.
//
//   openrig_render --preset factory/amber-crunch --input di.wav --output out.wav
//   openrig_render --preset my-tone.openrig --demo auto --output demo.ogg
//   openrig_render --list
//
// Output format follows the extension: .wav (24-bit), .flac or .ogg.
#include "DemoDi.h"

#include "plugin/PluginProcessor.h"
#include "presets/Preset.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <cstdio>
#include <map>

using namespace openrig;

// Headless: no editor.
juce::AudioProcessorEditor* openrig::OpenRigProcessor::createEditor() { return nullptr; }

namespace {

int usage()
{
    std::fprintf(
        stderr,
        "usage: openrig_render --preset <id|file.openrig> (--input <di.wav> | --demo <auto|rock|clean|lead|bass>)\n"
        "                      --output <file.wav|.flac|.ogg> [--save-di <file.wav>]\n"
        "       openrig_render --list\n");
    return 2;
}

bool write(const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate)
{
    std::unique_ptr<juce::AudioFormat> format;
    auto options = juce::AudioFormatWriterOptions{}.withSampleRate(sampleRate).withNumChannels(audio.getNumChannels());
    if (file.hasFileExtension(".flac"))
    {
        format = std::make_unique<juce::FlacAudioFormat>();
        options = options.withBitsPerSample(24);
    }
    else if (file.hasFileExtension(".ogg"))
    {
        format = std::make_unique<juce::OggVorbisAudioFormat>();
        options = options.withBitsPerSample(16).withQualityOptionIndex(4); // 128 kbps
    }
    else
    {
        format = std::make_unique<juce::WavAudioFormat>();
        options = options.withBitsPerSample(24);
    }
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream>(file);
    auto writer = format->createWriterFor(stream, options);
    return writer != nullptr && writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}

float dbfs(float gain) { return juce::Decibels::gainToDecibels(gain, -120.0f); }

} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    std::map<std::string, std::string> args;
    for (int i = 1; i < argc; ++i)
    {
        const std::string key = argv[i];
        if (key == "--list")
            args[key] = "1";
        else if (key.rfind("--", 0) == 0 && i + 1 < argc)
            args[key] = argv[++i];
        else
            return usage();
    }

    OpenRigProcessor proc;
    if (args.contains("--list"))
    {
        for (const auto& e : proc.core().session().presetLibrary().list())
            std::printf("%-32s %s\n", e.id.c_str(), e.info.name.c_str());
        return 0;
    }
    if (!args.contains("--preset") || !args.contains("--output") ||
        (args.contains("--input") == args.contains("--demo")))
        return usage();

    // The DI.
    double sampleRate = 48000.0;
    juce::AudioBuffer<float> di;
    if (args.contains("--input"))
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        const juce::File file(juce::File::getCurrentWorkingDirectory().getChildFile(args["--input"]));
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
        if (reader == nullptr)
        {
            std::fprintf(stderr, "Can't read %s\n", file.getFullPathName().toRawUTF8());
            return 1;
        }
        sampleRate = reader->sampleRate;
        di.setSize(1, static_cast<int>(reader->lengthInSamples));
        reader->read(&di, 0, di.getNumSamples(), 0, true, false); // the left channel: a guitar DI
    }

    // The preset, by library id or from a file.
    std::string error;
    const auto& preset = args["--preset"];
    const juce::File presetFile(juce::File::getCurrentWorkingDirectory().getChildFile(preset));
    const bool fromFile = presetFile.existsAsFile();
    if (fromFile)
    {
        const auto json = nlohmann::json::parse(presetFile.loadFileAsString().toStdString(), nullptr, false);
        if (!proc.core().session().loadPresetJson(json, error))
        {
            std::fprintf(stderr, "Can't load %s: %s\n", preset.c_str(), error.c_str());
            return 1;
        }
    }
    else if (!proc.core().session().loadPreset(preset, error))
    {
        std::fprintf(stderr, "Can't load %s: %s (try --list)\n", preset.c_str(), error.c_str());
        return 1;
    }

    if (args.contains("--demo"))
    {
        auto style = demo::styleFor(proc.core().session().currentPreset().info);
        for (auto s : {demo::Style::Rock, demo::Style::Clean, demo::Style::Lead, demo::Style::Bass})
            if (args["--demo"] == demo::nameOf(s))
                style = s;
        di = demo::performance(style, sampleRate);
        std::printf("demo DI: %s, %.1f s\n", demo::nameOf(style), di.getNumSamples() / sampleRate);
        if (args.contains("--save-di"))
            write(juce::File::getCurrentWorkingDirectory().getChildFile(args["--save-di"]), di, sampleRate);
    }

    // Play it, the way a host would: stereo in and out, 256-sample blocks.
    constexpr int block = 256;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add(juce::AudioChannelSet::stereo());
    layout.outputBuses.add(juce::AudioChannelSet::stereo());
    proc.setBusesLayout(layout);
    proc.setRateAndBufferSizeDetails(sampleRate, block);
    proc.prepareToPlay(sampleRate, block);
    proc.core().session().waitForLoads();
    proc.core().service();

    juce::AudioBuffer<float> io(2, block);
    juce::MidiBuffer midi;
    // A second of silence first, so captures, IRs and crossfades settle.
    for (int i = 0; i < static_cast<int>(sampleRate) / block; ++i)
    {
        io.clear();
        proc.processBlock(io, midi);
        proc.core().session().waitForLoads();
        proc.core().service();
    }

    const int tail = static_cast<int>(2.0 * sampleRate); // let delays and reverbs ring out
    const int total = di.getNumSamples() + tail;
    juce::AudioBuffer<float> out(2, total);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min(block, total - pos);
        io.clear();
        for (int i = 0; i < n; ++i)
        {
            const float x = pos + i < di.getNumSamples() ? di.getSample(0, pos + i) : 0.0f;
            io.setSample(0, i, x);
            io.setSample(1, i, x);
        }
        juce::AudioBuffer<float> view(io.getArrayOfWritePointers(), 2, n);
        proc.processBlock(view, midi);
        proc.core().service();
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom(ch, pos, io, ch, 0, n);
    }

    // A broken rig shows up as silence or as NaNs and infinities.
    const float peak = out.getMagnitude(0, total);
    if (!std::isfinite(peak) || dbfs(out.getRMSLevel(0, 0, di.getNumSamples())) < -60.0f)
    {
        std::fprintf(stderr, "The output is silent or not finite (peak %f)\n", static_cast<double>(peak));
        return 1;
    }

    // Leave a decibel of headroom for lossy formats and players.
    if (peak > juce::Decibels::decibelsToGain(-1.0f))
    {
        const float trim = juce::Decibels::decibelsToGain(-1.0f) / peak;
        out.applyGain(trim);
        std::printf("trimmed %.1f dB to peak at -1 dBFS\n", dbfs(trim));
    }

    const juce::File outFile(juce::File::getCurrentWorkingDirectory().getChildFile(args["--output"]));
    if (!write(outFile, out, sampleRate))
    {
        std::fprintf(stderr, "Can't write %s\n", outFile.getFullPathName().toRawUTF8());
        return 1;
    }
    std::printf("%s: %s, %.1f s, RMS %.1f dBFS, peak %.1f dBFS\n", outFile.getFileName().toRawUTF8(),
                proc.core().session().currentPreset().info.name.c_str(), total / sampleRate,
                dbfs(out.getRMSLevel(0, 0, di.getNumSamples())), dbfs(out.getMagnitude(0, total)));
    return 0;
}
