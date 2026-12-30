// An amp with more than one input channel: each channel's level against the others as its circuit
// gives it, and the vibrato unit's sway.
#include "gear/amps/AmpBlock.h"
#include "support/AmpFixtures.h"
#include "support/RackFixtures.h"
#include <complex>
#include <string_view>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

using namespace openrig;
using namespace openrig::gear;
using namespace openrig::test;

namespace {

struct Volumes
{
    float brilliant = 0.0f, normal = 0.0f, vibTrem = 0.0f;
};

void turn(AmpBlock& amp, const Volumes& v)
{
    set(amp, "gain", v.brilliant);
    set(amp, "volume2", v.normal);
    set(amp, "volume3", v.vibTrem);
}

// A quiet note, so no tube is near clipping, through the channels that are turned up.
float levelOf(const Volumes& v, double hz, float level = 0.002f)
{
    AmpBlock amp(ampNamed("amp.chimewood"));
    turn(amp, v);
    Runner r(amp);
    auto x = sine(hz, level, 1.5);
    CHECK(r.run(x) == 0); // nothing allocated while it played
    return dbOf(toneBetween(x, 0, hz, 0.75, 1.5));
}

// How a 1 kHz note's phase and level move over two seconds through the Vib-Trem channel alone:
// one reading each millisecond, which is one cycle of the note.
struct Sway
{
    double phaseSwing, levelSwingDb, perSecond;
};
Sway swayOf(int speed, bool tremolo, bool footSwitch, double sr)
{
    AmpBlock amp(ampNamed("amp.chimewood"));
    turn(amp, {.vibTrem = 5.0f});
    set(amp, "vibspeed", static_cast<float>(speed));
    set(amp, "vibmode", tremolo ? 1.0f : 0.0f);
    set(amp, "vibrato", footSwitch ? 1.0f : 0.0f);
    Runner r(amp, sr);
    auto x = sine(1000.0, 0.002f, 3.0, sr);
    r.run(x);
    const int cycle = static_cast<int>(sr / 1000.0), first = static_cast<int>(sr);
    std::vector<double> phase, level;
    for (int start = first; start + cycle <= x.getNumSamples(); start += cycle)
    {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < cycle; ++i)
        {
            const double w = 2.0 * std::numbers::pi * 1000.0 * (start + i) / sr;
            re += x.getSample(0, start + i) * std::cos(w);
            im += x.getSample(0, start + i) * std::sin(w);
        }
        const double turned = std::atan2(im, re);
        // Unwrapped: a reading never jumps half a turn from the one before.
        phase.push_back(
            phase.empty() ? turned : phase.back() + std::remainder(turned - phase.back(), 2.0 * std::numbers::pi));
        level.push_back(10.0 * std::log10(re * re + im * im + 1.0e-30));
    }
    REQUIRE(*std::ranges::max_element(level) > -200.0); // a note, not silence
    const auto [low, high] = std::ranges::minmax(phase);
    const auto [quiet, loud] = std::ranges::minmax(level);
    // Whichever of the two moves more says how often.
    const auto& moving = high - low > 0.3 ? phase : level;
    const auto [bottom, top] = std::ranges::minmax(moving);
    const double middle = 0.5 * (bottom + top);
    int rises = 0;
    for (std::size_t i = 1; i < moving.size(); ++i)
        rises += moving[i - 1] < middle && moving[i] >= middle;
    return {high - low, loud - quiet, rises / 2.0};
}

} // namespace

TEST_CASE("Each of Chimewood's channels is as loud against the others as its circuit makes it", "[amps][channels]")
{
    // The maker's two sheets solved as one circuit, each channel alone with its volume at 5 and the tone knobs
    // at 5: the Normal channel is 9.0 dB under the Brilliant one at 1 kHz, 2.1 dB under at a low E and 12.7 dB
    // under at 4 kHz. (These were 10.1, 4.5 and 23.5 while the tubes were straight lines and the tone
    // controls a later amp's.) The Vib-Trem channel is 6.4 dB under the Normal one at 1 kHz, as before. The
    // note is 0.87 mV, so the Brilliant channel's 64 dB at 4 kHz is still small at the speaker.
    constexpr float quiet = 0.0002f;
    const auto under = [&](const Volumes& v, double hz) {
        return levelOf(v, hz, quiet) - levelOf({.brilliant = 5.0f}, hz, quiet);
    };
    CHECK(levelOf({.brilliant = 5.0f}, 1000.0, quiet) > -60.0f); // heard, at this quiet note
    CHECK(under({.normal = 5.0f}, 1000.0) == Catch::Approx(-9.0).margin(0.7));
    CHECK(under({.vibTrem = 5.0f}, 1000.0) == Catch::Approx(-15.4).margin(0.7));
    CHECK(under({.normal = 5.0f}, 82.0) == Catch::Approx(-2.1).margin(0.7));
    CHECK(under({.normal = 5.0f}, 4000.0) == Catch::Approx(-12.7).margin(0.7));
    // The Vib-Trem channel's capacitors thin its lows: beside the Normal channel, which has no tone
    // circuit, it has 12.3 dB less of a low E than of 1 kHz.
    const float thinned = levelOf({.vibTrem = 5.0f}, 82.0) - levelOf({.vibTrem = 5.0f}, 1000.0),
                plain = levelOf({.normal = 5.0f}, 82.0) - levelOf({.normal = 5.0f}, 1000.0);
    CHECK(thinned - plain == Catch::Approx(-12.3).margin(1.5));
}

TEST_CASE("A channel turned right down is silent, and one turned up is heard", "[amps][channels]")
{
    CHECK(levelOf({}, 1000.0) < -150.0f);
    for (const Volumes& one : {Volumes{.brilliant = 10.0f}, Volumes{.normal = 10.0f}, Volumes{.vibTrem = 10.0f}})
    {
        const float is = levelOf(one, 1000.0);
        CHECK(std::isfinite(is));
        CHECK(is > -60.0f);
    }
}

TEST_CASE("The vibrato sways the pitch at the speed switch's three speeds", "[amps][channels]")
{
    const double sr = GENERATE(44100.0, 48000.0, 96000.0);
    const std::array<double, 3> hz{6.4, 8.0, 9.5}; // where the oscillator's parts put them
    for (int speed = 0; speed < 3; ++speed)
    {
        INFO("speed " << speed << " at " << sr);
        const Sway s = swayOf(speed, false, true, sr);
        CHECK(s.perSecond == Catch::Approx(hz[static_cast<std::size_t>(speed)]).margin(0.5));
        CHECK(s.phaseSwing > 1.2); // the two networks are 105 degrees apart at 1 kHz
    }
}

TEST_CASE("Switched to Trem the loudness sways and the pitch holds; with the foot switch off nothing moves",
          "[amps][channels]")
{
    const Sway trem = swayOf(1, true, true, 48000.0);
    CHECK(trem.phaseSwing < 0.2);
    CHECK(trem.levelSwingDb > 6.0);
    CHECK(trem.perSecond == Catch::Approx(8.0).margin(0.5));
    const Sway still = swayOf(1, false, false, 48000.0);
    CHECK(still.phaseSwing < 0.05);
    CHECK(still.levelSwingDb < 0.2);
}

namespace {

// One volume at 5 and the other shut, on an amp with two: how loud a note comes out that is too quiet
// to bend in any tube.
// What a capacitor across a 1M volume pot lifts at `hz`, in dB, with the pot letting `passedDb` through:
// the pot's upper part and the capacitor side by side, over its lower part.
float capacitorLiftDb(float farads, float passedDb, double hz)
{
    if (farads <= 0.0f)
        return 0.0f;
    const double passed = std::pow(10.0, passedDb / 20.0);
    const double zeroHz = 1.0 / (2.0 * std::numbers::pi * (1.0 - passed) * 1.0e6 * farads);
    const std::complex<double> up(1.0, hz / zeroHz), down(1.0, hz * passed / zeroHz);
    return static_cast<float>(20.0 * std::log10(std::abs(up / down)));
}
// The same for an amp with its volume at noon.
float brightAtNoonDb(const AmpModel& model, double hz)
{
    return capacitorLiftDb(model.brightFarads, 20.0f * std::log10(model.volumeShare(0.5f)), hz);
}

float aloneDb(const char* type, bool normal, double hz)
{
    AmpBlock amp(ampNamed(type));
    set(amp, "gain", normal ? 0.0f : 5.0f);
    set(amp, "volume2", normal ? 5.0f : 0.0f);
    Runner r(amp);
    auto x = sine(hz, 0.00005f, 1.5);
    CHECK(r.run(x) == 0);
    return dbOf(toneBetween(x, 0, hz, 0.75, 1.5));
}

} // namespace

TEST_CASE("A Normal channel is against the bright one what the amp's parts make it", "[amps][channels]")
{
    // Normal minus bright in dB at 110 Hz and at 4 kHz, computed from each drawing with both volumes at noon
    // and no capacitor on the bright volume. Where the drawing has that capacitor, what it lifts at noon
    // comes off as well; an amp with a bright shelf instead has 0.6 of it there.
    struct Case
    {
        const char* type;
        float lows, treble;
    };
    const auto c = GENERATE(Case{"amp.bramble", 0.0f, 0.0f}, Case{"amp.tarpit", -0.1f, -15.2f},
                            Case{"amp.highmoor", 9.2f, -3.0f}, Case{"amp.haystack", -0.8f, -5.8f});
    INFO(c.type);
    const auto& model = ampNamed(c.type);
    const float bright = aloneDb(c.type, false, 110.0), normal = aloneDb(c.type, true, 110.0);
    CHECK(bright > -110.0f); // there, 60 dB under a played note
    CHECK(normal - bright == Catch::Approx(c.lows - brightAtNoonDb(model, 110.0)).margin(1.0));
    const float own = model.secondInput->keepsBright ? 0.0f : 0.6f * model.brightDb + brightAtNoonDb(model, 4000.0);
    CHECK(aloneDb(c.type, true, 4000.0) - aloneDb(c.type, false, 4000.0) == Catch::Approx(c.treble - own).margin(1.5));
}

TEST_CASE("Either volume shut leaves the other channel; both shut is silence", "[amps][channels]")
{
    const char* type =
        GENERATE("amp.bramble", "amp.amberline", "amp.foxglove", "amp.tarpit", "amp.highmoor", "amp.haystack");
    INFO(type);
    AmpBlock amp(ampNamed(type));
    set(amp, "gain", 0.0f);
    set(amp, "volume2", 0.0f);
    Runner r(amp);
    auto x = sine(1000.0, 0.05f, 1.0);
    r.run(x);
    CHECK(rmsDb(x, 0, 0.5, 1.0) < -150.0f);
    CHECK(aloneDb(type, true, 1000.0) > -110.0f);
    CHECK(aloneDb(type, false, 1000.0) > -110.0f);
}

namespace {

// A reverb amp's Normal channel alone (or its Vibrato channel alone), with the reverb off so no echo
// colours the note: how loud a quiet note comes out, after `turn` has set any other knobs.
template <typename Turn> float reverbAmpDb(const char* type, bool normal, double hz, Turn turn)
{
    AmpBlock amp(ampNamed(type));
    set(amp, "gain", 5.0f);
    set(amp, "volume2", 5.0f);
    set(amp, "input", normal ? 0.0f : 2.0f);
    set(amp, "reverb", 0.0f);
    turn(amp);
    Runner r(amp);
    auto x = sine(hz, 0.00005f, 1.5);
    CHECK(r.run(x) == 0);
    return dbOf(toneBetween(x, 0, hz, 0.75, 1.5));
}
float reverbAmpDb(const char* type, bool normal, double hz)
{
    return reverbAmpDb(type, normal, hz, [](AmpBlock&) {});
}

} // namespace

TEST_CASE("A reverb amp's Normal channel is 3 dB under its Vibrato channel", "[amps][channels]")
{
    // From the AB763 drawing solved as one circuit: the Vibrato channel loses 27 dB in the 3.3M that mixes in
    // the reverb and gains 31 dB in the tube after it, which has the Intensity pot's 50k on its plate; the
    // Normal channel has neither. Grid for grid it is 3.15 dB under at 1 kHz, 2.9 at 110 Hz, 5.0 at 4 kHz and
    // 7.9 at 8 kHz.
    const char* type = GENERATE("amp.porchlight", "amp.silverbell");
    INFO(type);
    // Porchlight's Vibrato volume also has a 47 pF capacitor with no switch, which the Normal one lacks.
    const auto& model = ampNamed(type);
    const auto under = [&](double hz, double drawn) {
        const bool soldered = AmpBlock(model).params().indexOf("bright") < 0;
        return Catch::Approx(drawn - (soldered ? brightAtNoonDb(model, hz) : 0.0f));
    };
    const float vibrato = reverbAmpDb(type, false, 1000.0);
    CHECK(vibrato > -110.0f);
    CHECK(reverbAmpDb(type, true, 1000.0) - vibrato == under(1000.0, -3.15).margin(0.7));
    CHECK(reverbAmpDb(type, true, 110.0) - reverbAmpDb(type, false, 110.0) == under(110.0, -2.9).margin(2.5));
    // The 10 pF across the 3.3M lifts the Vibrato channel's treble, less what the next tube's own
    // capacitance takes back. At 8 kHz the amp is 1.2 dB off the whole circuit.
    CHECK(reverbAmpDb(type, true, 4000.0) - reverbAmpDb(type, false, 4000.0) == under(4000.0, -5.0).margin(0.8));
    CHECK(reverbAmpDb(type, true, 8000.0) - reverbAmpDb(type, false, 8000.0) == under(8000.0, -7.9).margin(1.3));
}

TEST_CASE("The Normal channel's own tone knobs and bright switch work, and only on it", "[amps][channels]")
{
    const char* type = GENERATE("amp.porchlight", "amp.silverbell");
    INFO(type);
    const auto with = [&](const char* id, float value, bool normal, double hz) {
        return reverbAmpDb(type, normal, hz, [&](AmpBlock& amp) { set(amp, id, value); });
    };
    CHECK(with("treble2", 10.0f, true, 4000.0) - with("treble2", 0.0f, true, 4000.0) > 6.0f);
    CHECK(with("bass2", 10.0f, true, 110.0) - with("bass2", 0.0f, true, 110.0) > 6.0f);
    CHECK(std::abs(with("treble2", 10.0f, false, 4000.0) - with("treble2", 0.0f, false, 4000.0)) < 0.1f);
    CHECK(std::abs(with("treble", 10.0f, true, 4000.0) - with("treble", 0.0f, true, 4000.0)) < 0.1f);
    CHECK(with("treble2", 0.0f, true, 4000.0) > -130.0f); // still there with the knob shut
    if (std::string_view(type) == "amp.silverbell")
    {
        CHECK(with("middle2", 10.0f, true, 500.0) - with("middle2", 0.0f, true, 500.0) > 6.0f);
        CHECK(with("bright2", 1.0f, true, 4000.0) - with("bright2", 0.0f, true, 4000.0) > 2.0f);
        CHECK(std::abs(with("bright2", 1.0f, false, 4000.0) - with("bright2", 0.0f, false, 4000.0)) < 0.1f);
    }
}

TEST_CASE("The lead goes in one socket: the second is half as loud, and the other channel hears nothing",
          "[amps][channels]")
{
    // Read off the AB763, AA1164, 5F1 and 5F2-A drawings: socket 2 reaches the tube through 68k with 68k to
    // ground.
    const char* type =
        GENERATE("amp.porchlight", "amp.silverbell", "amp.lamplight", "amp.littleember", "amp.hearthlight");
    INFO(type);
    const bool two = ampNamed(type).secondChannel != nullptr;
    const bool springs = ampNamed(type).reverbInto >= 0;
    const auto from = [&](float socket, const char* shut = nullptr) {
        AmpBlock amp(ampNamed(type));
        if (two)
            set(amp, "volume2", 5.0f);
        if (springs)
            set(amp, "reverb", 0.0f);
        set(amp, "input", socket);
        if (shut != nullptr)
            set(amp, shut, 0.0f);
        Runner r(amp);
        auto x = sine(1000.0, 0.00005f, 1.5);
        CHECK(r.run(x) == 0);
        return dbOf(toneBetween(x, 0, 1000.0, 0.75, 1.5));
    };
    const float last = two ? 3.0f : 1.0f;
    CHECK(from(last - 1.0f) > -110.0f);
    CHECK(from(last) - from(last - 1.0f) == Catch::Approx(-6.02).margin(0.1));
    if (two)
    {
        CHECK(from(0.0f) > -110.0f);
        CHECK(from(1.0f) - from(0.0f) == Catch::Approx(-6.02).margin(0.1));
        // In a Vibrato socket only the Vibrato volume is heard, and in a Normal one only the Normal volume.
        CHECK(from(2.0f, "gain") < -160.0f);
        CHECK(from(0.0f, "volume2") < -160.0f);
        CHECK(std::abs(from(2.0f, "volume2") - from(2.0f)) < 0.05f);
        CHECK(std::abs(from(0.0f, "gain") - from(0.0f)) < 0.05f);
    }
}
