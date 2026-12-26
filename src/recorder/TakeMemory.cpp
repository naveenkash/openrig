#include "recorder/TakeMemory.h"

#include <algorithm>
#include <cmath>

namespace openrig::recorder {

namespace {
constexpr double spareSeconds = 1.0;   // written over while the rest is being read
constexpr double windowSeconds = 0.05; // sound and rest are told apart in steps of this
constexpr double restSeconds = 4.0;    // a rest this long starts something new
constexpr double shortest = 1.5;       // less than this is a knock on the way to the mouse
constexpr double leadIn = 0.1, ringOut = 1.5;
constexpr float quietest = 0.003f;     // -50 dB: never a note
constexpr float belowLoudest = 0.025f; // -32 dB under the loudest note: hum, or a string left ringing
constexpr float emptyInput = 0.01f;    // -40 dB under the other input: nothing is plugged into it
} // namespace

void TakeMemory::prepare(double sampleRate, int numInputs)
{
    const auto channels = static_cast<std::size_t>(std::clamp(numInputs, 1, 2));
    if (sampleRate == rate && rings.size() == channels)
        return;
    rate = sampleRate;
    rings.assign(channels, std::vector<float>(static_cast<std::size_t>((seconds + spareSeconds) * sampleRate)));
    // The rings are written from their start again.
    claimed = written = validFrom = 0;
}

void TakeMemory::push(const float* left, const float* right, int numSamples) noexcept
{
    if (rings.empty() || rings.front().empty())
        return;
    const auto size = rings.front().size();
    const auto start = written.load(std::memory_order_relaxed);
    const auto end = start + static_cast<std::uint64_t>(numSamples);
    claimed.store(end, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    for (std::size_t ch = 0; ch < rings.size(); ++ch)
    {
        const float* from = ch == 0 || right == nullptr ? left : right;
        auto at = static_cast<std::size_t>(start % size);
        for (int i = 0; i < numSamples; ++i)
        {
            rings[ch][at] = from[i];
            at = at + 1 == size ? 0 : at + 1;
        }
    }
    written.store(end, std::memory_order_release);
}

juce::AudioBuffer<float> TakeMemory::recall() const
{
    if (rings.empty() || rings.front().empty())
        return {};
    const auto size = rings.front().size();
    const auto end = written.load(std::memory_order_acquire);
    const auto longest = std::min<std::uint64_t>(
        end - validFrom.load(std::memory_order_relaxed), static_cast<std::uint64_t>(seconds * rate));
    const auto start = end - longest;
    const int length = static_cast<int>(longest);
    juce::AudioBuffer<float> out(static_cast<int>(rings.size()), length);
    for (std::size_t ch = 0; ch < rings.size(); ++ch)
    {
        auto* to = out.getWritePointer(static_cast<int>(ch));
        auto at = static_cast<std::size_t>(start % size);
        for (int i = 0; i < length; ++i)
        {
            const float v = rings[ch][at];
            to[i] = std::isfinite(v) ? v : 0.0f;
            at = at + 1 == size ? 0 : at + 1;
        }
    }
    std::atomic_thread_fence(std::memory_order_acquire);
    const auto now = claimed.load(std::memory_order_relaxed);
    if (now - start <= size)
        return out;
    // The computer was held up for so long that the oldest part was played over.
    const int lost = static_cast<int>(std::min<std::uint64_t>(now - start - size, longest));
    juce::AudioBuffer<float> rest(out.getNumChannels(), length - lost);
    for (int ch = 0; ch < out.getNumChannels(); ++ch)
        rest.copyFrom(ch, 0, out, ch, lost, length - lost);
    return rest;
}

std::optional<KeptTake> takeFrom(const juce::AudioBuffer<float>& heard, double sampleRate)
{
    const int length = heard.getNumSamples();
    const float loudest = length > 0 ? heard.getMagnitude(0, length) : 0.0f;
    if (loudest < quietest)
        return std::nullopt;

    const int window = std::max(1, static_cast<int>(windowSeconds * sampleRate));
    const auto windowsIn = [](double t) { return static_cast<int>(std::lround(t / windowSeconds)); };
    const float sound = std::max(quietest, loudest * belowLoudest);
    // From the end back: a long rest ends the search, once there is enough before it.
    int first = -1, last = -1, from = -1, sounding = 0;
    bool found = false;
    for (int w = (length - 1) / window; w >= 0; --w)
    {
        if (heard.getMagnitude(w * window, std::min(window, length - w * window)) < sound)
            continue;
        if (last < 0)
            last = w;
        else if (first - w > windowsIn(restSeconds) && sounding >= windowsIn(shortest))
            found = true;
        first = w;
        if (!found)
        {
            from = w;
            ++sounding;
        }
    }

    const auto samples = [&](double t) { return static_cast<int>(t * sampleRate); };
    const int start = std::max(0, first * window - samples(leadIn));
    const int end = std::min(length, (last + 1) * window + samples(ringOut));
    KeptTake take;
    take.from = std::max(0, from * window - samples(leadIn)) - start;
    take.to = end - start;

    int channel = 0, channels = heard.getNumChannels();
    if (channels > 1)
    {
        const float left = heard.getMagnitude(0, 0, length), right = heard.getMagnitude(1, 0, length);
        if (std::min(left, right) <= std::max(left, right) * emptyInput)
        {
            channels = 1;
            channel = right > left ? 1 : 0;
        }
        take.input = channels > 1 ? Input::Stereo : channel == 1 ? Input::Right : Input::Left;
    }
    take.audio.setSize(channels, end - start);
    for (int ch = 0; ch < channels; ++ch)
        take.audio.copyFrom(ch, 0, heard, channel + ch, start, end - start);
    return take;
}

} // namespace openrig::recorder
