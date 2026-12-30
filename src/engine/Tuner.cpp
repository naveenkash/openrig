#include "engine/Tuner.h"

namespace openrig::engine {

namespace {
constexpr int hopMs = 20;
constexpr double idleSeconds = 0.3; // no audio for this long: inactive
} // namespace

nlohmann::json TunerSettings::toJson() const
{
    return {{"reference", reference}, {"transpose", transpose}, {"temperament", temperament}, {"root", root}};
}

TunerSettings TunerSettings::fromJson(const nlohmann::json& j)
{
    TunerSettings s;
    if (!j.is_object())
        return s;
    const auto num = [&](const char* key, double fallback) {
        const auto it = j.find(key);
        return it != j.end() && it->is_number() ? it->get<double>() : fallback;
    };
    s.reference = std::clamp(num("reference", 440.0), 415.0, 466.0);
    s.transpose = std::clamp(static_cast<int>(num("transpose", 0)), -12, 12);
    s.temperament = std::clamp(static_cast<int>(num("temperament", 0)), 0, dsp::temperamentCount - 1);
    s.root = std::clamp(static_cast<int>(num("root", 0)), 0, 11);
    return s;
}

Tuner::Tuner() : juce::Thread("OpenRig Tuner") {}

void Tuner::setSettings(const TunerSettings& s)
{
    std::lock_guard lock(mutex);
    tuning = TunerSettings::fromJson(s.toJson()); // clamped
}

TunerSettings Tuner::settings() const
{
    std::lock_guard lock(mutex);
    return tuning;
}

Tuner::~Tuner() { stopThread(2000); }

void Tuner::prepare(double sampleRate)
{
    {
        std::lock_guard lock(mutex);
        rate = sampleRate;
        // About 85 ms: two periods of a five-string bass's low B fit.
        windowLength = 2048;
        while (windowLength < static_cast<int>(sampleRate * 0.085))
            windowLength <<= 1;
        std::size_t capacity = 1;
        while (capacity < static_cast<std::size_t>(windowLength) * 4)
            capacity <<= 1;
        ring.assign(capacity, 0.0f);
        mask = capacity - 1;
        written.store(0, std::memory_order_relaxed);
        window.assign(static_cast<std::size_t>(windowLength), 0.0f);
        detector.prepare(sampleRate, windowLength);
        tracker.reset();
        analysedAt = freshFrom = 0;
        latest = {};
    }
    // Normal priority: at low priority a busy machine starves the analysis
    // and the display lags behind the string.
    if (!isThreadRunning())
        startThread(juce::Thread::Priority::normal);
}

void Tuner::push(const float* left, const float* right, int numSamples) noexcept
{
    if (ring.empty())
        return;
    auto w = written.load(std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i, ++w)
        ring[static_cast<std::size_t>(w) & mask] = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
    written.store(w, std::memory_order_release);
}

Tuner::Reading Tuner::reading() const
{
    std::lock_guard lock(mutex);
    return latest;
}

bool Tuner::caughtUp() const
{
    std::lock_guard lock(mutex);
    return analysedAt == written.load(std::memory_order_acquire);
}

void Tuner::run()
{
    auto last = juce::Time::getMillisecondCounterHiRes();
    while (!threadShouldExit())
    {
        wait(hopMs);
        const auto now = juce::Time::getMillisecondCounterHiRes();
        analyse((now - last) * 0.001);
        last = now;
    }
}

void Tuner::analyse(double dt)
{
    std::lock_guard lock(mutex);
    if (ring.empty())
        return;
    const auto end = written.load(std::memory_order_acquire);
    if (end == analysedAt)
    {
        // Nothing new: the tuner is off, or the host stopped processing.
        idleFor += dt;
        if (idleFor > idleSeconds)
        {
            // What is in the ring is from before the pause: read nothing until a whole window is new.
            freshFrom = end;
            if (latest.active)
            {
                latest = {};
                tracker.reset();
            }
        }
        return;
    }
    idleFor = 0.0;
    analysedAt = end;
    if (end - freshFrom < static_cast<std::uint64_t>(windowLength))
    {
        latest.active = true;
        return; // not a full window yet
    }

    const auto start = end - static_cast<std::uint64_t>(windowLength);
    for (int i = 0; i < windowLength; ++i)
        window[static_cast<std::size_t>(i)] =
            ring[static_cast<std::size_t>(start + static_cast<std::uint64_t>(i)) & mask];
    // The audio thread may have lapped the copy (only if this thread
    // stalled for most of the ring's length); skip a torn window.
    if (written.load(std::memory_order_acquire) - start > ring.size())
        return;

    const auto result = detector.analyse(window.data());
    const auto tracked = tracker.update(result, dt);
    latest.active = true;
    latest.pitched = tracked.pitched;
    latest.hz = tracked.hz;
    latest.clarity = result.clarity;
    latest.level = result.rms;
    latest.note = {};
    latest.strobe.fill(0.0f);
    if (!tracked.pitched)
        return;
    latest.note = dsp::temperedNoteFor(tracked.hz, tuning.reference, tuning.temperament, tuning.root, tuning.transpose);

    // Fold the newest audio (up to 8 target periods) over two periods by
    // absolute sample time: each bin's phase is fixed in time, so the shape
    // moves only by the difference between the string and the target.
    const double cycles = latest.note.targetHz / rate; // target periods per sample
    const int span = std::min(windowLength, static_cast<int>(8.0 / cycles));
    std::array<float, 64> sum{};
    std::array<int, 64> count{};
    for (int i = windowLength - span; i < windowLength; ++i)
    {
        const auto t = start + static_cast<std::uint64_t>(i);
        double phase = std::fmod(static_cast<double>(t) * cycles, 2.0); // 0..2 periods
        // Mirrored, so a sharp string drifts right, as on a strobe tuner
        // (folded the plain way it would drift left).
        const auto bin = 63 - static_cast<std::size_t>(std::min(63.0, phase * 32.0));
        sum[bin] += window[static_cast<std::size_t>(i)];
        ++count[bin];
    }
    float peak = 1.0e-9f;
    for (std::size_t b = 0; b < sum.size(); ++b)
    {
        latest.strobe[b] = count[b] > 0 ? sum[b] / static_cast<float>(count[b]) : 0.0f;
        peak = std::max(peak, std::abs(latest.strobe[b]));
    }
    for (auto& v : latest.strobe)
        v /= peak;
}

} // namespace openrig::engine
