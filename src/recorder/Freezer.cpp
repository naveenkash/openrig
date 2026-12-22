#include "recorder/Freezer.h"

namespace openrig::recorder {

namespace {
constexpr int blockSize = 512;
}

Freezer::Freezer(const Host& host, double sampleRate, int inputs)
    : juce::Thread("OpenRig freezer"), rate(sampleRate), inputChannels(std::clamp(inputs, 1, 2)),
      offline(host.makeOfflineRig(rate, inputChannels, blockSize))
{
    startThread(juce::Thread::Priority::low);
}

Freezer::~Freezer()
{
    cancelled = true;
    signalThreadShouldExit();
    wake.signal();
    stopThread(10000);
}

bool Freezer::start(const nlohmann::json& rig, Job next)
{
    if (working.load())
        return false;
    if (next.rig != loadedRig)
    {
        if (!offline->restore(rig.value("rig", nlohmann::json())))
            return false;
        loadedRig = next.rig;
    }
    job = std::move(next);
    cancelled = false;
    done = 0.0f;
    working = true;
    wake.signal();
    return true;
}

std::optional<Freezer::Result> Freezer::take()
{
    std::lock_guard lock(resultLock);
    auto r = std::move(result);
    result.reset();
    return r;
}

void Freezer::run()
{
    while (!threadShouldExit())
    {
        wake.wait(200);
        if (threadShouldExit())
            return;
        if (!working.load())
            continue;

        Result out;
        out.source = job.source;
        out.rig = job.rig;
        const auto& dry = *job.dry;
        const int length = dry.getNumSamples();
        juce::AudioBuffer<float> io(2, blockSize);

        // Let the rig settle: its schedule taken, captures and cabs loaded,
        // then a moment of silence for their crossfades and the knobs. A rig
        // that hasn't loaded in ten seconds is played as it is.
        const auto silence = [&](int blocks) {
            for (int i = 0; i < blocks; ++i)
            {
                io.clear();
                offline->process(io);
            }
        };
        const auto started = juce::Time::getMillisecondCounter();
        do
        {
            offline->waitForLoads();
            silence(20);
            juce::Thread::sleep(5); // let the message thread catch up
        } while (!offline->isSettled() && !threadShouldExit() && !cancelled.load() &&
                 juce::Time::getMillisecondCounter() - started < 10000);
        offline->reset(); // the rig may have just played another take
        silence(static_cast<int>(0.3 * rate) / blockSize);
        const int latency = std::max(0, offline->latencySamples());

        auto wet = std::make_shared<juce::AudioBuffer<float>>(2, length);
        wet->clear();
        const int total = length + latency;
        const bool stereo = dry.getNumChannels() > 1;
        for (int at = 0; at < total && !threadShouldExit() && !cancelled.load(); at += blockSize)
        {
            const int n = std::min(blockSize, total - at);
            io.setSize(2, n, false, false, true);
            io.clear();
            const int fromDry = std::clamp(length - at, 0, n);
            if (fromDry > 0)
            {
                // As the live rig heard it: the take on its own input, the
                // other input silent (a mono input bus gets it either way).
                const int channel = inputChannels == 1 || job.input != Input::Right ? 0 : 1;
                io.copyFrom(stereo ? 0 : channel, 0, dry, 0, at, fromDry);
                if (stereo)
                    io.copyFrom(1, 0, dry, 1, at, fromDry);
            }
            offline->process(io);
            // Output sample i is the input from latency samples before.
            for (int i = 0; i < n; ++i)
            {
                const int t = at + i - latency;
                if (t < 0 || t >= length)
                    continue;
                wet->setSample(0, t, io.getSample(0, i));
                wet->setSample(1, t, io.getSample(1, i));
            }
            done = static_cast<float>(at + n) / static_cast<float>(std::max(1, total));
        }
        if (!cancelled.load() && !threadShouldExit())
            out.wet = std::move(wet);
        {
            std::lock_guard lock(resultLock);
            result = std::move(out);
        }
        working = false;
    }
}

} // namespace openrig::recorder
