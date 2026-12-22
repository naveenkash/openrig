#include "presets/NgrrImport.h"

#include "engine/FileRef.h"
#include "engine/Rig.h"
#include "gear/Registry.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <memory>

namespace openrig::presets {

using json = nlohmann::json;

namespace {

// ---------------------------------------------------------------- container

constexpr std::size_t kMaxXmlBytes = 64u * 1024u * 1024u;
constexpr int kMaxIrSamples = 4'000'000;

std::uint32_t le32(const char* p) noexcept
{
    const auto* b = reinterpret_cast<const unsigned char*>(p);
    return static_cast<std::uint32_t>(b[0]) | static_cast<std::uint32_t>(b[1]) << 8 |
           static_cast<std::uint32_t>(b[2]) << 16 | static_cast<std::uint32_t>(b[3]) << 24;
}

// ------------------------------------------------------------- translation

// "Hot Solo+" -> "hotsolo": names are matched without case, spaces or signs.
std::string key(const juce::String& s)
{
    std::string out;
    for (const auto c : s.toStdString())
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            out.push_back(c);
        else if (c >= 'A' && c <= 'Z')
            out.push_back(static_cast<char>(c - 'A' + 'a'));
    return out;
}

enum class Role {
    Amp,
    Cab,
    Effect,
    Convolution, // a cab when it holds its own IR and passes no dry signal
    Tool         // the other program's looper and so on: nothing to translate
};

struct GearMap
{
    const char* source; // key() of the component's name
    Role role;
    const char* type; // OpenRig gear ("" for Cab: it follows the amp)
};

// The other program's components and the nearest kind of gear here. The
// names are the ones its files use, checked against a catalogue of all 147
// components of version 7 (github.com/aleivag/ngrr, MIT, built from saved
// presets). A component that isn't listed has no counterpart here and is
// reported as left out, as is any name a later version adds.
const GearMap kGear[] = {
    // Amps, by character.
    {"twangreverb", Role::Amp, "amp.clearwater"},
    {"jazzamp", Role::Amp, "amp.clearwater"},
    {"reverbdelight", Role::Amp, "amp.clearwater"},
    {"tweedman", Role::Amp, "amp.clearwater"},
    {"acbox", Role::Amp, "amp.amberline"},
    {"acboxxv", Role::Amp, "amp.amberline"},
    {"chicago", Role::Amp, "amp.amberline"},
    {"citrus", Role::Amp, "amp.amberline"},
    {"coolplex", Role::Amp, "amp.amberline"},
    {"hotplex", Role::Amp, "amp.amberline"},
    {"jump", Role::Amp, "amp.amberline"},
    {"lead800", Role::Amp, "amp.amberline"},
    {"plex", Role::Amp, "amp.amberline"},
    {"highwhite", Role::Amp, "amp.amberline"},
    {"tweeddelight", Role::Amp, "amp.amberline"},
    {"fireseeker", Role::Amp, "amp.amberline"},
    {"firebreather", Role::Amp, "amp.amberline"},
    {"hotsolo", Role::Amp, "amp.redline"},
    {"van51", Role::Amp, "amp.redline"},
    {"superfast100", Role::Amp, "amp.redline"},
    {"gratifier", Role::Amp, "amp.ironclad"},
    {"ultrasonic", Role::Amp, "amp.ironclad"},
    {"rammfire", Role::Amp, "amp.ironclad"},
    {"bassinvader", Role::Amp, "amp.deepwell"},
    {"basspro", Role::Amp, "amp.deepwell"},
    {"bassrage", Role::Amp, "amp.deepwell"},
    // Cabinets: the cab OpenRig pairs with the amp.
    {"cabinetirloader", Role::Cab, ""},
    {"controlroom", Role::Cab, ""},
    {"controlroompro", Role::Cab, ""},
    {"matchedcabinet", Role::Cab, ""},
    {"matchedcabinetpro", Role::Cab, ""},
    {"digitallofi", Role::Effect, "rack.crusher"},
    {"transientmaster", Role::Effect, "rack.transient"},
    {"gater", Role::Effect, "rack.gater"},
    {"noisemachine", Role::Effect, "rack.noise"},
    {"resochord", Role::Effect, "rack.resonator"},
    {"graindelay", Role::Effect, "rack.graindelay"},
    {"reversegrain", Role::Effect, "rack.scrub"},
    {"traktorsreversegrain", Role::Effect, "rack.scrub"},
    {"beatslicer", Role::Effect, "rack.slicer"},
    {"traktorsbeatslicer", Role::Effect, "rack.slicer"},
    {"beatmasher", Role::Effect, "rack.stutter"},
    {"traktorsbeatmasher", Role::Effect, "rack.stutter"},
    {"freak", Role::Effect, "rack.ringmod"},
    {"stereotune", Role::Effect, "rack.enhancer"},
    {"cabinetsmics", Role::Cab, ""},
    {"cabpanel", Role::Cab, ""},
    // Drive.
    {"bigfuzz", Role::Effect, "overdrive"},
    {"bite", Role::Effect, "overdrive"},
    {"cat", Role::Effect, "overdrive"},
    {"chainsaw", Role::Effect, "overdrive"},
    {"demon", Role::Effect, "overdrive"},
    {"dirt", Role::Effect, "overdrive"},
    {"distortion", Role::Effect, "overdrive"},
    {"fuzz", Role::Effect, "overdrive"},
    {"gainbooster", Role::Effect, "overdrive"},
    {"ivpstomp", Role::Effect, "overdrive"},
    {"kolor", Role::Effect, "overdrive"},
    {"mezone", Role::Effect, "overdrive"},
    {"mulhollanddrive", Role::Effect, "overdrive"},
    {"redfuzz", Role::Effect, "overdrive"},
    {"seattlefuzz", Role::Effect, "overdrive"},
    {"skreamer", Role::Effect, "overdrive"},
    {"skreamerdeluxe", Role::Effect, "overdrive"},
    {"sledgehammer", Role::Effect, "overdrive"},
    {"transamp", Role::Effect, "overdrive"},
    {"treblebooster", Role::Effect, "overdrive"},
    // Dynamics.
    {"noisegate", Role::Effect, "gate"},
    {"noisereduction", Role::Effect, "gate"},
    {"fastcomp", Role::Effect, "compressor"},
    {"stompcompressor", Role::Effect, "compressor"},
    {"tubecompressor", Role::Effect, "compressor"},
    {"supercharger", Role::Effect, "compressor"},
    {"superchargergt", Role::Effect, "compressor"},
    {"vc76", Role::Effect, "rack.fet"},
    {"vc2a", Role::Effect, "rack.opto"},
    {"vc160", Role::Effect, "rack.varimu"},
    {"solidbuscomp", Role::Effect, "rack.varimu"},
    {"soliddynamics", Role::Effect, "rack.varimu"},
    {"limiter", Role::Effect, "rack.limiter"},
    {"maximizer", Role::Effect, "rack.limiter"},
    {"volumepedal", Role::Effect, "volume"},
    // EQ and filters.
    {"eqgraphic", Role::Effect, "rack.graphic10"},
    {"eqparametric", Role::Effect, "rack.parametric"},
    {"eqshelving", Role::Effect, "rack.parametric"},
    {"customeq", Role::Effect, "rack.parametric"},
    {"solideq", Role::Effect, "rack.parametric"},
    {"crywah", Role::Effect, "wah"},
    {"realwah", Role::Effect, "wah"},
    {"talkwah", Role::Effect, "wah"},
    {"wahwah", Role::Effect, "wah"},
    {"autofilter", Role::Effect, "rack.filter"},
    {"profilter", Role::Effect, "rack.filter"},
    {"filterbank", Role::Effect, "rack.filter"},
    {"doppelfilter", Role::Effect, "rack.filter"},
    {"driver", Role::Effect, "rack.filter"},
    {"formantfilter", Role::Effect, "rack.filter"},
    {"peakfilter", Role::Effect, "rack.filter"},
    // Modulation and pitch.
    {"choral", Role::Effect, "rack.ensemble"},
    {"ensemble", Role::Effect, "rack.ensemble"},
    {"electriclady", Role::Effect, "rack.flanger"},
    {"flanger", Role::Effect, "rack.flanger"},
    {"flair", Role::Effect, "rack.flanger"},
    {"phasernine", Role::Effect, "rack.phaser"},
    {"stonedphaser", Role::Effect, "rack.phaser"},
    {"phasis", Role::Effect, "rack.phaser"},
    {"rotator", Role::Effect, "rack.rotary"},
    {"tremolo", Role::Effect, "rack.autopan"},
    {"tapewobble", Role::Effect, "chorus"},
    {"vintagevibrato", Role::Effect, "chorus"},
    {"ringmodulator", Role::Effect, "rack.ringmod"},
    {"ringmod", Role::Effect, "rack.ringmod"},
    {"harmonicsynthesizer", Role::Effect, "rack.pitch"},
    {"oktaver", Role::Effect, "rack.pitch"},
    {"pitchpedal", Role::Effect, "rack.pitch"},
    {"transposestretch", Role::Effect, "rack.pitch"},
    // Delay and reverb.
    {"delayman", Role::Effect, "delay"},
    {"replikagr", Role::Effect, "delay"},
    {"traktordelay", Role::Effect, "delay"},
    {"tapeecho", Role::Effect, "rack.tapeecho"},
    {"psychedelay", Role::Effect, "rack.stereodelay"},
    {"quaddelay", Role::Effect, "rack.stereodelay"},
    {"twindelay", Role::Effect, "rack.stereodelay"},
    {"springreverb", Role::Effect, "reverb"},
    {"studioreverb", Role::Effect, "rack.hall"},
    {"raum", Role::Effect, "rack.hall"},
    {"rc24", Role::Effect, "rack.hall"},
    {"rc48", Role::Effect, "rack.hall"},
    {"traktorreverb", Role::Effect, "rack.hall"},
    {"vintageverb", Role::Effect, "rack.plate"},
    {"iceverb", Role::Effect, "rack.shimmer"},
    {"octaverb", Role::Effect, "rack.shimmer"},
    {"replikashimmer", Role::Effect, "rack.shimmer"},
    // Convolution: a cab when it holds its own IR and passes no dry signal.
    {"reflektor", Role::Convolution, "rack.hall"},
    {"littlereflektor", Role::Convolution, "rack.hall"},
    // Modifiers and tools: nothing to translate.
    {"loopmachine", Role::Tool, ""},
    {"analogsequencer", Role::Tool, ""},
    {"envelope", Role::Tool, ""},
    {"inputlevel", Role::Tool, ""},
    {"lfo", Role::Tool, ""},
    {"stepsequencer", Role::Tool, ""},
};

const GearMap* findGear(const std::string& source)
{
    for (const auto& g : kGear)
        if (source == g.source)
            return &g;
    return nullptr;
}

// Knobs carried across by position, where the two controls do the same
// job: {OpenRig parameter, the other program's names for it, first found
// wins}. Times, frequencies and thresholds are not carried this way: the
// files give a knob position, not a value. The few whose value at each
// position has been measured are in carryMeasured().
struct Carry
{
    const char* to;
    std::vector<const char*> from;
};

const std::vector<Carry>& carriesFor(const std::string& type)
{
    static const std::vector<Carry> amp = {
        {"gain", {"gain", "preamp", "preampvolume", "overdrive", "drive", "pregain", "lead", "volume"}},
        {"bass", {"bass", "low"}},
        {"middle", {"middle", "mid", "midrange"}},
        {"treble", {"treble"}},
        {"presence", {"presence"}},
        {"depth", {"depth", "resonance"}},
        {"master", {"master", "mastervolume", "postgain", "volume"}},
    };
    static const std::map<std::string, std::vector<Carry>> byType = {
        {"overdrive",
         {{"drive", {"drive", "gain", "distortion", "fuzz", "sustain", "boost", "overdrive", "harmonics"}},
          {"tone", {"tone", "filter"}},
          {"level", {"volume", "level", "output"}}}},
        {"compressor", {{"sustain", {"sustain", "compression", "compress"}}}},
        {"rack.opto", {{"peakReduction", {"peakred"}}}},
        {"wah", {{"pedal", {"pedal", "wah"}}}},
        {"volume", {{"position", {"volume", "pedal"}}}},
        {"chorus", {{"depth", {"depth", "intensity"}}, {"mix", {"mix", "drywet"}}}},
        {"rack.ensemble", {{"depth", {"depth", "intensity", "amount"}}, {"mix", {"mix", "drywet"}}}},
        {"rack.phaser",
         {{"depth", {"depth", "intensity", "amount"}},
          {"feedback", {"feedback", "resonance"}},
          {"mix", {"mix", "drywet"}}}},
        {"rack.flanger", {{"depth", {"depth", "intensity", "amount"}}, {"mix", {"mix", "drywet"}}}},
        {"rack.rotary", {{"mix", {"mix", "drywet"}}}},
        {"rack.autopan", {{"depth", {"depth", "intensity"}}}},
        {"rack.ringmod", {{"mix", {"mix", "drywet", "dw"}}}},
        {"rack.crusher", {{"mix", {"mix"}}}},
        {"rack.transient", {{"attack", {"attack"}}, {"sustain", {"sustain"}}}},
        {"rack.gater", {{"depth", {"mix", "wet"}}}},
        {"rack.resonator", {{"mix", {"mix"}}}},
        {"rack.graindelay", {{"mix", {"mix"}}}},
        {"rack.scrub", {{"mix", {"mix"}}}},
        {"rack.slicer", {{"mix", {"mix"}}}},
        {"rack.stutter", {{"mix", {"mix"}}}},
        {"rack.pitch", {{"mix", {"mix", "drywet"}}}},
        {"rack.filter", {{"resonance", {"resonance", "res"}}, {"mix", {"mix", "drywet"}}}},
        {"delay", {{"feedback", {"feedback"}}, {"mix", {"mix", "wet", "drywet"}}}},
        {"rack.stereodelay",
         {{"feedback", {"feedback", "feedbackl", "feedbackleft"}},
          {"cross", {"crossfeedback", "xfb"}},
          {"mix", {"wet", "mix", "drywet"}}}},
        {"rack.tapeecho", {{"feedback", {"feedback"}}, {"wow", {"warble"}}, {"mix", {"echovolume", "mix", "drywet"}}}},
        {"reverb", {{"mix", {"mix", "wet", "drywet"}}}},
        {"rack.hall", {{"mix", {"mix", "wet", "drywet"}}}},
        {"rack.plate", {{"mix", {"mix", "wet", "drywet"}}}},
        {"rack.shimmer", {{"shimmer", {"shimmer", "ice"}}, {"mix", {"mix", "wet", "drywet"}}}},
    };
    static const std::vector<Carry> none;
    if (type.rfind("amp.", 0) == 0)
        return amp;
    const auto it = byType.find(type);
    return it == byType.end() ? none : it->second;
}

struct Component
{
    std::string name; // as written in the file
    std::string id;   // key(name)
    bool on = true;
    std::map<std::string, double> params; // key(parameter name) -> value
    const juce::XmlElement* xml = nullptr;
    const GearMap* gear = nullptr;
    bool asCab = false; // a convolution component used as the cabinet
};

double param(const Component& c, const char* name, double fallback)
{
    const auto it = c.params.find(name);
    return it == c.params.end() ? fallback : it->second;
}

bool isCabLike(const Component& c) { return c.gear != nullptr && (c.gear->role == Role::Cab || c.asCab); }
bool isAmp(const Component& c) { return c.gear != nullptr && c.gear->role == Role::Amp; }

std::string gearName(const std::string& type)
{
    const auto* info = gear::Registry::instance().find(type);
    return info == nullptr ? type : info->name;
}

// Knobs whose real value is known (github.com/IamP5/tubamp, docs/research/fx).
// Two kinds of figure come from there, and each one below says which it is:
// "measured" was found by rendering sound through the other program at each
// knob position; "read" was taken from that program's own code and not
// checked by ear or meter. Only a full law is used (what every position
// gives), never just the two ends of a range.
//
// Measured.
// Two-band parametric EQ: gain is 40 dB across the knob (-20.00 at 0, +10.00
// at 0.75, +20.00 at 1) and the centre is 20 Hz * 1000^position (633 Hz at
// 0.5, 4980 at 0.8, 9686 at 0.9). Its width knob was measured at three
// points only, so the width stays at OpenRig's default.
//
// Tremolo: the rate is 0.2555 Hz * 64^position (eight points from 0.43 to
// 16.35 Hz), the quietest point is 1 - Intensity, and the wave is a pulse.
// Ensemble, chorus mode: its Intensity knob is the speed, 0.1 + 2.9 * position
// Hz (1.55 Hz at 0.5, 3.01 at 1), and the sweep is a fixed 2.6 ms, so nothing
// of it is a depth.
//
// Read.
// Noise gate: threshold 60 * position - 63 dB; release time constant
// 10^(4 * position) ms. OpenRig's Release is four of its time constants.
// Noise reduction: threshold 90 * position - 80 dB.
// Ensemble, vibrato mode: rate 8.1758 Hz * 2^((22 * position - 16) / 12).
// Phaser Nine: one sweep takes 30 - 230x seconds below 0.1, 8.9667 - 19.6667x
// below 0.4, 1.765 - 1.6625x above.
// Vintage Vibrato: rate 6 Hz * 2^(5 * position - 3).
std::string hzText(double hz)
{
    return hz >= 1000.0 ? juce::String(hz / 1000.0, 1).toStdString() + " kHz"
                        : juce::String(juce::roundToInt(hz)).toStdString() + " Hz";
}

// `handled` gets the OpenRig knobs that must not then be set by position.
void carryMeasured(const Component& c, const std::string& type, json& params, std::vector<std::string>& carried,
                   std::vector<std::string>& missed, std::vector<std::string>& handled)
{
    // A rate in Hz onto OpenRig's Rate knob, if it goes that fast or slow.
    const auto rate = [&](double hz, double lo, double hi) {
        handled.emplace_back("rate");
        if (hz >= lo && hz <= hi)
        {
            params["rate"] = std::round(hz * 1000.0) / 1000.0;
            carried.push_back("Rate " + juce::String(hz, 2).toStdString() + " Hz");
        }
        else
            missed.push_back("its rate of " + juce::String(hz, 2).toStdString() + " Hz (" +
                             (hz > hi ? "faster" : "slower") + " than this one goes)");
    };
    const bool synced = param(c, "sync", param(c, "temposync", 0.0)) >= 0.5; // then the knob is a note length
    const auto position = [&](const std::string& name, double& v) {
        const auto it = c.params.find(name);
        if (it == c.params.end() || !(it->second >= 0.0 && it->second <= 1.0))
            return false;
        v = it->second;
        return true;
    };
    if (c.id == "eqparametric" && type == "rack.parametric")
    {
        struct Band
        {
            double hz, db;
        };
        std::vector<Band> bands;
        for (const char* n : {"1", "2"})
            if (double f = 0.0, g = 0.0; position(std::string("freq") + n, f) && position(std::string("gain") + n, g))
                if (const double db = 40.0 * g - 20.0; std::abs(db) >= 0.05) // a band at centre does nothing
                    bands.push_back({20.0 * std::pow(1000.0, f), db});
        std::sort(bands.begin(), bands.end(), [](const Band& x, const Band& y) { return x.hz < y.hz; });
        // OpenRig's two bell bands: 100 Hz to 2 kHz and 500 Hz to 8 kHz, 15 dB each way.
        struct Slot
        {
            const char *freq, *gain, *name;
            double lo, hi;
            bool taken;
        };
        std::array<Slot, 2> slots{{{"mid1Freq", "mid1Gain", "Lo-Mid", 100.0, 2000.0, false},
                                   {"mid2Freq", "mid2Gain", "Hi-Mid", 500.0, 8000.0, false}}};
        for (const auto& b : bands)
        {
            // Bands come lowest first: each takes the lowest free slot it fits in.
            Slot* slot = nullptr;
            for (auto& candidate : slots)
                if (slot == nullptr && !candidate.taken && b.hz >= candidate.lo && b.hz <= candidate.hi)
                    slot = &candidate;
            const std::string what = juce::String(b.db > 0.0 ? "+" : "").toStdString() +
                                     juce::String(b.db, 1).toStdString() + " dB at " + hzText(b.hz);
            if (slot == nullptr || std::abs(b.db) > 15.0)
            {
                missed.push_back(what +
                                 (slot == nullptr ? " (outside this EQ's two bands)" : " (more than this EQ's 15 dB)"));
                continue;
            }
            slot->taken = true;
            params[slot->freq] = std::round(b.hz * 10.0) / 10.0;
            params[slot->gain] = std::round(b.db * 100.0) / 100.0;
            carried.push_back(std::string(slot->name) + " " + what);
        }
    }
    else if (c.id == "tremolo" && type == "rack.autopan")
    {
        params["mode"] = param(c, "pan", 0.0) >= 0.5 ? 0 : 1;
        params["shape"] = 2;
        if (double r = 0.0; !synced && position("rate", r))
            rate(0.2555 * std::pow(64.0, r), 0.05, 12.0);
    }
    else if (c.id == "ensemble" && type == "rack.ensemble")
    {
        double v = 0.0;
        if (param(c, "mode", 0.0) < 0.5)
        {
            handled.emplace_back("depth"); // in this mode the sweep is fixed: no knob of it is a depth
            if (position("intensity", v) || position("chorusintens", v))
                rate(0.1 + 2.9 * v, 0.05, 5.0);
        }
        else if (!synced && (position("rate", v) || position("vibratorate", v)))
            rate(8.1758 * std::pow(2.0, (22.0 * v - 16.0) / 12.0), 0.05, 5.0);
    }
    else if (c.id == "phasernine" && type == "rack.phaser")
    {
        if (double x = 0.0; !synced && position("rate", x))
            rate(1.0 / (x < 0.1 ? 30.0 - 230.0 * x : x < 0.4 ? 8.9667 - 19.6667 * x : 1.765 - 1.6625 * x), 0.02, 8.0);
    }
    else if (c.id == "vintagevibrato" && type == "chorus")
    {
        if (double x = 0.0; !synced && position("rate", x))
            rate(6.0 * std::pow(2.0, 5.0 * x - 3.0), 0.05, 8.0);
    }
    else if ((c.id == "noisegate" || c.id == "noisereduction") && type == "gate")
    {
        if (double t = 0.0; position("threshold", t))
        {
            const double db = c.id == "noisegate" ? 60.0 * t - 63.0 : 90.0 * t - 80.0;
            const std::string what = "Threshold " + juce::String(db, 1).toStdString() + " dB";
            if (db <= 0.0)
            {
                params["threshold"] = std::round(db * 10.0) / 10.0;
                carried.push_back(what);
            }
            else
                missed.push_back(what + " (above full scale)");
        }
        if (double r = 0.0; c.id == "noisegate" && position("release", r))
        {
            const double ms = 4.0 * std::pow(10.0, 4.0 * r);
            if (ms >= 5.0 && ms <= 1000.0)
            {
                params["release"] = std::round(ms * 10.0) / 10.0;
                carried.push_back("Release " + juce::String(juce::roundToInt(ms)).toStdString() + " ms");
            }
            else
                missed.push_back("its release of " + juce::String(juce::roundToInt(ms)).toStdString() + " ms (" +
                                 (ms > 1000.0 ? "longer" : "shorter") + " than this one goes)");
        }
    }
}

// One OpenRig block with the knobs that carry over. `carried` gets their
// names as OpenRig shows them, `missed` what was in the file and has no
// place here.
json makeBlock(const Component& c, const std::string& type, std::vector<std::string>& carried,
               std::vector<std::string>& missed)
{
    json block{{"type", type}, {"bypass", !c.on}, {"params", json::object()}};
    std::vector<std::string> handled;
    carryMeasured(c, type, block["params"], carried, missed, handled);
    const auto& carries = carriesFor(type);
    if (carries.empty())
        return block;
    const auto made = gear::Registry::instance().create(type, {});
    if (made == nullptr)
        return block;
    const auto& set = made->params();
    // What drives an amp isn't always called Gain. Amps with a knob per
    // channel and a switch between them: the switch says which is heard.
    // Amps whose two channels are both always on: the louder one.
    static const std::map<std::string, std::pair<const char*, const char*>> switched = {
        {"hotsolo", {"normal", "overdrive"}}, {"superfast100", {"normal", "overdrive"}}, {"van51", {"rhythm", "lead"}}};
    static const std::map<std::string, std::pair<const char*, const char*>> blended = {
        {"acbox", {"nvolume", "bvolume"}},      {"coolplex", {"brightvolume", "warmvolume"}},
        {"highwhite", {"normal", "brilliant"}}, {"hotplex", {"volumei", "volumeii"}},
        {"plex", {"volumei", "volumeii"}},      {"tweeddelight", {"bright", "normal"}},
        {"tweedman", {"bright", "normal"}}};
    std::vector<std::string> used; // a knob in the file sets one knob here
    for (const auto& carry : carries)
    {
        if (std::find(handled.begin(), handled.end(), carry.to) != handled.end())
            continue;
        std::vector<const char*> from = carry.from;
        if (std::strcmp(carry.to, "gain") == 0)
        {
            if (const auto sw = switched.find(c.id); sw != switched.end())
            {
                // Older files spell this amp's switch and its two knobs differently.
                const bool lead = param(c, "channel", param(c, "leadchannel", 1.0)) >= 0.5;
                from = {lead ? sw->second.second : sw->second.first};
                if (c.id == "van51")
                    from.push_back(lead ? "leadpregain" : "rhythmpregain");
            }
            else if (const auto bl = blended.find(c.id); bl != blended.end())
                from = {param(c, bl->second.first, 0.0) >= param(c, bl->second.second, 0.0) ? bl->second.first
                                                                                            : bl->second.second};
        }
        for (const auto* name : from)
        {
            const auto it = c.params.find(name);
            if (it == c.params.end() || !(it->second >= 0.0 && it->second <= 1.0) ||
                std::find(used.begin(), used.end(), name) != used.end())
                continue;
            used.emplace_back(name);
            for (int i = 0; i < set.size(); ++i)
                if (set.spec(i).id == carry.to)
                {
                    block["params"][carry.to] = set.spec(i).fromNormalised(static_cast<float>(it->second));
                    carried.push_back(set.spec(i).name);
                }
            break;
        }
    }
    return block;
}

std::string joined(const std::vector<std::string>& names)
{
    std::string out;
    for (std::size_t i = 0; i < names.size(); ++i)
        out += (i == 0 ? "" : ", ") + names[i];
    return out;
}

// ------------------------------------------------------- impulse responses

// Writes the IR inside a convolution component as a 32-bit float .wav in
// `folder`, or finds the copy an earlier import made. Returns the file, or
// an empty one with a reason.
juce::File saveEmbeddedIr(const Component& c, const juce::File& folder, double& seconds, std::string& reason)
{
    const auto* conv = c.xml->getChildByName("convolutionreverb");
    if (conv == nullptr || !conv->hasAttribute("channel0"))
    {
        reason = "its impulse response isn't stored in the file";
        return {};
    }
    const int channels = conv->getIntAttribute("numchannels", 1);
    const int samples = conv->getIntAttribute("numsamples", 0);
    const double rate = conv->getDoubleAttribute("samplerate", 0.0);
    if (channels < 1 || channels > 2 || samples < 1 || samples > kMaxIrSamples || rate < 8000.0 || rate > 384000.0)
    {
        reason = "its impulse response has a size or sample rate OpenRig can't use";
        return {};
    }
    juce::AudioBuffer<float> ir(channels, samples);
    for (int ch = 0; ch < channels; ++ch)
    {
        juce::MemoryOutputStream raw;
        const auto text = conv->getStringAttribute("channel" + juce::String(ch));
        if (!juce::Base64::convertFromBase64(raw, text) || raw.getDataSize() != static_cast<std::size_t>(samples) * 4u)
        {
            reason = "its impulse response is damaged";
            return {};
        }
        const auto* bytes = static_cast<const char*>(raw.getData());
        auto* dest = ir.getWritePointer(ch);
        for (int i = 0; i < samples; ++i)
        {
            const auto bits = le32(bytes + static_cast<std::size_t>(i) * 4u);
            float value;
            std::memcpy(&value, &bits, sizeof value);
            if (!std::isfinite(value))
            {
                reason = "its impulse response is damaged";
                return {};
            }
            dest[i] = value;
        }
    }
    seconds = samples / rate;

    juce::MemoryBlock wav;
    {
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream>(wav, false);
        const auto options = juce::AudioFormatWriterOptions{}
                                 .withSampleRate(rate)
                                 .withNumChannels(channels)
                                 .withBitsPerSample(32)
                                 .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint);
        auto writer = juce::WavAudioFormat().createWriterFor(stream, options);
        if (writer == nullptr || !writer->writeFromAudioSampleBuffer(ir, 0, samples))
        {
            reason = "its impulse response couldn't be converted";
            return {};
        }
    }

    auto base = juce::File::createLegalFileName(conv->getStringAttribute("irname").trim());
    if (base.isEmpty())
        base = "Imported IR";
    base = base.substring(0, 80);
    if (!folder.createDirectory())
    {
        reason = "the folder " + folder.getFullPathName().toStdString() + " couldn't be made";
        return {};
    }
    for (int n = 1; n < 1000; ++n)
    {
        const auto file = folder.getChildFile(base + (n == 1 ? juce::String() : " " + juce::String(n)) + ".wav");
        if (file.existsAsFile())
        {
            juce::MemoryBlock existing;
            if (file.getSize() == static_cast<juce::int64>(wav.getSize()) && file.loadFileAsData(existing) &&
                existing == wav)
                return file; // the same IR, from an earlier import
            continue;
        }
        if (file.replaceWithData(wav.getData(), wav.getSize()))
            return file;
        break;
    }
    reason = "its impulse response couldn't be written to " + folder.getFullPathName().toStdString();
    return {};
}

// ---------------------------------------------------------------- placement

struct Builder
{
    json zones = json::object();
    std::map<std::string, int> capacity;
    ImportReport& report;
    const juce::File& irFolder;

    explicit Builder(engine::ChainType type, ImportReport& r, const juce::File& irs) : report(r), irFolder(irs)
    {
        for (const auto& z : engine::Rig::zonesFor(type))
            capacity[z.id] = z.capacity;
    }

    bool hasRoom(const std::string& zone) const
    {
        const auto cap = capacity.find(zone);
        const auto it = zones.find(zone);
        return cap != capacity.end() && static_cast<int>(it == zones.end() ? 0 : it->size()) < cap->second;
    }

    void add(const std::string& zone, json block)
    {
        if (!zones.contains(zone))
            zones[zone] = json::array();
        zones[zone].push_back(std::move(block));
    }

    ImportLine& line(ImportLine::Kind kind, const Component& c, const std::string& path, const std::string& text)
    {
        const bool off = !c.on && kind != ImportLine::Kind::Skipped;
        report.lines.emplace_back(kind, c.name, path + text + (off ? " (off, as in the file)" : ""));
        auto& made = report.lines.back().on(path, off);
        if (kind == ImportLine::Kind::Skipped)
            made.detail = text;
        return made;
    }

    // An effect into the first of `into` that has room.
    void effect(const Component& c, const std::vector<std::string>& into, const std::string& path)
    {
        using K = ImportLine::Kind;
        if (c.gear == nullptr)
        {
            line(K::Skipped, c, path, "OpenRig doesn't know this component yet");
            return;
        }
        if (c.gear->role == Role::Tool)
        {
            if (c.on)
                line(K::Skipped, c, path, "it's a tool of the other program, not part of the sound");
            return;
        }
        for (const auto& zone : into)
            if (hasRoom(zone))
            {
                std::vector<std::string> carried, missed;
                add(zone, makeBlock(c, c.gear->type, carried, missed));
                line(K::Substituted, c, path,
                     "became OpenRig's " + gearName(c.gear->type) +
                         (carried.empty() ? ", at OpenRig's default settings" : "; carried over: " + joined(carried)) +
                         (missed.empty() ? "" : "; not carried: " + joined(missed)))
                    .to(gearName(c.gear->type))
                    .settings(carried, missed);
                return;
            }
        line(K::Skipped, c, path, "that part of OpenRig's chain is full");
    }

    // One signal path with (at most) an amp and a cab, in order.
    void path(const std::vector<const Component*>& items, const std::string& pre, const std::string& branch,
              const std::vector<std::string>& after, const std::string& label)
    {
        using K = ImportLine::Kind;
        enum { BeforeAmp, AfterAmp, AfterCab } stage = BeforeAmp;
        std::string ampType;
        bool hasAmp = false, hasCab = false;
        for (const auto* c : items)
        {
            if (isAmp(*c))
            {
                if (hasAmp || stage == AfterCab)
                {
                    line(K::Skipped, *c, label,
                         hasAmp ? "OpenRig has one amp on each path" : "OpenRig's amp comes before its cab");
                    continue;
                }
                std::vector<std::string> carried, missed;
                ampType = c->gear->type;
                add(branch + ".amp", makeBlock(*c, ampType, carried, missed));
                line(K::Substituted, *c, label,
                     "became OpenRig's " + gearName(ampType) + ", its nearest kind of amp" +
                         (carried.empty() ? ", at its default settings" : "; carried over: " + joined(carried)))
                    .to(gearName(ampType), "the nearest kind of amp")
                    .settings(carried);
                hasAmp = true;
                stage = AfterAmp;
            }
            else if (isCabLike(*c))
            {
                if (hasCab)
                {
                    // The older cabinet component is written as one unit and a panel for each of its cabinets.
                    if (c->id == "cabpanel")
                        continue;
                    line(K::Skipped, *c, label, "OpenRig has one cab on each path");
                    continue;
                }
                if (c->asCab)
                {
                    double seconds = 0.0;
                    std::string reason;
                    const auto file = saveEmbeddedIr(*c, irFolder, seconds, reason);
                    if (file == juce::File())
                    {
                        line(K::Skipped, *c, label, reason);
                        continue;
                    }
                    json block{{"type", "ircab"},
                               {"bypass", !c->on},
                               {"params", json::object()},
                               {"ir", file.getFullPathName().toStdString()}};
                    if (const auto sha = engine::sha256Of(file); !sha.empty())
                        block["irSha256"] = sha;
                    add(branch + ".cab", std::move(block));
                    line(K::Carried, *c, label,
                         "its own impulse response is loaded in the IR Loader, saved as " +
                             file.getFileName().toStdString() +
                             (seconds > 0.5 ? " (OpenRig uses its first 500 ms)" : ""))
                        .to("IR Loader", "its own impulse response, saved as " + file.getFileName().toStdString() +
                                             (seconds > 0.5 ? " (OpenRig uses its first 500 ms)" : ""));
                }
                else
                {
                    const auto* amp = gear::Registry::instance().find(ampType);
                    std::string cab = "cab.vintage412";
                    if (amp != nullptr)
                        if (const auto made = amp->make({}))
                        {
                            json traits = json::object();
                            made->describe(traits);
                            cab = traits.value("defaultCab", cab);
                        }
                    add(branch + ".cab", json{{"type", cab}, {"bypass", !c->on}, {"params", json::object()}});
                    line(K::Substituted, *c, label,
                         "became OpenRig's " + gearName(cab) +
                             (hasAmp ? ", the cab it pairs with " + gearName(ampType) : "") +
                             "; its cabinets and microphones don't exist here")
                        .to(gearName(cab),
                            (hasAmp ? "the cab that pairs with " + gearName(ampType) + "; " : std::string()) +
                                "the file's cabinets and microphones don't exist here");
                }
                hasCab = true;
                stage = AfterCab;
            }
            else if (stage == BeforeAmp)
                effect(*c, {pre}, label);
            else if (stage == AfterAmp)
                effect(*c, {branch + ".loop"}, label);
            else
                effect(*c, after, label);
        }
    }
};

} // namespace

// ------------------------------------------------------------------ public

namespace {

// The rack's text out of one " LMX" block: a twelve-byte header (the tag, a
// version, the text's length), then the XML.
bool rackText(const char* block, std::size_t available, juce::String& xml)
{
    if (available < 13 || std::memcmp(block, " LMX", 4) != 0)
        return false;
    const std::size_t length = le32(block + 8);
    if (length == 0 || length > available - 12 || length > kMaxXmlBytes)
        return false;
    const char* start = block + 12;
    const char* end = start + length;
    while (end > start && (end[-1] == '\0' || end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' '))
        --end;
    if (end - start < 5 || std::memcmp(start, "<?xml", 5) != 0 ||
        !juce::CharPointer_UTF8::isValidString(start, static_cast<int>(end - start)))
        return false;
    auto text = juce::String::fromUTF8(start, static_cast<int>(end - start));
    // The file holds two documents; the rack is this one. No document types
    // or entities: a preset has no use for them.
    if (!text.contains("<gr-instrument-chunk") || text.contains("<!DOCTYPE") || text.contains("<!ENTITY"))
        return false;
    xml = std::move(text);
    return true;
}

} // namespace

bool ngrrRackXml(const juce::MemoryBlock& file, juce::String& xml, std::string& error)
{
    static const char* unreadable = "This isn't a Guitar Rig rack preset OpenRig can read.";
    const auto* data = static_cast<const char*>(file.getData());
    const std::size_t size = file.getSize();
    if (size < 64)
    {
        error = unreadable;
        return false;
    }
    // Version 5 and earlier: an "-in-" file of chunks, each "atad", a
    // version, the tag backwards, "bilz" (zlib), then the packed and
    // unpacked sizes. The rack is the "prst" chunk.
    if (std::memcmp(data, "-in-", 4) == 0)
    {
        for (std::size_t i = 8; i + 24 <= size; ++i)
        {
            if (std::memcmp(data + i, "atad", 4) != 0 || std::memcmp(data + i + 8, "tsrpbilz", 8) != 0)
                continue;
            const std::size_t packed = le32(data + i + 16), unpacked = le32(data + i + 20);
            if (packed > size - (i + 24) || unpacked < 16 || unpacked > kMaxXmlBytes)
                break;
            juce::MemoryInputStream in(data + i + 24, packed, false);
            juce::GZIPDecompressorInputStream inflate(&in, false, juce::GZIPDecompressorInputStream::zlibFormat);
            juce::MemoryBlock raw;
            inflate.readIntoMemoryBlock(raw, static_cast<juce::pointer_sized_int>(unpacked) + 1);
            if (raw.getSize() == unpacked && rackText(static_cast<const char*>(raw.getData()), raw.getSize(), xml))
                return true;
            break;
        }
    }
    // Versions 6 and 7: nested "hsin" items, with the same " LMX" blocks
    // stored as they are, not compressed.
    else if (std::memcmp(data + 12, "hsin", 4) == 0)
    {
        for (std::size_t i = 16; i + 13 <= size; ++i)
            if (data[i] == ' ' && rackText(data + i, size - i, xml))
                return true;
    }
    error = unreadable;
    return false;
}

bool ngrrToRig(const juce::String& xml, const juce::File& irFolder, ImportedPreset& out, std::string& error)
{
    using K = ImportLine::Kind;
    const auto root = juce::parseXML(xml);
    const auto* rack =
        root != nullptr && root->hasTagName("gr-instrument-chunk") ? root->getChildByName("gr-rack") : nullptr;
    const auto* list = rack != nullptr ? rack->getChildByName("non-fix-components") : nullptr;
    if (list == nullptr)
    {
        error = "This isn't a Guitar Rig rack preset OpenRig can read.";
        return false;
    }

    // The rack is a flat list, top to bottom. A split is three markers in
    // it: "Split" starts path A, "Split B" starts path B, "Split Mix" ends
    // both.
    std::vector<Component> all;
    bool containers = false;
    const std::function<void(const juce::XmlElement&, int)> read = [&](const juce::XmlElement& parent, int depth) {
        for (const auto* e : parent.getChildWithTagNameIterator("component"))
        {
            if (all.size() >= 512)
                return;
            // A container is a rack within the rack: its components, in
            // order, where it stood.
            if (const auto* inner = e->getChildByName("component-container"); inner != nullptr && depth < 8)
            {
                containers = true;
                for (const auto* data : inner->getChildWithTagNameIterator("component-data"))
                    read(*data, depth + 1);
                continue;
            }
            Component c;
            c.name = e->getStringAttribute("name").toStdString();
            c.id = key(e->getStringAttribute("name"));
            c.xml = e;
            if (const auto* audio = e->getChildByName("component-audio"))
                if (const auto* params = audio->getChildByName("parameters"))
                    for (const auto* p : params->getChildWithTagNameIterator("parameter"))
                        c.params[key(p->getStringAttribute("name"))] = p->getDoubleAttribute("value");
            c.on = param(c, "onoff", 1.0) >= 0.5;
            c.gear = findGear(c.id);
            // A convolution component that holds its own IR and passes no
            // dry signal is doing a cabinet's job.
            c.asCab = c.gear != nullptr && c.gear->role == Role::Convolution && param(c, "dry", 1.0) <= 0.0 &&
                      param(c, "wet", 0.0) > 0.0 && e->getChildByName("convolutionreverb") != nullptr &&
                      e->getChildByName("convolutionreverb")->hasAttribute("channel0");
            all.push_back(std::move(c));
        }
    };
    read(*list, 0);
    // The rack's fixed parts include one that holds effects after everything
    // else ("Master FX" in version 5, "Global FX" since).
    const std::size_t rackCount = all.size();
    if (const auto* fixed = rack->getChildByName("fix-components"))
        for (const auto* part : fixed->getChildWithTagNameIterator("fix-component"))
        {
            const auto name = key(part->getStringAttribute("name"));
            if (name != "globalfx" && name != "masterfx")
                continue;
            if (const auto* complete = part->getChildByName("complete"))
                read(*complete, 0);
        }
    std::vector<Component> global(std::make_move_iterator(all.begin() + static_cast<std::ptrdiff_t>(rackCount)),
                                  std::make_move_iterator(all.end()));
    all.resize(rackCount);

    // The three kinds of split (plain, by frequency, mid/side) are written the
    // same way; OpenRig has the plain one.
    const auto opens = [](const std::string& id) { return id == "split" || id == "crossover" || id == "splitms"; };
    const auto second = [](const std::string& id) { return id == "splitb" || id == "crossoverb" || id == "splitmsb"; };
    const auto closes = [](const std::string& id) {
        return id == "splitmix" || id == "crossovermix" || id == "splitmsmix";
    };
    std::vector<const Component*> before, a, b, after;
    const Component* mix = nullptr;
    bool split = false, nested = false, special = false;
    {
        int depth = 0;
        auto* into = &before;
        for (const auto& c : all)
        {
            if (opens(c.id))
            {
                special = special || c.id != "split";
                if (++depth == 1 && !split)
                {
                    split = true;
                    into = &a;
                }
                else
                    nested = true;
            }
            else if (second(c.id))
            {
                if (depth == 1 && into == &a)
                    into = &b;
            }
            else if (closes(c.id))
            {
                if (depth > 0 && --depth == 0 && into != &after)
                {
                    mix = &c;
                    into = &after;
                }
            }
            else
                into->push_back(&c);
        }
    }

    ImportReport report;
    Builder build(split ? engine::ChainType::Split2 : engine::ChainType::Single, report, irFolder);
    json rig{{"chainType", split ? "split2" : "single"}};

    if (!split)
        build.path(before, "pre", "b0", {"b0.post", "master"}, "");
    else
    {
        // OpenRig's split has an amp and a cab on each path. An amp above
        // the split, or a cab below it, goes on both paths: that's the same
        // signal flow.
        const auto firstAmp =
            std::find_if(before.begin(), before.end(), [](const Component* c) { return isAmp(*c) || isCabLike(*c); });
        if (firstAmp != before.end())
        {
            const std::vector<const Component*> shared(firstAmp, before.end());
            before.erase(firstAmp, before.end());
            a.insert(a.begin(), shared.begin(), shared.end());
            b.insert(b.begin(), shared.begin(), shared.end());
            report.lines.push_back(
                {K::Note, "",
                 "The amp section above the split is on both paths, as OpenRig's split comes before its amps."});
        }
        const auto lastCab =
            std::find_if(after.rbegin(), after.rend(), [](const Component* c) { return isAmp(*c) || isCabLike(*c); });
        if (lastCab != after.rend())
        {
            const std::vector<const Component*> shared(after.begin(), lastCab.base());
            after.erase(after.begin(), lastCab.base());
            a.insert(a.end(), shared.begin(), shared.end());
            b.insert(b.end(), shared.begin(), shared.end());
            report.lines.push_back(
                {K::Note, "",
                 "The amp section below the split is on both paths, as OpenRig's paths meet after their cabs."});
        }
        for (const auto* c : before)
            build.effect(*c, {"pre"}, "");
        build.path(a, "b0.pre", "b0", {"b0.post"}, "Path A: ");
        build.path(b, "b1.pre", "b1", {"b1.post"}, "Path B: ");
        for (const auto* c : after)
            build.effect(*c, {"master"}, "");

        if (mix != nullptr)
        {
            const auto pan = [&](const char* name, double fallback) {
                return std::clamp(param(*mix, name, fallback), 0.0, 1.0) * 200.0 - 100.0;
            };
            // A plain split's mixer has a pan for each path; the names differ between versions.
            if (mix->id == "splitmix")
                rig["mixer"] = {{"params", {{"a.pan", pan("pana", 0.5)}, {"b.pan", pan("panb", 0.5)}}}};
            if (std::abs(param(*mix, "crossfade", param(*mix, "xfade", 0.5)) - 0.5) > 0.005)
                report.lines.push_back(
                    {K::Note, "", "The split's A/B balance wasn't carried over: set the two levels in the mixer."});
        }
        if (special)
            report.lines.push_back({K::Note, "",
                                    "The rack splits the signal by frequency or into mid and side. OpenRig's split "
                                    "sends the whole signal down both paths."});
        if (nested)
            report.lines.push_back({K::Note, "", "A split inside a split was flattened into the path it sat on."});
    }

    // What the fixed section holds comes after everything, where OpenRig has its master effects.
    for (const auto& c : global)
    {
        if (opens(c.id) || second(c.id) || closes(c.id))
            continue;
        if (isAmp(c) || isCabLike(c))
            build.line(K::Skipped, c, "", "it sits after the whole rack, where OpenRig has effects only");
        else
            build.effect(c, {"master"}, "");
    }

    const bool anything = std::any_of(report.lines.begin(), report.lines.end(), [](const ImportLine& l) {
        return l.kind == K::Carried || l.kind == K::Substituted;
    });
    if (!anything)
    {
        error = "Nothing in this preset could be translated to OpenRig's gear.";
        return false;
    }
    report.lines.push_back({K::Note, "",
                            "Knobs are carried over by position. Most times, frequencies and thresholds are left at "
                            "OpenRig's defaults: the file doesn't say what they are."});
    report.lines.push_back({K::Note, "",
                            "This is the same kind of rig in the same order, built from OpenRig's own gear. It won't "
                            "sound the same as the original: adjust it by ear."});
    report.lines.push_back({K::Note, "",
                            "Check the output level before playing loud: the same knob positions can be much louder "
                            "here than in the original."});

    rig["zones"] = std::move(build.zones);
    out.rig = std::move(rig);
    out.info = {};
    if (const auto* meta = root->getChildByName("metadata"))
    {
        out.info.name = meta->getStringAttribute("preset-name").trim().toStdString();
        out.info.author = meta->getStringAttribute("preset-author").trim().toStdString();
    }
    // The metronome's tempo is the one setting the file holds as a plain number.
    if (const auto* fixed = rack->getChildByName("fix-components"))
        for (const auto* part : fixed->getChildWithTagNameIterator("fix-component"))
            if (const auto* preset = part->getChildByName("preset-part"))
                if (const auto* metronome = preset->getChildByName("metronom-preset-part"))
                    for (const auto* p : metronome->getChildWithTagNameIterator("parameter"))
                        if (const double bpm = p->getDoubleAttribute("value");
                            p->getStringAttribute("name") == "Tempo" && bpm >= 20.0 && bpm <= 400.0)
                            out.info.tempo = std::round(bpm * 100.0) / 100.0;
    out.info.description = "Imported from a Guitar Rig preset and rebuilt from OpenRig's gear.";
    out.info.tags = {"Imported"};
    out.report = std::move(report);
    if (out.info.tempo > 0.0)
    {
        const auto firstNote = std::find_if(out.report.lines.begin(), out.report.lines.end(),
                                            [](const ImportLine& l) { return l.kind == K::Note; });
        ImportLine tempo(K::Carried, "Tempo", juce::String(out.info.tempo, 2).toStdString() + " BPM, as in the file");
        tempo.to("Tempo", juce::String(out.info.tempo, 2).toStdString() + " BPM");
        out.report.lines.insert(firstNote, std::move(tempo));
    }
    out.report.name = out.info.name;
    return true;
}

bool importNgrr(const juce::File& file, const juce::File& irFolder, ImportedPreset& out, std::string& error)
{
    error.clear();
    juce::MemoryBlock bytes;
    if (!file.existsAsFile() || file.getSize() > 256 * 1024 * 1024 || !file.loadFileAsData(bytes))
    {
        error = "The preset file couldn't be read";
        return false;
    }
    juce::String xml;
    if (!ngrrRackXml(bytes, xml, error) || !ngrrToRig(xml, irFolder, out, error))
        return false;
    // The program that wrote the file goes by the file's name too.
    out.info.name = file.getFileNameWithoutExtension().toStdString();
    out.report.name = out.info.name;
    return true;
}

} // namespace openrig::presets
