// The cab room (M8: F8, F8a, F8b): speakers, two placed mics with bleed,
// rooms, the mix into one stereo IR, and smooth mic moves.
#include "dsp/CabSynth.h"
#include "dsp/RoomSynth.h"
#include "gear/cabs/BuiltInCab.h"
#include "plugin/PluginProcessor.h"
#include "presets/RigState.h"
#include "support/CabRoomFixtures.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <complex>
#include <nlohmann/json.hpp>
#include <numbers>

using namespace openrig;
using namespace openrig::test;

namespace {

const dsp::CabDesign& designOf(const char* type)
{
    for (const auto& c : gear::builtInCabs())
        if (std::string(c.type) == type)
            return c.design;
    FAIL("no cab " << type);
    return gear::builtInCabs().front().design;
}

// Average gain in dB over a band, from the IR's spectrum at log-spaced points.
double bandDb(const juce::AudioBuffer<float>& ir, int ch, double lo, double hi, double rate = 48000.0)
{
    double power = 0.0;
    constexpr int points = 24;
    for (int k = 0; k < points; ++k)
    {
        const double hz = lo * std::pow(hi / lo, k / double(points - 1));
        std::complex<double> h;
        for (int i = 0; i < ir.getNumSamples(); ++i)
            h += static_cast<double>(ir.getSample(ch, i)) * std::polar(1.0, -2.0 * std::numbers::pi * hz * i / rate);
        power += std::norm(h) / points;
    }
    return 10.0 * std::log10(power);
}

int onset(const juce::AudioBuffer<float>& ir)
{
    float peak = 0.0f;
    for (int i = 0; i < ir.getNumSamples(); ++i)
        peak = std::max(peak, std::abs(ir.getSample(0, i)));
    for (int i = 0; i < ir.getNumSamples(); ++i)
        if (std::abs(ir.getSample(0, i)) > 0.1f * peak)
            return i;
    return -1;
}

gear::CabRoomSetup defaultSetup(const char* type)
{
    gear::CabRoomSetup s;
    s.cab = designOf(type);
    s.speakers.assign(static_cast<std::size_t>(s.cab.cones), 0);
    s.mics[0].placement.x = 0.3;
    s.mics[0].placement.distance = 0.1;
    s.mics[1].muted = true;
    return s;
}

} // namespace

TEST_CASE("A cabinet's ripples are the same on every system", "[cab]")
{
    const auto& cab = designOf("cab.open112");
    const auto at = [&](double hz) { return dsp::cabMagnitudeDb(cab, {}, hz); };
    CHECK(at(2000.0) - at(1000.0) == Catch::Approx(0.6644).margin(0.01));
    CHECK(at(3000.0) - at(1000.0) == Catch::Approx(5.1050).margin(0.01));
    CHECK(at(5000.0) - at(1000.0) == Catch::Approx(0.6119).margin(0.01));
}

TEST_CASE("Cones sit on the baffle and bleed into a mic by distance", "[cabroom]")
{
    const auto& four = designOf("cab.vintage412");
    const auto centres = dsp::coneCentres(four);
    REQUIRE(centres.size() == 4);
    CHECK(centres[0].x < 0.0);
    CHECK(centres[0].y > 0.0); // top left first
    CHECK(centres[3].x > 0.0);
    CHECK(centres[3].y < 0.0);
    REQUIRE(dsp::coneCentres(designOf("cab.open112")).size() == 1);

    dsp::MicPlacement close;
    close.cone = 0;
    close.x = 0.0;
    close.distance = 0.0;
    auto far = close;
    far.distance = 1.0;
    const auto gClose = dsp::coneGains(four, close), gFar = dsp::coneGains(four, far);
    CHECK(gClose[0] == 1.0);
    for (std::size_t j = 1; j < 4; ++j)
    {
        CHECK(gClose[j] < 0.1);         // up close, the other cones barely leak in
        CHECK(gFar[j] > gClose[j] * 4); // further back, they all join in
    }
    CHECK(gClose[3] < gClose[1]); // the diagonal cone is the furthest
}

TEST_CASE("Leaving the cone's centre costs the highs what a real cab loses", "[cabroom][cab]")
{
    // Mean change of nine bands from 2.5 to 10 kHz against 200 to 1200 Hz, on
    // four speakers of the 4x12 in SOURCES.md.
    const auto& cab = designOf("cab.heavy212");
    const auto level = [&](double inches, std::initializer_list<double> bands) {
        dsp::MicSetup mic;
        mic.position = inches / dsp::coneRadiusInches(cab);
        double sum = 0.0;
        for (const double f : bands)
            sum += dsp::cabMagnitudeDb(cab, mic, f);
        return sum / static_cast<double>(bands.size());
    };
    const auto brightness = [&](double inches) {
        return level(inches, {2500, 3000, 3600, 4200, 5000, 6000, 7000, 8000, 10000}) -
               level(inches, {200, 400, 800, 1200});
    };
    for (const auto& [inches, lossDb] : {std::pair{1.0, 1.6}, {1.5, 3.4}, {2.0, 4.9}})
    {
        INFO(inches << " inches from the centre");
        CHECK(brightness(0.0) - brightness(inches) == Catch::Approx(lossDb).margin(1.0));
    }
}

TEST_CASE("Speakers and mics shape the cab's response", "[cabroom]")
{
    const auto& cab = designOf("cab.studio212");
    dsp::MicSetup mic;
    // The stock speaker is the cab as designed.
    const auto stock = dsp::withSpeaker(cab, 0);
    CHECK(stock.presenceHz == cab.presenceHz);
    CHECK(stock.topHz == cab.topHz);
    // Every replacement speaker sounds different from the others.
    const auto& list = dsp::speakers();
    REQUIRE(list.size() >= 7);
    for (std::size_t a = 1; a < list.size(); ++a)
        for (std::size_t b = a + 1; b < list.size(); ++b)
        {
            double diff = 0.0;
            for (double f = 100.0; f < 8000.0; f *= 1.1)
                diff += std::abs(dsp::cabMagnitudeDb(dsp::withSpeaker(cab, static_cast<int>(a)), mic, f) -
                                 dsp::cabMagnitudeDb(dsp::withSpeaker(cab, static_cast<int>(b)), mic, f));
            CHECK(diff > 10.0);
        }
    // Turning a mic 45 degrees softens its top.
    auto angled = mic;
    angled.angled = true;
    CHECK(dsp::cabMagnitudeDb(cab, angled, 5000.0) < dsp::cabMagnitudeDb(cab, mic, 5000.0) - 2.0);
}

TEST_CASE("A placed mic hears the air gap, and moves without steps", "[cabroom]")
{
    const auto& cab = designOf("cab.vintage412");
    const std::vector<int> stock(4, 0);
    dsp::MicPlacement m;
    m.x = 0.0; // on the cone's axis, so the path is just the distance
    m.distance = 0.0;
    auto back = m;
    back.distance = 0.5;
    // Half the distance range is 0.235 m: 33 samples at 48 kHz.
    const int gap = onset(dsp::synthesiseMic(cab, stock, back)) - onset(dsp::synthesiseMic(cab, stock, m));
    CHECK(gap == Catch::Approx(0.235 / 343.0 * 48000.0).margin(3.0));

    // Small moves give small, even changes: the onset delay is fractional,
    // so there's no jump each time it crosses a whole sample.
    std::vector<double> steps;
    juce::AudioBuffer<float> previous;
    for (int i = 0; i <= 30; ++i)
    {
        auto at = m;
        at.distance = 0.2 + 0.001 * i;
        auto ir = dsp::synthesiseMic(cab, stock, at);
        if (previous.getNumSamples() > 0)
        {
            double d = 0.0;
            for (int s = 0; s < ir.getNumSamples(); ++s)
                d += std::pow(ir.getSample(0, s) - previous.getSample(0, s), 2.0);
            steps.push_back(std::sqrt(d));
        }
        previous = std::move(ir);
    }
    const auto [lo, hi] = std::minmax_element(steps.begin(), steps.end());
    CHECK(*hi < *lo * 2.0);
}

TEST_CASE("Rooms ring for as long as they're designed to, in stereo", "[cabroom]")
{
    const auto& list = dsp::rooms();
    REQUIRE(list.size() == 8);
    for (int r : {1, 5}) // the live room and the hall
    {
        const auto& room = list[static_cast<std::size_t>(r)];
        INFO(room.name);
        const auto ir = dsp::synthesiseRoom(r);
        REQUIRE(ir.getNumChannels() == 2);
        CHECK(ir.getNumSamples() <= static_cast<int>(dsp::maxRoomSeconds * 48000.0));
        // T20 from the Schroeder integral of the left channel.
        std::vector<double> tail(static_cast<std::size_t>(ir.getNumSamples()));
        double sum = 0.0;
        for (int i = ir.getNumSamples() - 1; i >= 0; --i)
            tail[static_cast<std::size_t>(i)] = (sum += std::pow(ir.getSample(0, i), 2.0));
        auto timeAt = [&](double db) {
            for (std::size_t i = 0; i < tail.size(); ++i)
                if (10.0 * std::log10(tail[i] / tail[0]) < db)
                    return static_cast<double>(i) / 48000.0;
            return tail.size() / 48000.0;
        };
        const double rt60 = 3.0 * (timeAt(-25.0) - timeAt(-5.0));
        CHECK(rt60 > room.rt60High * 0.8);
        CHECK(rt60 < room.rt60Low * 1.25);
        // The pair is spaced, so the late sound differs between the sides.
        const int from = static_cast<int>(0.1 * 48000);
        double lr = 0.0;
        for (int i = from; i < ir.getNumSamples(); ++i)
            lr += static_cast<double>(ir.getSample(0, i)) * ir.getSample(1, i);
        CHECK(std::abs(lr) / std::sqrt(energy(ir, 0, from) * energy(ir, 1, from)) < 0.3);
    }
}

TEST_CASE("The cab room mixes its mics and room into one stereo IR", "[cabroom]")
{
    gear::RoomCache cache;
    auto setup = defaultSetup("cab.vintage412");

    SECTION("one centred mic is the v0.5 cab: unity over the guitar band, the same both sides")
    {
        const auto ir = gear::buildCabRoom(setup, cache);
        REQUIRE(ir.getNumChannels() == 2);
        CHECK(ir.getNumSamples() < 48000 / 10); // short without a room
        CHECK(bandDb(ir, 0, 100.0, 4000.0) == Catch::Approx(0.0).margin(1.5));
        for (int i = 0; i < ir.getNumSamples(); ++i)
            REQUIRE(ir.getSample(0, i) == ir.getSample(1, i));
    }
    SECTION("level, pan and polarity")
    {
        const auto unity = gear::buildCabRoom(setup, cache);
        setup.mics[0].levelDb = -6.0f;
        setup.mics[0].pan = -1.0f;
        setup.mics[0].inverted = true;
        const auto ir = gear::buildCabRoom(setup, cache);
        CHECK(10.0 * std::log10(energy(ir, 0) / energy(unity, 0)) == Catch::Approx(-6.0).margin(0.01));
        CHECK(energy(ir, 1) == 0.0);
        CHECK(ir.getSample(0, onset(unity)) * unity.getSample(0, onset(unity)) < 0.0f);
    }
    SECTION("two mics comb-filter where they meet")
    {
        const auto one = gear::buildCabRoom(setup, cache);
        setup.mics[1].muted = false;
        setup.mics[1].placement = setup.mics[0].placement;
        setup.mics[1].placement.distance = 0.4;
        const auto two = gear::buildCabRoom(setup, cache);
        // Not just louder: the response changes shape.
        double spread = 0.0;
        for (double f = 300.0; f < 4000.0; f *= 1.25)
        {
            const double a = bandDb(one, 0, f, f * 1.01), b = bandDb(two, 0, f, f * 1.01);
            spread = std::max(spread, std::abs((b - a) - 6.0));
        }
        CHECK(spread > 3.0);
    }
    SECTION("the room adds a stereo tail with its own level, width and pre-delay")
    {
        setup.roomMuted = false;
        setup.room = 1;
        setup.roomLevelDb = 0.0f;
        const auto wide = gear::buildCabRoom(setup, cache);
        CHECK(wide.getNumSamples() > 48000 / 2);
        const int late = 48000 / 10;
        CHECK(energy(wide, 0, late) > 0.0);
        double diff = 0.0;
        for (int i = late; i < wide.getNumSamples(); ++i)
            diff += std::pow(wide.getSample(0, i) - wide.getSample(1, i), 2.0);
        CHECK(diff > 0.1 * energy(wide, 0, late));

        setup.roomWidth = 0.0f;
        const auto mono = gear::buildCabRoom(setup, cache);
        for (int i = late; i < mono.getNumSamples(); ++i)
            REQUIRE(mono.getSample(0, i) == Catch::Approx(mono.getSample(1, i)).margin(1.0e-6));

        setup.roomWidth = 1.0f;
        setup.roomLevelDb = -12.0f;
        const auto quieter = gear::buildCabRoom(setup, cache);
        CHECK(10.0 * std::log10(energy(quieter, 0, late) / energy(wide, 0, late)) == Catch::Approx(-12.0).margin(0.1));

        setup.roomPredelayMs = 20.0f;
        const auto later = gear::buildCabRoom(setup, cache);
        CHECK(later.getNumSamples() == quieter.getNumSamples() + 960);
    }
}

TEST_CASE("Soloing a mic or the room silences the cab's other channels", "[cabroom][mixer]")
{
    gear::RoomCache cache;
    auto setup = defaultSetup("cab.vintage412");
    setup.mics[1].muted = false;
    setup.mics[1].placement.x = -0.4;
    setup.mics[1].placement.distance = 0.5;
    setup.roomMuted = false;

    auto only = setup;
    only.mics[1].muted = true;
    only.roomMuted = true;
    const auto mic1Alone = gear::buildCabRoom(only, cache);

    setup.mics[0].soloed = true;
    const auto soloed = gear::buildCabRoom(setup, cache);
    REQUIRE(soloed.getNumSamples() == mic1Alone.getNumSamples());
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < soloed.getNumSamples(); ++i)
            REQUIRE(soloed.getSample(ch, i) == mic1Alone.getSample(ch, i));

    // Soloing the room too adds it back; a muted channel stays muted even soloed.
    setup.roomSoloed = true;
    const auto withRoom = gear::buildCabRoom(setup, cache);
    CHECK(withRoom.getNumSamples() > soloed.getNumSamples());
    setup.mics[0].muted = true;
    setup.roomSoloed = false;
    const auto silent = gear::buildCabRoom(setup, cache);
    CHECK(energy(silent, 0) == 0.0);

    // The block reads its solo parameters.
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    const auto cab = proc.core().session().createBlock("cab.vintage412");
    REQUIRE(cab != nullptr);
    for (const char* id : {"mic1.solo", "mic2.solo", "room.solo"})
        CHECK(cab->params().indexOf(id) >= 0);
}

TEST_CASE("v0.5 cab presets load their mic into mic 1", "[cabroom][presets]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    const auto block = presets::loadBlock(
        nlohmann::json::parse(R"({"type":"cab.vintage412","params":{"mic":2,"position":6,"distance":3,"lowCut":80}})"),
        proc.core().session().services());
    REQUIRE(block != nullptr);
    const auto& p = block->params();
    CHECK(p.get(p.indexOf("mic1.model")) == 2.0f);
    CHECK(p.get(p.indexOf("mic1.x")) == 6.0f);
    CHECK(p.get(p.indexOf("mic1.distance")) == 3.0f);
    CHECK(p.get(p.indexOf("lowCut")) == 80.0f);
    CHECK(p.get(p.indexOf("mic2.mute")) == 1.0f);
    CHECK(p.get(p.indexOf("room.mute")) == 1.0f);
}

TEST_CASE("Every mic, speaker and room on the lists gives the cab a sound of its own", "[cabroom][choices]")
{
    // What the cab plays is the impulse response buildCabRoom makes. Two
    // choices sound different when their responses differ: the difference's
    // energy against the first one's, in dB. Identical is -infinity; a
    // difference a player hears across a list is well above -30.
    gear::RoomCache cache;
    const auto differenceDb = [](const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b) {
        const int n = std::max(a.getNumSamples(), b.getNumSamples());
        double diff = 0.0, ref = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
            {
                const double x = i < a.getNumSamples() ? a.getSample(ch, i) : 0.0;
                const double y = i < b.getNumSamples() ? b.getSample(ch, i) : 0.0;
                diff += (x - y) * (x - y);
                ref += x * x;
            }
        REQUIRE(ref > 1.0e-6); // not a comparison of two silences
        return 10.0 * std::log10(std::max(diff, 1.0e-30) / ref);
    };
    const auto allDiffer = [&](const std::vector<juce::AudioBuffer<float>>& irs) {
        for (std::size_t a = 0; a < irs.size(); ++a)
            for (std::size_t b = a + 1; b < irs.size(); ++b)
            {
                INFO("choices " << a << " and " << b);
                CHECK(differenceDb(irs[a], irs[b]) > -30.0);
            }
    };

    SECTION("the mics")
    {
        std::vector<juce::AudioBuffer<float>> irs;
        for (std::size_t m = 0; m < dsp::micNames().size(); ++m)
        {
            auto setup = defaultSetup("cab.vintage412");
            setup.mics[0].placement.mic = static_cast<dsp::Mic>(m);
            irs.push_back(gear::buildCabRoom(setup, cache));
        }
        REQUIRE(irs.size() == static_cast<std::size_t>(dsp::Mic::Count));
        allDiffer(irs);
    }
    SECTION("the speakers, the cab's own among them")
    {
        std::vector<juce::AudioBuffer<float>> irs;
        for (std::size_t s = 0; s < dsp::speakers().size(); ++s)
        {
            auto setup = defaultSetup("cab.vintage412");
            setup.speakers.assign(setup.speakers.size(), static_cast<int>(s));
            irs.push_back(gear::buildCabRoom(setup, cache));
        }
        REQUIRE(irs.size() >= 7);
        allDiffer(irs);
    }
    SECTION("the eight rooms, with the room mics up")
    {
        std::vector<juce::AudioBuffer<float>> irs;
        auto dry = defaultSetup("cab.vintage412");
        const auto close = gear::buildCabRoom(dry, cache);
        for (std::size_t r = 0; r < dsp::rooms().size(); ++r)
        {
            auto setup = defaultSetup("cab.vintage412");
            setup.room = static_cast<int>(r);
            setup.roomMuted = false;
            irs.push_back(gear::buildCabRoom(setup, cache));
            // And each is heard: the cab with the room differs from the cab without.
            INFO("room " << r);
            CHECK(differenceDb(close, irs.back()) > -30.0);
        }
        REQUIRE(irs.size() == 8);
        allDiffer(irs);
    }
    SECTION("a room that is muted changes nothing, whichever it is")
    {
        auto a = defaultSetup("cab.vintage412");
        auto b = a;
        b.room = 5;
        CHECK(differenceDb(gear::buildCabRoom(a, cache), gear::buildCabRoom(b, cache)) < -120.0);
    }
}
