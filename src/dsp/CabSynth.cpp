#include "dsp/CabSynth.h"

#include "dsp/Fft.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace openrig::dsp {

namespace {

// Deterministic on every platform (std distributions are not).
struct Rng
{
    explicit Rng(unsigned seed) : state(seed * 2654435761u + 1u) {}
    double next() noexcept // [0, 1)
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<double>(state) / 4294967296.0;
    }
    std::uint32_t state;
};

double bump(double freq, double centre, double octaves) noexcept
{
    const double x = std::log2(freq / centre) / octaves;
    return std::exp(-0.5 * x * x);
}

double highPass2Db(double f, double fc, double q) noexcept
{
    const double x = f / fc;
    const double mag = x * x / std::sqrt((1.0 - x * x) * (1.0 - x * x) + (x / q) * (x / q));
    return 20.0 * std::log10(std::max(mag, 1.0e-9));
}

double lowPassButterDb(double f, double fc, int order) noexcept
{
    return -10.0 * std::log10(1.0 + std::pow(f / fc, 2.0 * order));
}

struct Ripple
{
    double centre, octaves, db;
};

std::array<Ripple, 10> breakupRipples(const CabDesign& cab)
{
    Rng rng(cab.seed);
    std::array<Ripple, 10> r{};
    for (auto& x : r)
    {
        const double lo = std::log2(cab.breakupHz), hi = std::log2(cab.topHz * 1.8);
        x.centre = std::exp2(lo + (hi - lo) * rng.next());
        x.octaves = 0.06 + 0.14 * rng.next();
        x.db = cab.rippleDb * (rng.next() * 2.0 - 1.0) * (rng.next() < 0.35 ? 2.2 : 1.0); // a few deep notches
    }
    return r;
}

double micDb(const MicSetup& m, double f) noexcept
{
    const double proximity = std::pow(1.0 - std::clamp(m.distance, 0.0, 1.0), 2.0);
    switch (m.mic)
    {
    case Mic::Dynamic:
        return 4.0 * bump(f, 5000.0, 0.7) + lowPassButterDb(f, 13000.0, 2) + highPass2Db(f, 45.0, 0.7) +
               5.0 * proximity * (1.0 - std::tanh(f / 220.0));
    case Mic::Condenser:
        return 1.5 * (1.0 + std::tanh(std::log2(f / 9000.0) * 2.0)) * 0.5 + lowPassButterDb(f, 20000.0, 2) +
               3.0 * proximity * (1.0 - std::tanh(f / 200.0));
    case Mic::Ribbon:
    {
        const double tilt = f > 1500.0 ? -2.6 * std::log2(f / 1500.0) : 0.0;
        return std::max(tilt, -16.0) + 1.5 * bump(f, 110.0, 1.0) + 6.0 * proximity * (1.0 - std::tanh(f / 180.0));
    }
    case Mic::DynamicBroad:
        return 3.0 * bump(f, 4200.0, 0.9) + 1.0 * bump(f, 150.0, 1.2) + lowPassButterDb(f, 15000.0, 2) +
               highPass2Db(f, 35.0, 0.7) + 4.0 * proximity * (1.0 - std::tanh(f / 200.0));
    case Mic::SmallCondenser:
        return 3.0 * (1.0 + std::tanh(std::log2(f / 7000.0) * 1.5)) * 0.5 + lowPassButterDb(f, 21000.0, 2) +
               highPass2Db(f, 60.0, 0.7) + 1.5 * proximity * (1.0 - std::tanh(f / 200.0));
    case Mic::VintageRibbon:
    {
        const double tilt = f > 1200.0 ? -3.4 * std::log2(f / 1200.0) : 0.0;
        return std::max(tilt, -20.0) + 2.0 * bump(f, 90.0, 1.0) + 6.5 * proximity * (1.0 - std::tanh(f / 170.0));
    }
    }
    return 0.0;
}

// Synthesis size: 16384 points at 48 kHz leaves room for the 90 ms IR and
// the delays, with no circular wrap.
constexpr std::size_t fftSize = 16384;

// The minimum-phase response with this magnitude, as an FFT of fftSize.
std::vector<std::complex<double>> responseSpectrum(const CabDesign& cab, const MicSetup& mic, double sampleRate,
                                                   double lowPassHz = 0.0)
{
    std::vector<double> magnitude(fftSize / 2 + 1);
    for (std::size_t k = 0; k <= fftSize / 2; ++k)
    {
        const double f = std::max(1.0, static_cast<double>(k) * sampleRate / static_cast<double>(fftSize));
        double db = cabMagnitudeDb(cab, mic, f);
        if (lowPassHz > 0.0)
            db += lowPassButterDb(f, lowPassHz, 1);
        magnitude[k] = std::pow(10.0, db / 20.0);
    }
    const auto h = minimumPhaseImpulse(magnitude, fftSize);
    std::vector<std::complex<double>> spectrum(fftSize);
    for (std::size_t i = 0; i < fftSize / 2; ++i) // the second half is ~0; dropping it avoids wrap
        spectrum[i] = h[i];
    fft(spectrum);
    return spectrum;
}

// Bin k's signed frequency index, for phase ramps.
double binIndex(std::size_t k) noexcept
{
    return k <= fftSize / 2 ? static_cast<double>(k) : static_cast<double>(k) - static_cast<double>(fftSize);
}

// total += gain * spectrum, delayed by a fractional number of samples.
void addDelayed(std::vector<std::complex<double>>& total, const std::vector<std::complex<double>>& spectrum,
                double gain, double delaySamples)
{
    const double w = -2.0 * std::numbers::pi * delaySamples / static_cast<double>(fftSize);
    for (std::size_t k = 0; k < fftSize; ++k)
        total[k] += gain * spectrum[k] * std::polar(1.0, w * binIndex(k));
}

} // namespace

double cabMagnitudeDb(const CabDesign& cab, const MicSetup& mic, double f)
{
    const double pos = std::clamp(mic.position, 0.0, 1.0);
    // Moving towards the cone's edge darkens the sound and softens the peak.
    const double top = cab.topHz * std::exp2(-1.3 * pos);
    const double presence = cab.presenceDb * (1.0 - 0.55 * pos);

    double db = highPass2Db(f, cab.resonanceHz, cab.resonanceQ);
    if (cab.openBack) // rear-wave cancellation thins the lows
        db += -10.0 * std::log10(1.0 + std::pow(1.6 * cab.resonanceHz / f, 2.0));
    db += cab.midDipDb * bump(f, cab.midDipHz, 0.6);
    db += presence * bump(f, cab.presenceHz, 0.55);
    for (const auto& r : breakupRipples(cab))
        db += r.db * bump(f, r.centre, r.octaves) * (f > cab.breakupHz * 0.7 ? 1.0 : 0.0);
    db += lowPassButterDb(f, top, 4) + lowPassButterDb(f, top * 2.2, 2);
    // Several cones sum with slight comb filtering in the highs.
    if (cab.cones > 1)
        db += -1.5 * bump(f, 3.0 * cab.topHz / std::sqrt(static_cast<double>(cab.cones)), 0.4);
    db -= 2.0 * pos * bump(f, 3000.0, 0.6);
    db += micDb(mic, f);
    if (mic.angled) // off-axis: the presence peak and the top fall away
        db += -2.5 * bump(f, 3500.0, 0.8) + lowPassButterDb(f, 9000.0, 1);
    return db;
}

const std::vector<std::string>& micNames()
{
    static const std::vector<std::string> names{"Dynamic",          "Condenser",        "Ribbon",
                                                "Broad Dynamic",    "Small Condenser",  "Vintage Ribbon"};
    return names;
}

const std::vector<SpeakerInfo>& speakers()
{
    // name, description, resonance scale, presence Hz/dB, breakup Hz, ripple dB, top Hz, mid dip dB, seed
    static const std::vector<SpeakerInfo> list{
        {"Cab Default", "The speakers the cabinet was designed around.", 1.0, 0, 0, 0, 0, 0, 0, 0},
        {"Warm 25", "A 25 W ceramic: mid-forward and soft on top, for classic rock.", 1.0, 1900, 5.0, 1500, 3.5, 4400,
         -0.5, 101},
        {"Heavy 30", "A 60 W ceramic with an aggressive upper-mid peak that cuts through.", 0.95, 2700, 6.5, 2200, 4.0,
         5200, -1.5, 103},
        {"Alnico 15", "A low-power alnico: chimey and bright, and it breaks up early.", 1.1, 3300, 4.0, 2600, 2.5,
         6400, -1.0, 107},
        {"American 12", "Scooped mids and a sparkling top, for clean tones.", 1.05, 3000, 3.0, 2800, 2.0, 6800, -3.0,
         109},
        {"Smooth 65", "A high-power ceramic: tight lows and a smooth top.", 0.9, 2200, 3.0, 2400, 1.5, 5000, -1.0, 113},
        {"Bass Neo", "A neodymium bass driver: deep, even and clear.", 0.85, 1800, 2.0, 2400, 1.5, 4200, 0.0, 127},
    };
    return list;
}

CabDesign withSpeaker(const CabDesign& cab, int speaker)
{
    const auto& list = speakers();
    if (speaker <= 0 || speaker >= static_cast<int>(list.size()))
        return cab;
    const auto& s = list[static_cast<std::size_t>(speaker)];
    // The speakers are described as 12-inch drivers; smaller cones reach higher.
    const double sizeScale = std::pow(12.0 / cab.coneInches, 0.25);
    CabDesign d = cab;
    d.resonanceHz = cab.resonanceHz * s.resonanceScale;
    d.presenceHz = s.presenceHz * sizeScale;
    d.presenceDb = s.presenceDb;
    d.breakupHz = s.breakupHz * sizeScale;
    d.rippleDb = s.rippleDb;
    d.topHz = s.topHz * sizeScale;
    d.midDipDb = cab.midDipDb + s.midDipDb;
    d.seed = cab.seed * 31u + s.seed;
    return d;
}

double coneRadiusInches(const CabDesign& cab) { return cab.coneInches * 0.45; }

std::vector<Point> coneCentres(const CabDesign& cab)
{
    const double s = cab.coneInches / 2.0 + 1.0; // half the spacing between cone centres
    switch (cab.cones)
    {
    case 1:
        return {{0.0, 0.0}};
    case 2:
        return {{-s, 0.0}, {s, 0.0}};
    case 4:
        return {{-s, s}, {s, s}, {-s, -s}, {s, -s}};
    default:
    {
        std::vector<Point> row;
        for (int i = 0; i < cab.cones; ++i)
            row.push_back({(i - (cab.cones - 1) / 2.0) * 2.0 * s, 0.0});
        return row;
    }
    }
}

double distanceMetres(double distance) noexcept { return 0.01 + 0.47 * std::clamp(distance, 0.0, 1.0); }

namespace {
struct Paths
{
    std::vector<double> lateral; // metres, mic to each cone centre across the baffle
    double depth = 0.0;          // metres from the baffle
    int own = 0;
};

Paths pathsFor(const CabDesign& cab, const MicPlacement& m)
{
    Paths p;
    const auto centres = coneCentres(cab);
    p.own = std::clamp(m.cone, 0, static_cast<int>(centres.size()) - 1);
    const double r = coneRadiusInches(cab);
    const auto& c = centres[static_cast<std::size_t>(p.own)];
    const double mx = c.x + std::clamp(m.x, -1.0, 1.0) * r, my = c.y + std::clamp(m.y, -1.0, 1.0) * r;
    for (const auto& q : centres)
        p.lateral.push_back(std::hypot(mx - q.x, my - q.y) * 0.0254);
    p.depth = distanceMetres(m.distance);
    return p;
}

double cardioid(double lateral, double depth) noexcept { return 0.5 + 0.5 * std::cos(std::atan2(lateral, depth)); }
} // namespace

std::vector<double> coneGains(const CabDesign& cab, const MicPlacement& m)
{
    const auto p = pathsFor(cab, m);
    const double d0 = std::hypot(p.lateral[static_cast<std::size_t>(p.own)], p.depth);
    const double c0 = cardioid(p.lateral[static_cast<std::size_t>(p.own)], p.depth);
    std::vector<double> gains;
    for (std::size_t j = 0; j < p.lateral.size(); ++j)
        gains.push_back(static_cast<int>(j) == p.own
                            ? 1.0
                            : d0 / std::hypot(p.lateral[j], p.depth) * cardioid(p.lateral[j], p.depth) / c0);
    return gains;
}

juce::AudioBuffer<float> synthesiseMic(const CabDesign& cab, const std::vector<int>& coneSpeakers, const MicPlacement& m,
                                       double sampleRate)
{
    constexpr double speedOfSound = 343.0;
    const int length = static_cast<int>(std::lround(0.09 * sampleRate));
    const auto paths = pathsFor(cab, m);
    const auto gains = coneGains(cab, m);
    const auto speakerOf = [&](std::size_t cone) {
        return cone < coneSpeakers.size() ? coneSpeakers[cone] : 0;
    };
    const auto own = static_cast<std::size_t>(paths.own);

    MicSetup setup;
    setup.mic = m.mic;
    setup.position = std::min(1.0, std::hypot(m.x, m.y));
    setup.distance = std::clamp(m.distance, 0.0, 1.0);
    setup.angled = m.angled;
    const auto ownSpectrum = responseSpectrum(withSpeaker(cab, speakerOf(own)), setup, sampleRate);

    std::vector<std::complex<double>> total(fftSize);
    const double d0 = std::hypot(paths.lateral[own], paths.depth);
    const double direct = d0 / speedOfSound * sampleRate;
    addDelayed(total, ownSpectrum, 1.0, direct);

    // The floor reflection: later and stronger relative to the direct
    // sound as the mic moves back, and dulled by the floor.
    {
        const double distance = setup.distance;
        const double bounce = direct + (0.0006 + 0.0022 * distance) * sampleRate;
        const double gain = 0.12 + 0.3 * distance;
        const double w = -2.0 * std::numbers::pi * bounce / static_cast<double>(fftSize);
        for (std::size_t k = 0; k < fftSize; ++k)
        {
            const double f = binIndex(k) * sampleRate / static_cast<double>(fftSize);
            const std::complex<double> floorLp = 1.0 / std::complex<double>(1.0, f / 2500.0);
            total[k] += gain * ownSpectrum[k] * floorLp * std::polar(1.0, w * binIndex(k));
        }
    }

    // Bleed from the other cones: each heard off its own axis (as the edge
    // of a cone sounds) and off the mic's axis, later by the extra path.
    for (std::size_t j = 0; j < gains.size(); ++j)
    {
        if (j == own || gains[j] < 1.0e-3)
            continue;
        const double dj = std::hypot(paths.lateral[j], paths.depth);
        const double offAxis = std::cos(std::atan2(paths.lateral[j], paths.depth));
        MicSetup edge = setup;
        edge.position = 1.0;
        const auto spectrum = responseSpectrum(withSpeaker(cab, speakerOf(j)), edge, sampleRate,
                                               std::clamp(9000.0 * offAxis, 1500.0, 9000.0));
        addDelayed(total, spectrum, gains[j], direct + (dj - d0) / speedOfSound * sampleRate);
    }

    // A short diffuse tail, louder with distance: the cabinet heard through
    // the mic, so the noise is shaped by the same response.
    {
        Rng rng(cab.seed * 7919u + 17u + static_cast<unsigned>(m.cone) * 131u);
        const double tailLevel = std::pow(10.0, (-40.0 + 20.0 * setup.distance) / 20.0);
        const double decay = std::exp(-6.9 / (0.06 * sampleRate)); // ~60 ms RT60
        // The noise stays put; only its (fractional) start and envelope move
        // with the mic, so small moves make small changes.
        const double tailStart = direct + (0.0026 + 0.0022 * setup.distance) * sampleRate;
        const double ramp = 0.001 * sampleRate;
        std::vector<std::complex<double>> noise(fftSize);
        for (int i = 0; i < length; ++i)
        {
            const double r = rng.next() * 2.0 - 1.0;
            const double t = i - tailStart;
            if (t <= 0.0)
                continue;
            const double fadeIn = t >= ramp ? 1.0 : 0.5 - 0.5 * std::cos(std::numbers::pi * t / ramp);
            noise[static_cast<std::size_t>(i)] = tailLevel * fadeIn * std::pow(decay, t) * r;
        }
        fft(noise);
        for (std::size_t k = 0; k < fftSize; ++k)
            total[k] += noise[k] * ownSpectrum[k];
    }

    fft(total, true);
    juce::AudioBuffer<float> ir(1, length);
    float* out = ir.getWritePointer(0);
    for (int i = 0; i < length; ++i)
        out[i] = static_cast<float>(total[static_cast<std::size_t>(i)].real());
    const int fade = length * 15 / 100;
    for (int i = 0; i < fade; ++i)
        out[length - fade + i] *= static_cast<float>(0.5 + 0.5 * std::cos(std::numbers::pi * i / fade));
    return ir;
}

juce::AudioBuffer<float> synthesiseCab(const CabDesign& cab, const MicSetup& mic, double sampleRate)
{
    const int length = static_cast<int>(std::lround(0.085 * sampleRate));

    std::vector<double> magnitude(fftSize / 2 + 1);
    for (std::size_t k = 0; k <= fftSize / 2; ++k)
    {
        const double f = std::max(1.0, static_cast<double>(k) * sampleRate / static_cast<double>(fftSize));
        magnitude[k] = std::pow(10.0, cabMagnitudeDb(cab, mic, f) / 20.0);
    }
    const auto h = minimumPhaseImpulse(magnitude, fftSize);

    juce::AudioBuffer<float> ir(1, length);
    ir.clear();
    float* out = ir.getWritePointer(0);
    const double distance = std::clamp(mic.distance, 0.0, 1.0);

    // Direct sound arrives after the air gap (0 to ~1.4 ms).
    const int direct = static_cast<int>(std::lround(distance * 0.0014 * sampleRate));
    for (int i = 0; i + direct < length && i < static_cast<int>(fftSize); ++i)
        out[i + direct] = static_cast<float>(h[static_cast<std::size_t>(i)]);

    // Floor reflection: later and stronger relative to the direct sound as
    // the mic moves back. Slightly dulled by the floor.
    const int bounce = direct + static_cast<int>(std::lround((0.0006 + 0.0022 * distance) * sampleRate));
    const float bounceGain = static_cast<float>(0.12 + 0.3 * distance);
    float lp = 0.0f;
    for (int i = 0; i + bounce < length && i < static_cast<int>(fftSize); ++i)
    {
        lp += 0.45f * (static_cast<float>(h[static_cast<std::size_t>(i)]) - lp);
        out[i + bounce] += bounceGain * lp;
    }

    // A short diffuse room tail, louder with distance. It is the cabinet
    // heard through the mic too, so the noise is filtered by the same
    // response (FFT convolution with h).
    {
        Rng rng(cab.seed * 7919u + 17u);
        const double tailLevel = std::pow(10.0, (-40.0 + 20.0 * distance) / 20.0);
        const double decay = std::exp(-6.9 / (0.06 * sampleRate)); // ~60 ms RT60
        const int tailStart = bounce + static_cast<int>(0.002 * sampleRate);
        std::vector<std::complex<double>> noise(fftSize), response(fftSize);
        double env = tailLevel;
        for (int i = tailStart; i < length; ++i)
        {
            noise[static_cast<std::size_t>(i)] = env * (rng.next() * 2.0 - 1.0);
            env *= decay;
        }
        for (std::size_t i = 0; i < fftSize / 2; ++i) // half: no circular wrap into the IR
            response[i] = h[i];
        fft(noise);
        fft(response);
        for (std::size_t k = 0; k < fftSize; ++k)
            noise[k] *= response[k];
        fft(noise, true);
        for (int i = tailStart; i < length; ++i)
            out[i] += static_cast<float>(noise[static_cast<std::size_t>(i)].real());
    }

    // Fade the last 15% so the IR ends at zero.
    const int fade = length * 15 / 100;
    for (int i = 0; i < fade; ++i)
        out[length - fade + i] *= static_cast<float>(0.5 + 0.5 * std::cos(std::numbers::pi * i / fade));
    return ir;
}

} // namespace openrig::dsp
