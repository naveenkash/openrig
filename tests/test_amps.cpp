// M4: built-in amps and cabinets.
#include "dsp/Fft.h"
#include "dsp/ToneStack.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_template_test_macros.hpp>
#include <catch2/catch_test_macros.hpp>

#include <set>
#include <tuple>

#include <array>
#include <complex>
#include <numbers>

using namespace openrig;
using cd = std::complex<double>;

namespace {

cd solveCircuit(const dsp::ToneStack::Components& c, double l, double m, double t, double freq)
{
    return dsp::ToneStack::solve<cd>(c, l, m, t, cd(0.0, 2.0 * std::numbers::pi * freq));
}

double db(double x) { return 20.0 * std::log10(x); }

const dsp::ToneStack::Components american{250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9};
const dsp::ToneStack::Components british{220e3, 1e6, 22e3, 33e3, 470e-12, 22e-9, 22e-9, true};

} // namespace

// The fitted third-order transfer function must reproduce the circuit at
// frequencies other than the six it was fitted at, for any knob setting.
TEST_CASE("Tone stack transfer function matches the circuit", "[amps]")
{
    for (const auto& c : {american, british})
        for (const double l : {0.0, 0.1, 0.5, 1.0})
            for (const double m : {0.0, 0.1, 0.5, 1.0})
                for (const double t : {0.0, 0.5, 1.0})
                    for (const double f : {30.0, 75.0, 120.0, 400.0, 1000.0, 3000.0, 8000.0, 15000.0})
                    {
                        const double closed = db(std::abs(dsp::ToneStack::analogResponse(c, l, m, t, f)));
                        const double circuit = db(std::abs(solveCircuit(c, l, m, t, f)));
                        INFO("l " << l << " m " << m << " t " << t << " f " << f);
                        CHECK(closed == Catch::Approx(circuit).margin(0.05));
                    }
}

TEST_CASE("Digital tone stack follows the analog one", "[amps]")
{
    dsp::ToneStack stack;
    const double sr = 96000.0;
    stack.set(american, sr, 0.5, 0.5, 0.5);
    for (const double f : {50.0, 200.0, 1000.0, 4000.0})
        CHECK(db(stack.magnitudeAt(f, sr)) ==
              Catch::Approx(db(std::abs(dsp::ToneStack::analogResponse(american, 0.5, 0.5, 0.5, f)))).margin(0.3));
}

#include "gear/amps/AmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "support/Signals.h"

#include <random>

namespace {

void runBlock(engine::Block& block, juce::AudioBuffer<float>& b, int blockSize = 256)
{
    juce::ScopedNoDenormals noDenormals;
    for (int offset = 0; offset < b.getNumSamples(); offset += blockSize)
    {
        const int n = std::min(blockSize, b.getNumSamples() - offset);
        std::array<float*, 2> io{b.getWritePointer(0, offset), b.getWritePointer(1, offset)};
        block.process(io.data(), 2, n);
    }
}

float levelDb(const juce::AudioBuffer<float>& b)
{
    return juce::Decibels::gainToDecibels(test::rms(b.getReadPointer(0), b.getNumSamples()), -200.0f);
}

} // namespace

TEST_CASE("Amp levels (calibration report)", "[.calibrate]")
{
    for (const auto& model : gear::ampModels())
        for (const float gain : {0.0f, 5.0f, 10.0f})
        {
            gear::AmpBlock amp(model);
            amp.params().set("gain", gain);
            amp.prepare({48000.0, 256});
            auto b = test::pluckedString(48000.0, 2.0);
            runBlock(amp, b);
            std::printf("%-12s gain %4.1f: %6.1f dBFS\n", model.name, gain, levelDb(b));
        }
}

#include "gear/Registry.h"
#include "plugin/PluginProcessor.h"
#include "support/TestHost.h"

#include <thread>

namespace {

double toneLevel(const juce::AudioBuffer<float>& b, double freq, double sr)
{
    // Goertzel over the second half, Hann-windowed.
    const int start = b.getNumSamples() / 2, n = b.getNumSamples() - start;
    const float* d = b.getReadPointer(0, start);
    const double w = 2.0 * std::numbers::pi * freq / sr, coeff = 2.0 * std::cos(w);
    double s1 = 0.0, s2 = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * i / (n - 1));
        const double s = d[i] * win + coeff * s1 - s2;
        s2 = s1;
        s1 = s;
    }
    return 2.0 * std::sqrt(std::max(0.0, s1 * s1 + s2 * s2 - coeff * s1 * s2)) / (n * 0.5);
}

juce::AudioBuffer<float> sineBuffer(double freq, double sr, float amp, double seconds)
{
    juce::AudioBuffer<float> b(2, static_cast<int>(sr * seconds));
    double phase = 0.0;
    test::fillSine(b, b.getNumSamples(), freq, sr, amp, phase);
    return b;
}

double thdOf(const juce::AudioBuffer<float>& b, double f0, double sr)
{
    double harmonics = 0.0;
    for (int h = 2; h <= 9; ++h)
        harmonics += std::pow(toneLevel(b, f0 * h, sr), 2.0);
    return std::sqrt(harmonics) / std::max(1.0e-9, toneLevel(b, f0, sr));
}

// Energy (dB) of an IR above a frequency, via a plain DFT on a log grid.
double bandEnergyDb(const juce::AudioBuffer<float>& ir, double sr, double lo, double hi)
{
    std::vector<std::complex<double>> spec(16384);
    for (int i = 0; i < std::min(ir.getNumSamples(), 16384); ++i)
        spec[static_cast<std::size_t>(i)] = ir.getSample(0, i);
    dsp::fft(spec);
    double e = 0.0;
    for (std::size_t k = 1; k < spec.size() / 2; ++k)
    {
        const double f = static_cast<double>(k) * sr / static_cast<double>(spec.size());
        if (f >= lo && f < hi)
            e += std::norm(spec[k]);
    }
    return 10.0 * std::log10(e + 1.0e-30);
}

} // namespace

TEST_CASE("Every amp runs at every rate without allocating and stays finite", "[amps][realtime]")
{
    for (const auto& model : gear::ampModels())
        for (const double sr : {44100.0, 48000.0, 96000.0, 192000.0})
            for (const int blockSize : {16, 256, 1024})
            {
                INFO(model.name << " at " << sr << " / " << blockSize);
                gear::AmpBlock amp(model);
                amp.prepare({sr, blockSize});
                for (int pass = 0; pass < 3; ++pass)
                {
                    for (int i = 0; i < amp.params().size() && pass > 0; ++i)
                        amp.params().set(i, pass == 1 ? amp.params().spec(i).min : amp.params().spec(i).max);
                    auto b = test::pluckedString(sr, 0.1);
                    b.applyGain(8.0f); // hot input
                    juce::ScopedNoDenormals noDenormals;
                    std::size_t allocs = 0;
                    for (int offset = 0; offset < b.getNumSamples(); offset += blockSize)
                    {
                        const int n = std::min(blockSize, b.getNumSamples() - offset);
                        std::array<float*, 2> io{b.getWritePointer(0, offset), b.getWritePointer(1, offset)};
                        test::AllocationGuard guard;
                        amp.process(io.data(), 2, n);
                        allocs += guard.allocations();
                    }
                    CHECK(allocs == 0);
                    bool finite = true;
                    for (int i = 0; i < b.getNumSamples(); ++i)
                        finite = finite && std::isfinite(b.getSample(0, i)) && std::abs(b.getSample(0, i)) < 8.0f;
                    CHECK(finite);
                }
            }
}

TEST_CASE("Amps sit at a similar level and gain adds distortion", "[amps]")
{
    for (const auto& model : gear::ampModels())
    {
        INFO(model.name);
        gear::AmpBlock amp(model);
        amp.prepare({48000.0, 256});
        auto b = test::pluckedString(48000.0, 2.0);
        runBlock(amp, b);
        CHECK(levelDb(b) == Catch::Approx(-14.0f).margin(2.0));

        auto thdAt = [&](float gain) {
            gear::AmpBlock a(model);
            a.params().set("gain", gain);
            a.prepare({48000.0, 256});
            auto s = sineBuffer(220.0, 48000.0, 0.1f, 0.5);
            runBlock(a, s);
            return thdOf(s, 220.0, 48000.0);
        };
        const double low = thdAt(0.0f), high = thdAt(10.0f);
        INFO("THD at gain 0: " << low << ", at gain 10: " << high);
        CHECK(high > low * 1.5);
        CHECK(high > 0.05); // a -20 dBFS sine; clean amps only start to break up
    }
}

// Most real high-gain heads drive low notes far less than the midrange, which
// is why a palm-muted low E stays tight; the rectifier kind doesn't, and is
// known for it. Measured on captures of each kind (SOURCES.md).
TEST_CASE("High-gain amps keep low notes as tight as the real ones", "[amps]")
{
    // The input level, in dBFS, at which a note has lost 3 dB of the amp's gain (0.4 s: whole cycles of both).
    const auto compressesAt = [](const gear::AmpModel& model, double hz) {
        double quietGain = -200.0;
        for (double level = -84.0; level <= -6.0; level += 3.0)
        {
            gear::AmpBlock amp(model);
            amp.params().set("gain", 9.0f);
            amp.prepare({48000.0, 256});
            auto b = sineBuffer(hz, 48000.0, juce::Decibels::decibelsToGain(static_cast<float>(level)), 0.4);
            runBlock(amp, b);
            const double gain = db(toneLevel(b, hz, 48000.0)) - level;
            quietGain = std::max(quietGain, gain);
            if (gain < quietGain - 3.0)
                return level;
        }
        return 0.0;
    };
    // How much later low E compresses than 880 Hz, in dB: at least, at most.
    using Kind = std::tuple<std::string_view, double, double>;
    for (const auto& [type, atLeast, atMost] :
         {Kind{"amp.thornback", 15.0, 27.0}, Kind{"amp.sawtooth", 12.0, 28.0}, Kind{"amp.skylark", 9.0, 22.0},
          Kind{"amp.nightjar", 6.0, 16.0}, Kind{"amp.blackthorn", 3.0, 9.0}})
    {
        const auto& model = *std::ranges::find(gear::ampModels(), type, [](const gear::AmpModel& m) {
            return std::string_view(m.type);
        });
        const double lowE = compressesAt(model, 82.5), mid = compressesAt(model, 880.0);
        INFO(model.name << ": low E compresses from " << lowE << " dBFS, 880 Hz from " << mid);
        CHECK((mid < -40.0 && lowE < 0.0)); // it does compress: a high-gain amp, not silence
        CHECK(lowE - mid >= atLeast);
        CHECK(lowE - mid <= atMost);
    }
}

TEST_CASE("Every amp with a Bright switch is brighter with it on", "[amps]")
{
    int without = 0;
    for (const auto& model : gear::ampModels())
    {
        INFO(model.name);
        // A switch only where the circuit has the capacitor; an amp without one takes no such setting.
        const bool has = gear::AmpBlock(model).params().indexOf("bright") >= 0;
        CHECK((!has || model.hasBright()));
        auto trebleAt = [&](bool bright) {
            gear::AmpBlock amp(model);
            CHECK(amp.params().set("bright", bright ? 1.0f : 0.0f) == has);
            amp.params().set("gain", 2.0f);
            amp.prepare({48000.0, 256});
            auto s = sineBuffer(3000.0, 48000.0, 0.01f, 0.5);
            runBlock(amp, s);
            return toneLevel(s, 3000.0, 48000.0);
        };
        const double off = trebleAt(false), on = trebleAt(true);
        CHECK(off > 1.0e-4);
        if (has)
            CHECK(on > off * 1.1);
        else
            ++without;
    }
    CHECK(without > 0);
}

TEST_CASE("Amp tone controls shape the response", "[amps]")
{
    const auto& clean = gear::ampModels().front();
    auto levelAt = [&](const char* knob, float value, double freq) {
        gear::AmpBlock amp(clean);
        amp.params().set("gain", 0.0f); // stay linear
        amp.params().set("master", 2.0f);
        amp.params().set(knob, value);
        amp.prepare({48000.0, 256});
        auto s = sineBuffer(freq, 48000.0, 0.05f, 0.5);
        runBlock(amp, s);
        return 20.0 * std::log10(toneLevel(s, freq, 48000.0));
    };
    CHECK(levelAt("bass", 10.0f, 80.0) > levelAt("bass", 0.0f, 80.0) + 6.0);
    // A knob at its end stop still passes sound: "lower" above must not be silence.
    CHECK(levelAt("bass", 0.0f, 1000.0) > -60.0);
    CHECK(levelAt("treble", 0.0f, 200.0) > -60.0);
    CHECK(levelAt("middle", 0.0f, 200.0) > -60.0);
    CHECK(levelAt("treble", 10.0f, 4000.0) > levelAt("treble", 0.0f, 4000.0) + 6.0);
    CHECK(levelAt("middle", 10.0f, 600.0) > levelAt("middle", 0.0f, 600.0) + 3.0);
    CHECK(levelAt("presence", 10.0f, 6000.0) > levelAt("presence", 0.0f, 6000.0) + 4.0);
}

TEST_CASE("Built-in cab IRs follow their design and the mic settings", "[amps][cab]")
{
    const double sr = 48000.0;
    for (const auto& cab : gear::builtInCabs())
    {
        INFO(cab.name);
        dsp::MicSetup close;
        close.distance = 0.0;
        const auto ir = dsp::synthesiseCab(cab.design, close, sr);
        // Minimum phase: the energy arrives in the first few milliseconds.
        double early = 0.0, total = 0.0;
        for (int i = 0; i < ir.getNumSamples(); ++i)
        {
            const double e = static_cast<double>(ir.getSample(0, i)) * ir.getSample(0, i);
            total += e;
            if (i < static_cast<int>(0.005 * sr))
                early += e;
        }
        CHECK(early / total > 0.8);

        // The spectrum follows the design, band by band (third octaves),
        // relative to the band around 1 kHz: mean power per bin measured
        // against mean designed power over the same frequencies.
        auto designedDb = [&](double lo, double hi) {
            double sum = 0.0;
            for (int k = 0; k < 64; ++k)
                sum += std::pow(10.0, dsp::cabMagnitudeDb(cab.design, close, lo + (hi - lo) * (k + 0.5) / 64.0) / 10.0);
            return 10.0 * std::log10(sum / 64.0);
        };
        auto measuredDb = [&](double lo, double hi) {
            const double binHz = sr / 16384.0;
            return bandEnergyDb(ir, sr, lo, hi) - 10.0 * std::log10((hi - lo) / binHz);
        };
        for (const double f : {150.0, 400.0, 2000.0, 3000.0})
        {
            const double lo = f / std::pow(2.0, 1.0 / 6.0), hi = f * std::pow(2.0, 1.0 / 6.0);
            const double measured = measuredDb(lo, hi) - measuredDb(900.0, 1100.0);
            const double expected = designedDb(lo, hi) - designedDb(900.0, 1100.0);
            INFO("band " << f << " Hz: measured " << measured << " dB, designed " << expected << " dB");
            CHECK(measured == Catch::Approx(expected).margin(2.0));
        }

        // Towards the cone's edge is darker; a ribbon's top falls
        // where a condenser's rises, above 6 kHz.
        dsp::MicSetup edge = close;
        edge.position = 1.0;
        dsp::MicSetup centre = close;
        centre.position = 0.0;
        auto highs = [&](const dsp::MicSetup& m) {
            const auto x = dsp::synthesiseCab(cab.design, m, sr);
            return bandEnergyDb(x, sr, 3000.0, 10000.0) - bandEnergyDb(x, sr, 200.0, 800.0);
        };
        CHECK(highs(centre) > highs(edge) + 4.0);
        dsp::MicSetup ribbon = close, condenser = close;
        ribbon.mic = dsp::Mic::Ribbon;
        condenser.mic = dsp::Mic::Condenser;
        auto air = [&](const dsp::MicSetup& m) {
            const auto x = dsp::synthesiseCab(cab.design, m, sr);
            return bandEnergyDb(x, sr, 6000.0, 12000.0) - bandEnergyDb(x, sr, 200.0, 800.0);
        };
        CHECK(air(condenser) > air(ribbon) + 2.0);
    }
}

TEST_CASE("Built-in cabs load in the processor and rebuild when the mic moves", "[amps][cab]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    auto cab = std::dynamic_pointer_cast<gear::BuiltInCabBlock>(session.createBlock("cab.studio212"));
    REQUIRE(cab != nullptr);
    session.setChain({cab});
    test::TestHost host(proc);
    host.prepare(48000.0, 256);

    auto impulseResponse = [&] {
        for (int i = 0; i < 100; ++i)
        {
            session.waitForLoads();
            proc.core().service();
            host.buffer.clear();
            proc.processBlock(host.buffer, host.midi);
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
        }
        std::vector<float> out;
        host.buffer.clear();
        host.buffer.setSample(0, 0, 1.0f);
        host.buffer.setSample(1, 0, 1.0f);
        for (int b = 0; b < 8; ++b)
        {
            proc.processBlock(host.buffer, host.midi);
            for (int i = 0; i < 256; ++i)
                out.push_back(host.buffer.getSample(0, i));
            host.buffer.clear();
        }
        return out;
    };
    const auto before = impulseResponse();
    // Cabs are normalised to unity average power gain over 100 Hz-4 kHz.
    double power = 0.0;
    constexpr int points = 48;
    for (int k = 0; k < points; ++k)
    {
        const double hz = 100.0 * std::pow(40.0, k / double(points - 1));
        std::complex<double> h;
        for (std::size_t i = 0; i < before.size(); ++i)
            h += static_cast<double>(before[i]) * std::polar(1.0, -2.0 * std::numbers::pi * hz * double(i) / 48000.0);
        power += std::norm(h) / points;
    }
    CHECK(10.0 * std::log10(power) == Catch::Approx(0.0).margin(1.5));
    CHECK(cab->status() == gear::LoadStatus::Ready);

    cab->params().set("mic1.x", 10.0f);
    const auto after = impulseResponse();
    double diff = 0.0;
    for (std::size_t i = 0; i < before.size(); ++i)
        diff += std::abs(before[i] - after[i]);
    CHECK(diff > 0.1);
    CHECK(host.runNoise(256, 50) == 0);
}

// Found by importing a preset with Bass at 0: the tone stack's fitted filter
// was unstable there and the amp put out nothing at all.
// The amps are shared out so these two long tests run side by side.
constexpr std::size_t shares = 8;

TEMPLATE_TEST_CASE_SIG("Every amp's tone stack is stable over the whole range of its knobs", "[amps][tonestack]",
                       ((std::size_t Share), Share), 0, 1, 2, 3, 4, 5, 6, 7)
{
    // The filter itself, over the whole range of the three pots and the
    // sample rates the amps run it at: an impulse dies away. Amps that share
    // a stack are the same filter, so each stack is measured once.
    const auto parts = [](const dsp::ToneStack::Components& c) {
        return std::tuple(c.R1, c.R2, c.R3, c.R4, c.C1, c.C2, c.C3, c.midAtWiper);
    };
    std::set<std::tuple<double, double, double, double, double, double, double, bool>> measured;
    for (const auto& model : gear::ampModels())
    {
        if (model.eq != nullptr || !measured.insert(parts(model.stack)).second || measured.size() % shares != Share)
            continue;
        for (const double rate : {44100.0, 88200.0, 96000.0, 192000.0, 384000.0, 768000.0})
            for (int li = 0; li <= 40; ++li)
                for (int mi = 0; mi <= 10; ++mi)
                    for (int ti = 0; ti <= 10; ++ti)
                    {
                        const double knob = li <= 20 ? li / 400.0 : (li - 20) / 20.0; // dense near zero
                        dsp::ToneStack stack;
                        stack.set(model.stack, rate, knob * knob, mi / 10.0, ti / 10.0);
                        stack.process(1.0f);
                        float tail = 0.0f;
                        for (int i = 0; i < 20000; ++i)
                            tail = stack.process(0.0f);
                        if (!(std::abs(tail) < 1.0e-3f))
                            FAIL(model.name
                                 << " at " << rate << " Hz, bass " << knob << ", middle " << mi / 10.0 << ", treble "
                                 << ti / 10.0 << ": the impulse response doesn't decay (" << tail << ")");
                    }
    }
    CHECK(measured.size() >= shares);
}

TEMPLATE_TEST_CASE_SIG("Every amp plays with its tone knobs at their end stops", "[amps][tonestack]",
                       ((std::size_t Share), Share), 0, 1, 2, 3, 4, 5, 6, 7)
{
    // The amp as a player meets it: a note in, with each combination of the
    // three knobs fully down or fully up, comes out finite and audible.
    for (std::size_t a = Share; a < gear::ampModels().size(); a += shares)
        for (int combo = 0; combo < 8; ++combo)
            for (const double rate : {44100.0, 48000.0, 96000.0})
            {
                const auto& model = gear::ampModels()[a];
                gear::AmpBlock amp(model);
                amp.params().set("bass", combo & 1 ? 10.0f : 0.0f);
                amp.params().set("middle", combo & 2 ? 10.0f : 0.0f);
                amp.params().set("treble", combo & 4 ? 10.0f : 0.0f);
                amp.params().set("gain", 10.0f);
                amp.prepare({rate, 256});
                auto s = sineBuffer(196.0, rate, 0.2f, 1.0);
                runBlock(amp, s);
                const int n = s.getNumSamples();
                bool finite = true;
                for (int i = 0; i < n; ++i)
                    finite = finite && std::isfinite(s.getSample(0, i));
                INFO(model.name << ", bass/middle/treble " << (combo & 1 ? 10 : 0) << "/" << (combo & 2 ? 10 : 0) << "/"
                                << (combo & 4 ? 10 : 0) << " at " << rate << " Hz");
                REQUIRE(finite);
                CHECK(s.getRMSLevel(0, n / 2, n / 2) >
                      1.0e-4f); // above -80 dBFS: both tone pots at zero is a real, very quiet, setting
            }
}
