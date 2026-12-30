#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>

namespace openrig::dsp {

// The classic passive bass/mid/treble network found in many guitar amps:
//
//   in -C1- T            T -(1-t)R1- out -(t)R1- B     (treble pot)
//   in -R4- N            B -(l)R2- M                   (bass pot)
//   N -C2- B, N -C3- M   M -(m)R3- ground              (mid pot)
//
// In the British wiring C3 goes to the mid pot's wiper instead, and the whole
// pot stays in the circuit: M -(1-m)R3- W -(m)R3- ground, N -C3- W.
//
// One British combo has the bass pot's far end at ground and its wiper on M: B -(l)R2- M, with the
// rest of the pot, (1-l)R2, beside R3 from M to ground.
//
// Three capacitors make it exactly third order. Its transfer function is
// found from the circuit itself: nodal analysis at six values of s, then a
// linear solve for the six coefficients. It is then discretised with the
// bilinear transform, so the knobs interact the way the circuit's do.
class ToneStack
{
public:
    struct Components
    {
        double R1, R2, R3, R4; // treble pot, bass pot, mid pot, slope resistor
        double C1, C2, C3;     // treble cap, bass cap, mid cap
        bool midAtWiper = false;
        // What feeds it and what hangs on its output, where those are known: the plate before it and
        // the volume pot after. Zero for a perfect source and for no load.
        double sourceOhms = 0.0, loadOhms = 0.0;
        // The bass pot's far end is at ground and its wiper on M: what is left of it lies across the mid resistor.
        bool bassFootGrounded = false;
    };

    // Output voltage for 1 V in at complex frequency s, pots at l (bass), m (mid),
    // t (treble) in [0, 1].
    template <typename S> static S solve(const Components& c, double l, double m, double t, S s) noexcept
    {
        // A pot never reaches zero ohms, and the bass pot mustn't here: with
        // it shorted the network is only second order, the third-order fit
        // in analog() has a pole and a zero that cancel, and that pole can
        // land outside the unit circle (the amp then went silent with Bass
        // at 0). 100 ohms of a megohm pot moves the response by 0.5 dB at
        // most, at the very bottom of the knob.
        const double rl = std::max(l * c.R2, minBassOhms), rm = std::max(m * c.R3, 1.0);
        // The part of the mid pot between M and the wiper.
        const double rw = c.midAtWiper ? std::max((1.0 - m) * c.R3, 1.0) : 1.0;
        const S y1 = s * c.C1, y2 = s * c.C2, y3 = s * c.C3;
        const double left = c.bassFootGrounded ? 1.0 / std::max((1.0 - l) * c.R2, 1.0) : 0.0;
        const double g4 = 1.0 / c.R4, gl = 1.0 / rl, gm = 1.0 / rm + left, gw = 1.0 / rw;
        const double above = 1.0 / std::max((1.0 - t) * c.R1, 1.0), below = 1.0 / std::max(t * c.R1, 1.0);
        const double gs = 1.0 / std::max(c.sourceOhms, 1.0e-3), load = c.loadOhms > 0.0 ? 1.0 / c.loadOhms : 0.0;
        // Unknowns: the input behind its source resistance, T, N, B, M, W and the treble pot's wiper.
        // The last column is the input's contribution.
        std::array<std::array<S, 8>, 7> a{{
            {gs + y1 + g4, -y1, S(-g4), S(0), S(0), S(0), S(0), S(gs)},
            {-y1, y1 + above, S(0), S(0), S(0), S(0), S(-above), S(0)},
            {S(-g4), S(0), g4 + y2 + y3, -y2, S(0), -y3, S(0), S(0)},
            {S(0), S(0), -y2, below + y2 + gl, S(-gl), S(0), S(-below), S(0)},
            {S(0), S(0), S(0), S(-gl), S(gl + gw), S(-gw), S(0), S(0)},
            {S(0), S(0), -y3, S(0), S(-gw), y3 + gw + gm, S(0), S(0)},
            {S(0), S(-above), S(0), S(-below), S(0), S(0), S(above + below + load), S(0)},
        }};
        gaussJordan(a);
        return a[6][7] / a[6][6];
    }

    static constexpr double minBassOhms = 100.0;

    // Analog coefficients b[0..3], a[0..3] (ascending powers of s, a[0] = 1)
    // in units where s is normalised to sNorm rad/s.
    static constexpr double sNorm = 2.0 * std::numbers::pi * 1000.0;

    static void analog(const Components& c, double l, double m, double t, std::array<double, 4>& b,
                       std::array<double, 4>& a) noexcept
    {
        // H(s) = (b1 s + b2 s^2 + b3 s^3) / (1 + a1 s + a2 s^2 + a3 s^3); b0 = 0
        // because the series caps block DC. For each sample point:
        //   b1 s + b2 s^2 + b3 s^3 - H a1 s - H a2 s^2 - H a3 s^3 = H
        constexpr std::array<double, 6> points{0.02, 0.1, 0.4, 1.5, 5.0, 20.0};
        std::array<std::array<double, 7>, 6> sys{};
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const double s = points[i];
            const double h = solve<double>(c, l, m, t, s * sNorm);
            const double s2 = s * s, s3 = s2 * s;
            sys[i] = {s, s2, s3, -h * s, -h * s2, -h * s3, h};
        }
        gaussJordan(sys);
        b = {0.0, sys[0][6] / sys[0][0], sys[1][6] / sys[1][1], sys[2][6] / sys[2][2]};
        a = {1.0, sys[3][6] / sys[3][3], sys[4][6] / sys[4][4], sys[5][6] / sys[5][5]};
    }

    static std::complex<double> analogResponse(const Components& c, double l, double m, double t, double freq) noexcept
    {
        std::array<double, 4> b{}, a{};
        analog(c, l, m, t, b, a);
        const std::complex<double> s(0.0, 2.0 * std::numbers::pi * freq / sNorm);
        return (((b[3] * s + b[2]) * s + b[1]) * s + b[0]) / (((a[3] * s + a[2]) * s + a[1]) * s + a[0]);
    }

    void set(const Components& c, double sampleRate, double l, double m, double t) noexcept
    {
        std::array<double, 4> b{}, a{};
        analog(c, std::clamp(l, 0.0, 1.0), std::clamp(m, 0.0, 1.0), std::clamp(t, 0.0, 1.0), b, a);
        // Bilinear transform: s = K (1 - q) / (1 + q), q = z^-1, with K in
        // normalised units. Multiply through by (1 + q)^3:
        //   sum_k coef_k K^k (1 - q)^k (1 + q)^(3 - k)
        const double K = 2.0 * sampleRate / sNorm;
        std::array<double, 4> nb{}, na{};
        double kPow = 1.0;
        for (std::size_t k = 0; k < 4; ++k)
        {
            const auto poly = binomialProduct(static_cast<int>(k), 3 - static_cast<int>(k));
            for (std::size_t i = 0; i < 4; ++i)
            {
                nb[i] += b[k] * kPow * poly[i];
                na[i] += a[k] * kPow * poly[i];
            }
            kPow *= K;
        }
        std::array<double, 4> newB{}, newA{};
        for (std::size_t i = 0; i < 4; ++i)
        {
            newB[i] = nb[i] / na[0];
            newA[i] = na[i] / na[0];
        }
        // Never run a filter that would blow up: keep the last good one.
        if (!stable(newA))
            return;
        bz = newB;
        az = newA;
    }

    // Whether 1 + a1 q + a2 q^2 + a3 q^3 has all its poles inside the unit
    // circle (the Jury test for a cubic).
    static bool stable(const std::array<double, 4>& a) noexcept
    {
        const double a1 = a[1], a2 = a[2], a3 = a[3];
        return std::isfinite(a1) && std::isfinite(a2) && std::isfinite(a3) && std::abs(a3) < 1.0 &&
               1.0 + a1 + a2 + a3 > 0.0 && 1.0 - a1 + a2 - a3 > 0.0 && 1.0 - a3 * a3 > std::abs(a2 - a1 * a3);
    }

    void reset() noexcept { s1 = s2 = s3 = 0.0; }

    float process(float in) noexcept
    {
        const double x = in;
        const double y = bz[0] * x + s1;
        s1 = bz[1] * x - az[1] * y + s2;
        s2 = bz[2] * x - az[2] * y + s3;
        s3 = bz[3] * x - az[3] * y;
        return static_cast<float>(y);
    }

    double magnitudeAt(double freq, double sampleRate) const noexcept
    {
        const double w = 2.0 * std::numbers::pi * freq / sampleRate;
        const std::complex<double> q = std::polar(1.0, -w);
        const auto num = ((bz[3] * q + bz[2]) * q + bz[1]) * q + bz[0];
        const auto den = ((az[3] * q + az[2]) * q + az[1]) * q + az[0];
        return std::abs(num / den);
    }

private:
    // Gauss-Jordan elimination with partial pivoting on an augmented matrix;
    // afterwards row i holds x_i * a[i][i] in its last column.
    template <typename T, std::size_t N, std::size_t M>
    static void gaussJordan(std::array<std::array<T, M>, N>& a) noexcept
    {
        for (std::size_t col = 0; col < N; ++col)
        {
            std::size_t pivot = col;
            for (std::size_t r = col + 1; r < N; ++r)
                if (std::abs(a[r][col]) > std::abs(a[pivot][col]))
                    pivot = r;
            std::swap(a[col], a[pivot]);
            for (std::size_t r = 0; r < N; ++r)
            {
                if (r == col || a[col][col] == T(0))
                    continue;
                const T f = a[r][col] / a[col][col];
                for (std::size_t k = col; k < M; ++k)
                    a[r][k] -= f * a[col][k];
            }
        }
    }

    // Coefficients of (1 - q)^minus (1 + q)^plus in ascending powers of q.
    static std::array<double, 4> binomialProduct(int minus, int plus) noexcept
    {
        std::array<double, 4> poly{1.0, 0.0, 0.0, 0.0};
        int degree = 0;
        auto multiply = [&](double sign) {
            for (int i = degree + 1; i > 0; --i)
                poly[static_cast<std::size_t>(i)] += sign * poly[static_cast<std::size_t>(i - 1)];
            ++degree;
        };
        for (int i = 0; i < minus; ++i)
            multiply(-1.0);
        for (int i = 0; i < plus; ++i)
            multiply(1.0);
        return poly;
    }

    std::array<double, 4> bz{1.0, 0.0, 0.0, 0.0}, az{1.0, 0.0, 0.0, 0.0};
    double s1 = 0.0, s2 = 0.0, s3 = 0.0;
};

} // namespace openrig::dsp
