// The microphones and speakers a cabinet can be fitted with, as data.
#include "dsp/CabSynth.h"

#include <array>

namespace openrig::dsp {

namespace {
// Name; presence peak Hz, octaves, dB; warmth Hz, octaves, dB; air Hz,
// slope, dB; tilt Hz, dB an octave, floor dB; top Hz, bottom Hz; proximity
// Hz, dB. In the order of the Mic enum.
constexpr std::array<MicTraits, static_cast<std::size_t>(Mic::Count)> mics{{
    {"Dynamic", 6000, 0.7, 6.0, 100, 1, 0, 0, 0, 0, 0, 0, 0, 15000, 80, 150, 7.0},
    {"Condenser", 9000, 0.8, 2.5, 100, 1, 0, 0, 0, 0, 0, 0, 0, 17000, 20, 200, 3.0},
    {"Ribbon", 2500, 0.8, 1.5, 50, 1.0, 1.0, 0, 0, 0, 4000, 1.6, 4.0, 18000, 0, 180, 6.0},
    {"Broad Dynamic", 4500, 0.9, 7.0, 150, 1.2, 0, 9000, 1.5, 4.0, 0, 0, 0, 15500, 38, 200, 4.0},
    {"Small Condenser", 5000, 1, 0, 100, 1, 0, 7000, 1.5, 3.0, 0, 0, 0, 21000, 60, 200, 1.5},
    {"Vintage Ribbon", 5000, 1, 0, 90, 1.0, 2.0, 0, 0, 0, 1200, 3.4, 20.0, 0, 0, 170, 6.5},
    {"Side Dynamic", 4500, 0.7, 8.0, 100, 1, 0, 0, 0, 0, 0, 0, 0, 14500, 40, 120, 14.0},
    {"Kick Dynamic", 4000, 0.6, 6.0, 90, 0.8, 4.0, 9000, 1.5, 2.0, 0, 0, 0, 16000, 25, 100, 10.0},
    {"Broadcast Dynamic", 9000, 1.2, 2.5, 180, 1.4, 0, 0, 0, 0, 0, 0, 0, 17000, 45, 160, 0.5},
    {"Warm Condenser", 10000, 0.9, 1.5, 160, 1.3, 0, 0, 0, 0, 0, 0, 0, 16500, 60, 200, 4.0},
    {"Tube Condenser", 4800, 1.0, 2.0, 120, 1.2, 2.5, 10000, 2.0, 3.5, 0, 0, 0, 20000, 0, 190, 4.5},
    {"Active Ribbon", 3500, 0.9, 1.5, 120, 1.0, 1.0, 0, 0, 0, 3500, 2.0, 9.0, 18000, 0, 180, 4.5},
    {"Bullet", 2200, 1.2, 1.0, 100, 1, 0, 0, 0, 0, 0, 0, 0, 4300, 190, 200, 0},
    {"Measurement", 5000, 1, 0, 100, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 200, 0},
}};
} // namespace

const MicTraits& micTraits(Mic mic) noexcept
{
    const auto i = static_cast<std::size_t>(mic);
    return mics[i < mics.size() ? i : 0];
}

const std::vector<std::string>& micNames()
{
    static const auto names = [] {
        std::vector<std::string> all;
        for (const auto& m : mics)
            all.emplace_back(m.name);
        return all;
    }();
    return names;
}

const std::vector<SpeakerInfo>& speakers()
{
    // name, description, resonance scale, presence Hz/dB, breakup Hz, ripple dB, top Hz, mid dip dB, seed,
    // then the dip under the presence peak that most of them have: Hz, dB
    static const std::vector<SpeakerInfo> list{
        {"Cab Default", "The speakers the cabinet was designed around.", 1.0, 0, 0, 0, 0, 0, 0, 0},
        {"Warm 25", "A 25 W ceramic: mid-forward and soft on top, for classic rock.", 1, 2820, 6.7, 1500, 3.5, 5530,
         -0.5, 101, 1560, -2.3},
        {"Heavy 30", "A 60 W ceramic: strong, even mids and a firm push up top, so it cuts through.", 0.95, 2720, 4.9,
         2200, 4, 5020, -1.5, 103, 1300, -1.4},
        {"Alnico 15", "A low-power alnico: chimey and bright, and it breaks up early.", 1.1, 3060, 6, 2600, 2.5, 5730,
         -1, 107, 1500, -4.7},
        {"American 12", "Scooped mids and a sparkling top, for clean tones.", 1.05, 2700, 8, 2800, 2, 6500, -3, 109,
         1600, -3},
        {"Smooth 65", "A high-power ceramic: tight lows, hollow mids and a smooth top.", 0.9, 2710, 6, 2400, 1.5, 5600,
         -1, 113, 1400, -5.3},
        {"Bass Neo", "A neodymium bass driver: deep, even and clear.", 0.85, 1800, 2.0, 2400, 1.5, 4200, 0.0, 127},
        {"Vintage 20", "An old, low-power ceramic: woolly lows and early, gritty breakup.", 1.1, 2100, 5.5, 1300, 5.0,
         4700, 0.5, 131},
        {"Alnico 50", "A stronger alnico: sweet and compressed, with a rounder top.", 1, 3030, 5.1, 2300, 2, 5630, -0.5,
         137, 1480, -5.3},
        {"Ceramic 75", "Scooped mids and a sizzling edge, for modern rock.", 0.95, 2680, 6.1, 2700, 3.5, 5020, -3.5,
         139, 1310, -3},
        {"Classic 80", "Clear and punchy, with a firm low end and a quick attack.", 0.95, 2670, 5.9, 2300, 2, 5370, 0,
         149, 1310, -3.2},
        {"Thick 65", "Thick, low-voiced mids and a soft attack.", 0.92, 1700, 5.5, 1700, 2.5, 4600, 0.5, 151},
        {"Dark 100", "A heavy driver: level mids, one hard peak up top and a solid, controlled low end.", 0.85, 3500,
         6.4, 2500, 1.5, 5000, -0.5, 157, 0, 0},
        {"Bright 120", "A loud, clean driver with a metal dome: hard-edged and hi-fi.", 0.9, 4000, 5.0, 3400, 1.0, 7600,
         -2.0, 163},
        {"Blend 40", "A light neodymium driver: open, quick and even.", 1.0, 2900, 4.0, 2600, 1.5, 6000, -0.5, 167},
        {"Growl 60", "A rough upper midrange that makes distortion bite.", 1.0, 2400, 7.5, 1700, 5.5, 5000, -1.0, 173},
        {"Paper 8", "A little speaker with a thin cone: nasal and lo-fi.", 1.45, 2600, 7.0, 1400, 6.0, 4300, 1.5, 179},
        {"Field Coil 12", "A pre-war design: soft, dark and slow, with a gentle bloom.", 1.15, 1500, 3.5, 1200, 3.5,
         3600, 0.5, 181},
        {"Bass Ceramic", "A classic bass driver: thick low mids and a growl on top.", 0.8, 1500, 4.0, 1900, 2.5, 3500,
         0.5, 191},
        {"Full Range", "A wide, nearly flat driver for synths and acoustic guitars.", 0.8, 3500, 1.0, 5000, 0.8, 11000,
         1.0, 193},
    };
    return list;
}

} // namespace openrig::dsp
