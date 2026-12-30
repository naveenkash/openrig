#include "dsp/TwoVolumes.h"

#include <algorithm>
#include <cmath>

namespace openrig::dsp {
namespace {

constexpr int nodes = 7; // each side's tube end of its capacitor, top of its pot and wiper; then the grid
constexpr int gridNode = 6, ground = -1;

struct Capacitor
{
    int from, to;
    double siemens; // what it looks like for one sample: 2 C over the sample's time
};

using Matrix = std::array<std::array<double, nodes>, nodes>;

void join(Matrix& m, int a, int b, double siemens) noexcept
{
    const auto add = [&](int row, int column, double value) {
        if (row != ground && column != ground)
            m[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)] += value;
    };
    add(a, a, siemens);
    add(b, b, siemens);
    add(a, b, -siemens);
    add(b, a, -siemens);
}

// Gauss-Jordan with the largest pivot in each column. The matrix is a passive network's, so it has an inverse.
Matrix inverseOf(Matrix m) noexcept
{
    Matrix inverse{};
    for (std::size_t i = 0; i < nodes; ++i)
        inverse[i][i] = 1.0;
    for (std::size_t column = 0; column < nodes; ++column)
    {
        std::size_t pivot = column;
        for (std::size_t row = column + 1; row < nodes; ++row)
            if (std::abs(m[row][column]) > std::abs(m[pivot][column]))
                pivot = row;
        std::swap(m[column], m[pivot]);
        std::swap(inverse[column], inverse[pivot]);
        const double scale = 1.0 / m[column][column];
        for (std::size_t k = 0; k < nodes; ++k)
        {
            m[column][k] *= scale;
            inverse[column][k] *= scale;
        }
        for (std::size_t row = 0; row < nodes; ++row)
        {
            const double times = m[row][column];
            if (row == column || times == 0.0)
                continue;
            for (std::size_t k = 0; k < nodes; ++k)
            {
                m[row][k] -= times * m[column][k];
                inverse[row][k] -= times * inverse[column][k];
            }
        }
    }
    return inverse;
}

} // namespace

void TwoVolumes::set(const TwoVolumesParts& parts, double first, double second, double sampleRate) noexcept
{
    constexpr double least = 1.0e-3; // ohms: a pot at its end stop is shut, to a player's ears
    Matrix m{};
    std::array<Capacitor, maxCapacitors> found{};
    int count = 0;
    const auto capacitor = [&](int from, int to, double farads) {
        if (farads <= 0.0)
            return;
        const double siemens = 2.0 * farads * sampleRate;
        found[static_cast<std::size_t>(count++)] = {from, to, siemens};
        join(m, from, to, siemens);
    };
    const double under[2] = {std::clamp(first, 0.0, 1.0), std::clamp(second, 0.0, 1.0)};
    std::array<double, 2> sourceSiemens{};
    for (int s = 0; s < 2; ++s)
    {
        const auto& side = parts.side[static_cast<std::size_t>(s)];
        const int tube = 3 * s, top = 3 * s + 1, wiper = 3 * s + 2;
        sourceSiemens[static_cast<std::size_t>(s)] = 1.0 / std::max(side.sourceOhms, least);
        join(m, tube, ground, sourceSiemens[static_cast<std::size_t>(s)]);
        capacitor(tube, top, side.feedFarads);
        join(m, top, wiper, 1.0 / std::max(parts.potOhms * (1.0 - under[s]), least));
        join(m, wiper, ground, 1.0 / std::max(parts.potOhms * under[s], least));
        capacitor(top, wiper, side.brightFarads);
        join(m, wiper, gridNode, 1.0 / parts.mixerOhms);
        capacitor(wiper, gridNode, side.mixerFarads);
    }
    capacitor(gridNode, ground, parts.gridFarads);
    const Matrix inverse = inverseOf(m);

    // A node's voltage for a current pushed into another: the inverse's entry. A capacitor's remembered current
    // goes into the node it leaves from and out of the one it goes to; a tube's voltage arrives as a current
    // through its own resistance.
    const auto voltage = [&](int node, int pushedInto) {
        return node == ground || pushedInto == ground
                   ? 0.0
                   : inverse[static_cast<std::size_t>(node)][static_cast<std::size_t>(pushedInto)];
    };
    const auto fromCapacitor = [&](int node, const Capacitor& c) {
        return voltage(node, c.from) - voltage(node, c.to);
    };
    for (int c = 0; c < count; ++c)
    {
        const auto k = static_cast<std::size_t>(c);
        const Capacitor& own = found[k];
        for (int j = 0; j < count; ++j)
            fromHeld[k][static_cast<std::size_t>(j)] =
                2.0 * own.siemens *
                (fromCapacitor(own.from, found[static_cast<std::size_t>(j)]) -
                 fromCapacitor(own.to, found[static_cast<std::size_t>(j)]));
        for (int s = 0; s < 2; ++s)
            fromInput[k][static_cast<std::size_t>(s)] = 2.0 * own.siemens * sourceSiemens[static_cast<std::size_t>(s)] *
                                                        (voltage(own.from, 3 * s) - voltage(own.to, 3 * s));
        gridFromHeld[k] = fromCapacitor(gridNode, own);
    }
    for (int s = 0; s < 2; ++s)
        gridFromInput[static_cast<std::size_t>(s)] =
            sourceSiemens[static_cast<std::size_t>(s)] * voltage(gridNode, 3 * s);
    capacitors = count;
}

} // namespace openrig::dsp
