#include "dsp/PitchDetector.h"

#include "dsp/Fft.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace openrig::dsp {

void PitchDetector::prepare(double sampleRate, int windowSize, double minHz, double maxHz)
{
    rate = sampleRate;
    size = std::max(64, windowSize);
    std::size_t n = 1;
    while (n < static_cast<std::size_t>(2 * size)) // zero-padded: a linear, not circular, autocorrelation
        n <<= 1;
    spectrum.assign(n, {});
    // At least two periods must fit in the window for the NSDF to be reliable.
    maxLag = std::min(size / 2, static_cast<int>(std::ceil(sampleRate / minHz)));
    minLag = std::max(2, static_cast<int>(std::floor(sampleRate / maxHz)));
    nsdf.assign(static_cast<std::size_t>(maxLag + 2), 0.0);
}

PitchDetector::Result PitchDetector::analyse(const float* samples)
{
    Result result;
    if (size == 0)
        return result;

    double mean = 0.0;
    for (int i = 0; i < size; ++i)
        mean += samples[i];
    mean /= size;

    std::fill(spectrum.begin(), spectrum.end(), std::complex<double>());
    double energy = 0.0;
    for (int i = 0; i < size; ++i)
    {
        const double x = samples[i] - mean;
        spectrum[static_cast<std::size_t>(i)] = x;
        energy += x * x;
    }
    result.rms = std::sqrt(energy / size);
    if (result.rms < 1.0e-5) // below -100 dBFS: nothing to tune
        return result;

    // Autocorrelation r(tau) as the inverse FFT of the power spectrum.
    fft(spectrum);
    for (auto& v : spectrum)
        v = std::norm(v);
    fft(spectrum, true);

    // m(tau) = sum of x[j]^2 + x[j+tau]^2 over the overlap, updated
    // incrementally; NSDF = 2 r / m, in -1..1, 1 at a perfect period.
    double m = 2.0 * energy;
    auto sample = [&](int i) { return samples[i] - mean; };
    for (int tau = 0; tau <= maxLag + 1 && tau < size; ++tau)
    {
        if (tau > 0)
        {
            const double a = sample(tau - 1), b = sample(size - tau);
            m -= a * a + b * b;
        }
        nsdf[static_cast<std::size_t>(tau)] =
            m > 1.0e-12 ? 2.0 * spectrum[static_cast<std::size_t>(tau)].real() / m : 0.0;
    }

    // Key maxima: the highest point of each positive lobe after the first
    // zero crossing.
    std::array<int, 64> peaks{};
    int numPeaks = 0;
    int tau = 1;
    while (tau < maxLag && nsdf[static_cast<std::size_t>(tau)] > 0.0)
        ++tau; // skip the lobe around lag 0
    while (tau < maxLag && numPeaks < static_cast<int>(peaks.size()))
    {
        while (tau < maxLag && nsdf[static_cast<std::size_t>(tau)] <= 0.0)
            ++tau;
        int best = -1;
        while (tau < maxLag && nsdf[static_cast<std::size_t>(tau)] > 0.0)
        {
            if (best < 0 || nsdf[static_cast<std::size_t>(tau)] > nsdf[static_cast<std::size_t>(best)])
                best = tau;
            ++tau;
        }
        if (best >= minLag)
            peaks[static_cast<std::size_t>(numPeaks++)] = best;
    }
    if (numPeaks == 0)
        return result;

    double highest = 0.0;
    for (int i = 0; i < numPeaks; ++i)
        highest = std::max(highest, nsdf[static_cast<std::size_t>(peaks[static_cast<std::size_t>(i)])]);
    // The first peak close to the highest is the fundamental; later ones are
    // its multiples (an octave or more down).
    constexpr double k = 0.9;
    int chosen = peaks[0];
    for (int i = 0; i < numPeaks; ++i)
        if (nsdf[static_cast<std::size_t>(peaks[static_cast<std::size_t>(i)])] >= k * highest)
        {
            chosen = peaks[static_cast<std::size_t>(i)];
            break;
        }

    const double a = nsdf[static_cast<std::size_t>(chosen - 1)];
    const double b = nsdf[static_cast<std::size_t>(chosen)];
    const double c = nsdf[static_cast<std::size_t>(chosen + 1)];
    const double denom = a - 2.0 * b + c;
    const double delta = std::abs(denom) > 1.0e-12 ? 0.5 * (a - c) / denom : 0.0;
    const double period = chosen + std::clamp(delta, -0.5, 0.5);
    result.hz = rate / period;
    result.clarity = std::clamp(b - 0.25 * (a - c) * delta, 0.0, 1.0);
    return result;
}

void PitchTracker::reset() noexcept
{
    dropNote();
    humRms = 0.0;
    steadyFor = -1.0;
    underHumFor = 0.0;
}

void PitchTracker::dropNote() noexcept
{
    pitched = false;
    historyCount = historyNext = 0;
    candidateFrames = 0;
    silentFor = 0.0;
}

// Whether this frame is mains hum: mains-pitched, at a level that has not
// moved for humLearnSeconds. Keeps the hum's level for update() to gate on.
bool PitchTracker::hearsHum(const PitchDetector::Result& r, double dt) noexcept
{
    underHumFor = r.rms < humRms / humGoneRatio ? underHumFor + dt : 0.0;
    if (underHumFor >= humGoneSeconds)
        humRms = 0.0;
    const auto near = [&](double mainsHz) { return std::abs(r.hz / mainsHz - 1.0) < humBand; };
    if (r.clarity < minClarity || r.rms < minRms || !(near(50.0) || near(60.0)))
    {
        steadyFor = -1.0;
        return false;
    }
    const double low = std::min(steadyLow, r.rms), high = std::max(steadyHigh, r.rms);
    if (steadyFor < 0.0 || high > low * humSteadyRatio)
    {
        // The level moved, as a string's does: start counting again from here.
        steadyLow = steadyHigh = r.rms;
        steadyFor = 0.0;
        return false;
    }
    steadyLow = low;
    steadyHigh = high;
    steadyFor += dt;
    if (steadyFor < humLearnSeconds)
        return false;
    humRms = high;
    return true;
}

void PitchTracker::restart(double log2Hz) noexcept
{
    pitched = true;
    logHz = log2Hz;
    history[0] = log2Hz;
    historyCount = 1;
    historyNext = 1;
    candidateFrames = 0;
}

PitchTracker::Reading PitchTracker::update(const PitchDetector::Result& r, double dt) noexcept
{
    // Hum is dropped at once: the hold is for a string that has stopped.
    if (hearsHum(r, dt))
        dropNote();
    const bool valid = r.hz > 0.0 && r.clarity >= minClarity && r.rms >= std::max(minRms, humRms * humMargin);
    if (!valid)
    {
        silentFor += dt;
        if (silentFor > holdSeconds)
            dropNote();
        return {pitched, pitched ? std::exp2(logHz) : 0.0};
    }
    silentFor = 0.0;
    const double x = std::log2(r.hz);
    if (!pitched)
    {
        restart(x);
        return {true, r.hz};
    }

    // More than half a semitone away: a new note, once two frames agree.
    if (std::abs(x - logHz) > 0.5 / 12.0)
    {
        if (candidateFrames > 0 && std::abs(x - candidate) < 0.5 / 12.0)
            ++candidateFrames;
        else
        {
            candidate = x;
            candidateFrames = 1;
        }
        if (candidateFrames >= 2)
            restart(x);
        return {true, std::exp2(logHz)};
    }
    candidateFrames = 0;

    history[historyNext] = x;
    historyNext = (historyNext + 1) % 5;
    historyCount = std::min(historyCount + 1, 5);
    double sorted[5];
    std::copy(history, history + historyCount, sorted);
    std::sort(sorted, sorted + historyCount);
    const double median = sorted[historyCount / 2];
    // About 80 ms to settle: steady enough to read, quick enough to tune by.
    logHz += (median - logHz) * (1.0 - std::exp(-dt / 0.08));
    return {true, std::exp2(logHz)};
}

namespace {
constexpr const char* temperamentNames[temperamentCount] = {
    "Equal", "Pythagorean", "Just Major", "Meantone", "Kirnberger III", "Werckmeister III", "Young", "Kellner"};
// Cents from equal temperament, C to B, for a root of C.
constexpr double temperamentTables[temperamentCount][12] = {
    {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    {0, -9.8, 3.9, -5.9, 7.8, -2.0, 11.7, 2.0, -7.8, 5.9, -3.9, 9.8},
    {0, -29.3, 3.9, 15.6, -13.7, -2.0, -9.8, 2.0, -27.4, -15.6, 17.6, -11.7},
    {0, -24.0, -6.8, 10.3, -13.7, 3.4, -20.5, -3.4, -27.4, -10.3, 6.8, -17.1},
    {0, -9.8, -6.8, -5.9, -13.7, -2.0, -9.8, -3.4, -7.8, -10.3, -3.9, -11.7},
    {0, -9.8, -7.8, -5.9, -9.8, -2.0, -11.7, -3.9, -7.8, -11.7, -3.9, -7.8},
    {0, -5.9, -3.9, -2.0, -7.8, 2.0, -7.8, -2.0, -3.9, -5.9, 0.0, -9.8},
    {0, -9.8, -6.3, -3.9, -9.8, -2.0, -9.8, -3.3, -7.8, -8.2, -2.0, -9.8},
};
} // namespace

const char* temperamentName(int t) noexcept { return temperamentNames[std::clamp(t, 0, temperamentCount - 1)]; }

double temperamentOffset(int t, int root, int pitchClass) noexcept
{
    const auto& table = temperamentTables[std::clamp(t, 0, temperamentCount - 1)];
    const auto at = [&](int pc) { return table[static_cast<std::size_t>(((pc - root) % 12 + 12) % 12)]; };
    return at(pitchClass) - at(9); // A stays at the reference
}

TemperedReading temperedNoteFor(double hz, double referenceA4, int temperament, int root, int transpose)
{
    static constexpr const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    TemperedReading r;
    if (hz <= 0.0 || referenceA4 <= 0.0)
        return r;
    const double semis = 12.0 * std::log2(hz / referenceA4);
    const int nearest = 69 + static_cast<int>(std::lround(semis));
    double best = 1.0e9;
    // A tempered note can sit up to about 30 cents from its equal-tempered
    // place, so the neighbours are candidates too.
    for (int m = nearest - 1; m <= nearest + 1; ++m)
    {
        const double offset = temperamentOffset(temperament, root, ((m % 12) + 12) % 12);
        const double target = referenceA4 * std::exp2((m - 69 + offset / 100.0) / 12.0);
        const double cents = 1200.0 * std::log2(hz / target);
        if (std::abs(cents) < std::abs(best))
        {
            best = cents;
            r.concertMidi = m;
            r.targetHz = target;
        }
    }
    r.cents = best;
    r.midi = r.concertMidi - transpose;
    r.name = names[((r.midi % 12) + 12) % 12];
    r.octave = static_cast<int>(std::floor(r.midi / 12.0)) - 1;
    return r;
}

NoteReading noteFor(double hz, double referenceA4)
{
    static constexpr const char* names[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    NoteReading r;
    if (hz <= 0.0 || referenceA4 <= 0.0)
        return r;
    const double semis = 12.0 * std::log2(hz / referenceA4);
    r.midi = 69 + static_cast<int>(std::lround(semis));
    r.cents = (semis - (r.midi - 69)) * 100.0;
    r.name = names[((r.midi % 12) + 12) % 12];
    r.octave = static_cast<int>(std::floor(r.midi / 12.0)) - 1;
    return r;
}

} // namespace openrig::dsp
