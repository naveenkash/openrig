// The microphones and speakers a cabinet can be fitted with, as data.
#include "dsp/CabSynth.h"

#include <array>

namespace openrig::dsp {

namespace {
// Name; presence peak Hz, octaves, dB; warmth Hz, octaves, dB; air Hz,
// slope, dB; tilt Hz, dB an octave, floor dB; top Hz, bottom Hz; proximity
// Hz, dB. In the order of the Mic enum.
constexpr std::array<MicTraits, static_cast<std::size_t>(Mic::Count)> mics{{
    {"Dynamic", 5000, 0.7, 4.0, 100, 1, 0, 0, 0, 0, 0, 0, 0, 13000, 45, 220, 5.0},
    {"Condenser", 5000, 1, 0, 100, 1, 0, 9000, 2.0, 1.5, 0, 0, 0, 20000, 0, 200, 3.0},
    {"Ribbon", 5000, 1, 0, 110, 1.0, 1.5, 0, 0, 0, 1500, 2.6, 16.0, 0, 0, 180, 6.0},
    {"Broad Dynamic", 4200, 0.9, 3.0, 150, 1.2, 1.0, 0, 0, 0, 0, 0, 0, 15000, 35, 200, 4.0},
    {"Small Condenser", 5000, 1, 0, 100, 1, 0, 7000, 1.5, 3.0, 0, 0, 0, 21000, 60, 200, 1.5},
    {"Vintage Ribbon", 5000, 1, 0, 90, 1.0, 2.0, 0, 0, 0, 1200, 3.4, 20.0, 0, 0, 170, 6.5},
    {"Side Dynamic", 3600, 0.6, 5.0, 100, 1, 0, 8000, 2.0, 1.5, 0, 0, 0, 14500, 60, 210, 3.5},
    {"Kick Dynamic", 4500, 0.5, 5.5, 70, 0.8, 5.0, 0, 0, 0, 0, 0, 0, 10000, 28, 150, 5.0},
    {"Broadcast Dynamic", 3500, 1.2, 1.5, 180, 1.4, 2.5, 0, 0, 0, 6000, 1.5, 6.0, 15000, 40, 160, 2.0},
    {"Warm Condenser", 3000, 1.2, 1.0, 160, 1.3, 2.0, 0, 0, 0, 6500, 2.0, 8.0, 19000, 25, 200, 4.0},
    {"Tube Condenser", 4800, 1.0, 2.0, 120, 1.2, 2.5, 10000, 2.0, 3.5, 0, 0, 0, 20000, 0, 190, 4.5},
    {"Active Ribbon", 3500, 0.9, 1.5, 120, 1.0, 1.0, 0, 0, 0, 3500, 2.0, 9.0, 18000, 0, 180, 4.5},
    {"Bullet", 1800, 0.8, 7.0, 100, 1, 0, 0, 0, 0, 0, 0, 0, 5000, 220, 200, 1.0},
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
    // name, description, resonance scale, presence Hz/dB, breakup Hz, ripple dB, top Hz, mid dip dB, seed
    static const std::vector<SpeakerInfo> list{
        {"Cab Default", "The speakers the cabinet was designed around.", 1.0, 0, 0, 0, 0, 0, 0, 0},
        {"Warm 25", "A 25 W ceramic: mid-forward and soft on top, for classic rock.", 1.0, 1900, 5.0, 1500, 3.5, 4400,
         -0.5, 101},
        {"Heavy 30", "A 60 W ceramic with an aggressive upper-mid peak that cuts through.", 0.95, 2700, 6.5, 2200, 4.0,
         5200, -1.5, 103},
        {"Alnico 15", "A low-power alnico: chimey and bright, and it breaks up early.", 1.1, 3300, 4.0, 2600, 2.5, 6400,
         -1.0, 107},
        {"American 12", "Scooped mids and a sparkling top, for clean tones.", 1.05, 3000, 3.0, 2800, 2.0, 6800, -3.0,
         109},
        {"Smooth 65", "A high-power ceramic: tight lows and a smooth top.", 0.9, 2200, 3.0, 2400, 1.5, 5000, -1.0, 113},
        {"Bass Neo", "A neodymium bass driver: deep, even and clear.", 0.85, 1800, 2.0, 2400, 1.5, 4200, 0.0, 127},
        {"Vintage 20", "An old, low-power ceramic: woolly lows and early, gritty breakup.", 1.1, 2100, 5.5, 1300, 5.0,
         4700, 0.5, 131},
        {"Alnico 50", "A stronger alnico: sweet and compressed, with a rounder top.", 1.0, 2800, 3.5, 2300, 2.0, 5700,
         -0.5, 137},
        {"Ceramic 75", "Scooped mids and a sizzling edge, for modern rock.", 0.95, 3600, 6.0, 2700, 3.5, 6300, -3.5,
         139},
        {"Classic 80", "Flat and balanced, with nothing pushed forward.", 0.95, 2500, 2.0, 2300, 2.0, 5300, 0.0, 149},
        {"Thick 65", "Thick, low-voiced mids and a soft attack.", 0.92, 1700, 5.5, 1700, 2.5, 4600, 0.5, 151},
        {"Dark 100", "A heavy driver with a dark top and a solid, controlled low end.", 0.85, 2000, 3.0, 2500, 1.5,
         4100, -0.5, 157},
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
