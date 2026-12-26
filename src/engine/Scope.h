#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace openrig::engine {

// What the scope panel shows: the guitar going in and the sound coming out,
// as waves or as spectra. While the panel is open the audio thread copies
// both into ring buffers (no locks, no allocation); the message thread
// measures the newest of it whenever the panel is redrawn.
class Scope
{
public:
    static constexpr int spectrumPoints = 160;
    static constexpr double lowestHz = 20.0, highestHz = 20000.0; // the spectrum's ends, evenly spaced in octaves
    static constexpr float floorDb = -120.0f;

    struct Wave
    {
        // Samples left to right. A window with more samples than fit has each
        // column's lowest and highest instead, so no peak is missed.
        std::vector<float> in, out;
        // How far into the first point the wave starts, in points: a steady
        // note stands still to less than a sample.
        float shift = 0.0f;
    };
    struct Spectrum
    {
        // dB; a full-scale sine reads 0. Stereo is the average power of the two sides.
        std::vector<float> in, out;
    };

    // ---- Any thread but the audio's, audio stopped.
    void prepare(double sampleRate) noexcept;

    // ---- Audio thread, in this order in every block. right may be null.
    void pushInput(const float* left, const float* right, int numSamples) noexcept;
    void pushOutput(const float* left, const float* right, int numSamples) noexcept;

    // ---- Message thread.
    void setWatched(bool watched);
    bool isWatched() const noexcept { return watching.load(std::memory_order_relaxed); }

    // Whether audio has arrived in the last moment. now is any steady clock, in seconds.
    bool isRunning(double now) noexcept;

    // The newest `milliseconds` of both, starting where the wave rises through
    // zero. The output is latencySamples behind the input; the two are lined up.
    // Empty until there is enough to show.
    Wave wave(double milliseconds, int latencySamples);
    Spectrum spectrum();

private:
    enum Channel : std::size_t { InL, InR, OutL, OutR, NumChannels };
    static constexpr std::size_t capacity = std::size_t{1} << 16;

    void write(Channel first, const float* left, const float* right) noexcept;
    // The numSamples of a channel that end at `end`. False if they aren't all there (any more).
    bool read(Channel channel, std::uint64_t end, std::size_t numSamples, std::vector<float>& to) const;
    // The louder side of a stereo pair. It changes over only when the other is clearly louder.
    bool readLouder(Channel left, bool& right, std::uint64_t end, std::size_t numSamples, std::vector<float>& to) const;
    double steadyEdge(const std::vector<float>& x, std::size_t span, std::size_t shown);
    std::vector<float> spectrumOf(Channel left, std::uint64_t end, std::size_t size) const;

    std::array<std::vector<float>, NumChannels> rings;
    std::atomic<double> rate{48000.0};
    std::atomic<bool> watching{false};
    // Samples being written and samples complete: a reader that finds its
    // oldest sample overtaken by the first throws the copy away.
    std::atomic<std::uint64_t> claimed{0}, written{0};
    std::atomic<std::uint64_t> validFrom{0}; // what is older is from before a pause

    // Audio thread: this block's size, 0 if its input wasn't kept.
    int blockSamples = 0;

    // Message thread.
    std::uint64_t lastSeen = 0;
    bool justOpened = false; // the first audio is given time to come
    double lastArrival = -1.0e9;
    bool inputRight = false, outputRight = false;
    static constexpr std::size_t shapePoints = 256;
    std::vector<float> lastShape; // the last wave drawn, thinned out; empty after silence
};

} // namespace openrig::engine
