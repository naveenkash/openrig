#include "presets/ToneFeatures.h"

#include "dsp/Fft.h"
#include "presets/ToneMatch.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace openrig::presets {

namespace {

using Spectrum = std::vector<std::complex<double>>;

// The first bin of a band (one past the last of the band below).
std::size_t bandStart(int band, std::size_t size)
{
    return static_cast<std::size_t>(
        std::ceil(toneBandHz(band) * std::exp2(-1.0 / 6.0) / toneMatchRate * static_cast<double>(size)));
}

// The spacing of the harmonics: the autocorrelation of a flattened spectrum.
double pitchOf(const Spectrum& windowed)
{
    const std::size_t n = windowed.size() * 2;
    Spectrum x(n);
    std::copy(windowed.begin(), windowed.end(), x.begin());
    dsp::fft(x);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double hz = static_cast<double>(std::min(i, n - i)) * toneMatchRate / static_cast<double>(n);
        x[i] = hz > 60.0 && hz < 2500.0 ? std::cbrt(std::norm(x[i])) : 0.0;
    }
    dsp::fft(x, true);
    double best = 0.0;
    std::size_t period = 0;
    const auto shortest = static_cast<std::size_t>(toneMatchRate / 700.0);
    const auto longest = static_cast<std::size_t>(toneMatchRate / 60.0);
    for (std::size_t lag = shortest; lag < longest; ++lag)
    {
        const double r = x[lag].real();
        // Later peaks have to be clearly higher: they are octaves below.
        if (r > x[lag - 1].real() && r >= x[lag + 1].real() && r > best * 1.05)
        {
            best = r;
            period = lag;
        }
    }
    return period > 0 ? toneMatchRate / static_cast<double>(period) : 0.0;
}

ToneMoment momentAt(std::span<const float> audio, bool findPitch)
{
    const std::size_t n = audio.size();
    ToneMoment m;
    double energy = 1.0e-12;
    Spectrum x(n);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double v = audio[i];
        energy += v * v;
        x[i] = v * (0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(n)));
    }
    m.level = 10.0 * std::log10(energy / static_cast<double>(n));
    if (findPitch)
        m.pitchHz = pitchOf(x);
    dsp::fft(x);

    double total = 1.0e-12;
    int filled = 0;
    for (int b = 0; b < toneBands; ++b)
    {
        const auto from = bandStart(b, n), to = bandStart(b + 1, n);
        double power = 0.0, logs = 0.0;
        for (std::size_t k = from; k < to; ++k)
        {
            const double p = std::norm(x[k]) + 1.0e-14;
            power += p;
            logs += std::log(p);
        }
        const double bins = static_cast<double>(to - from);
        // Below, a band is only a few bins wide; above, there is little but hiss.
        if (const double hz = toneBandHz(b); hz > 790.0 && hz < 4100.0)
        {
            m.fill += 10.0 * std::log10(std::exp(logs / bins) / (power / bins));
            ++filled;
        }
        m.bands[static_cast<std::size_t>(b)] = power;
        total += power;
    }
    m.fill /= filled;
    for (auto& band : m.bands)
        band = 10.0 * std::log10(band / total + 1.0e-9);
    return m;
}

} // namespace

double toneBandHz(int band) noexcept { return 100.0 * std::exp2(band / 3.0); }

std::vector<ToneMoment> listen(std::span<const float> audio, bool findPitch)
{
    std::vector<ToneMoment> moments;
    for (std::size_t at = 0; at + toneMomentSize <= audio.size(); at += toneMomentHop)
        moments.push_back(momentAt(audio.subspan(at, toneMomentSize), findPitch));
    return moments;
}

std::vector<bool> sounding(std::span<const ToneMoment> moments)
{
    double loudest = -70.0; // quieter than this is silence
    for (const auto& m : moments)
        loudest = std::max(loudest, m.level);
    std::vector<bool> on;
    for (const auto& m : moments)
        on.push_back(m.level > loudest - 30.0);
    return on;
}

ToneSummary summarise(std::span<const ToneMoment> moments, std::span<const double> weights)
{
    ToneSummary s;
    double total = 1.0e-12, level = 0.0;
    for (std::size_t i = 0; i < moments.size(); ++i)
    {
        const double w = weights[i];
        total += w;
        level += w * moments[i].level;
        s.fill += w * moments[i].fill;
        for (std::size_t b = 0; b < s.bands.size(); ++b)
            s.bands[b] += w * std::pow(10.0, moments[i].bands[b] / 10.0);
    }
    level /= total;
    s.fill /= total;
    for (auto& band : s.bands)
        band = 10.0 * std::log10(band / total + 1.0e-12);
    for (std::size_t i = 0; i < moments.size(); ++i)
        s.spread += weights[i] * (moments[i].level - level) * (moments[i].level - level);
    s.spread = std::sqrt(s.spread / total);
    return s;
}

ToneCurve bandResponse(std::span<const float> impulse)
{
    Spectrum x(16384);
    for (std::size_t i = 0; i < std::min(impulse.size(), x.size()); ++i)
        x[i] = static_cast<double>(impulse[i]);
    dsp::fft(x);
    ToneCurve curve{};
    for (int b = 0; b < toneBands; ++b)
    {
        const auto from = bandStart(b, x.size()), to = bandStart(b + 1, x.size());
        double power = 0.0;
        for (std::size_t k = from; k < to; ++k)
            power += std::norm(x[k]);
        curve[static_cast<std::size_t>(b)] = 10.0 * std::log10(power / static_cast<double>(to - from) + 1.0e-12);
    }
    return curve;
}

} // namespace openrig::presets
