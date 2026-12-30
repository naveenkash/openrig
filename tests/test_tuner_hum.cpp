// The tuner and mains hum: hum alone is not a note, a string that fades
// into hum is not read as another note, and bass strings at mains pitch
// still tune.
#include "dsp/PitchDetector.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdio>
#include <numbers>
#include <tuple>
#include <vector>

using namespace openrig;

namespace {

constexpr double hopSeconds = 0.02; // the tuner thread's hop

double amplitude(double dbfs) { return std::pow(10.0, dbfs / 20.0); }

// Mains hum at a steady level, with a plucked string over it from
// `pluckAt` seconds on (stringPeak 0 for none). The string's harmonic h
// starts at 1, 0.7, 0.4, 0.25, 0.15 of the fundamental and dies away h
// times as fast, as a string's do.
std::vector<float> humAndString(double sampleRate, double seconds, double humHz, double humPeak, double stringHz,
                                double stringPeak, double pluckAt, double decayDbPerSecond)
{
    constexpr double harmonics[] = {1.0, 0.7, 0.4, 0.25, 0.15};
    std::vector<float> x(static_cast<std::size_t>(sampleRate * seconds));
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = static_cast<double>(i) / sampleRate;
        double v = humPeak * std::sin(2.0 * std::numbers::pi * humHz * t);
        const double since = t - pluckAt;
        if (stringPeak > 0.0 && since >= 0.0)
            for (int h = 1; h <= 5; ++h)
                v += stringPeak * harmonics[h - 1] * std::pow(10.0, -decayDbPerSecond * h * since / 20.0) *
                     std::sin(2.0 * std::numbers::pi * stringHz * h * since + 0.3 * h);
        x[i] = static_cast<float>(v);
    }
    return x;
}

struct Frame
{
    double at = 0.0; // seconds, the end of the window
    bool pitched = false;
    double hz = 0.0;                // what the tuner shows
    dsp::PitchDetector::Result raw; // what the detector made of the window
};

// What the tuner shows for a signal: the detector on the tuner's window
// every 20 ms, through the tracker.
std::vector<Frame> readings(const std::vector<float>& x, double sampleRate)
{
    int window = 2048; // as Tuner::prepare sizes it
    while (window < static_cast<int>(sampleRate * 0.085))
        window <<= 1;
    dsp::PitchDetector detector;
    detector.prepare(sampleRate, window);
    dsp::PitchTracker tracker;
    std::vector<Frame> frames;
    const int hop = static_cast<int>(sampleRate * hopSeconds);
    for (int start = 0; start + window <= static_cast<int>(x.size()); start += hop)
    {
        const auto raw = detector.analyse(x.data() + start);
        const auto reading = tracker.update(raw, hopSeconds);
        frames.push_back({(start + window) / sampleRate, reading.pitched, reading.hz, raw});
    }
    return frames;
}

double centsOff(double hz, double from) { return 1200.0 * std::log2(hz / from); }

} // namespace

TEST_CASE("Mains hum with nobody playing stops reading as a note", "[tuner]")
{
    for (const double sampleRate : {44100.0, 48000.0, 96000.0})
        for (const auto& [humHz, peakDb] : {std::pair{50.0, -60.0}, std::pair{60.0, -50.0}})
        {
            INFO(sampleRate << " Hz, " << humHz << " Hz hum at " << peakDb << " dBFS");
            const auto x = humAndString(sampleRate, 2.5, humHz, amplitude(peakDb), 0.0, 0.0, 0.0, 0.0);
            int shownLate = 0;
            // A second to know it for hum, and the first window before that.
            for (const auto& f : readings(x, sampleRate))
                if (f.at > 1.2 && f.pitched)
                    ++shownLate;
            CHECK(shownLate == 0);
        }
}

TEST_CASE("A string that fades into hum is not read as another note", "[tuner]")
{
    // The tuner is on for a second and a half before the pluck: hum at
    // -40 dBFS, then a string at -20 dBFS that dies away into it.
    constexpr double pluckAt = 1.5;
    const double hum = amplitude(-40.0);
    double loudestWrongDb = -100.0;
    int fewestRight = 1000;
    for (const auto& [sampleRate, humHz, stringHz] :
         {std::tuple{48000.0, 50.0, 41.2}, std::tuple{48000.0, 50.0, 49.0}, std::tuple{48000.0, 50.0, 110.0},
          std::tuple{48000.0, 50.0, 329.63}, std::tuple{48000.0, 60.0, 61.74}, std::tuple{48000.0, 60.0, 110.0},
          std::tuple{44100.0, 50.0, 110.0}, std::tuple{96000.0, 60.0, 55.0}})
    {
        INFO(sampleRate << " Hz, " << stringHz << " Hz string over " << humHz << " Hz hum");
        const auto x = humAndString(sampleRate, 5.5, humHz, hum, stringHz, 0.1, pluckAt, 4.0);
        int right = 0, wrong = 0;
        for (const auto& f : readings(x, sampleRate))
        {
            if (f.at < pluckAt + 0.2)
                continue;
            if (f.pitched)
                (std::abs(centsOff(f.hz, stringHz)) < 50.0 ? right : wrong) += 1;
            // What the detector alone says, as the tracker without hum
            // rejection takes it: how loud can a window be and still be wrong?
            const bool clear = f.raw.hz > 0.0 && f.raw.clarity >= dsp::PitchTracker::minClarity;
            if (clear && std::abs(centsOff(f.raw.hz, stringHz)) >= 50.0)
                loudestWrongDb = std::max(loudestWrongDb, 20.0 * std::log10(f.raw.rms / (hum / std::numbers::sqrt2)));
        }
        CHECK(wrong == 0);
        fewestRight = std::min(fewestRight, right);
    }
    std::printf("tuner over hum: the loudest window read wrong was %.1f dB above the hum; the note read for %.2f s "
                "at least\n",
                loudestWrongDb, fewestRight * hopSeconds);
    // The tracker's margin over the hum has to cover the loudest wrong window.
    CHECK(loudestWrongDb < 20.0 * std::log10(dsp::PitchTracker::humMargin));
    // It is still a tuner: every one of these notes read for 1.68 s or more
    // (measured) before it was too far into the hum.
    CHECK(fewestRight >= 75);
}

TEST_CASE("Bass strings at and around mains pitch tune all the way down their decay", "[tuner]")
{
    // No hum. A lone fundamental, the nearest a string comes to hum, fading
    // at 1 dB a second: twice as slow as the 0.5 dB a second the tracker
    // takes for steady. 50 and 60 Hz themselves are strings mid-tuning.
    constexpr double sampleRate = 48000.0;
    for (const double stringHz : {30.87, 49.0, 50.0, 60.0, 61.74})
    {
        INFO(stringHz << " Hz");
        std::vector<float> x(static_cast<std::size_t>(sampleRate * 4.0));
        for (std::size_t i = 0; i < x.size(); ++i)
        {
            const double t = static_cast<double>(i) / sampleRate;
            x[i] =
                static_cast<float>(0.1 * std::pow(10.0, -t / 20.0) * std::sin(2.0 * std::numbers::pi * stringHz * t));
        }
        int unread = 0;
        double worst = 0.0;
        for (const auto& f : readings(x, sampleRate))
        {
            if (!f.pitched)
                ++unread;
            else
                worst = std::max(worst, std::abs(centsOff(f.hz, stringHz)));
        }
        CHECK(unread == 0);
        CHECK(worst < 1.0);
    }
}

TEST_CASE("A steady test tone away from mains pitch reads for as long as it lasts", "[tuner]")
{
    const auto x = humAndString(48000.0, 2.5, 55.0, 0.1, 0.0, 0.0, 0.0, 0.0);
    for (const auto& f : readings(x, 48000.0))
        REQUIRE(f.pitched);
}

TEST_CASE("Hum that has gone is forgotten", "[tuner]")
{
    dsp::PitchTracker t;
    const auto frame = [](double hz, double rms) { return dsp::PitchDetector::Result{hz, 0.99, rms}; };
    dsp::PitchTracker::Reading r;
    for (int i = 0; i < 100; ++i) // two seconds of hum
        r = t.update(frame(50.0, 0.01), hopSeconds);
    CHECK_FALSE(r.pitched);
    // A note well above it reads; the same note down by the hum does not.
    r = t.update(frame(110.0, 0.1), hopSeconds);
    CHECK(r.pitched);
    for (int i = 0; i < 40; ++i)
        r = t.update(frame(110.0, 0.02), hopSeconds);
    CHECK_FALSE(r.pitched);
    // The guitar's volume goes down, and the hum with it: a quiet note reads again.
    for (int i = 0; i < 55; ++i) // a second and a bit
        t.update(dsp::PitchDetector::Result{0.0, 0.0, 0.0001}, hopSeconds);
    r = t.update(frame(110.0, 0.02), hopSeconds);
    CHECK(r.pitched);
}
