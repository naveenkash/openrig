#pragma once

#include <cmath>
#include <numbers>

namespace openrig::dsp {

// Allocation-free biquad (RBJ audio EQ cookbook), transposed direct form II.
// Coefficients can be recomputed on the audio thread.
class Biquad
{
public:
    enum class Type { LowPass, HighPass, BandPass, Peak, LowShelf, HighShelf, Notch, AllPass };

    void setBypass() noexcept
    {
        b0 = 1.0f;
        b1 = b2 = a1 = a2 = 0.0f;
    }

    void set(Type type, double sampleRate, double freq, double q, double gainDb = 0.0) noexcept
    {
        freq = std::fmin(std::fmax(freq, 1.0), sampleRate * 0.49);
        q = std::fmax(q, 0.01);
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w0 = 2.0 * std::numbers::pi * freq / sampleRate;
        const double cw = std::cos(w0), sw = std::sin(w0);
        const double alpha = sw / (2.0 * q);
        double nb0 = 1, nb1 = 0, nb2 = 0, na0 = 1, na1 = 0, na2 = 0;
        switch (type)
        {
        case Type::LowPass:
            nb0 = (1 - cw) / 2;
            nb1 = 1 - cw;
            nb2 = nb0;
            na0 = 1 + alpha;
            na1 = -2 * cw;
            na2 = 1 - alpha;
            break;
        case Type::HighPass:
            nb0 = (1 + cw) / 2;
            nb1 = -(1 + cw);
            nb2 = nb0;
            na0 = 1 + alpha;
            na1 = -2 * cw;
            na2 = 1 - alpha;
            break;
        case Type::BandPass:
            nb0 = alpha;
            nb1 = 0;
            nb2 = -alpha;
            na0 = 1 + alpha;
            na1 = -2 * cw;
            na2 = 1 - alpha;
            break;
        case Type::Peak:
            nb0 = 1 + alpha * A;
            nb1 = -2 * cw;
            nb2 = 1 - alpha * A;
            na0 = 1 + alpha / A;
            na1 = -2 * cw;
            na2 = 1 - alpha / A;
            break;
        case Type::LowShelf:
        {
            const double s = 2 * std::sqrt(A) * alpha;
            nb0 = A * ((A + 1) - (A - 1) * cw + s);
            nb1 = 2 * A * ((A - 1) - (A + 1) * cw);
            nb2 = A * ((A + 1) - (A - 1) * cw - s);
            na0 = (A + 1) + (A - 1) * cw + s;
            na1 = -2 * ((A - 1) + (A + 1) * cw);
            na2 = (A + 1) + (A - 1) * cw - s;
            break;
        }
        case Type::HighShelf:
        {
            const double s = 2 * std::sqrt(A) * alpha;
            nb0 = A * ((A + 1) + (A - 1) * cw + s);
            nb1 = -2 * A * ((A - 1) + (A + 1) * cw);
            nb2 = A * ((A + 1) + (A - 1) * cw - s);
            na0 = (A + 1) - (A - 1) * cw + s;
            na1 = 2 * ((A - 1) - (A + 1) * cw);
            na2 = (A + 1) - (A - 1) * cw - s;
            break;
        }
        case Type::Notch:
            nb0 = 1;
            nb1 = -2 * cw;
            nb2 = 1;
            na0 = 1 + alpha;
            na1 = -2 * cw;
            na2 = 1 - alpha;
            break;
        case Type::AllPass:
            nb0 = 1 - alpha;
            nb1 = -2 * cw;
            nb2 = 1 + alpha;
            na0 = 1 + alpha;
            na1 = -2 * cw;
            na2 = 1 - alpha;
            break;
        }
        b0 = static_cast<float>(nb0 / na0);
        b1 = static_cast<float>(nb1 / na0);
        b2 = static_cast<float>(nb2 / na0);
        a1 = static_cast<float>(na1 / na0);
        a2 = static_cast<float>(na2 / na0);
    }

    // A first-order step up: unity at the bottom, rising from `zeroHz` to level off at `poleHz`.
    void setStep(double sampleRate, double zeroHz, double poleHz) noexcept
    {
        const auto warped = [&](double hz) {
            return std::tan(std::numbers::pi * std::fmin(hz, sampleRate * 0.49) / sampleRate);
        };
        const double kz = warped(zeroHz), kp = warped(poleHz);
        b0 = static_cast<float>(kp / kz * (kz + 1.0) / (kp + 1.0));
        b1 = static_cast<float>(kp / kz * (kz - 1.0) / (kp + 1.0));
        a1 = static_cast<float>((kp - 1.0) / (kp + 1.0));
        b2 = a2 = 0.0f;
    }

    void reset() noexcept { z1 = z2 = 0.0f; }

    // The same filter as another, keeping this one's own state.
    void copyCoefficients(const Biquad& other) noexcept
    {
        b0 = other.b0;
        b1 = other.b1;
        b2 = other.b2;
        a1 = other.a1;
        a2 = other.a2;
    }

    float process(float x) noexcept
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void process(float* data, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
            data[i] = process(data[i]);
    }

    // Magnitude response at a frequency, for tests and UI curves.
    double magnitudeAt(double freq, double sampleRate) const noexcept
    {
        const double w = 2.0 * std::numbers::pi * freq / sampleRate;
        const double cr = std::cos(w), ci = -std::sin(w);
        const double c2r = std::cos(2 * w), c2i = -std::sin(2 * w);
        const double nr = b0 + b1 * cr + b2 * c2r, ni = b1 * ci + b2 * c2i;
        const double dr = 1 + a1 * cr + a2 * c2r, di = a1 * ci + a2 * c2i;
        return std::sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
    }

private:
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;
};

} // namespace openrig::dsp
