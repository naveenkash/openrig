// Every built-in cabinet, described by its acoustic traits, in browser order.
#include "gear/cabs/BuiltInCab.h"

namespace openrig::gear {

namespace {

// Cones, their size in inches, open back; low resonance Hz and Q; lower-mid
// dip Hz and dB; presence Hz and dB; breakup Hz and ripple dB; top Hz;
// seed; the dip under the presence peak, Hz and dB.
dsp::CabDesign design(int cones, double inches, bool open, double res, double q, double dipHz, double dipDb,
                      double presHz, double presDb, double breakup, double ripple, double top, unsigned seed,
                      double valleyHz = 0, double valleyDb = 0)
{
    return {cones, inches, open, res, q, dipHz, dipDb, presHz, presDb, breakup, ripple, top, seed, valleyHz, valleyDb};
}

// Published resonances: tweed 69 Hz, chime 73 to 75, vintage 102 to 114, bright 115 to 118.
std::vector<CabInfo> guitarCabs()
{
    return {
        {"cab.open112", "Open 1x12", "1x12", "Open-back combo cab: airy and loose, with a wide sound.",
         design(1, 12, true, 95, 1.1, 450, -1.5, 2700, 6.5, 1800, 3.0, 6500, 11, 1600, -3)},
        {"cab.closed112", "Closed 1x12", "1x12", "Small sealed cab: tight, direct and thick in the mids.",
         design(1, 12, false, 105, 1.5, 520, -1.0, 2300, 4.5, 2000, 2.5, 5000, 13)},
        {"cab.tweed112", "Tweed 1x12", "1x12", "A thin old pine box: warm, woody and rattling along with you.",
         design(1, 12, true, 69, 1.0, 400, -2, 2100, 8, 1400, 4.5, 4500, 73)},
        {"cab.mini106", "Mini 1x6", "Small Combos", "A six-inch speaker in a lunchbox: all midrange, for lo-fi parts.",
         design(1, 6, true, 190, 1.6, 700, 1.5, 2900, 6.0, 1700, 5.0, 4600, 17)},
        {"cab.practice108", "Practice 1x8", "Small Combos", "Eight-inch practice amp cab: boxy, honky and close.",
         design(1, 8, true, 150, 1.5, 600, 0.5, 2700, 5.0, 1700, 4.5, 5000, 19)},
        {"cab.combo110", "Combo 1x10", "Small Combos", "One quick ten-inch speaker: snappy, with less low end.",
         design(1, 10, true, 120, 1.2, 520, -1.0, 2900, 4.5, 2000, 3.0, 5800, 21)},
        {"cab.studio212", "Studio 2x12", "2x12", "Closed 2x12: balanced and focused, a studio favourite.",
         design(2, 12, false, 90, 1.4, 500, -3.0, 2710, 6, 2400, 1.5, 5600, 23, 1400, -5.3)},
        {"cab.open212", "Open 2x12", "2x12", "Big open-back combo: wide, clear and bright for cleans.",
         design(2, 12, true, 88, 1.1, 400, -2.5, 2700, 6, 2600, 2.0, 6500, 57, 1600, -3)},
        {"cab.chime212", "Chime 2x12", "2x12", "Open 2x12 with ringing upper mids and a sweet, airy top.",
         design(2, 12, true, 74, 1.2, 420, -1.5, 3060, 6, 2400, 3.0, 5730, 29, 1500, -4.7)},
        {"cab.heavy212", "Heavy 2x12", "2x12",
         "Sealed 2x12 with aggressive speakers: thick, forward and nearly as big as a 4x12.",
         design(2, 12, false, 98, 1.6, 370, -1.5, 2720, 4.9, 2100, 4.0, 5020, 79, 1300, -1.4)},
        {"cab.open210", "Open 2x10", "10-inch", "Two open tens: punchy and bright, quick under the fingers.",
         design(2, 10, true, 110, 1.2, 500, -1.5, 2900, 4.0, 2200, 2.5, 6000, 31)},
        {"cab.open310", "Open 3x10", "10-inch", "Three open tens: a full, textured sound with a silky top.",
         design(3, 10, true, 100, 1.2, 480, -2.0, 2700, 3.5, 2100, 3.0, 5800, 59)},
        {"cab.open410", "Open 4x10", "10-inch", "Four open tens: big, warm lows and a fast, clear attack.",
         design(4, 10, true, 85, 1.2, 460, -2.0, 2600, 4.0, 2000, 3.0, 5900, 35)},
        {"cab.vintage412", "Vintage 4x12", "4x12", "Classic closed 4x12 with a warm, mid-forward voice.",
         design(4, 12, false, 108, 1.6, 550, -2.5, 2820, 6.7, 1600, 3.5, 5530, 37, 1560, -2.3)},
        {"cab.modern412", "Modern 4x12", "4x12", "Tight low end and a scooped, cutting top for high gain.",
         design(4, 12, false, 80, 1.9, 650, -4.0, 3200, 4.5, 2500, 3.0, 6200, 41)},
        {"cab.stage412", "Stage 4x12", "4x12", "High-power speakers that never flinch: wide, clear and hard-hitting.",
         design(4, 12, false, 76, 1.4, 520, -0.5, 3500, 3.0, 3000, 1.5, 6800, 83)},
        {"cab.bright412", "Bright 4x12", "4x12", "Hollow mids, big lows and a sizzling top: the eighties metal cab.",
         design(4, 12, false, 116, 1.7, 380, -2.5, 2680, 7, 2700, 4.0, 5020, 89, 1350, -4)},
        {"cab.slant412", "Slant 4x12", "4x12", "Angled front: more spread and a rougher, throatier midrange.",
         design(4, 12, false, 92, 1.5, 480, -1.0, 2400, 5.5, 1800, 4.5, 5000, 43)},
        {"cab.oversize412", "Oversized 4x12", "4x12", "An extra-deep 4x12: huge lows and a smooth, dark top.",
         design(4, 12, false, 68, 1.8, 600, -3.5, 2500, 5.0, 2100, 3.0, 5200, 61)},
        {"cab.open115", "Open 1x15", "15-inch", "One big open fifteen: round, woody and slow to break up.",
         design(1, 15, true, 65, 1.1, 420, -1.0, 2000, 3.0, 1500, 3.0, 4200, 49)},
    };
}

// The 8x10 is 3 dB down at 58 Hz and 10 dB down at 40, like the data sheet.
std::vector<CabInfo> bassCabs()
{
    return {
        {"cab.bass410", "Bass 4x10", "Bass", "Punchy bass cab with clear mids.",
         design(4, 10, false, 65, 1.3, 700, -2.0, 2200, 2.0, 2500, 2.0, 4500, 53)},
        {"cab.bass210", "Bass 2x10", "Bass", "Two quick tens: tight, punchy and easy to hear.",
         design(2, 10, false, 74, 1.4, 650, -0.5, 2500, 3.5, 2600, 2.5, 5000, 97)},
        {"cab.bass810", "Bass 8x10", "Bass", "The big stage stack: eight sealed tens, thick and hard-hitting.",
         design(8, 10, false, 76, 1.08, 750, -1.0, 2800, 1, 2200, 2.5, 5000, 57, 2300, -4)},
        {"cab.bass212", "Bass 2x12", "Bass", "Modern 2x12: full and even, with room for slap.",
         design(2, 12, false, 55, 1.2, 600, -2.0, 2600, 2.5, 2800, 1.5, 5600, 59)},
        {"cab.bass115", "Bass 1x15", "Bass", "Deep, round single 15-inch bass cab.",
         design(1, 15, false, 50, 1.2, 400, -1.0, 1500, 2.0, 1200, 2.5, 2800, 61)},
        {"cab.bass215", "Bass 2x15", "Bass", "Two fifteens: a wide, soft low end that moves a lot of air.",
         design(2, 15, false, 45, 1.3, 450, -1.5, 1700, 2.5, 1400, 2.5, 3200, 67)},
        {"cab.bass118", "Bass 1x18", "Bass", "One eighteen: sub-heavy weight under everything else.",
         design(1, 18, false, 36, 1.4, 350, -1.0, 1200, 2.0, 1000, 2.5, 2300, 71)},
        {"cab.horn118", "Folded Horn 1x18", "Bass",
         "An eighteen firing through a folded horn: a deep, hollow honk that carries.",
         design(1, 18, false, 48, 1.8, 240, -4.0, 850, 5.0, 900, 4.5, 2700, 101)},
    };
}

} // namespace

const std::vector<CabInfo>& builtInCabs()
{
    static const auto cabs = [] {
        auto all = guitarCabs();
        for (auto& c : bassCabs())
            all.push_back(std::move(c));
        return all;
    }();
    return cabs;
}

} // namespace openrig::gear
