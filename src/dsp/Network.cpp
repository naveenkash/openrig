#include "dsp/Network.h"

#include <algorithm>
#include <cmath>

namespace openrig::dsp {
namespace {

constexpr double least = 1.0e-3; // ohms: a pot at its end stop is shut, to a player's ears

} // namespace

void Network::start(int nodeCount, double sampleRate) noexcept
{
    wired = {};
    sources = {};
    nodes = nodeCount;
    count = 0;
    rate = sampleRate;
}

void Network::join(int a, int b, double siemens) noexcept
{
    const auto add = [&](int row, int column, double value) {
        if (row != ground && column != ground)
            wired[static_cast<std::size_t>(row)][static_cast<std::size_t>(column)] += value;
    };
    add(a, a, siemens);
    add(b, b, siemens);
    add(a, b, -siemens);
    add(b, a, -siemens);
}

void Network::resistor(int a, int b, double ohms) noexcept { join(a, b, 1.0 / std::max(ohms, least)); }

void Network::capacitor(int a, int b, double farads) noexcept
{
    if (farads <= 0.0)
        return;
    const double siemens = 2.0 * farads * rate;
    found[static_cast<std::size_t>(count++)] = {a, b, siemens};
    join(a, b, siemens);
}

void Network::source(int which, int node, double ohms) noexcept
{
    const double siemens = 1.0 / std::max(ohms, least);
    sources[static_cast<std::size_t>(which)] = {node, siemens};
    join(node, ground, siemens);
}

void Network::listenAt(int out, int also, double share) noexcept
{
    // Gauss-Jordan with the largest pivot in each column. The matrix is a passive network's, so it has an
    // inverse.
    Matrix m = wired, inverse{};
    const auto n = static_cast<std::size_t>(nodes);
    for (std::size_t i = 0; i < n; ++i)
        inverse[i][i] = 1.0;
    for (std::size_t column = 0; column < n; ++column)
    {
        std::size_t pivot = column;
        for (std::size_t row = column + 1; row < n; ++row)
            if (std::abs(m[row][column]) > std::abs(m[pivot][column]))
                pivot = row;
        std::swap(m[column], m[pivot]);
        std::swap(inverse[column], inverse[pivot]);
        const double scale = 1.0 / m[column][column];
        for (std::size_t k = 0; k < n; ++k)
        {
            m[column][k] *= scale;
            inverse[column][k] *= scale;
        }
        for (std::size_t row = 0; row < n; ++row)
        {
            const double times = m[row][column];
            if (row == column || times == 0.0)
                continue;
            for (std::size_t k = 0; k < n; ++k)
            {
                m[row][k] -= times * m[column][k];
                inverse[row][k] -= times * inverse[column][k];
            }
        }
    }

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
        for (std::size_t s = 0; s < 2; ++s)
            fromInput[k][s] = 2.0 * own.siemens * sources[s].siemens *
                              (voltage(own.from, sources[s].node) - voltage(own.to, sources[s].node));
        outFromHeld[k] = fromCapacitor(out, own) + share * fromCapacitor(also, own);
    }
    for (std::size_t s = 0; s < 2; ++s)
        outFromInput[s] = sources[s].siemens * (voltage(out, sources[s].node) + share * voltage(also, sources[s].node));
    capacitors = count;
}

} // namespace openrig::dsp
