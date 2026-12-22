#pragma once

// Making .ngrr files.

#include "presets/PresetLibrary.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstring>

namespace openrig::test {

inline std::string component(const std::string& name, const std::vector<std::pair<std::string, double>>& params,
                             const std::string& extra = {})
{
    std::string s =
        "<component id=\"1\" name=\"" + name + "\">" + extra + "<component-audio version=\"2\"><parameters>";
    for (const auto& [n, v] : params)
        s += "<parameter name=\"" + n + "\" value=\"" + std::to_string(v) + "\"/>";
    return s + "</parameters></component-audio></component>";
}

inline std::string rack(const std::string& components, const std::string& name = "From The File")
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"no\" ?>\n<gr-instrument-chunk major-version=\"5\">"
           "<gr-rack version=\"1\"><fix-components num-items=\"0\"/><non-fix-components>" +
           components + "</non-fix-components></gr-rack><metadata preset-author=\"Someone\" preset-name=\"" + name +
           "\"/></gr-instrument-chunk>\n";
}

// A convolution component holding a short IR of its own.
inline std::string convolution(const std::vector<float>& ir, double dry, double rate = 44100.0)
{
    juce::MemoryOutputStream raw;
    for (const float v : ir)
        raw.writeFloat(v);
    const auto b64 = juce::Base64::toBase64(raw.getData(), raw.getDataSize()).toStdString();
    return component(
        "Reflektor", {{"On/Off", 1}, {"Wet", 1}, {"Dry", dry}},
        "<convolutionreverb channel0=\"" + b64 + "\" irname=\"My / Cab: IR\" numchannels=\"1\" numsamples=\"" +
            std::to_string(ir.size()) + "\" samplerate=\"" + std::to_string(rate) + "\"/>");
}

inline std::vector<float> decayingIr(int length)
{
    std::vector<float> ir(static_cast<std::size_t>(length));
    for (int i = 0; i < length; ++i)
        ir[static_cast<std::size_t>(i)] = std::exp(-i / 40.0f) * std::sin(i * 0.9f);
    return ir;
}

struct Scratch
{
    juce::File dir = juce::File::createTempFile("openrig-ngrr");
    Scratch() { dir.createDirectory(); }
    ~Scratch() { dir.deleteRecursively(); }
};

// The report is sent both as a sentence and in parts (file name, OpenRig gear, settings). The two must say the same.
inline void checkParts(const presets::ImportReport& report)
{
    using K = presets::ImportLine::Kind;
    for (const auto& l : report.lines)
    {
        INFO(l.source << ": " << l.text);
        if (l.kind == K::Note)
            continue;
        CHECK_FALSE(l.source.empty());
        if (l.kind == K::Skipped)
        {
            CHECK(l.target.empty());
            CHECK_FALSE(l.detail.empty());
            CHECK(l.text.find(l.detail) != std::string::npos);
            continue;
        }
        CHECK_FALSE(l.target.empty());
        if (l.kind == K::Substituted)
            CHECK(l.text.find(l.target) != std::string::npos);
        // The sentence counts a long list ("10 settings"); the parts always name each one.
        const bool counted = l.text.find(std::to_string(l.carried.size()) + " settings") != std::string::npos;
        for (const auto& c : l.carried)
            CHECK((counted || l.text.find(c) != std::string::npos));
        CHECK((l.text.find("carried over: ") != std::string::npos) == (l.kind == K::Substituted && !l.carried.empty()));
        if (l.text.find("not carried: ") != std::string::npos)
            CHECK_FALSE(l.missed.empty());
        for (const auto& m : l.missed)
            CHECK(l.text.find(m) != std::string::npos);
        if (!l.where.empty())
            CHECK(l.text.find(l.where + ": ") == 0);
        CHECK(l.off == (l.text.find("(off, as in the file)") != std::string::npos));
    }
}

inline void put32(juce::MemoryOutputStream& out, std::uint32_t v)
{
    out.writeInt(static_cast<int>(v));
} // little-endian

// A container holding one rack, as the importer expects it.
inline juce::MemoryBlock container(const std::string& xml)
{
    juce::MemoryOutputStream chunk;
    chunk.write(" LMX", 4);
    put32(chunk, 1);
    put32(chunk, static_cast<std::uint32_t>(xml.size()));
    chunk.write(xml.data(), xml.size());

    juce::MemoryOutputStream packed;
    {
        juce::GZIPCompressorOutputStream deflate(packed, 6, 0); // zlib header
        deflate.write(chunk.getData(), chunk.getDataSize());
    }

    juce::MemoryOutputStream file;
    file.write("-in-", 4);
    put32(file, 2);
    file.writeRepeatedByte(0, 56);
    file.write("atad", 4);
    put32(file, 2);
    file.write("tsrpbilz", 8);
    put32(file, static_cast<std::uint32_t>(packed.getDataSize()));
    put32(file, static_cast<std::uint32_t>(chunk.getDataSize()));
    file.write(packed.getData(), packed.getDataSize());
    return file.getMemoryBlock();
}

} // namespace openrig::test
