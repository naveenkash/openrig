// Importing another program's presets (.at5p). The files here are built by
// the test in the layout the importer reads: none of that program's own
// presets are in the repository.
#include "app/UiController.h"
#include "plugin/PluginProcessor.h"
#include "presets/At5pImport.h"
#include "presets/PresetLibrary.h"
#include "support/Env.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <iostream>
#include <map>
#include <thread>

using namespace openrig;
using Catch::Approx;
using json = nlohmann::json;

namespace {

const char* const kEmpty = "773b8ea7-b54a-4a3c-99df-ffbbf6d29271";
const char* const kNoiseGate = "0455f997-43ca-4c9b-9269-286a19d10d48";
const char* const kOverScream = "fa1de2e2-102b-4edf-b3b5-23ceaeddedf0";
const char* const kCrusher = "305c9b6b-04cf-4673-b58a-e62afb4fefcb";
const char* const kGraphic10 = "babadeaf-9c28-4641-8fa9-d7366a3238a2";
const char* const kDigitalDelay = "1189979a-db5d-4dc1-9228-7bd974d8a8c5";
const char* const kParametric3 = "9f1147a6-302f-48f3-a5bc-26cc5d399a8b";
const char* const kDigitalReverb = "59ab0817-b168-4bdc-b837-e3cba1efb2dd";
const char* const kNobody = "12345678-aaaa-bbbb-cccc-1234567890ab";

struct Slot
{
    std::string model;
    std::string settings; // attributes of its <SlotN>
};

// An effect section with `size` slots, the first ones filled.
std::string section(const std::string& tag, const std::vector<Slot>& slots, int size = 6,
                    const std::string& attributes = "Bypass=\"0\" Mute=\"0\"")
{
    std::string s = "<" + tag + " " + attributes + " OutputVolume=\"1\"";
    for (int i = 0; i < size; ++i)
        s += " Stomp" + std::to_string(i) + "=\"" +
             (i < static_cast<int>(slots.size()) ? slots[static_cast<std::size_t>(i)].model : kEmpty) + "\"";
    s += ">";
    for (int i = 0; i < size; ++i)
        s += "<Slot" + std::to_string(i) + " " +
             (i < static_cast<int>(slots.size()) ? slots[static_cast<std::size_t>(i)].settings : "") + "/>";
    return s + "</" + tag + ">";
}

std::string amp(char path, const std::string& model, const std::string& settings,
                const std::string& attributes = "Bypass=\"0\" Mute=\"0\"")
{
    const std::string tag = std::string("Amp") + path;
    return "<" + tag + " " + attributes + " OutputVolume=\"1\" Model=\"" + model + "\"><Amp " + settings + "/></" +
           tag + ">";
}

std::string cab(char path, const std::string& attributes = "Bypass=\"0\" Mute=\"0\"")
{
    const std::string tag = std::string("Cab") + path;
    return "<" + tag + " " + attributes +
           " CabModel=\"72b72d5c-a977-4921-8ed9-d342ddfe964d\"><Cab Mic0Distance=\"0.1\"/></" + tag + ">";
}

std::string preset(const std::string& chain, const std::string& body, const std::string& format = "at5p")
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Preset Version=\"2\" Format=\"" + format +
           "\" PresetBPM=\"120\"><Chain Preset=\"" + chain + "\" DIBeforeAmp=\"0\"/><Input Input=\"1\"/>" + body +
           "<Output Output=\"1\"/><MetaInfo SoundCharacter=\"None\"/></Preset>\n";
}

const std::string kLeadAmp = amp('A', "8fe96936-5178-4950-9b80-d89c32534bad",
                                 "PreAmp_JCM800AT4=\"6.5\" Bass_JCM800AT4=\"4\" Middle_JCM800AT4=\"7\" "
                                 "Treble_JCM800AT4=\"5.5\" Presence_JCM800AT4=\"3\" "
                                 "Master_JCM800AT4=\"2.5\" Sensitivity_JCM800AT4=\"1\"");

struct Scratch
{
    juce::File dir = juce::File::createTempFile("openrig-at5p");
    Scratch() { dir.createDirectory(); }
    ~Scratch() { dir.deleteRecursively(); }
};

std::vector<std::string> types(const json& rig, const char* zone)
{
    std::vector<std::string> out;
    if (rig["zones"].contains(zone))
        for (const auto& b : rig["zones"][zone])
            out.push_back(b["type"].get<std::string>());
    return out;
}

// The report is sent both as a sentence and in parts (file name, OpenRig gear, settings). The two must say the same.
void checkParts(const presets::ImportReport& report)
{
    using K = presets::ImportLine::Kind;
    for (const auto& l : report.lines)
    {
        INFO(l.source << ": " << l.text);
        if (l.kind == K::Note)
            continue;
        CHECK_FALSE(l.source.empty());
        if (l.kind == K::Skipped)
        {
            CHECK(l.target.empty());
            CHECK_FALSE(l.detail.empty());
            CHECK(l.text.find(l.detail) != std::string::npos);
            continue;
        }
        CHECK_FALSE(l.target.empty());
        if (l.kind == K::Substituted)
            CHECK(l.text.find(l.target) != std::string::npos);
        // The sentence counts a long list ("10 settings"); the parts always name each one.
        const bool counted = l.text.find(std::to_string(l.carried.size()) + " settings") != std::string::npos;
        for (const auto& c : l.carried)
            CHECK((counted || l.text.find(c) != std::string::npos));
        CHECK((l.text.find("carried over: ") != std::string::npos) == (l.kind == K::Substituted && !l.carried.empty()));
        if (l.text.find("not carried: ") != std::string::npos)
            CHECK_FALSE(l.missed.empty());
        for (const auto& m : l.missed)
            CHECK(l.text.find(m) != std::string::npos);
        if (!l.where.empty())
            CHECK(l.text.find(l.where + ": ") == 0);
        CHECK(l.off == (l.text.find("(off, as in the file)") != std::string::npos));
    }
}

const presets::ImportLine* lineFor(const presets::ImportReport& r, const std::string& source, std::size_t nth = 0)
{
    for (const auto& l : r.lines)
        if (l.source == source && nth-- == 0)
            return &l;
    return nullptr;
}

bool noted(const presets::ImportReport& r, const std::string& words)
{
    for (const auto& l : r.lines)
        if (l.text.find(words) != std::string::npos)
            return true;
    return false;
}

} // namespace

TEST_CASE("Anything that isn't an .at5p preset is refused", "[presets][at5p]")
{
    test::ScopedJuce juce;
    presets::ImportedPreset out;
    std::string error;
    const auto good = preset("Chain11", kLeadAmp + cab('A'));
    REQUIRE(presets::at5pToRig(good, out, error));

    CHECK_FALSE(presets::at5pToRig("", out, error));
    CHECK_FALSE(presets::at5pToRig("not xml at all", out, error));
    CHECK_FALSE(presets::at5pToRig("<Other><Chain Preset=\"Chain11\"/></Other>", out, error));
    CHECK(error.find("AmpliTube") != std::string::npos);
    CHECK_FALSE(presets::at5pToRig("<!DOCTYPE x [<!ENTITY a \"b\">]>" + good, out, error));

    // The earlier program's layout, a chain this one doesn't know, and a preset with nothing in it.
    CHECK_FALSE(presets::at5pToRig(preset("0", kLeadAmp + cab('A'), "at4p"), out, error));
    CHECK(error.find("earlier") != std::string::npos);
    CHECK_FALSE(presets::at5pToRig(preset("Chain99", kLeadAmp + cab('A')), out, error));
    CHECK(error.find("Chain99") != std::string::npos);
    CHECK_FALSE(presets::at5pToRig(preset("Chain11", section("StompA1", {})), out, error));
    CHECK(error.find("Nothing") != std::string::npos);

    // Cut short or damaged anywhere: refused or read, never a crash.
    const auto whole = preset("Chain12", section("StompA1", {{kOverScream, "Drive=\"7\""}}) + kLeadAmp + cab('A') +
                                             section("RackA", {{kParametric3, ""}}, 2));
    for (std::size_t n = 0; n < whole.size(); n += 7)
        presets::at5pToRig(juce::String(whole.substr(0, n)), out, error);
    for (std::size_t i = 0; i < whole.size(); i += 5)
    {
        auto bad = whole;
        bad[i] = bad[i] == '"' ? 'x' : '"';
        presets::at5pToRig(juce::String(bad), out, error);
    }
}

TEST_CASE("A single-chain .at5p becomes the same chain, with settings in the same units carried over",
          "[presets][at5p]")
{
    test::ScopedJuce juce;
    presets::ImportedPreset out;
    std::string error;
    const auto xml = preset(
        "Chain11",
        section("StompA1", {{kNoiseGate, "Bypass=\"0\" Threshold=\"0.01\" Release=\"200\" Depth=\"-60\""},
                            {kOverScream, "Bypass=\"1\" Drive=\"7\" Level=\"5\" Tone=\"3\""},
                            {kNobody, "Bypass=\"0\" Amount=\"3\""},
                            {kCrusher, "Bypass=\"0\""}}) +
            // A section the single chain doesn't use.
            section("StompA2", {{kOverScream, "Drive=\"1\""}}) +
            section("StompB1", {{kGraphic10, "Band31=\"-15\" Band62=\"-3\" Band125=\"0\" Band250=\"1.5\" Band500=\"2\" "
                                             "Band1000=\"-4\" Band2000=\"3\" "
                                             "Band4000=\"4.5\" Band8000=\"6\" Band16000=\"-10\" Level=\"-2\""}}) +
            kLeadAmp +
            section("LoopFxA",
                    {{kDigitalDelay, "Bypass=\"0\" Mode=\"ST\" DelayTime=\"375\" Feedback=\"30\" Mix=\"25\" "
                                     "BPMSync=\"0\" BPMMeter=\"1/4\""},
                     {kDigitalDelay,
                      "Bypass=\"0\" DelayTime=\"750\" Feedback=\"40\" Mix=\"100\" BPMSync=\"1\" BPMMeter=\"1/8d\""}},
                    4) +
            cab('A') +
            // Gains are factors: 2 is +6.02 dB, 0.5 is -6.02 dB, 1 is flat. 60 Hz is below both of OpenRig's bell
            // bands.
            section("RackA",
                    {{kParametric3, "BassGain=\"0.5\" BassFreq=\"60\" BassQ=\"1\" MidGain=\"2\" MidFreq=\"800\" "
                                    "MidQ=\"1.5\" HighGain=\"1\" "
                                    "HighFreq=\"5000\" HighQ=\"0.7\" Mode_ParametricEQ=\"Mid\""}},
                    2) +
            section("RackMaster", {{kDigitalReverb, "Bypass=\"0\" DecayTime=\"3\" Mix=\"20\""}}, 6,
                    "Bypass=\"1\" Mute=\"0\""));
    REQUIRE(presets::at5pToRig(xml, out, error));
    const auto& rig = out.rig;
    CHECK(rig["chainType"] == "single");
    CHECK(types(rig, "pre") == std::vector<std::string>{"gate", "overdrive", "rack.graphic10"});
    CHECK(types(rig, "b0.amp") == std::vector<std::string>{"amp.amberline"});
    CHECK(types(rig, "b0.loop") == std::vector<std::string>{"delay", "delay"});
    CHECK(types(rig, "b0.cab").size() == 1);
    CHECK(types(rig, "b0.post") == std::vector<std::string>{"rack.parametric"});
    CHECK(types(rig, "master") == std::vector<std::string>{"rack.hall"});
    CHECK_FALSE(rig.contains("mixer"));

    // The gate: a gain factor of 0.01 is -40 dB; the times and depths are the file's.
    const auto& gate = rig["zones"]["pre"][0];
    CHECK(gate["bypass"] == false);
    CHECK(gate["params"]["threshold"].get<double>() == Approx(-40.0).margin(0.01));
    CHECK(gate["params"]["release"].get<double>() == Approx(200.0));
    CHECK(gate["params"]["range"].get<double>() == Approx(-60.0));

    // A pedal that is off stays off; its 0-10 knobs come across, its Level (a knob there, decibels here) doesn't.
    const auto& drive = rig["zones"]["pre"][1];
    CHECK(drive["bypass"] == true);
    CHECK(drive["params"]["drive"].get<double>() == Approx(7.0));
    CHECK(drive["params"]["tone"].get<double>() == Approx(3.0));
    CHECK_FALSE(drive["params"].contains("level"));

    // The graphic EQ's ten bands are at the same frequencies: decibels straight across, held to OpenRig's +/-12.
    const auto& eq = rig["zones"]["pre"][2]["params"];
    CHECK(eq["band1"].get<double>() == Approx(-12.0));
    CHECK(eq["band4"].get<double>() == Approx(1.5));
    CHECK(eq["band9"].get<double>() == Approx(6.0));
    CHECK(eq["band10"].get<double>() == Approx(-10.0));

    // The amp's knobs: its preamp is the gain.
    const auto& head = rig["zones"]["b0.amp"][0]["params"];
    CHECK(head["gain"].get<double>() == Approx(6.5));
    CHECK(head["bass"].get<double>() == Approx(4.0));
    CHECK(head["middle"].get<double>() == Approx(7.0));
    CHECK(head["treble"].get<double>() == Approx(5.5));
    CHECK(head["presence"].get<double>() == Approx(3.0));
    CHECK(head["master"].get<double>() == Approx(2.5));

    // A delay: milliseconds and percent. One that follows the tempo keeps OpenRig's time.
    const auto& delay = rig["zones"]["b0.loop"][0]["params"];
    CHECK(delay["time"].get<double>() == Approx(375.0));
    CHECK(delay["feedback"].get<double>() == Approx(30.0));
    CHECK(delay["mix"].get<double>() == Approx(25.0));
    const auto& synced = rig["zones"]["b0.loop"][1]["params"];
    CHECK_FALSE(synced.contains("time"));
    CHECK(synced["mix"].get<double>() == Approx(100.0));
    REQUIRE(lineFor(out.report, "Digital Delay", 1) != nullptr);
    CHECK(lineFor(out.report, "Digital Delay", 1)->text.find("tempo") != std::string::npos);

    // The parametric EQ: the mid band lands in a bell band here, the 60 Hz one has nowhere to go, the flat one is
    // nothing.
    const auto& para = rig["zones"]["b0.post"][0]["params"];
    CHECK(para["mid1Freq"].get<double>() == Approx(800.0));
    CHECK(para["mid1Gain"].get<double>() == Approx(6.0206).margin(0.001));
    CHECK(para["mid1Q"].get<double>() == Approx(1.5));
    CHECK_FALSE(para.contains("mid2Freq"));
    REQUIRE(lineFor(out.report, "Parametric EQ 3") != nullptr);
    CHECK(lineFor(out.report, "Parametric EQ 3")->text.find("1 band is outside") != std::string::npos);

    // A section that is switched off has everything in it off.
    CHECK(rig["zones"]["master"][0]["bypass"] == true);
    CHECK(rig["zones"]["master"][0]["params"]["mix"].get<double>() == Approx(20.0));

    // The report: an unknown model with its id, a model with no counterpart, and the section that isn't in this layout.
    using K = presets::ImportLine::Kind;
    REQUIRE(lineFor(out.report, "Unknown unit") != nullptr);
    CHECK(lineFor(out.report, "Unknown unit")->kind == K::Skipped);
    CHECK(lineFor(out.report, "Unknown unit")->text.find("12345678") != std::string::npos);
    REQUIRE(lineFor(out.report, "Crusher") != nullptr);
    CHECK(lineFor(out.report, "Crusher")->kind == K::Skipped);
    REQUIRE(lineFor(out.report, "JCM800AT4") != nullptr);
    CHECK(lineFor(out.report, "JCM800AT4")->text.find("Gain, Bass, Middle, Treble, Presence, Master") !=
          std::string::npos);
    REQUIRE(lineFor(out.report, "Cab A") != nullptr);
    CHECK(noted(out.report, "1 unit sits in a part of the chain this layout doesn't use (StompA2)"));
    CHECK(out.info.tags == std::vector<std::string>{"Imported"});

    // Every value written is one the gear accepts as it is.
    for (const auto& [zone, blocks] : rig["zones"].items())
        for (const auto& b : blocks)
        {
            if (b["params"].empty())
                continue;
            const auto made = gear::Registry::instance().create(b["type"].get<std::string>(), {});
            REQUIRE(made != nullptr);
            for (const auto& [id, value] : b["params"].items())
            {
                bool found = false;
                for (int i = 0; i < made->params().size(); ++i)
                    if (made->params().spec(i).id == id)
                    {
                        found = true;
                        CHECK(made->params().spec(i).clamp(value.get<float>()) == Approx(value.get<float>()));
                    }
                INFO(zone << " " << id);
                CHECK(found);
            }
        }
}

TEST_CASE("A three-way .at5p becomes three paths with the file's mixer, and each amp its nearest kind",
          "[presets][at5p]")
{
    test::ScopedJuce juce;
    presets::ImportedPreset out;
    std::string error;
    const std::string studio = "<Studio DI_Level=\"-201\" DI_Pan=\"0.5\" DI_Mute=\"0\" Cab1_Bus_Level=\"0.65\" "
                               "Cab1_Bus_Pan=\"0.5\" Cab1_Bus_Mute=\"0\" "
                               "Cab2_Bus_Level=\"-201\" Cab2_Bus_Pan=\"1\" Cab2_Bus_Mute=\"0\" Cab3_Bus_Level=\"-3\" "
                               "Cab3_Bus_Pan=\"0\" Cab3_Bus_Mute=\"1\"/>";
    const auto xml = preset(
        "Chain13",
        section("StompA1", {{kOverScream, "Drive=\"11\" Tone=\"5\""}}) +
            section("StompStereo", {{kDigitalDelay, "DelayTime=\"5000\" Mix=\"50\""}}, 3) +
            section("StompB3", {{kNoiseGate, "Threshold=\"0\""}}) +
            // An amp the table doesn't list, named by its own settings; one with only a volume; one nobody could place.
            amp('A', "0000aaaa-0000-0000-0000-000000000001",
                "Gain_AmpegSomethingNew=\"3\" Bass_AmpegSomethingNew=\"6\" Volume_AmpegSomethingNew=\"8\"") +
            amp('B', "e3d7fcaa-742f-421c-902e-5f04c0290b96", "Volume_AmpVoxAC30BrianMay=\"10\"",
                "Bypass=\"1\" Mute=\"0\"") +
            amp('C', "0000aaaa-0000-0000-0000-000000000002", "Loudness=\"4\" Bass=\"12\" Treble=\"-6 dB\"") + cab('A') +
            cab('B', "Bypass=\"1\" Mute=\"0\"") + cab('C') + studio +
            section("RackC", {{kDigitalReverb, "Mix=\"35\""}}, 2) +
            section("RackDI", {{kDigitalReverb, "Mix=\"35\""}}, 2));
    REQUIRE(presets::at5pToRig(xml, out, error));
    const auto& rig = out.rig;
    CHECK(rig["chainType"] == "split3");
    CHECK(types(rig, "pre") == std::vector<std::string>{"overdrive"});
    CHECK(types(rig, "split") == std::vector<std::string>{"delay"});
    CHECK(types(rig, "b2.pre") == std::vector<std::string>{"gate"});
    CHECK(types(rig, "b0.amp") == std::vector<std::string>{"amp.deepwell"});
    CHECK(types(rig, "b1.amp") == std::vector<std::string>{"amp.amberline"});
    CHECK(types(rig, "b2.amp") == std::vector<std::string>{"amp.amberline"});
    CHECK(types(rig, "b2.post") == std::vector<std::string>{"rack.hall"});
    for (const char* zone : {"b0.cab", "b1.cab", "b2.cab"})
        CHECK(types(rig, zone).size() == 1);

    // A knob past 10 isn't a 0-10 knob, so it is left; a time past OpenRig's longest is its longest; a gate at zero is
    // at the bottom.
    CHECK_FALSE(rig["zones"]["pre"][0]["params"].contains("drive"));
    CHECK(rig["zones"]["pre"][0]["params"]["tone"].get<double>() == Approx(5.0));
    CHECK(rig["zones"]["split"][0]["params"]["time"].get<double>() == Approx(2000.0));
    CHECK(rig["zones"]["b2.pre"][0]["params"]["threshold"].get<double>() == Approx(-96.0));

    // With a gain knob the volume is the master; without one the volume is what drives the amp.
    const auto& a = rig["zones"]["b0.amp"][0]["params"];
    CHECK(a["gain"].get<double>() == Approx(3.0));
    CHECK(a["master"].get<double>() == Approx(8.0));
    const auto& b = rig["zones"]["b1.amp"][0];
    CHECK(b["bypass"] == true);
    CHECK(b["params"]["gain"].get<double>() == Approx(10.0));
    CHECK_FALSE(b["params"].contains("master"));
    CHECK(rig["zones"]["b1.cab"][0]["bypass"] == true);
    CHECK(rig["zones"]["b2.amp"][0]["params"].empty());

    REQUIRE(lineFor(out.report, "Ampeg Something New") != nullptr);
    REQUIRE(lineFor(out.report, "Vox AC30 Brian May") != nullptr);
    REQUIRE(lineFor(out.report, "Amp (model 0000aaaa)") != nullptr);
    CHECK(lineFor(out.report, "Amp (model 0000aaaa)")->text.find("stands in") != std::string::npos);
    CHECK(lineFor(out.report, "Amp (model 0000aaaa)")->text.find("Path C: ") == 0);

    // The mixer: decibels held to the fader's range, pan from 0..1 to left..right, mutes.
    const auto& mixer = rig["mixer"]["params"];
    CHECK(mixer["a.level"].get<double>() == Approx(0.65));
    CHECK(mixer["a.pan"].get<double>() == Approx(0.0));
    CHECK(mixer["a.mute"] == false);
    CHECK(mixer["b.level"].get<double>() == Approx(-60.0));
    CHECK(mixer["b.pan"].get<double>() == Approx(100.0));
    CHECK(mixer["c.level"].get<double>() == Approx(-3.0));
    CHECK(mixer["c.pan"].get<double>() == Approx(-100.0));
    CHECK(mixer["c.mute"] == true);
    REQUIRE(lineFor(out.report, "Mixer") != nullptr);
    CHECK(lineFor(out.report, "Mixer")->kind == presets::ImportLine::Kind::Carried);
    checkParts(out.report);

    // The three-way split has no DI rack; the file's DI is mentioned.
    CHECK(noted(out.report, "1 unit sits in a part of the chain this layout doesn't use (RackDI)"));
    CHECK(noted(out.report, "direct signal"));
}

TEST_CASE("The other .at5p layouts: two in parallel, and one amp into two cabs", "[presets][at5p]")
{
    test::ScopedJuce juce;
    std::string error;
    const auto second = amp('B', "52f28b23-0000-0000-0000-000000000000", "Gain_AmpegSVTClassic=\"5\"");

    presets::ImportedPreset parallel;
    REQUIRE(presets::at5pToRig(
        preset("Chain22", section("StompA1", {{kOverScream, ""}}) + section("StompA2", {{kNoiseGate, ""}}) +
                              section("StompB2", {{kGraphic10, ""}}) + kLeadAmp + second + cab('A') + cab('B') +
                              section("RackB", {{kDigitalReverb, ""}}, 2) + amp('C', "8fe96936-0", "") + cab('C')),
        parallel, error));
    CHECK(parallel.rig["chainType"] == "parallel");
    CHECK(types(parallel.rig, "inL") == std::vector<std::string>{"overdrive"});
    CHECK(types(parallel.rig, "inR") == std::vector<std::string>{"gate"});
    CHECK(types(parallel.rig, "b1.pre") == std::vector<std::string>{"rack.graphic10"});
    CHECK(types(parallel.rig, "b0.amp") == std::vector<std::string>{"amp.amberline"});
    CHECK(types(parallel.rig, "b1.amp") == std::vector<std::string>{"amp.deepwell"});
    // The table knows the model by one spelling and the file's settings use another: the knobs still come across.
    presets::ImportedPreset respelled;
    REQUIRE(presets::at5pToRig(
        preset("Chain11",
               amp('A', "5d235e0d-9fd7-429e-b483-6f815281f3d7",
                   "NormalVol_VOXCopperAC30=\"8\" Bass_VOXCopperAC30=\"3\" VibTrem_VOXCopperAC30=\"Vibrato\"") +
                   cab('A')),
        respelled, error));
    CHECK(respelled.rig["zones"]["b0.amp"][0]["params"]["gain"].get<double>() == Approx(8.0));
    CHECK(respelled.rig["zones"]["b0.amp"][0]["params"]["bass"].get<double>() == Approx(3.0));
    CHECK(types(parallel.rig, "b1.post") == std::vector<std::string>{"rack.hall"});
    CHECK_FALSE(parallel.rig["zones"].contains("b2.amp"));
    // No settings in the file: everything at OpenRig's defaults, and said so.
    CHECK(parallel.rig["zones"]["inL"][0]["params"].empty());
    CHECK(lineFor(parallel.report, "OverScream")->text.find("default settings") != std::string::npos);

    presets::ImportedPreset twoCabs;
    REQUIRE(presets::at5pToRig(preset("Chain11Split", section("StompB1", {{kOverScream, ""}}) + kLeadAmp + cab('A') +
                                                          cab('B') + section("RackA", {{kDigitalReverb, ""}}, 2) +
                                                          section("RackB", {{kDigitalDelay, ""}}, 2)),
                               twoCabs, error));
    CHECK(twoCabs.rig["chainType"] == "single");
    CHECK(types(twoCabs.rig, "pre") == std::vector<std::string>{"overdrive"});
    CHECK(types(twoCabs.rig, "b0.cab").size() == 1);
    CHECK(types(twoCabs.rig, "b0.post") == std::vector<std::string>{"rack.hall", "delay"});
    CHECK(noted(twoCabs.report, "two cabs"));

    // More units than a zone holds: the rest are reported, not dropped silently.
    presets::ImportedPreset full;
    const std::vector<Slot> six(6, Slot{kOverScream, ""});
    REQUIRE(presets::at5pToRig(
        preset("Chain12", section("StompA1", six) + section("StompStereo", six, 6) + kLeadAmp + cab('A')), full,
        error));
    CHECK(types(full.rig, "pre").size() == 6);
    CHECK(types(full.rig, "split").size() == 3);
    CHECK(noted(full.report, "chain is full"));
}

TEST_CASE("An imported .at5p is saved to the library, loads and plays", "[presets][at5p]")
{
    test::ScopedJuce juce;
    Scratch scratch;
    test::setEnv("OPENRIG_PRESETS_DIR", scratch.dir.getChildFile("Presets").getFullPathName().toRawUTF8());
    {
        const std::string studio = "<Studio DI_Mute=\"1\" Cab1_Bus_Level=\"0\" Cab1_Bus_Pan=\"0\" Cab1_Bus_Mute=\"0\" "
                                   "Cab2_Bus_Level=\"0\" Cab2_Bus_Pan=\"1\" "
                                   "Cab2_Bus_Mute=\"0\"/>";
        const auto source = scratch.dir.getChildFile("My Tone.at5p");
        REQUIRE(source.replaceWithText(preset(
            "Chain12", section("StompA1", {{kOverScream, "Drive=\"2\" Tone=\"5\""}}) + kLeadAmp +
                           amp('B', "e3d7fcaa-742f-421c-902e-5f04c0290b96", "Volume_AmpVoxAC30BrianMay=\"10\"") +
                           cab('A') + cab('B') + studio +
                           section("RackMaster",
                                   {{kDigitalDelay, "DelayTime=\"300\" Feedback=\"20\" Mix=\"15\" BPMSync=\"0\""}}))));

        OpenRigProcessor proc;
        test::TestHost host(proc);
        host.prepare(48000.0, 256);
        presets::ImportReport report;
        std::string error;
        const auto id = proc.presetLibrary().importFile(source, error, &report);
        INFO(error);
        REQUIRE(id == "user/My Tone");
        CHECK(report.name == "My Tone");

        REQUIRE(proc.loadPreset(id, error));
        CHECK(proc.rig().chainType() == engine::ChainType::Split2);
        REQUIRE(proc.rig().zone("b0.amp").size() == 1);
        REQUIRE(proc.rig().zone("b1.cab").size() == 1);
        REQUIRE(proc.rig().zone("master").size() == 1);
        CHECK(proc.rig().zone("master").front()->params().get(0) == Approx(300.0f));

        juce::AudioBuffer<float> buffer(2, 256);
        juce::MidiBuffer midi;
        const auto ready = [&] {
            if (!proc.isRigSettled())
                return false;
            for (const auto& block : proc.rig().allBlocks())
                if (!block->isSettled())
                    return false;
            return true;
        };
        bool settled = false;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        for (int i = 0; !settled && std::chrono::steady_clock::now() < deadline; ++i)
        {
            proc.waitForLoads();
            buffer.clear();
            proc.processBlock(buffer, midi);
            proc.serviceMessageThread();
            settled = i >= 4 && ready();
            if (!settled)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(settled);

        // A note comes out of both sides (path A is panned left, path B right), finite and audible.
        double peak[2] = {0.0, 0.0};
        for (int block = 0; block < 200; ++block)
        {
            for (int i = 0; i < 256; ++i)
            {
                const int n = block * 256 + i;
                const float s =
                    0.2f * std::sin(static_cast<float>(n) * 2.0f * juce::MathConstants<float>::pi * 196.0f / 48000.0f);
                buffer.setSample(0, i, s);
                buffer.setSample(1, i, s);
            }
            proc.processBlock(buffer, midi);
            for (int ch = 0; ch < 2; ++ch)
            {
                REQUIRE(std::isfinite(buffer.getMagnitude(ch, 0, 256)));
                if (block > 100)
                    peak[ch] = std::max(peak[ch], static_cast<double>(buffer.getMagnitude(ch, 0, 256)));
            }
        }
        CHECK(peak[0] > 0.01);
        CHECK(peak[1] > 0.01);

        // The Import button offers .at5p, loads the preset, and tells the window once what became what.
        UiController ui(proc);
        ui.poll();
        std::string patterns;
        ui.setFileChooser([&](const std::string&, const std::string& p, const std::string&, auto done) {
            patterns = p;
            done(source.getFullPathName().toStdString());
        });
        REQUIRE(ui.handle("importPreset", {})["ok"] == true);
        CHECK(patterns.find("*.at5p") != std::string::npos);
        CHECK(proc.currentPreset().id == "user/My Tone 2");
        json told;
        for (const auto& e : ui.poll())
            if (e.name == "rig")
                told = e.payload["session"]["imported"];
        REQUIRE(told.is_object());
        CHECK(told["name"] == "My Tone");
        CHECK(told["lines"].size() == report.lines.size());
        CHECK(told["lines"][0]["source"] == "OverScream");
        CHECK(told["lines"][0]["target"] == report.lines[0].target); // the parts reach the window too
        CHECK_FALSE(report.lines[0].target.empty());

        const auto junk = scratch.dir.getChildFile("junk.at5p");
        junk.replaceWithText("not a preset");
        ui.setFileChooser([&](const std::string&, const std::string&, const std::string&, auto done) {
            done(junk.getFullPathName().toStdString());
        });
        REQUIRE(ui.handle("importPreset", {})["ok"] == true);
        CHECK(proc.currentPreset().id == "user/My Tone 2");
        CHECK(ui.snapshot()["session"]["error"].get<std::string>().find("AmpliTube") != std::string::npos);
    }
    test::unsetEnv("OPENRIG_PRESETS_DIR");
}

// For checking real files by hand: OPENRIG_AT5P_DIR=<folder> openrig_tests "[.at5p-files]"
// OPENRIG_AT5P_OUT=<folder> also saves each as a preset there, as the Import button does.
TEST_CASE("Real .at5p files import", "[.at5p-files]")
{
    test::ScopedJuce juce;
    const juce::File dir{juce::SystemStats::getEnvironmentVariable("OPENRIG_AT5P_DIR", {})};
    REQUIRE(dir.isDirectory());
    const auto saveTo = juce::SystemStats::getEnvironmentVariable("OPENRIG_AT5P_OUT", {});
    const bool quiet = juce::SystemStats::getEnvironmentVariable("OPENRIG_AT5P_QUIET", {}).isNotEmpty();
    int files = 0, read = 0;
    std::map<std::string, int> refused, kinds, leftOut;
    for (const auto& entry : juce::RangedDirectoryIterator(dir, true, "*.at5p", juce::File::findFiles))
    {
        ++files;
        presets::ImportedPreset out;
        std::string error;
        const bool ok = presets::importAt5p(entry.getFile(), out, error);
        if (ok)
            checkParts(out.report);
        if (!ok)
        {
            ++refused[error.substr(0, 60)];
            continue;
        }
        ++read;
        if (saveTo.isNotEmpty())
            CHECK_FALSE(presets::PresetLibrary(juce::File(saveTo).getChildFile("Presets"))
                            .importFile(entry.getFile(), error)
                            .empty());
        if (!quiet)
            std::cout << "\n== " << entry.getFile().getFileName() << "\n";
        for (const auto& l : out.report.lines)
        {
            ++kinds[l.kind == presets::ImportLine::Kind::Substituted ? "became"
                    : l.kind == presets::ImportLine::Kind::Skipped   ? "left out"
                                                                     : "other"];
            if (l.kind == presets::ImportLine::Kind::Skipped)
                ++leftOut[l.source + ": " +
                          l.text.substr(l.text.rfind(": ") == std::string::npos ? 0 : l.text.rfind(": ") + 2)];
            if (!quiet)
                std::cout << "  [" << static_cast<int>(l.kind) << "] " << l.source << (l.source.empty() ? "" : ": ")
                          << l.text << "\n";
        }
    }
    std::cout << "\n" << files << " files, " << read << " read\n";
    for (const auto& [why, n] : refused)
        std::cout << "  refused " << n << ": " << why << "\n";
    for (const auto& [kind, n] : kinds)
        std::cout << "  " << kind << ": " << n << "\n";
    for (const auto& [what, n] : leftOut)
        std::cout << "  left out x" << n << " " << what << "\n";
    CHECK(read > 0);
}
