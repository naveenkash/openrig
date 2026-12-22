#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <string>
#include <vector>

namespace openrig::dsp {

// A guitar or bass cabinet described by its acoustic traits. OpenRig's
// built-in cabinets are generated from these, not recorded, so they carry no
// third-party IR content.
struct CabDesign
{
    int cones = 1;
    double coneInches = 12.0;
    bool openBack = false;
    double resonanceHz = 100.0; // speaker-in-box low resonance
    double resonanceQ = 1.4;
    double midDipHz = 500.0; // boxy lower-mid dip
    double midDipDb = -2.0;
    double presenceHz = 2500.0; // upper-mid peak of the cone
    double presenceDb = 4.0;
    double breakupHz = 2000.0; // cone breakup ripple starts here
    double rippleDb = 3.0;
    double topHz = 5500.0; // main high roll-off
    unsigned seed = 1;     // shapes the breakup ripple; fixed per cabinet
    double valleyHz = 0.0; // a dip just under the presence peak; 0 = none
    double valleyDb = 0.0;
};

// Mic models. Presets store the index, so new ones go at the end.
enum class Mic {
    Dynamic,        // the classic cab dynamic: tight, upper-mid bite
    Condenser,      // large diaphragm: full and even
    Ribbon,         // smooth, rolled-off top, big lows up close
    DynamicBroad,   // a broader dynamic: fuller lows, presence higher up
    SmallCondenser, // bright and detailed, little proximity effect
    VintageRibbon,  // darker and rounder than the modern ribbon
    SideDynamic,    // a flat side-address dynamic: brighter and more open than the classic
    KickDynamic,    // a big-diaphragm dynamic: deep lows, a click on top
    Broadcast,      // a speech dynamic: flat, thick and smooth
    WarmCondenser,  // a large condenser with a gentle top
    TubeCondenser,  // a large tube condenser: rich lows, sparkling air
    ActiveRibbon,   // a ribbon that keeps more of its top
    Bullet,         // a harmonica mic: all midrange
    Measurement,    // an omni: flat, and no proximity effect
    Count
};
const std::vector<std::string>& micNames();

// A mic's response on axis, as the few shapes that make it up.
struct MicTraits
{
    const char* name;
    double peakHz, peakOctaves, peakDb;       // presence peak
    double warmthHz, warmthOctaves, warmthDb; // broad low lift
    double airHz, airSlope, airDb;            // a shelf in the highs
    double tiltHz, tiltDb, tiltFloorDb;       // falls this much an octave above tiltHz, no further than the floor
    double topHz, bottomHz;                   // where the response ends; 0 = beyond hearing
    double proximityHz, proximityDb;          // the low lift with the mic on the grille
};
const MicTraits& micTraits(Mic mic) noexcept;

struct MicSetup
{
    Mic mic = Mic::Dynamic;
    double position = 0.3; // 0 = centre of the cone (bright) .. 1 = edge (dark)
    double distance = 0.1; // 0 = on the grille .. 1 = about half a metre back
    bool angled = false;   // 45 degrees off-axis: a softer top and presence
};

// Replacement speakers (F8, Speaker Swap). Index 0 keeps the cabinet's own.
// Presets store the index, so new ones go at the end.
struct SpeakerInfo
{
    std::string name;
    std::string description;
    double resonanceScale = 1.0; // multiplies the cab's low resonance
    double presenceHz = 0.0, presenceDb = 0.0;
    double breakupHz = 0.0, rippleDb = 0.0, topHz = 0.0;
    double midDipDb = 0.0; // added to the cab's own dip
    unsigned seed = 0;
    double valleyHz = 0.0, valleyDb = 0.0;
};
const std::vector<SpeakerInfo>& speakers();
// The cabinet with one of speakers() fitted (0 = as designed).
CabDesign withSpeaker(const CabDesign& cab, int speaker);

// Where the cones sit on the baffle, in inches from its centre (x right,
// y up). Order: left to right, then top to bottom.
struct Point
{
    double x = 0.0, y = 0.0;
};
std::vector<Point> coneCentres(const CabDesign& cab);
double coneRadiusInches(const CabDesign& cab);

// A mic in front of a cabinet (F8): aimed at one cone, offset from its
// centre by x and y (in cone radii, -1..1), some distance back.
struct MicPlacement
{
    Mic mic = Mic::Dynamic;
    int cone = 0;
    double x = 0.3, y = 0.0;
    double distance = 0.1; // as MicSetup
    bool angled = false;
};
double distanceMetres(double distance) noexcept; // MicSetup distance -> metres
// How loud each cone is in the mic relative to the cone it faces (1), from
// the path lengths and the mic's cardioid pattern. The UI's bleed glow uses
// the same formula (src/ui/src/gear/cabGeometry.ts).
std::vector<double> coneGains(const CabDesign& cab, const MicPlacement& m);

// One placed mic's impulse response at sampleRate, mono: the cone it faces,
// bleed from the other cones (each with its own speaker, delayed by the
// extra path), a floor reflection and a short ambience tail. The direct
// sound arrives after the air gap, with fractional-sample accuracy, so two
// mics at different distances comb-filter as real ones do. Not normalised.
juce::AudioBuffer<float> synthesiseMic(const CabDesign& cab, const std::vector<int>& coneSpeakers,
                                       const MicPlacement& m, double sampleRate = 48000.0);

// Magnitude response in dB at a frequency (for tests and UI curves).
double cabMagnitudeDb(const CabDesign& cab, const MicSetup& mic, double freq);

// The cabinet's impulse response at sampleRate: minimum phase, plus a floor
// reflection and a short room tail that grow with mic distance. Mono, about
// 85 ms. Not normalised.
juce::AudioBuffer<float> synthesiseCab(const CabDesign& cab, const MicSetup& mic, double sampleRate = 48000.0);

} // namespace openrig::dsp
