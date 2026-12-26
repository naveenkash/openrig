// The Session's half that keeps each track's sound rendered through its rig.

#include "recorder/Session.h"

#include <algorithm>
#include <set>

namespace openrig::recorder {

float Session::frozen(int track) const
{
    const auto& t = doc.tracks[static_cast<std::size_t>(track)];
    if (t.rigBypass || t.clips.empty())
        return 1.0f;
    const auto h = rigHash(t);
    std::set<std::string> sources;
    for (const auto& c : t.clips)
        sources.insert(c.source);
    float ready = 0.0f;
    for (const auto& s : sources)
        if (wet.count({s, h}) > 0)
            ready += 1.0f;
        else if (freezer != nullptr && freezer->busy() && freezer->currentRig() == h && freezer->currentSource() == s)
            ready += std::min(0.99f, freezer->progress()); // done when it's collected
    return ready / static_cast<float>(sources.size());
}

void Session::runFreezer()
{
    if (!rateMatches())
        return;
    if (freezer != nullptr)
    {
        if (auto r = freezer->take(); r && r->wet != nullptr)
        {
            wet[{r->source, r->rig}] = {std::move(r->wet), ++wetCounter};
            pruneWet();
            changed(false);
        }
        if (freezer->busy())
        {
            // Nobody wants it any more (the rig changed again): stop.
            bool wanted = false;
            for (const auto& t : doc.tracks)
                if (!t.rigBypass && rigHash(t) == freezer->currentRig())
                    for (const auto& c : t.clips)
                        wanted = wanted || c.source == freezer->currentSource();
            if (!wanted)
                freezer->cancel();
            return;
        }
    }
    const double now = juce::Time::getMillisecondCounterHiRes();
    for (int pass = 0; pass < numTracks; ++pass)
    {
        // The selected track last: its rig is the one being played with.
        const int k = (doc.selected + 1 + pass) % numTracks;
        const auto& t = doc.tracks[static_cast<std::size_t>(k)];
        if (t.rigBypass || t.clips.empty() || !t.rig.is_object())
            continue;
        if (k == doc.selected && now - liveRigChangedAt < freezeDelayMs)
            continue; // still being turned
        const auto h = rigHash(t);
        for (const auto& c : t.clips)
        {
            if (wet.count({c.source, h}) > 0)
                continue;
            const auto* s = doc.source(c.source);
            if (s == nullptr || s->audio == nullptr)
                continue;
            if (freezer == nullptr || freezer->sampleRate() != doc.sampleRate)
            {
                freezer.reset();
                freezer = std::make_unique<Freezer>(*host, doc.sampleRate, std::max(1, host->inputChannels()));
            }
            freezer->start(t.rig, {c.source, h, s->audio, s->input});
            return;
        }
    }
}

void Session::pruneWet()
{
    std::set<std::pair<std::string, std::size_t>> wanted;
    for (const auto& t : doc.tracks)
        if (!t.rigBypass)
            for (const auto& c : t.clips)
                wanted.insert({c.source, rigHash(t)});
    std::map<std::string, std::uint64_t> newest;
    for (const auto& [key, w] : wet)
        newest[key.first] = std::max(newest[key.first], w.made);
    for (auto it = wet.begin(); it != wet.end();)
        if (wanted.count(it->first) == 0 && it->second.made != newest[it->first.first])
            it = wet.erase(it);
        else
            ++it;
}

} // namespace openrig::recorder
