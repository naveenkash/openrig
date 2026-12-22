#include "app/DiAlignment.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace openrig {

namespace {

constexpr int block = 512, burst = 4096, total = 32 * block;

// A copy of the rig to play the burst through.
class Probe
{
public:
    explicit Probe(double sampleRate) : rate(sampleRate) { session.prepare(rate, block); }

    // False if the rig couldn't be copied, or didn't load in time.
    bool load(const RigSession& live)
    {
        if (!session.restoreRig(live.captureRig()))
            return false;
        session.setCabsBypassed(live.cabsBypassed());
        auto& mix = mixer();
        mix.set("di.delay", 0.0f);
        for (int ch = 0; ch <= engine::MixerBlock::maxBranches; ++ch)
        {
            const std::string key = engine::MixerBlock::channelKey(ch);
            mix.set(key + ".solo", 0.0f);
            mix.set(key + ".invert", 0.0f);
            mix.set(key + ".pan", 0.0f);
        }
        // The UI waits on this, so not for long: a rig that hasn't loaded in
        // four seconds is reported, not waited out.
        const auto started = juce::Time::getMillisecondCounter();
        for (int i = 0; juce::Time::getMillisecondCounter() - started < 4000; ++i)
        {
            session.waitForLoads();
            runSilence(4);
            if (i >= 4 && settled())
            {
                runSilence(static_cast<int>(0.3 * rate) / block); // crossfades
                return true;
            }
            juce::Thread::sleep(2);
        }
        return false;
    }

    // The noise burst down the DI path, or the amp's.
    std::vector<float> capture(bool di)
    {
        for (int ch = 0; ch <= engine::MixerBlock::maxBranches; ++ch)
            mixer().set(std::string(engine::MixerBlock::channelKey(ch)) + ".mute",
                        (ch == engine::MixerBlock::diChannel) == di ? 0.0f : 1.0f);
        runSilence(60); // mutes ramp, tails die away
        std::vector<float> out;
        out.reserve(static_cast<std::size_t>(total));
        juce::Random random(1234);
        while (out.size() < static_cast<std::size_t>(total))
        {
            for (int i = 0; i < block; ++i)
            {
                const bool sounding = out.size() + static_cast<std::size_t>(i) < static_cast<std::size_t>(burst);
                const float x = sounding ? (random.nextFloat() * 2.0f - 1.0f) * 0.1f : 0.0f;
                buffer.setSample(0, i, x);
                buffer.setSample(1, i, x);
            }
            process();
            for (int i = 0; i < block; ++i)
                out.push_back(0.5f * (buffer.getSample(0, i) + buffer.getSample(1, i)));
        }
        return out;
    }

private:
    engine::ParamSet& mixer() { return session.rig().mixer()->params(); }

    void process()
    {
        juce::ScopedNoDenormals noDenormals;
        engine::ProcessContext context;
        context.bpm = session.tempo();
        session.engine().process(buffer, 2, context);
    }

    void runSilence(int blocks)
    {
        for (int b = 0; b < blocks; ++b)
        {
            buffer.clear();
            process();
            session.service();
        }
    }

    // Captures and IRs load in the background, then crossfade in. Nothing
    // is measured until every block plays what it was asked to load.
    bool settled()
    {
        if (!session.isRigSettled() || session.engine().alignmentStale())
            return false;
        const auto blocks = session.rig().allBlocks();
        return std::all_of(blocks.begin(), blocks.end(), [](const auto& b) { return b->isSettled(); });
    }

    const double rate;
    RigSession session;
    juce::AudioBuffer<float> buffer{2, block};
};

// By how many samples `amp` lags `direct`, up to maxLag.
std::optional<double> findLag(const std::vector<float>& direct, const std::vector<float>& amp, int maxLag)
{
    // The lag where the amp path matches the DI best (either polarity).
    std::vector<double> match(static_cast<std::size_t>(maxLag + 1));
    const int span = total - maxLag;
    double best = 0.0, directEnergy = 0.0, ampEnergy = 0.0;
    int bestLag = 0;
    for (int n = 0; n < span; ++n)
        directEnergy += static_cast<double>(direct[static_cast<std::size_t>(n)]) * direct[static_cast<std::size_t>(n)];
    for (const float v : amp)
        ampEnergy += static_cast<double>(v) * v;
    if (directEnergy < 1.0e-9 || ampEnergy < 1.0e-9)
        return std::nullopt; // one of the paths is silent: nothing to line up
    for (int lag = 0; lag <= maxLag; ++lag)
    {
        double sum = 0.0;
        for (int n = 0; n < span; ++n)
            sum += static_cast<double>(direct[static_cast<std::size_t>(n)]) * amp[static_cast<std::size_t>(n + lag)];
        match[static_cast<std::size_t>(lag)] = std::abs(sum);
        if (std::abs(sum) > best)
        {
            best = std::abs(sum);
            bestLag = lag;
        }
    }
    // Between samples: the peak of a parabola through its neighbours.
    double lag = bestLag;
    if (bestLag > 0 && bestLag < maxLag)
    {
        const double a = match[static_cast<std::size_t>(bestLag - 1)], b = match[static_cast<std::size_t>(bestLag)],
                     c = match[static_cast<std::size_t>(bestLag + 1)];
        if (const double curve = a - 2.0 * b + c; curve < 0.0)
            lag += 0.5 * (a - c) / curve;
    }
    return lag;
}

} // namespace

double measureDiAlignment(const RigSession& live, double sampleRate)
{
    const double rate = sampleRate > 0.0 ? sampleRate : 48000.0;
    Probe probe(rate);
    if (!probe.load(live))
        return -2.0;
    const auto direct = probe.capture(true);
    const auto amp = probe.capture(false);
    constexpr double maxMs = engine::MixerBlock::maxDiDelayMs;
    const auto lag = findLag(direct, amp, static_cast<int>(maxMs * 0.001 * rate));
    return lag ? std::clamp(*lag * 1000.0 / rate, 0.0, maxMs) : -1.0;
}

} // namespace openrig
