// Every drive pedal's circuit traits, in browser order. The notes say what
// each does; SOURCES.md has the circuits, and which numbers are estimates.
#include "gear/stomps/DrivePedals.h"

namespace openrig::gear {

namespace {
// Type, name, description; clip; high-pass Hz; push Hz, dB; gain min, max;
// second stage dB; headroom; clean; scoop Hz, dB; fizz Hz; body Hz; output
// trim; then lows kept, high-pass Hz at no Drive, dark Hz, thin Hz, and the low
// and high peaks (Hz, dB, Q).
// clang-format off: one pedal is two lines, not ten
const std::vector<DriveModel> models{
    {"boost.clean", "Clean Boost", "Louder without changing the sound: drives the amp, not itself.",
     Clip::Soft, 10, 1000, 0, 0, 10, 0, 4, 0, 1000, 0, 20000, 200, 0},
    // 5 nF into the transistor, so everything under 2.6 kHz falls away.
    {"boost.treble", "Treble Boost", "Thins the lows and pushes the top, to wake up a dark amp.",
     Clip::Uneven, 2600, 3000, 0, 12, 38, 0, 1.2f, 0, 1000, 0, 14000, 300, -8},
    // Flat, then about 6 dB up on top; one transistor.
    {"boost.tape", "Tape Boost", "The front end of an old tape echo: a little fatter, a little brighter, never plain.",
     Clip::Uneven, 10, 6500, 5, 2, 20, 0, 1.6f, 0, 1000, 0, 13000, 160, -7.5f, 0, 0, 7200},
    // Flat at low Drive and tilting up as it rises; four diodes behind 6.8k, so it only half clips.
    {"drive.open", "Open Drive", "Transparent overdrive: your own tone, with a little grit.",
     Clip::Soft, 700, 1500, 0, 6, 38, 0, 0.7f, 0.4f, 1000, 0, 9000, 180, -9, 0.15f, 60},
    // Two gain stages into red LEDs, then an amp's own dip.
    {"drive.stack", "Stack Drive", "A cranked rock amp in a pedal: open, loud mids and a hard edge.",
     Clip::Hard, 723, 900, 0, 16, 52, 0, 0.9f, 0, 1200, -5, 9000, 150, -8, 0.12f},
    // Germanium diodes, a peak at 1 kHz, 23 dB up at noon and 47 at most, and clean mixed
    // back under it: solved from the parts, 7 dB more with Drive down and 3 less with it up.
    {"drive.gold", "Gold Drive", "Smooth, sweet lead overdrive with a rounded top.",
     Clip::Hard, 300, 1000, 5, -6, 42, 0, 0.35f, 0.35f, 700, 0, 7500, 200, -9, 0.1f, 0, 20000, 0, {}, {}, 0.7f, 7, -3},
    // 928 Hz, but only a step down to unity; hard and a little lopsided.
    {"drive.wide", "Wide Drive", "Big and open: hits like a loud combo and keeps all of your low end.",
     Clip::Uneven, 928, 1100, 0, 19, 46, 0, 0.6f, 0.05f, 1100, 0, 9000, 140, -11.5f, 0.12f, 40},
    // 796 Hz into two starved tubes, and an amp-type dip at 860 Hz.
    {"drive.valve", "Valve Drive", "A real valve's worth of warmth: soft, creamy and uneven, for singing solos.",
     Clip::Uneven, 796, 1450, 3, 12, 44, 12, 0.45f, 0, 860, -6, 6500, 170, -8, 0.1f, 0, 20000, 0, {90, 7, 0.6f}},
    // Three transistors in a row, tight below 930 Hz, dark above 3.4 kHz.
    {"drive.brown", "Brown Drive", "Hot-rodded eighties rock: saturated, springy and thick in the middle.",
     Clip::Uneven, 930, 1000, 3, 16, 50, 14, 0.4f, 0, 750, 0, 4200, 130, -9, 0.08f, 0, 20000, 0, {110, 7, 0.6f}},
    // The bass cut climbs from 3 to 720 Hz with Drive.
    {"dist.raspy", "Raspy Distortion", "Two small diodes and not much else: a thin, dry, buzzing snarl.",
     Clip::Hard, 720, 1500, 0, 6, 46.5f, 0, 0.35f, 0, 900, 0, 12000, 220, -5, 0, 5},
    // A transistor booster into hard diodes, then a deep notch at 500 Hz.
    {"dist.classic", "Distortion", "Straight-ahead hard-clipped distortion with a sharp attack.",
     Clip::Hard, 72, 1000, 0, 24, 58, 0, 0.7f, 0, 500, -10, 7200, 160, -6, 0, 72},
    // 1.5 kHz and 60 Hz gain legs, and a slow chip that dulls it at full gain.
    {"dist.grit", "Grit Distortion", "Gnarly, compressed distortion that turns into a fuzz at the top.",
     Clip::Hard, 1539, 1400, 0, 14, 56, 0, 0.65f, 0, 1200, 0, 6000, 180, -7, 0.12f, 0, 3000},
    // 36 dB at 950 Hz and dark above 677 Hz into the diodes, then peaks at 105 Hz and
    // 4.9 kHz, as simulated. The dip at 650 Hz is its Mid knob turned down.
    {"dist.scoop", "Scooped Metal", "Heavy, hollowed-out metal: big lows, no mids, cutting top.",
     Clip::Hard, 106, 950, 36, 0, 42, 0, 0.65f, 0, 650, -12, 9000, 110, -8, 0, 0, 677, 0, {105, 4.8f, 1.5f}, {4900, 9.8f, 1.4f}, 1.7f},
    {"dist.tight", "Tight Metal", "Precise high gain with trimmed lows, for fast palm mutes.",
     Clip::Hard, 320, 1500, 6, 18, 54, 8, 0.35f, 0, 1600, 3, 7500, 130, -7.5f},
    // +20 dB at 87 Hz and again from 950 to 1300 Hz.
    {"dist.saw", "Buzzsaw Metal", "Everything up full: the tearing, chainsaw grind of old-school death metal.",
     Clip::Hard, 185, 900, 0, 28, 58, 12, 0.6f, 0, 1100, 0, 9000, 95, -24, 0, 0, 3200, 0, {87, 20, 3.6f}, {1100, 22, 1.6f}},
    // A notch at 750 Hz before the clipping and a speaker-like dip at 470 Hz after it, from
    // simulations of the circuit and a near copy; Blend keeps the clean lows.
    {"dist.bass", "Bass Drive", "Growl on top, with your clean low end kept underneath.",
     Clip::Uneven, 72, 750, -24, 12.5f, 40, 0, 0.35f, 0.7f, 470, -11, 6000, 90, -5, 0, 0, 4800},
    // Nearly all the lows, 19 dB and up, two transistors.
    {"fuzz.round", "Round Fuzz", "Sixties fuzz: warm, woolly, and it cleans up as you play softer.",
     Clip::Uneven, 14, 500, 0, 19, 52, 0, 0.4f, 0, 500, 0, 6500, 150, -4.5f},
    // 36 to 60 dB through three uneven transistors; bass goes as Attack comes up.
    {"fuzz.bite", "Biting Fuzz", "Three transistors in a tin: brighter, louder and longer than a round fuzz.",
     Clip::Uneven, 470, 1000, 0, 26, 58, 8, 0.4f, 0, 1500, 0, 7200, 170, -8, 0, 215, 3800, 159},
    // Two starved stages that clip one side at once, and the lows cut afterwards.
    {"fuzz.wasp", "Wasp Fuzz", "Thin, nasal and furious: sixties garage fuzz that cuts through anything.",
     Clip::Uneven, 60, 2400, 0, 18, 52, 10, 0.35f, 0, 1900, 0, 11000, 260, -5, 0, 0, 20000, 1450},
    // Two soft stages of 23 and 25 dB, and a 1 kHz notch 6.5 dB deep.
    {"fuzz.wall", "Wall Fuzz", "Endless sustain behind a wide, scooped wall of fuzz.",
     Clip::Soft, 94, 700, 0, 20, 60, 24, 0.6f, 0, 1000, -6.5f, 6500, 120, -3, 0, 0, 1500},
    {"fuzz.torn", "Torn Fuzz", "A dying battery: notes rip, splutter and cut off short.",
     Clip::Gated, 90, 1200, 3, 24, 56, 0, 0.4f, 0, 900, 0, 7000, 150, -7},
    // A fuzz into a transformer and two diodes that fold it over.
    {"fuzz.octave", "Octave Fuzz", "Fuzz with a ringing octave above; best on single high notes.",
     Clip::Octave, 20, 900, 0, 24, 52, 0, 0.35f, 0, 1000, 0, 8000, 150, -6},
    // 20 dB down at 1.07 kHz.
    {"fuzz.canyon", "Canyon Fuzz", "Hollow, two-voiced fuzz: huge lows, a ghost octave and nothing in between.",
     Clip::Octave, 164, 400, 0, 22, 58, 12, 0.3f, 0, 1070, -20, 9000, 100, 12, 0, 0, 3500},
};
// clang-format on
} // namespace

const std::vector<DriveModel>& driveModels() { return models; }

} // namespace openrig::gear
