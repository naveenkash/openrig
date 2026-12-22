#pragma once

#include "dsp/Smooth.h"

#include <array>
#include <cmath>

namespace openrig::dsp {

// Follows the pitch of a single line on the audio thread: the signal at
// about 12 kHz, its normalised difference function every few milliseconds,
// the first strong peak. Cheap and coarse (it names the note; it is no
// tuner), and it keeps the last note through chords, noise and silence.
class NoteFollower
{
public:
    void prepare(double sampleRate) noexcept
    {
        step = std::max(1, static_cast<int>(std::lround(sampleRate / 12000.0)));
        rate = sampleRate / step;
        for (auto& f : smooth)
            f.setLowPass(sampleRate, 1800.0);
        reset();
    }

    void reset() noexcept
    {
        for (auto& f : smooth)
            f.reset();
        history.fill(0.0f);
        write = count = sinceLast = 0;
        note = 0.0f;
    }

    // Returns the MIDI note being played, with its fraction; 0 before the first.
    float process(float x) noexcept
    {
        const float s = smooth[1].lowPass(smooth[0].lowPass(x));
        if (++count >= step)
        {
            count = 0;
            history[static_cast<std::size_t>(write)] = s;
            write = (write + 1) % size;
            if (++sinceLast >= hop)
            {
                sinceLast = 0;
                analyse();
            }
        }
        return note;
    }

private:
    static constexpr int size = 480, maxLag = 170, minLag = 8, hop = 72;

    float likeness(int lag) const noexcept
    {
        float cross = 0.0f, power = 1.0e-9f;
        for (int i = 0; i + lag < size; ++i)
        {
            const float a = window[static_cast<std::size_t>(i)], b = window[static_cast<std::size_t>(i + lag)];
            cross += a * b;
            power += a * a + b * b;
        }
        return 2.0f * cross / power;
    }

    void analyse() noexcept
    {
        float energy = 0.0f;
        for (int i = 0; i < size; ++i)
        {
            const float v = history[static_cast<std::size_t>((write + i) % size)];
            window[static_cast<std::size_t>(i)] = v;
            energy += v * v;
        }
        if (energy < size * 1.0e-6f) // -60 dBFS
            return;
        bool fell = false; // past the peak at lag 0
        float before = likeness(minLag - 1), at = likeness(minLag);
        for (int lag = minLag; lag < maxLag; ++lag)
        {
            const float after = likeness(lag + 1);
            fell = fell || at < 0.5f;
            if (fell && at > 0.85f && at >= before && at > after)
            {
                const float bend = before - 2.0f * at + after;
                const float exact = static_cast<float>(lag) + (bend < 0.0f ? 0.5f * (before - after) / bend : 0.0f);
                note = 69.0f + 12.0f * std::log2(static_cast<float>(rate) / exact / 440.0f);
                return;
            }
            before = at;
            at = after;
        }
    }

    std::array<OnePole, 2> smooth;
    std::array<float, size> history{}, window{};
    double rate = 12000.0;
    int step = 4, write = 0, count = 0, sinceLast = 0;
    float note = 0.0f;
};

} // namespace openrig::dsp
