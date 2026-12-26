#include "app/ToneMatching.h"

#include "recorder/AudioFiles.h"

#include <OpenRigPlayingData.h>

namespace openrig {

namespace {

std::vector<float> mono(const juce::AudioBuffer<float>& audio)
{
    std::vector<float> out(static_cast<std::size_t>(audio.getNumSamples()), 0.0f);
    const float share = 1.0f / static_cast<float>(std::max(1, audio.getNumChannels()));
    for (int ch = 0; ch < audio.getNumChannels(); ++ch)
        juce::FloatVectorOperations::addWithMultiply(
            out.data(), audio.getReadPointer(ch), share, audio.getNumSamples());
    return out;
}

// Five short pieces of dry electric guitar, from chords to a lead.
std::vector<std::vector<float>> examplePlaying(std::string& error)
{
    std::vector<std::vector<float>> clips;
    for (int i = 0; i < OpenRigPlayingData::namedResourceListSize; ++i)
    {
        int size = 0;
        const char* data = OpenRigPlayingData::getNamedResource(OpenRigPlayingData::namedResourceList[i], size);
        clips.push_back(mono(readAudioData(data, static_cast<std::size_t>(size), presets::toneMatchRate, error)));
    }
    return clips;
}

} // namespace

void ToneMatching::start(const juce::File& recording, std::vector<float> playedPart)
{
    cancel();
    cancelled = false;
    done = 0.0f;
    found.reset();
    problem.clear();
    job = {};
    job.samePart = !playedPart.empty();
    if (job.samePart)
        job.playing.push_back(std::move(playedPart));
    now = State::Working;
    worker = std::thread([this, recording] { run(recording); });
}

void ToneMatching::cancel()
{
    cancelled = true;
    if (worker.joinable())
        worker.join();
    now = State::Idle;
}

void ToneMatching::run(const juce::File& recording)
{
    job.recording = mono(readAudioFile(recording, presets::toneMatchRate, problem));
    if (problem.empty() && job.playing.empty())
        job.playing = examplePlaying(problem);
    if (problem.empty())
        found = presets::matchTone(job, problem, done, cancelled);
    job = {};
    now.store(found ? State::Done : State::Failed, std::memory_order_release);
}

} // namespace openrig
