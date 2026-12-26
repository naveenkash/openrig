#include "engine/Scope.h"

#include "dsp/Fft.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <complex>
#include <numbers>

namespace openrig::engine {

namespace {
constexpr double searchSeconds = 0.035;   // a period of a five-string bass's low B fits
constexpr double spectrumSeconds = 0.15;  // low notes a semitone apart are told apart
constexpr double idleSeconds = 0.3;       // no audio for this long: not running
constexpr float quietest = 0.001f;        // -60 dB: below this there is no wave to line up
constexpr std::size_t maxRawPoints = 512; // more samples than this are drawn as columns

float peakOf(const std::vector<float>& x) noexcept
{
    float peak = 0.0f;
    for (const float v : x)
        peak = std::max(peak, std::abs(v));
    return peak;
}

// Where the wave rises through zero, and how tall the crest after it is.
struct RisingEdge
{
    double at; // between samples
    float crest;
};

// Those among the first `span` samples.
std::vector<RisingEdge> risingEdges(const std::vector<float>& x, std::size_t span)
{
    std::vector<RisingEdge> edges;
    bool inCrest = false;
    for (std::size_t i = 1; i < x.size(); ++i)
    {
        if (x[i - 1] <= 0.0f && x[i] > 0.0f)
        {
            if (i > span)
                break;
            edges.push_back({static_cast<double>(i) - static_cast<double>(x[i] / (x[i] - x[i - 1])), 0.0f});
            inCrest = true;
        }
        else if (x[i] <= 0.0f)
            inCrest = false;
        if (inCrest)
            edges.back().crest = std::max(edges.back().crest, x[i]);
    }
    return edges;
}

// How alike two shapes are, whatever their levels: 1 is the same shape, -1 upside down.
template <typename SampleOf> float likeness(const std::vector<float>& shape, SampleOf sampleOf)
{
    float both = 0.0f, a = 0.0f, b = 0.0f;
    for (std::size_t i = 0; i < shape.size(); ++i)
    {
        const float v = sampleOf(i);
        both += shape[i] * v;
        a += shape[i] * shape[i];
        b += v * v;
    }
    return a > 0.0f && b > 0.0f ? both / std::sqrt(a * b) : 0.0f;
}

// One value a sample, or each column's lowest and highest in the order they come.
std::vector<float> pointsOf(const float* x, std::size_t n)
{
    if (n <= maxRawPoints)
        return {x, x + n};
    constexpr std::size_t columns = maxRawPoints / 2;
    std::vector<float> points;
    points.reserve(maxRawPoints);
    for (std::size_t c = 0; c < columns; ++c)
    {
        const auto [low, high] = std::minmax_element(x + c * n / columns, x + (c + 1) * n / columns);
        points.push_back(*std::min(low, high));
        points.push_back(*std::max(low, high));
    }
    return points;
}
} // namespace

void Scope::prepare(double sampleRate) noexcept
{
    rate.store(sampleRate, std::memory_order_relaxed);
    validFrom.store(written.load(std::memory_order_relaxed), std::memory_order_relaxed);
}

void Scope::setWatched(bool watched)
{
    if (watched == isWatched())
        return;
    if (watched)
    {
        for (auto& ring : rings)
            ring.resize(capacity); // the first time; from then on it stays
        validFrom.store(written.load(std::memory_order_acquire), std::memory_order_relaxed);
        justOpened = true;
        lastShape.clear();
    }
    watching.store(watched, std::memory_order_release);
}

void Scope::write(Channel first, const float* left, const float* right) noexcept
{
    const auto start = written.load(std::memory_order_relaxed);
    auto& l = rings[first];
    auto& r = rings[first + 1];
    for (int i = 0; i < blockSamples; ++i)
    {
        const auto at = static_cast<std::size_t>(start + static_cast<std::uint64_t>(i)) & (capacity - 1);
        l[at] = left[i];
        r[at] = right != nullptr ? right[i] : left[i];
    }
}

void Scope::pushInput(const float* left, const float* right, int numSamples) noexcept
{
    blockSamples = watching.load(std::memory_order_acquire) ? numSamples : 0;
    if (blockSamples == 0)
        return;
    claimed.store(written.load(std::memory_order_relaxed) + static_cast<std::uint64_t>(numSamples),
                  std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    write(InL, left, right);
}

void Scope::pushOutput(const float* left, const float* right, int numSamples) noexcept
{
    if (blockSamples != numSamples || blockSamples == 0)
        return; // opened in the middle of this block
    write(OutL, left, right);
    written.store(written.load(std::memory_order_relaxed) + static_cast<std::uint64_t>(numSamples),
                  std::memory_order_release);
}

bool Scope::isRunning(double now) noexcept
{
    if (const auto end = written.load(std::memory_order_acquire); end != lastSeen || justOpened)
    {
        justOpened = false;
        lastSeen = end;
        lastArrival = now;
    }
    return now - lastArrival < idleSeconds;
}

bool Scope::read(Channel channel, std::uint64_t end, std::size_t numSamples, std::vector<float>& to) const
{
    const auto& ring = rings[channel];
    if (ring.empty() || numSamples > capacity ||
        end < validFrom.load(std::memory_order_relaxed) + static_cast<std::uint64_t>(numSamples))
        return false;
    const auto start = end - static_cast<std::uint64_t>(numSamples);
    to.resize(numSamples);
    for (std::size_t i = 0; i < numSamples; ++i)
    {
        const float v = ring[static_cast<std::size_t>(start + i) & (capacity - 1)];
        to[i] = std::isfinite(v) ? v : 0.0f;
    }
    std::atomic_thread_fence(std::memory_order_acquire);
    return claimed.load(std::memory_order_relaxed) - start <= capacity;
}

bool Scope::readLouder(Channel left, bool& right, std::uint64_t end, std::size_t numSamples,
                       std::vector<float>& to) const
{
    const auto side = [&](bool r) { return static_cast<Channel>(left + (r ? 1 : 0)); };
    std::vector<float> other;
    if (!read(side(right), end, numSamples, to) || !read(side(!right), end, numSamples, other))
        return false;
    if (peakOf(other) > 2.0f * peakOf(to))
    {
        right = !right;
        to.swap(other);
    }
    return true;
}

// The place to start drawing from: a rise into one of the taller crests, and
// of those the one that looks most like the last picture. The tallest alone
// jumps between a chord's crests, which are nearly level.
double Scope::steadyEdge(const std::vector<float>& x, std::size_t span, std::size_t shown)
{
    const auto edges = peakOf(x) > quietest ? risingEdges(x, span) : std::vector<RisingEdge>{};
    if (edges.empty())
    {
        lastShape.clear();
        return static_cast<double>(span);
    }
    const auto taller = [](const RisingEdge& a, const RisingEdge& b) { return a.crest < b.crest; };
    auto best = *std::max_element(edges.begin(), edges.end(), taller);
    const auto from = [&](const RisingEdge& e) {
        return [&x, shown, first = static_cast<std::size_t>(e.at)](std::size_t i) {
            return x[first + i * shown / shapePoints];
        };
    };
    if (!lastShape.empty())
    {
        const float tallEnough = 0.5f * best.crest;
        float most = -2.0f;
        for (const auto& e : edges)
            if (e.crest >= tallEnough)
                if (const float alike = likeness(lastShape, from(e)); alike > most)
                {
                    most = alike;
                    best = e;
                }
    }
    lastShape.resize(shapePoints);
    for (std::size_t i = 0; i < shapePoints; ++i)
        lastShape[i] = from(best)(i);
    return best.at;
}

Scope::Wave Scope::wave(double milliseconds, int latencySamples)
{
    const double sampleRate = rate.load(std::memory_order_relaxed);
    const auto shown = static_cast<std::size_t>(milliseconds * 0.001 * sampleRate);
    const auto search = static_cast<std::size_t>(searchSeconds * sampleRate);
    const auto total = shown + search + 1;
    const auto behind = static_cast<std::uint64_t>(std::max(0, latencySamples));
    const auto end = written.load(std::memory_order_acquire);
    std::vector<float> in, out;
    if (shown == 0 || end < behind || !readLouder(OutL, outputRight, end, total, out) ||
        !readLouder(InL, inputRight, end - behind, total, in))
        return {};

    // Line up on what is played; on the output if that is all there is (a loop, a tail).
    const auto& steady = peakOf(in) > quietest ? in : out;
    const double edge = steadyEdge(steady, search, shown);
    const auto first = static_cast<std::size_t>(edge);

    Wave w;
    w.in = pointsOf(in.data() + first, shown);
    w.out = pointsOf(out.data() + first, shown);
    w.shift =
        static_cast<float>((edge - std::floor(edge)) * static_cast<double>(w.in.size()) / static_cast<double>(shown));
    return w;
}

Scope::Spectrum Scope::spectrum()
{
    const auto size = std::bit_ceil(static_cast<std::size_t>(rate.load(std::memory_order_relaxed) * spectrumSeconds));
    const auto end = written.load(std::memory_order_acquire);
    Spectrum s{spectrumOf(InL, end, size), spectrumOf(OutL, end, size)};
    return s.in.empty() || s.out.empty() ? Spectrum{} : s;
}

std::vector<float> Scope::spectrumOf(Channel left, std::uint64_t end, std::size_t size) const
{
    std::vector<float> l, r;
    if (!read(left, end, size, l) || !read(static_cast<Channel>(left + 1), end, size, r))
        return {};
    // Both sides in one transform, as its real and imaginary parts; the
    // powers at k and -k together are twice those of the two sides.
    std::vector<std::complex<double>> bins(size);
    const double n = static_cast<double>(size);
    for (std::size_t i = 0; i < size; ++i)
    {
        const double window = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(i) / n);
        bins[i] = std::complex<double>(l[i], r[i]) * window;
    }
    dsp::fft(bins);
    // A sine of level A gives a peak of A n / 4 through this window.
    const double scale = 16.0 / (n * n) / 4.0;
    const auto decibels = [&](std::size_t k) {
        const double power = (std::norm(bins[k]) + std::norm(bins[size - k])) * scale;
        return std::max(static_cast<double>(floorDb), 10.0 * std::log10(power + 1.0e-20));
    };

    const double binHz = rate.load(std::memory_order_relaxed) / n;
    const double step = std::pow(highestHz / lowestHz, 1.0 / (spectrumPoints - 1));
    std::vector<float> points;
    points.reserve(spectrumPoints);
    double hz = lowestHz;
    for (int p = 0; p < spectrumPoints; ++p, hz *= step)
    {
        const double at = hz / binHz;
        const auto from = static_cast<std::size_t>(std::ceil(at / std::sqrt(step)));
        const auto to = std::min(size / 2, static_cast<std::size_t>(at * std::sqrt(step)) + 1);
        double db = floorDb;
        if (from + 1 < to) // several bins to a point: the tallest
            for (auto k = from; k < to; ++k)
                db = std::max(db, decibels(k));
        else if (at + 1.0 < n / 2.0) // several points to a bin: between the two nearest
        {
            const auto k = static_cast<std::size_t>(at);
            db = std::lerp(decibels(k), decibels(k + 1), at - std::floor(at));
        }
        points.push_back(static_cast<float>(db));
    }
    return points;
}

} // namespace openrig::engine
