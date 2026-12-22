#include "dsp/RoomSynth.h"

#include "dsp/Biquad.h"
#include "dsp/Fft.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace openrig::dsp {

const std::vector<RoomInfo>& rooms()
{
    static const std::vector<RoomInfo> list{
        {"Booth", "A small, dead vocal booth: just a touch of air.", 2.2, 2.6, 2.4, 0.22, 0.18, 0.12},
        {"Live Room", "A studio live room with a wood floor: natural and warm.", 6.0, 8.0, 3.5, 0.65, 0.55, 0.38},
        {"Big Studio", "A large tracking room with a high ceiling.", 12.0, 16.0, 6.0, 1.2, 1.0, 0.7},
        {"Garage", "Concrete and a metal door: hard, splashy reflections.", 5.0, 6.0, 2.8, 1.0, 1.1, 0.8},
        {"Club", "A club stage with a crowd to soak up the top end.", 10.0, 14.0, 4.0, 0.9, 0.75, 0.45},
        {"Concert Hall", "A big hall with a long, smooth tail.", 24.0, 40.0, 15.0, 2.4, 2.0, 1.3},
        {"Bathroom", "Tiles everywhere: small, bright and ringing.", 2.2, 2.8, 2.5, 1.2, 1.4, 1.1},
        {"Tunnel", "A long underground tunnel: dark, with a long echoing tail.", 6.0, 60.0, 5.0, 2.6, 2.2, 1.4},
    };
    return list;
}

namespace {

struct Rng
{
    explicit Rng(unsigned seed) : state(seed * 2654435761u + 1u) {}
    float next() noexcept // [-1, 1)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(static_cast<double>(state) / 2147483648.0 - 1.0);
    }
    std::uint32_t state;
};

struct Vec3
{
    double x, y, z;
};

void addImpulse(float* out, int length, double at, double gain) noexcept
{
    const int i = static_cast<int>(std::floor(at));
    const double frac = at - i;
    if (i >= 0 && i < length)
        out[i] += static_cast<float>(gain * (1.0 - frac));
    if (i + 1 >= 0 && i + 1 < length)
        out[i + 1] += static_cast<float>(gain * frac);
}

} // namespace

juce::AudioBuffer<float> synthesiseRoom(int index, double sampleRate)
{
    const auto& list = rooms();
    const auto& room = list[static_cast<std::size_t>(std::clamp(index, 0, static_cast<int>(list.size()) - 1))];
    constexpr double c = 343.0;
    const double volume = room.width * room.length * room.height;
    const double surface = 2.0 * (room.width * room.length + room.width * room.height + room.length * room.height);
    const double rtMax = std::max({room.rt60Low, room.rt60Mid, room.rt60High});
    const int length = static_cast<int>(std::min(maxRoomSeconds, 0.15 + 1.1 * rtMax) * sampleRate);
    juce::AudioBuffer<float> ir(2, length);
    ir.clear();

    // The cab sits on the floor a third of the way in; the overhead pair
    // hangs a couple of metres in front, 70 cm apart.
    const Vec3 source{room.width * 0.5, std::min(room.length * 0.3, 4.0), 0.5};
    const double ahead = std::min(2.2, room.length * 0.45);
    const double high = std::min(room.height - 0.3, 2.0);
    const std::array<Vec3, 2> mics{Vec3{source.x - 0.35, source.y + ahead, high},
                                   Vec3{source.x + 0.35, source.y + ahead, high}};

    // Early reflections (image sources) up to the mixing time.
    const double alpha = std::clamp(0.161 * volume / (surface * room.rt60Mid), 0.02, 0.95);
    const double beta = std::sqrt(1.0 - alpha);
    const double early = std::clamp(0.0025 * std::sqrt(volume), 0.02, 0.12); // seconds
    const double reach = early * c;
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto& mic = mics[static_cast<std::size_t>(ch)];
        float* out = ir.getWritePointer(ch);
        const auto images = [&](double size, double s) {
            std::vector<std::pair<double, int>> list; // offset from the mic axis value, reflections
            const int k = static_cast<int>(std::ceil(reach / (2.0 * size))) + 1;
            for (int m = -k; m <= k; ++m)
                for (int q = 0; q <= 1; ++q)
                    list.emplace_back((1 - 2 * q) * s + 2.0 * m * size, std::abs(m - q) + std::abs(m));
            return list;
        };
        const auto xs = images(room.width, source.x), ys = images(room.length, source.y),
                   zs = images(room.height, source.z);
        for (const auto& [x, nx] : xs)
            for (const auto& [y, ny] : ys)
                for (const auto& [z, nz] : zs)
                {
                    const double d =
                        std::sqrt((x - mic.x) * (x - mic.x) + (y - mic.y) * (y - mic.y) + (z - mic.z) * (z - mic.z));
                    if (d > reach)
                        continue;
                    addImpulse(out, length, d / c * sampleRate, std::pow(beta, nx + ny + nz) / std::max(d, 0.3));
                }
        // Walls and air take the top off the reflections.
        Biquad soften;
        soften.set(Biquad::Type::LowPass, sampleRate, 7000.0, 0.6);
        soften.process(out, length);
    }

    // The late tail in three bands, each decaying at its own rate. Its
    // energy relative to the direct sound is (r / critical distance)^2.
    struct Band
    {
        double rt;
        Biquad::Type type;
        double hz;
    };
    const std::array<Band, 3> bands{Band{room.rt60Low, Biquad::Type::LowPass, 250.0},
                                    Band{room.rt60Mid, Biquad::Type::BandPass, 900.0},
                                    Band{room.rt60High, Biquad::Type::HighPass, 3000.0}};
    const int fadeIn0 = static_cast<int>(early * 0.4 * sampleRate), fadeIn1 = static_cast<int>(early * sampleRate);
    std::vector<float> noise(static_cast<std::size_t>(length));
    for (int ch = 0; ch < 2; ++ch)
        for (std::size_t b = 0; b < bands.size(); ++b)
        {
            Rng rng(1009u * static_cast<unsigned>(index + 1) + 97u * static_cast<unsigned>(ch) +
                    13u * static_cast<unsigned>(b));
            for (auto& x : noise)
                x = rng.next();
            Biquad filter;
            filter.set(bands[b].type, sampleRate, bands[b].hz, b == 1 ? 0.4 : 0.707);
            filter.process(noise.data(), length);
            filter.reset();
            filter.process(noise.data(), length); // 4th order
            double power = 0.0;
            for (float x : noise)
                power += static_cast<double>(x) * x;
            const double rms = std::sqrt(power / length);
            const double criticalDistance = 0.057 * std::sqrt(volume / bands[b].rt);
            const double energy = 1.0 / (criticalDistance * criticalDistance) / static_cast<double>(bands.size());
            const double amplitude = std::sqrt(energy * 13.8 / (bands[b].rt * sampleRate)) / std::max(rms, 1.0e-9);
            const double decay = std::exp(-6.9 / (bands[b].rt * sampleRate));
            double env = amplitude;
            float* out = ir.getWritePointer(ch);
            for (int i = 0; i < length; ++i, env *= decay)
            {
                if (i < fadeIn0)
                    continue;
                const double ramp =
                    i >= fadeIn1
                        ? 1.0
                        : 0.5 - 0.5 * std::cos(std::numbers::pi * (i - fadeIn0) / std::max(1, fadeIn1 - fadeIn0));
                out[i] += static_cast<float>(env * ramp * noise[static_cast<std::size_t>(i)]);
            }
        }

    const int fade = length / 10;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < fade; ++i)
            ir.getWritePointer(ch)[length - fade + i] *=
                static_cast<float>(0.5 + 0.5 * std::cos(std::numbers::pi * i / fade));
    return ir;
}

juce::AudioBuffer<float> convolve(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    const int outLength = a.getNumSamples() + b.getNumSamples() - 1;
    std::size_t n = 1;
    while (n < static_cast<std::size_t>(outLength))
        n <<= 1;
    juce::AudioBuffer<float> out(a.getNumChannels(), outLength);
    std::vector<std::complex<double>> fa(n), fb(n);
    int lastB = -1;
    for (int ch = 0; ch < a.getNumChannels(); ++ch)
    {
        const int bch = std::min(ch, b.getNumChannels() - 1);
        if (bch != lastB)
        {
            std::fill(fb.begin(), fb.end(), std::complex<double>());
            for (int i = 0; i < b.getNumSamples(); ++i)
                fb[static_cast<std::size_t>(i)] = b.getSample(bch, i);
            fft(fb);
            lastB = bch;
        }
        std::fill(fa.begin(), fa.end(), std::complex<double>());
        for (int i = 0; i < a.getNumSamples(); ++i)
            fa[static_cast<std::size_t>(i)] = a.getSample(ch, i);
        fft(fa);
        for (std::size_t k = 0; k < n; ++k)
            fa[k] *= fb[k];
        fft(fa, true);
        for (int i = 0; i < outLength; ++i)
            out.setSample(ch, i, static_cast<float>(fa[static_cast<std::size_t>(i)].real()));
    }
    return out;
}

} // namespace openrig::dsp
