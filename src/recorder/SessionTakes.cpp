// The Session's half that makes takes: from what the audio thread recorded.

#include "recorder/Session.h"

#include <algorithm>

namespace openrig::recorder {

void Session::collectTakes()
{
    events.clear();
    engine.service(events);
    for (const auto& e : events)
    {
        switch (e.type)
        {
        case Recorder::EventType::TakeStart:
            take = {};
            take.open = true;
            take.armed = e.armed;
            take.inputs = e.inputs;
            take.rig = rigHash(doc.tracks[static_cast<std::size_t>(doc.selected)]);
            break;
        case Recorder::EventType::SegmentStart:
            take.segments.push_back({e.timeline, e.frame, -1});
            break;
        case Recorder::EventType::SegmentEnd:
            if (!take.segments.empty() && take.segments.back().to < 0)
                take.segments.back().to = e.frame;
            break;
        case Recorder::EventType::Chunk:
        case Recorder::EventType::Lost:
        {
            if (take.open && e.stream < Recorder::numStreams)
            {
                auto& stream = take.streams[e.stream];
                const bool stereo = e.stream == Recorder::wetStream ||
                                    static_cast<Input>((take.inputs >> (2 * e.stream)) & 3u) == Input::Stereo;
                for (int ch = 0; ch < (stereo ? 2 : 1); ++ch)
                {
                    auto& v = stream[static_cast<std::size_t>(ch)];
                    if (e.chunk != nullptr)
                        v.insert(v.end(), e.chunk->data[static_cast<std::size_t>(ch)].begin(),
                                 e.chunk->data[static_cast<std::size_t>(ch)].begin() + e.frames);
                    else
                        v.insert(v.end(), static_cast<std::size_t>(e.frames), 0.0f);
                }
            }
            if (e.type == Recorder::EventType::Lost)
                message = "The recording lost some audio: the computer couldn't keep up";
            engine.recycle(e.chunk);
            break;
        }
        case Recorder::EventType::TakeEnd:
            if (take.open)
                finishTake(e.frame);
            take = {};
            break;
        }
    }
}

void Session::finishTake(std::int64_t frames)
{
    if (frames <= 0 || take.armed == 0)
        return;
    for (auto& s : take.segments)
        if (s.to < 0)
            s.to = frames;
    const int length = static_cast<int>(frames);
    const auto copyInto = [length](juce::AudioBuffer<float>& b, int ch, const std::vector<float>& v, int skip) {
        const int n = std::clamp(static_cast<int>(v.size()) - skip, 0, length);
        if (n > 0)
            b.copyFrom(ch, 0, v.data() + skip, n);
    };

    // The rig's output, moved earlier by the rig's latency so it lines up.
    const int latency = std::max(0, host->latencySamples());
    auto wetAudio = std::make_shared<juce::AudioBuffer<float>>(2, length);
    wetAudio->clear();
    for (int ch = 0; ch < 2; ++ch)
        copyInto(*wetAudio, ch, take.streams[Recorder::wetStream][static_cast<std::size_t>(ch)], latency);

    ++takeCount;
    int armedCount = 0;
    for (int k = 0; k < numTracks; ++k)
        armedCount += (take.armed >> k) & 1;
    doc.checkpoint("Record");
    for (int k = 0; k < numTracks; ++k)
    {
        if (((take.armed >> k) & 1u) == 0)
            continue;
        const auto input = static_cast<Input>((take.inputs >> (2 * k)) & 3u);
        const int channels = input == Input::Stereo ? 2 : 1;
        auto dry = std::make_shared<juce::AudioBuffer<float>>(channels, length);
        dry->clear();
        for (int ch = 0; ch < channels; ++ch)
            copyInto(*dry, ch, take.streams[static_cast<std::size_t>(k)][static_cast<std::size_t>(ch)], 0);
        auto name = "Take " + std::to_string(takeCount);
        if (armedCount > 1)
            name += " (" + doc.tracks[static_cast<std::size_t>(k)].name + ")";
        const auto id = doc.addSource(name, std::move(dry), input);
        wet[{id, take.rig}] = {wetAudio, ++wetCounter};
        for (const auto& s : take.segments)
            if (s.to > s.from)
            {
                Clip c;
                c.source = id;
                c.start = s.timeline;
                c.offset = s.from;
                c.length = s.to - s.from;
                doc.place(k, c);
            }
    }
    changed(true);
}

} // namespace openrig::recorder
