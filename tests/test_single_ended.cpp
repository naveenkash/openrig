#include "dsp/SingleEnded.h"
#include "gear/amps/AmpBlock.h"
#include "support/AllocationGuard.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

using namespace openrig;

namespace {

constexpr double rate = 192000.0;

// The back half of the tweed Champ as Fender's 5F1 drawing has it, on the supply its layout prints and with
// the figures of the maker's replacement transformer; the screen and the driver stand where the whole
// circuit solved as one puts them (SOURCES.md, Little Ember in volts).
dsp::SingleEndedParts champ()
{
    return {
        .driver = &dsp::twelveAX7,
        .driverSupplyVolts = 258.7,
        .driverPlateOhms = 100e3,
        .driverCathodeOhms = 1500.0,
        .driverSourceOhms = 1e3,
        .feedbackOhms = 22e3,
        .couplingFarads = 0.02e-6,
        .leakOhms = 220e3,
        .tube = &dsp::sixV6,
        .cathodeOhms = 470.0,
        .cathodeFarads = 25e-6,
        .supplyVolts = 340.0,
        .screenDropVolts = 41.0,
        .screenFeedOhms = 1.0e-3,
        .screenFarads = 8e-6,
        .primaryOhms = 5000.0,
        .primaryHenries = 14.25,
        .primaryWindingOhms = 255.84,
        .secondaryWindingOhms = 0.295,
        .loadOhms = 3.2,
        .supplyOhms = 1.0e-3,
        .reservoirFarads = 16e-6};
}

dsp::SingleEnded made(const dsp::SingleEndedParts& parts)
{
    dsp::SingleEnded stage;
    stage.prepare(std::make_shared<const dsp::SingleEndedSolved>(parts), rate);
    return stage;
}

// What comes out for a sine in: the highest and lowest it reaches, its level, and where the cathode stands,
// over the last hundredth of a second of `seconds`.
struct Heard
{
    double high, low, rms, cathode;
};
Heard driven(dsp::SingleEnded& stage, double volts, double hz, double seconds)
{
    const int n = static_cast<int>(seconds * rate), from = n - static_cast<int>(0.01 * rate);
    std::vector<double> out;
    double cathode = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const float y = stage.process(static_cast<float>(volts * std::sin(2.0 * std::numbers::pi * hz * i / rate)));
        if (i >= from)
        {
            out.push_back(y);
            cathode += stage.cathodeVolts();
        }
    }
    double mean = 0.0, squares = 0.0;
    for (double y : out)
        mean += y / static_cast<double>(out.size());
    for (double y : out)
        squares += (y - mean) * (y - mean);
    return {*std::max_element(out.begin(), out.end()), *std::min_element(out.begin(), out.end()),
            std::sqrt(squares / static_cast<double>(out.size())), cathode / static_cast<double>(out.size())};
}

// Speaker volts for a volt on the driver's grid, in dB, for a signal far too small to bend.
double gainDb(const dsp::SingleEndedParts& parts, double hz)
{
    auto stage = made(parts);
    constexpr double volts = 0.002;
    // Whole cycles, after the capacitors have settled.
    const int cycle = static_cast<int>(std::lround(rate / hz)), settle = 40 * cycle + static_cast<int>(0.2 * rate);
    double sine = 0.0, cosine = 0.0;
    for (int i = 0; i < settle + 20 * cycle; ++i)
    {
        const double turn = 2.0 * std::numbers::pi * i / cycle;
        const double y = stage.process(static_cast<float>(volts * std::sin(turn)));
        if (i >= settle)
        {
            sine += y * std::sin(turn);
            cosine += y * std::cos(turn);
        }
    }
    return 20.0 * std::log10(std::hypot(sine, cosine) / (10.0 * cycle) / volts);
}

} // namespace

TEST_CASE("One power tube rests where its drawing prints", "[power][single]")
{
    // Fender's 5F1 layout prints +18 V on the 6V6GT's cathode, give or take 20%; the whole circuit solved as
    // one has 18.2 V there with 36.5 mA through the plate and 2.26 mA through the screen.
    const dsp::SingleEndedSolved solved(champ());
    CHECK(solved.cathodeVolts == Catch::Approx(18.0).epsilon(0.2));
    CHECK(solved.cathodeVolts == Catch::Approx(18.2).epsilon(0.02));
    CHECK(solved.plateAmps == Catch::Approx(0.0365).epsilon(0.02));
    CHECK(solved.screenAmps == Catch::Approx(0.00226).epsilon(0.03));
    CHECK(solved.driverPlateVolts == Catch::Approx(165.9).epsilon(0.02));
    CHECK(solved.driverCathodeVolts == Catch::Approx(1.30).epsilon(0.03));
}

TEST_CASE("One power tube passes what its whole circuit does", "[power][single]")
{
    // The same circuit: dB at the speaker for a volt on the second triode's grid, with the 22k from the
    // speaker to that triode's cathode and without. The lows go to the transformer's small inductance and to
    // the capacitor into the power tube's grid; the feedback gives some of them back.
    const double hz[] = {40.0, 60.0, 100.0, 200.0, 400.0, 1000.0, 4000.0, 16000.0};
    const double fedBack[] = {12.28, 15.16, 16.08, 16.25, 16.27, 16.27, 16.28, 16.28};
    const double open[] = {11.15, 15.36, 18.43, 20.08, 20.54, 20.67, 20.70, 20.70};
    auto without = champ();
    without.feedbackOhms = 0.0;
    for (std::size_t i = 0; i < std::size(hz); ++i)
    {
        INFO(hz[i]);
        CHECK(gainDb(champ(), hz[i]) == Catch::Approx(fedBack[i]).margin(0.3));
        CHECK(gainDb(without, hz[i]) == Catch::Approx(open[i]).margin(0.3));
    }
}

TEST_CASE("One power tube is silent at rest and takes no memory to play", "[power][single]")
{
    auto parts = champ();
    parts.speaker = {3.35417, 0.167427e-3, 1.56056, 0.107109e-3, 16.0283, 13.8351, 129.438, 8.00291};
    auto stage = made(parts);
    for (int i = 0; i < 1000; ++i)
        REQUIRE(std::abs(stage.process(0.0f)) < 1.0e-5f);
    test::AllocationGuard guard;
    float sum = 0.0f, peak = 0.0f;
    for (int i = 0; i < 20000; ++i)
    {
        const float y = stage.process(static_cast<float>(30.0 * std::sin(0.03 * i)));
        sum += y;
        peak = std::max(peak, std::abs(y));
    }
    CHECK(guard.allocations() == 0);
    CHECK(std::isfinite(sum));
    CHECK(peak > 1.0f);
    // When the tube shuts off, the current it had in the transformer goes through the speaker instead: 2.3 A
    // at the secondary into at most the 35 ohms the speaker's parts add up to.
    CHECK(peak < 80.0f);
}

TEST_CASE("One power tube driven hard clips where its circuit does", "[power][single]")
{
    // The same parts stepped through time with nothing tabled (the tubes' law solved afresh at every step, a
    // million steps a second would give the same to a part in a hundred): a 1 kHz sine on the second triode's
    // grid for 0.06 s, then the speaker's highest and lowest volts, its level and where the 6V6GT's cathode
    // has risen to. One tube clips unevenly: it runs out of current one way and of voltage the other.
    struct Row
    {
        bool fedBack;
        double volts, high, low, rms, cathode;
    };
    const Row rows[] = {
        {true, 0.05, 0.324, -0.327, 0.230, 18.23},  {true, 0.3, 1.864, -1.991, 1.369, 18.37},
        {true, 0.8, 4.194, -5.108, 3.399, 19.37},   {true, 2.0, 5.167, -6.495, 4.994, 20.14},
        {false, 0.05, 0.532, -0.549, 0.383, 18.24}, {false, 0.3, 2.810, -3.366, 2.210, 18.62},
        {false, 0.8, 4.904, -6.357, 4.501, 20.35},  {false, 2.0, 5.048, -6.543, 5.161, 19.53},
    };
    for (const Row& row : rows)
    {
        INFO((row.fedBack ? "fed back, " : "open, ") << row.volts);
        auto parts = champ();
        if (!row.fedBack)
            parts.feedbackOhms = 0.0;
        auto stage = made(parts);
        const Heard heard = driven(stage, row.volts, 1000.0, 0.06);
        CHECK(heard.high == Catch::Approx(row.high).epsilon(0.03));
        CHECK(heard.low == Catch::Approx(row.low).epsilon(0.03));
        CHECK(heard.rms == Catch::Approx(row.rms).epsilon(0.03));
        CHECK(heard.cathode == Catch::Approx(row.cathode).epsilon(0.03));
    }
}

TEST_CASE("One power tube cannot pull its plate below its cathode", "[power][single]")
{
    // Driven far past clipping the tube can take no more than brings its plate down to its cathode: with
    // 340 V of supply, some 20 V under the cathode and 25 V lost in the copper, 6.9 V at the speaker. (A solve
    // that stepped past that point and back gave 10 V.)
    auto parts = champ();
    parts.feedbackOhms = 0.0;
    auto stage = made(parts);
    const Heard heard = driven(stage, 5.0, 1000.0, 0.06);
    CHECK(heard.low > -7.0);
    CHECK(heard.low < -6.0);
    CHECK(heard.high > 4.5);
    CHECK(heard.high < 6.0);
}

TEST_CASE("One power tube driven into its rails with the speaker fed back settles on one answer", "[power][single]")
{
    // Two things are solved within each sample: the plate's current against what hangs on the plate, and what
    // comes back from the speaker against what goes in. Driven into the rails, steps along the slope went back
    // and forth across the tube's knee in the first, and two looks were not enough for the second: every
    // sample got a different answer, a buzz at half the sample rate, and which answer depended on the last bit
    // of the arithmetic. Built without fused multiply-add (x86) an amp came out 2 dB under what it gave with
    // it (ARM), its supply 25 V up and its cathode 8 V down. Held here two ways for the two amps' own back
    // halves: a note a millionth louder comes out the same (it moved 0.4% at 40 V), and one sample to the next
    // moves no more than a clipped 1 kHz wave's edges do (0.15 of its level at 5 V and 0.49 at 40 V, at
    // 96 kHz, half that at 192 kHz; 0.74 at 5 V before).
    struct Row
    {
        double volts, step;
    };
    for (const auto& amp : gear::ampModels())
        for (const double at : {96000.0, 192000.0})
            for (const Row row : {Row{5.0, 0.25}, Row{40.0, 0.6}})
            {
                if (amp.onePower.tube == nullptr)
                    continue;
                INFO(amp.name << " at " << at << ", " << row.volts << " V");
                const auto solved = std::make_shared<const dsp::SingleEndedSolved>(amp.onePower);
                const auto played = [&](double volts) {
                    dsp::SingleEnded stage;
                    stage.prepare(solved, at);
                    const int n = static_cast<int>(0.5 * at);
                    double squares = 0.0, steps = 0.0;
                    float last = 0.0f;
                    for (int i = 0; i < n; ++i)
                    {
                        const double turn = 2.0 * std::numbers::pi * 1000.0 * i / at;
                        const float y = stage.process(static_cast<float>(volts * std::sin(turn)));
                        if (i >= n / 2)
                        {
                            squares += static_cast<double>(y) * y;
                            steps += static_cast<double>(y - last) * (y - last);
                        }
                        last = y;
                    }
                    return std::pair{std::sqrt(squares / (n / 2)), std::sqrt(steps / (n / 2))};
                };
                const auto [level, step] = played(row.volts);
                const double nudged = played(row.volts * (1.0 + 1.0e-6)).first;
                CHECK(level > 5.0);
                CHECK(level < 8.0);
                CHECK(nudged == Catch::Approx(level).epsilon(0.0005));
                CHECK(step / level < row.step * 96000.0 / at);
            }
}
