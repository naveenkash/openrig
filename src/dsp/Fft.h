#pragma once

#include <cmath>
#include <complex>
#include <numbers>
#include <utility>
#include <vector>

namespace openrig::dsp {

// In-place iterative radix-2 FFT, for design-time work off the audio thread
// (cabinet IR synthesis). data.size() must be a power of two. The inverse
// transform includes the 1/N scale.
inline void fft(std::vector<std::complex<double>>& data, bool inverse = false)
{
    const std::size_t n = data.size();
    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        std::size_t bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap(data[i], data[j]);
    }
    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        const double angle = 2.0 * std::numbers::pi / static_cast<double>(len) * (inverse ? 1.0 : -1.0);
        const std::complex<double> step(std::cos(angle), std::sin(angle));
        for (std::size_t i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0, 0.0);
            for (std::size_t k = 0; k < len / 2; ++k)
            {
                const auto u = data[i + k];
                const auto v = data[i + k + len / 2] * w;
                data[i + k] = u + v;
                data[i + k + len / 2] = u - v;
                w *= step;
            }
        }
    }
    if (inverse)
        for (auto& x : data)
            x /= static_cast<double>(n);
}

// Minimum-phase spectrum with the given magnitude (bins 0..n/2 of an n-point
// FFT), by folding the real cepstrum. Returns the time-domain response.
inline std::vector<double> minimumPhaseImpulse(const std::vector<double>& magnitude, std::size_t n)
{
    std::vector<std::complex<double>> spec(n);
    for (std::size_t k = 0; k <= n / 2; ++k)
    {
        const double logMag = std::log(std::max(magnitude[k], 1.0e-9));
        spec[k] = logMag;
        if (k > 0 && k < n / 2)
            spec[n - k] = logMag;
    }
    fft(spec, true); // real cepstrum
    for (std::size_t i = 1; i < n / 2; ++i)
        spec[i] *= 2.0;
    for (std::size_t i = n / 2 + 1; i < n; ++i)
        spec[i] = 0.0;
    fft(spec, false);
    for (auto& x : spec)
        x = std::exp(x);
    fft(spec, true);
    std::vector<double> out(n);
    for (std::size_t i = 0; i < n; ++i)
        out[i] = spec[i].real();
    return out;
}

} // namespace openrig::dsp
