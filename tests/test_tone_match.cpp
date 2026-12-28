// Song tone match: hearing a recording, finding a rig like it, and the
// command that puts it on.
#include "app/UiController.h"
#include "gear/amps/AmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "presets/ToneFeatures.h"
#include "presets/ToneMatch.h"
#include "recorder/AudioFiles.h"
#include "support/PresetFixtures.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <numbers>
#include <random>
#include <thread>

using namespace openrig;
using namespace openrig::test;
using presets::toneMatchRate;

namespace {

constexpr float pi = std::numbers::pi_v<float>;

// Plucked strings, dry: decaying harmonics, one note every half second.
std::vector<float> riff(double seconds, std::vector<float> notes = {82.4f, 110.0f, 98.0f, 146.8f})
{
    std::vector<float> x(static_cast<std::size_t>(seconds * toneMatchRate));
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = static_cast<double>(i) / toneMatchRate;
        const auto n = static_cast<std::size_t>(t / 0.5);
        const auto since = static_cast<float>(t - 0.5 * static_cast<double>(n));
        const float hz = notes[n % notes.size()];
        for (int h = 1; h <= 25; ++h)
        {
            const auto k = static_cast<float>(h);
            x[i] += 0.12f / k * std::exp(-since * (1.5f + 0.4f * k)) * std::sin(2.0f * pi * hz * k * since);
        }
    }
    return x;
}

std::vector<float> through(const char* amp, float gain, const char* cab, std::vector<float> audio)
{
    for (const auto& model : gear::ampModels())
        if (std::string(model.type) == amp)
        {
            gear::AmpBlock block(model);
            block.prepare({toneMatchRate, 512});
            block.params().set("gain", gain);
            block.params().set("reverb", 0.0f); // a dry recording
            block.reset();
            for (std::size_t at = 0; at < audio.size(); at += 512)
            {
                float* io = audio.data() + at;
                block.process(&io, 1, static_cast<int>(std::min<std::size_t>(512, audio.size() - at)));
            }
        }
    juce::AudioBuffer<float> ir;
    for (const auto& c : gear::builtInCabs())
        if (std::string(c.type) == cab)
            ir = dsp::synthesiseCab(c.design, {}, toneMatchRate);
    REQUIRE(ir.getNumSamples() > 0);
    std::vector<float> wet(audio.size(), 0.0f);
    const float* h = ir.getReadPointer(0);
    const auto taps = static_cast<std::size_t>(std::min(ir.getNumSamples(), 1500));
    for (std::size_t i = 0; i < taps; ++i)
        juce::FloatVectorOperations::addWithMultiply(
            wet.data() + i, audio.data(), h[i], static_cast<int>(audio.size() - i));
    return wet;
}

std::optional<presets::ToneMatch>
match(std::vector<float> recording, std::vector<float> playing, bool samePart, std::string& error)
{
    presets::ToneMatchJob job;
    job.recording = std::move(recording);
    job.playing = {std::move(playing)};
    job.samePart = samePart;
    std::atomic<float> progress{0.0f};
    const std::atomic<bool> cancelled{false};
    return presets::matchTone(job, error, progress, cancelled);
}

float gainRange(const std::string& amp, float gain) // the knob in dB, to compare amps by
{
    for (const auto& m : gear::ampModels())
        if (amp == m.type)
            return m.gainMinDb + (m.gainMaxDb - m.gainMinDb) * gain / 10.0f;
    return 0.0f;
}

} // namespace

TEST_CASE("The tone match hears pitch, distortion and which moments are silent", "[tonematch]")
{
    auto x = riff(2.0, {110.0f});
    x.resize(x.size() + 48000, 0.0f);
    const auto heard = presets::listen(x, true);
    const auto on = presets::sounding(heard);
    CHECK(on.front());
    CHECK_FALSE(on.back());
    CHECK(heard[1].pitchHz == Catch::Approx(110.0).margin(3.0));

    // Noise fills the gaps between harmonics; a clean string doesn't.
    std::mt19937 random(1);
    std::normal_distribution<float> hiss(0.0f, 0.1f);
    std::vector<float> noise(48000);
    for (auto& v : noise)
        v = hiss(random);
    CHECK(presets::listen(noise, false)[2].fill > heard[1].fill + 8.0);

    // Silence all through has no sounding moments.
    const auto nothing = presets::sounding(presets::listen(std::vector<float>(48000, 0.0f), false));
    CHECK(std::count(nothing.begin(), nothing.end(), true) == 0);
}

TEST_CASE("Playing the same part finds a rig close to the recording", "[tonematch]")
{
    std::string error;
    const auto part = riff(2.2);
    // A second of it is enough here, and trying every amp is slow in a sanitizer build.
    const auto played = riff(1.0);
    const auto driven = match(through("amp.ironclad", 7.0f, "cab.modern412", part), played, true, error);
    REQUIRE(driven);
    INFO(driven->amp << " " << driven->gain << " " << driven->cab);
    CHECK(driven->differenceDb < 3.0f);
    CHECK(driven->eq.has_value());
    REQUIRE(driven->recording.size() == static_cast<std::size_t>(presets::toneBands));

    // A clean recording gets a clean rig.
    const auto clean = match(through("amp.silverbell", 2.0f, "cab.open212", part), played, true, error);
    REQUIRE(clean);
    INFO(clean->amp << " " << clean->gain << " " << clean->cab);
    CHECK(clean->differenceDb < 3.0f);
    CHECK(gainRange(clean->amp, clean->gain) < gainRange(driven->amp, driven->gain) - 10.0f);
}

TEST_CASE("The matched rig sounds as the match says it does", "[tonematch]")
{
    std::string error;
    const auto part = riff(2.2);
    const auto found = match(through("amp.redline", 6.0f, "cab.vintage412", part), part, true, error);
    REQUIRE(found);

    OpenRigProcessor proc;
    REQUIRE(proc.core().session().restoreRig(found->toRig()));
    prepare(proc);
    std::vector<float> heard;
    constexpr std::size_t block = 256;
    // Twice through: the first settles the cab.
    for (std::size_t at = 0; at + block <= part.size() * 2; at += block)
    {
        juce::AudioBuffer<float> io(proc.getTotalNumOutputChannels(), static_cast<int>(block));
        for (int ch = 0; ch < io.getNumChannels(); ++ch)
            for (std::size_t i = 0; i < block; ++i)
                io.setSample(ch, static_cast<int>(i), part[(at + i) % part.size()]);
        juce::MidiBuffer midi;
        proc.processBlock(io, midi);
        if (at >= part.size())
            heard.insert(heard.end(), io.getReadPointer(0), io.getReadPointer(0) + block);
    }
    const auto moments = presets::listen(heard, false);
    const auto on = presets::sounding(moments);
    const auto summary = presets::summarise(moments, std::vector<double>(on.begin(), on.end()));
    double mean = 0.0, sum = 0.0, power = 0.0;
    for (const double v : summary.bands)
        mean += v / presets::toneBands;
    for (std::size_t b = 0; b < summary.bands.size(); ++b)
        sum += std::pow(summary.bands[b] - mean - static_cast<double>(found->rig[b]), 2.0);
    for (const float v : heard)
        power += static_cast<double>(v) * static_cast<double>(v) / static_cast<double>(heard.size());
    INFO(found->amp << " " << found->cab << " level " << 10.0 * std::log10(power));
    CHECK(std::sqrt(sum / presets::toneBands) < 1.5);
    // Neither lost nor clipping.
    CHECK(10.0 * std::log10(power) > -26.0);
    CHECK(10.0 * std::log10(power) < -10.0);
}

TEST_CASE("Too little guitar is said, and a cancelled match stops", "[tonematch]")
{
    std::string error;
    CHECK_FALSE(match(std::vector<float>(480000, 0.0f), riff(2.0), false, error));
    CHECK(error.find("too little guitar") != std::string::npos);
    error.clear();
    CHECK_FALSE(match(riff(1.0), riff(2.0), false, error));
    CHECK_FALSE(error.empty());
    error.clear();
    CHECK_FALSE(match({}, riff(2.0), false, error));
    CHECK_FALSE(error.empty());

    presets::ToneMatchJob job{riff(2.2), {riff(2.2)}, true};
    std::atomic<float> progress{0.0f};
    const std::atomic<bool> cancelled{true};
    error.clear();
    CHECK_FALSE(presets::matchTone(job, error, progress, cancelled));
    CHECK(error.empty());
}

TEST_CASE("Matching a recording sets up the rig, as one undo step", "[tonematch]")
{
    OpenRigProcessor proc;
    prepare(proc);
    UiController ui(proc.core());
    ui.handle("getState", {});
    const auto before = proc.core().session().captureRig();

    // Nothing was played here, so only the example playing can be used.
    CHECK(ui.handle("toneMatchOpen", {})["playedSeconds"] == 0.0);
    CHECK(ui.handle("toneMatchStart", {{"samePart", true}})["ok"] == false);

    const juce::TemporaryFile temporary(".wav");
    const auto sound = through("amp.ironclad", 7.0f, "cab.modern412", riff(2.2));
    juce::AudioBuffer<float> audio(1, static_cast<int>(sound.size()));
    audio.copyFrom(0, 0, sound.data(), audio.getNumSamples());
    std::string error;
    REQUIRE(writeAudioFile(temporary.getFile(), audio, toneMatchRate, 24, error));

    std::string chosen;
    ui.setFileChooser([&](const auto&, const auto&, const auto&, auto done) { done(chosen); });
    const auto finished = [&] {
        const auto started = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - started < std::chrono::minutes(5))
        {
            for (auto& event : ui.poll())
                if (event.name == "toneMatch" && event.payload["state"] != "working")
                    return event.payload;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        return nlohmann::json{{"state", "never"}};
    };

    // Closing the file dialog without a choice starts nothing.
    CHECK(ui.handle("toneMatchStart", nlohmann::json::object())["ok"] == true);
    for (const auto& event : ui.poll())
        CHECK(event.name != "toneMatch");

    chosen = "/no/such/recording.wav";
    ui.handle("toneMatchStart", nlohmann::json::object());
    auto result = finished();
    CHECK(result["state"] == "failed");
    CHECK(result["error"] == "Can't read recording.wav");
    CHECK(proc.core().session().captureRig() == before);

    chosen = temporary.getFile().getFullPathName().toStdString();
    ui.handle("toneMatchStart", nlohmann::json::object());
    result = finished();
    INFO(result.dump());
    REQUIRE(result["state"] == "done");
    CHECK(result["recording"].size() == result["rig"].size());
    CHECK(result["eq"] == false);
    const auto& rig = proc.core().session().rig();
    REQUIRE(rig.zone("b0.amp").size() == 1);
    REQUIRE(rig.zone("b0.cab").size() == 1);
    const auto& amp = rig.zone("b0.amp").front()->params();
    CHECK(amp.get(amp.indexOf("gain")) == result["gain"].get<float>());
    // It is told once.
    for (const auto& event : ui.poll())
        CHECK(event.name != "toneMatch");

    CHECK(proc.core().session().undo());
    CHECK(proc.core().session().captureRig() == before);
}

TEST_CASE("A match can be stopped halfway, or its window closed", "[tonematch]")
{
    OpenRigProcessor proc;
    prepare(proc);
    const auto before = proc.core().session().captureRig();
    const juce::TemporaryFile temporary(".wav");
    const auto sound = riff(2.2);
    juce::AudioBuffer<float> audio(1, static_cast<int>(sound.size()));
    audio.copyFrom(0, 0, sound.data(), audio.getNumSamples());
    std::string error;
    REQUIRE(writeAudioFile(temporary.getFile(), audio, toneMatchRate, 24, error));
    const auto path = temporary.getFile().getFullPathName().toStdString();

    UiController ui(proc.core());
    ui.setFileChooser([&](const auto&, const auto&, const auto&, auto done) { done(path); });
    const auto matchEvents = [&] {
        const auto events = ui.poll();
        return std::count_if(events.begin(), events.end(), [](const auto& e) { return e.name == "toneMatch"; });
    };
    ui.handle("toneMatchStart", nlohmann::json::object());
    CHECK(matchEvents() == 1);
    CHECK(ui.handle("toneMatchCancel", nlohmann::json::object())["ok"] == true);
    CHECK(matchEvents() == 0);
    // Starting again drops the one before.
    ui.handle("toneMatchStart", nlohmann::json::object());
    ui.handle("toneMatchStart", nlohmann::json::object());
    CHECK(matchEvents() == 1);
    {
        UiController other(proc.core());
        other.setFileChooser([&](const auto&, const auto&, const auto&, auto done) { done(path); });
        other.handle("toneMatchStart", nlohmann::json::object());
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }
    CHECK(proc.core().session().captureRig() == before);
}
