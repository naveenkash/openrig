// Importing another program's rack presets (.ngrr). The files here are
// built by the test in the layout the importer reads: none of that
// program's own presets are in the repository.
#include "engine/FileRef.h"
#include "gear/IrCabBlock.h"
#include "presets/NgrrImport.h"
#include "presets/PresetLibrary.h"
#include "support/NgrrFixtures.h"
#include "support/TestHost.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstring>

using namespace openrig;
using Catch::Approx;
using json = nlohmann::json;
using namespace openrig::test;

namespace {

std::vector<std::string> types(const json& rig, const char* zone)
{
    std::vector<std::string> out;
    if (rig["zones"].contains(zone))
        for (const auto& b : rig["zones"][zone])
            out.push_back(b["type"].get<std::string>());
    return out;
}

int count(const presets::ImportReport& r, presets::ImportLine::Kind kind)
{
    return static_cast<int>(
        std::count_if(r.lines.begin(), r.lines.end(), [&](const auto& l) { return l.kind == kind; }));
}

} // namespace

TEST_CASE("A .ngrr rack is unpacked from its container, and anything else is refused", "[presets][ngrr]")
{
    test::ScopedJuce juce;
    const auto xml = rack(component("Skreamer", {{"On/Off", 1}}));
    juce::String read;
    std::string error;
    REQUIRE(presets::ngrrRackXml(container(xml), read, error));
    CHECK(read.trim().toStdString() == juce::String(xml).trim().toStdString());

    // The newer container: nested items with the same block stored as it is, among other things.
    {
        const auto block = [](const std::string& text) {
            juce::MemoryOutputStream out;
            out.writeInt64(static_cast<juce::int64>(text.size() + 12));
            out.write(" LMX", 4);
            put32(out, 1);
            put32(out, static_cast<std::uint32_t>(text.size()));
            out.write(text.data(), text.size());
            return out.getMemoryBlock();
        };
        juce::MemoryOutputStream newer;
        newer.writeInt64(0);
        put32(newer, 1);
        newer.write("hsin", 4);
        newer.writeRepeatedByte(0, 40);
        newer << block("<?xml version=\"1.0\" ?>\n<soundinfo version=\"400\"/>") << block(xml);
        newer.write(" LMX then nothing", 17);
        juce::String fromNewer;
        REQUIRE(presets::ngrrRackXml(newer.getMemoryBlock(), fromNewer, error));
        CHECK(fromNewer == read);
        const auto whole = newer.getMemoryBlock();
        for (std::size_t i = 0; i < whole.getSize(); i += 3)
        {
            auto bad = whole;
            static_cast<char*>(bad.getData())[i] = static_cast<char>(static_cast<char*>(bad.getData())[i] ^ 0x5a);
            presets::ImportedPreset out;
            Scratch scratch;
            if (presets::ngrrRackXml(bad, fromNewer, error))
                presets::ngrrToRig(fromNewer, scratch.dir, out, error);
        }
        CHECK_FALSE(presets::ngrrRackXml(juce::MemoryBlock(whole.getData(), 200), fromNewer, error));
    }

    // Not the container, cut short, sizes that lie, and a document type.
    const auto good = container(xml);
    CHECK_FALSE(presets::ngrrRackXml(juce::MemoryBlock("{\"format\": \"openrig-preset\"}", 28), read, error));
    CHECK_FALSE(error.empty());
    CHECK_FALSE(presets::ngrrRackXml(juce::MemoryBlock(), read, error));
    for (const std::size_t keep : {std::size_t{60}, std::size_t{80}, good.getSize() - 5})
        CHECK_FALSE(presets::ngrrRackXml(juce::MemoryBlock(good.getData(), keep), read, error));
    {
        auto lying = good;
        const std::uint32_t huge = 0x7fffffffu;
        std::memcpy(static_cast<char*>(lying.getData()) + 64 + 20, &huge, 4); // unpacked size
        CHECK_FALSE(presets::ngrrRackXml(lying, read, error));
        lying = good;
        std::memcpy(static_cast<char*>(lying.getData()) + 64 + 16, &huge, 4); // packed size
        CHECK_FALSE(presets::ngrrRackXml(lying, read, error));
    }
    CHECK_FALSE(presets::ngrrRackXml(container("<!DOCTYPE x [<!ENTITY a \"b\">]>" + xml), read, error));

    // Every byte flipped in turn: refused or read, never a crash.
    for (std::size_t i = 0; i < good.getSize(); ++i)
    {
        auto bad = good;
        static_cast<char*>(bad.getData())[i] = static_cast<char>(static_cast<char*>(bad.getData())[i] ^ 0x5a);
        presets::ImportedPreset out;
        Scratch scratch;
        if (presets::ngrrRackXml(bad, read, error))
            presets::ngrrToRig(read, scratch.dir, out, error);
    }
}

TEST_CASE("A single-path rack becomes the same kind of chain in the same order", "[presets][ngrr]")
{
    test::ScopedJuce juce;
    Scratch scratch;
    const auto xml = rack(
        component("Noise Reduction", {{"On/Off", 1}, {"Threshold", 0.25}}) +
        component("Skreamer", {{"On/Off", 0}, {"Volume", 1.0}, {"Tone", 0.5}, {"Drive", 0.2}}) +
        component("Hot Solo+",
                  {{"On/Off", 1},
                   {"Normal", 0.1},
                   {"Overdrive", 0.7},
                   {"Channel", 1},
                   {"Bass", 0.5},
                   {"Middle", 1.0},
                   {"Treble", 0.0},
                   {"Master", 0.4},
                   {"Presence", 0.9},
                   {"Depth", 0.3}}) +
        component("Custom EQ", {{"On/Off", 1}, {"Tone", 0.4}}) +
        component("Control Room Pro", {{"On/Off", 1}, {"Cabinet 1", 24}}) +
        component("Tape Echo", {{"On/Off", 1}, {"Feedback", 0.5}, {"Echo Volume", 0.2}, {"Head A", 4}}) +
        component("Some Future Thing", {{"On/Off", 1}}) + component("Loop Machine", {{"On/Off", 0}}));
    presets::ImportedPreset out;
    std::string error;
    REQUIRE(presets::ngrrToRig(xml, scratch.dir, out, error));

    const auto& rig = out.rig;
    CHECK(rig["chainType"] == "single");
    CHECK(types(rig, "pre") == std::vector<std::string>{"gate", "overdrive"});
    CHECK(types(rig, "b0.amp") == std::vector<std::string>{"amp.skylark"});
    CHECK(types(rig, "b0.loop") == std::vector<std::string>{"rack.parametric"});
    CHECK(types(rig, "b0.cab") == std::vector<std::string>{"cab.heavy212"}); // Stormglass's own cab
    CHECK(types(rig, "b0.post") == std::vector<std::string>{"rack.tapeecho"});

    // On and off as in the file.
    CHECK(rig["zones"]["pre"][0]["bypass"] == false);
    CHECK(rig["zones"]["pre"][1]["bypass"] == true);

    // Knobs by position: the amp's gain is the channel in use.
    const auto& amp = rig["zones"]["b0.amp"][0]["params"];
    CHECK(amp["gain"].get<float>() == Approx(7.0f));
    CHECK(amp["bass"].get<float>() == Approx(5.0f));
    CHECK(amp["middle"].get<float>() == Approx(10.0f));
    CHECK(amp["treble"].get<float>() == Approx(0.0f));
    CHECK(amp["master"].get<float>() == Approx(4.0f));
    const auto& drive = rig["zones"]["pre"][1]["params"];
    CHECK(drive["drive"].get<float>() == Approx(2.0f));
    CHECK(drive["level"].get<float>() == Approx(12.0f)); // fully up
    // The noise reduction's threshold is known in dB (90 * position - 80); nothing else of it is.
    CHECK(rig["zones"]["pre"][0]["params"].size() == 1);
    CHECK(rig["zones"]["pre"][0]["params"]["threshold"].get<double>() == Approx(-57.5));
    CHECK_FALSE(rig["zones"]["b0.post"][0]["params"].contains("time"));
    CHECK_FALSE(rig["zones"]["b0.post"][0]["params"].contains("heads"));
    CHECK(rig["zones"]["b0.post"][0]["params"]["mix"].get<float>() == Approx(20.0f));

    // The report names what it couldn't place, and says what this is.
    using K = presets::ImportLine::Kind;
    CHECK(count(out.report, K::Substituted) == 6);
    CHECK(count(out.report, K::Skipped) == 1); // the unknown one; the looper, off, isn't worth a line
    const auto skipped = std::find_if(out.report.lines.begin(), out.report.lines.end(), [](const auto& l) {
        return l.kind == K::Skipped;
    });
    CHECK(skipped->source == "Some Future Thing");
    CHECK(skipped->detail == "OpenRig doesn't know this component yet");
    const auto asJson = out.report.toJson();
    CHECK(asJson["lines"][0].contains("target"));
    CHECK(asJson["lines"][0]["carried"].is_array());
    REQUIRE(out.report.lines.size() >= 2);
    CHECK(out.report.lines[out.report.lines.size() - 2].text.find("won't sound the same") != std::string::npos);
    CHECK(out.report.lines.back().text.find("Check the output level") != std::string::npos);
    CHECK(out.info.name == "From The File");
    checkParts(out.report);
    CHECK(out.info.author == "Someone");

    // The other channel of that amp.
    presets::ImportedPreset normal;
    REQUIRE(presets::ngrrToRig(rack(component("Hot Solo+", {{"Normal", 0.1}, {"Overdrive", 0.7}, {"Channel", 0}})),
                               scratch.dir, normal, error));
    CHECK(normal.rig["zones"]["b0.amp"][0]["params"]["gain"].get<float>() == Approx(1.0f));

    // A container's components take its place, in order; a split by frequency becomes a plain split.
    presets::ImportedPreset boxed;
    REQUIRE(presets::ngrrToRig(
        rack(component("Skreamer", {}) +
             "<component id=\"90000\" "
             "name=\"Container\"><component-audio><parameters/></"
             "component-audio><component-container num-components=\"2\">"
             "<component-data component-id=\"1\">" +
             component("Cat", {}) + "</component-data><component-data component-id=\"2\">" + component("Lead 800", {}) +
             "</component-data></component-container></component>" + component("Raum", {})),
        scratch.dir, boxed, error));
    CHECK(types(boxed.rig, "pre") == std::vector<std::string>{"overdrive", "dist.grit"});
    CHECK(types(boxed.rig, "b0.amp") == std::vector<std::string>{"amp.nightjar"});
    CHECK(types(boxed.rig, "b0.loop") == std::vector<std::string>{"rack.hall"});
    presets::ImportedPreset banded;
    REQUIRE(presets::ngrrToRig(rack(component("CrossOver", {}) + component("Bass Pro", {}) +
                                    component("CrossOver B", {}) + component("Plex", {}) +
                                    component("CrossOver Mix", {{"Pan Low", 0.5}, {"Pan High", 0.5}, {"X-Fade", 0.5}})),
                               scratch.dir, banded, error));
    CHECK(banded.rig["chainType"] == "split2");
    CHECK(types(banded.rig, "b0.amp") == std::vector<std::string>{"amp.deepwell"});
    CHECK(types(banded.rig, "b1.amp") == std::vector<std::string>{"amp.amberline"});

    // The fixed section that holds effects after the whole rack ("Global FX"; "Master FX" in older files) goes to the
    // master zone, and the metronome's tempo, the one plain number in the file, is the preset's.
    {
        const std::string fixed =
            "<fix-components num-items=\"2\"><fix-component id=\"12000\" name=\"Metronome\"><complete/><preset-part>"
            "<metronom-preset-part><parameter id=\"Tmp\" name=\"Tempo\" "
            "value=\"109.999992\"/></metronom-preset-part></preset-part>"
            "</fix-component><fix-component id=\"99000\" name=\"Global FX\"><complete><component id=\"99000\" "
            "name=\"Global FX\">"
            "<component-audio version=\"2\"/><component-container num-components=\"2\"><component-data "
            "component-id=\"1\">" +
            component("Raum", {{"Mix", 0.25}}) + "</component-data><component-data component-id=\"2\">" +
            component("Plex", {}) +
            "</component-data></component-container></component></complete><preset-part/></fix-component></"
            "fix-components>";
        auto text = rack(component("Skreamer", {}) + component("Lead 800", {{"Preamp", 0.7}, {"Master", 0.3}}) +
                         component("Twin Delay", {}));
        const std::string empty = "<fix-components num-items=\"0\"/>";
        REQUIRE(text.find(empty) != std::string::npos);
        text.replace(text.find(empty), empty.size(), fixed);
        presets::ImportedPreset global;
        REQUIRE(presets::ngrrToRig(text, scratch.dir, global, error));
        CHECK(types(global.rig, "pre") == std::vector<std::string>{"overdrive"});
        CHECK(types(global.rig, "b0.loop") == std::vector<std::string>{"rack.stereodelay"});
        CHECK(types(global.rig, "master") == std::vector<std::string>{"rack.hall"});
        CHECK(global.rig["zones"]["master"][0]["params"]["mix"].get<double>() == Approx(25.0));
        CHECK(types(global.rig, "b0.amp") == std::vector<std::string>{"amp.nightjar"});
        CHECK(global.rig["zones"]["b0.amp"][0]["params"]["gain"].get<double>() ==
              Approx(7.0)); // this amp's gain is its Preamp
        CHECK(global.rig["zones"]["b0.amp"][0]["params"]["master"].get<double>() == Approx(3.0));
        CHECK(global.info.tempo == Approx(110.0));
        bool tempoLine = false, ampLeftOut = false;
        for (const auto& l : global.report.lines)
        {
            tempoLine = tempoLine || (l.source == "Tempo" && l.text.find("110") == 0);
            ampLeftOut = ampLeftOut || (l.source == "Plex" && l.kind == presets::ImportLine::Kind::Skipped);
        }
        CHECK(tempoLine);
        CHECK(ampLeftOut);
    }

    // What drives an amp: the louder of two channels that are both always on; the channel the switch selects; and a
    // volume is the gain on an amp with nothing else, the master on one that has a gain.
    {
        const auto gainOf = [&](const std::string& components) {
            presets::ImportedPreset p;
            REQUIRE(presets::ngrrToRig(rack(components), scratch.dir, p, error));
            return p.rig["zones"]["b0.amp"][0]["params"];
        };
        CHECK(gainOf(component("Plex", {{"Volume I", 0.2}, {"Volume II", 0.8}}))["gain"].get<double>() == Approx(8.0));
        CHECK(gainOf(component("High White", {{"Normal", 0.6}, {"Brilliant", 0.1}, {"Master", 0.4}}))["gain"]
                  .get<double>() == Approx(6.0));
        CHECK(gainOf(component("Van 51", {{"Rhythm", 0.3}, {"Lead", 0.9}, {"Channel", 0}, {"Post Gain", 0.5}}))["gain"]
                  .get<double>() == Approx(3.0));
        CHECK(
            gainOf(component("Van 51", {{"Rhythm", 0.3}, {"Lead", 0.9}, {"Channel", 1}, {"Post Gain", 0.5}}))["master"]
                .get<double>() == Approx(5.0));
        // Names as older files spell them.
        CHECK(
            gainOf(component("Van 51", {{"Rhythm Pre Gain", 0.3}, {"Lead Pre Gain", 0.9}, {"LeadChannel", 1}}))["gain"]
                .get<double>() == Approx(9.0));
        CHECK(
            gainOf(component("Van 51", {{"Rhythm Pre Gain", 0.3}, {"Lead Pre Gain", 0.9}, {"LeadChannel", 0}}))["gain"]
                .get<double>() == Approx(3.0));
        const auto jump = gainOf(component("Jump", {{"Pre Amp Volume", 0.6}, {"Master Volume", 0.2}}));
        CHECK(jump["gain"].get<double>() == Approx(6.0));
        CHECK(jump["master"].get<double>() == Approx(2.0));
        const auto jazz = gainOf(component("Jazz Amp", {{"Volume", 0.4}}));
        CHECK(jazz["gain"].get<double>() == Approx(4.0));
        CHECK_FALSE(jazz.contains("master")); // one knob in the file sets one knob here
        const auto rage = gainOf(component("Bass Rage", {{"Gain", 0.2}, {"Volume", 0.9}, {"Midrange", 0.3}}));
        CHECK(rage["gain"].get<double>() == Approx(2.0));
        CHECK_FALSE(rage.contains("master")); // the amp it becomes has no master volume
        CHECK(rage["middle"].get<double>() == Approx(3.0));
    }

    // The older cabinet component is one unit and a panel per cabinet: one cab here, and nothing reported as left out.
    {
        presets::ImportedPreset legacy;
        REQUIRE(presets::ngrrToRig(
            rack(component("Twang Reverb", {}) + component("Cabinets &amp; Mics", {}) + component("CabPanel", {}) +
                 component("CabPanel", {}) + component("Freak", {}) + component("Stereo Tune", {})),
            scratch.dir, legacy, error));
        CHECK(types(legacy.rig, "b0.cab").size() == 1);
        CHECK(types(legacy.rig, "b0.post") == std::vector<std::string>{"rack.ringmod", "rack.enhancer"});
        CHECK(count(legacy.report, presets::ImportLine::Kind::Skipped) == 0);
    }

    // Knobs whose real value was measured on the other program carry as that value, not as a position: the parametric
    // EQ's gain (40 dB across the knob) and centre (20 Hz * 1000^position), and the tremolo's rate (0.2555 Hz *
    // 64^position).
    {
        const auto first = [&](const std::string& components, std::string& text) {
            presets::ImportedPreset p;
            REQUIRE(presets::ngrrToRig(rack(component("Plex", {}) + components), scratch.dir, p, error));
            for (const auto& l : p.report.lines)
                if (l.source != "Plex" && l.kind == presets::ImportLine::Kind::Substituted)
                    text = l.text;
            return p.rig["zones"]["b0.loop"][0];
        };
        std::string text;
        // 0.5 -> 632.5 Hz, 0.75 -> +10 dB; 0.8 -> 5024 Hz, 0.25 -> -10 dB. Written high band first: they are placed by
        // frequency.
        auto eq = first(
            component(
                "EQ Parametric",
                {{"Freq 1", 0.8}, {"Gain 1", 0.25}, {"Q 1", 0.1}, {"Freq 2", 0.5}, {"Gain 2", 0.75}, {"Volume", 0.6}}),
            text);
        CHECK(eq["type"] == "rack.parametric");
        CHECK(eq["params"]["mid1Freq"].get<double>() == Approx(632.5).margin(0.1));
        CHECK(eq["params"]["mid1Gain"].get<double>() == Approx(10.0));
        CHECK(eq["params"]["mid2Freq"].get<double>() == Approx(5023.8).margin(0.1));
        CHECK(eq["params"]["mid2Gain"].get<double>() == Approx(-10.0));
        CHECK_FALSE(eq["params"].contains("mid1Q")); // measured at three points only: not carried
        CHECK_FALSE(eq["params"].contains("output"));
        CHECK(text.find("Lo-Mid +10.0 dB at 632 Hz") != std::string::npos);
        CHECK(text.find("Hi-Mid -10.0 dB at 5.0 kHz") != std::string::npos);

        // A band at centre does nothing and isn't mentioned. One that has no place here is named, not bent to fit:
        // 20 Hz * 1000^0.95 is 14.2 kHz, above the upper band; -20 dB is more than the 15 dB there is.
        eq = first(component("EQ Parametric", {{"Freq 1", 0.95}, {"Gain 1", 0.7}, {"Freq 2", 0.5}, {"Gain 2", 0.5}}),
                   text);
        CHECK(eq["params"].empty());
        CHECK(text.find(
                  "at OpenRig's default settings; not carried: +8.0 dB at 14.2 kHz (outside this EQ's two bands)") !=
              std::string::npos);
        eq = first(component("EQ Parametric", {{"Freq 1", 0.5}, {"Gain 1", 0.0}, {"Freq 2", 0.6}, {"Gain 2", 0.5}}),
                   text);
        CHECK(eq["params"].empty());
        CHECK(text.find("not carried: -20.0 dB at 632 Hz (more than this EQ's 15 dB)") != std::string::npos);
        // Two bands that both fit only the lower slot: the second has no place.
        eq = first(component("EQ Parametric", {{"Freq 1", 0.3}, {"Gain 1", 0.6}, {"Freq 2", 0.35}, {"Gain 2", 0.4}}),
                   text);
        CHECK(eq["params"]["mid1Freq"].get<double>() == Approx(158.9).margin(0.1));
        CHECK_FALSE(eq["params"].contains("mid2Freq"));
        CHECK(text.find("not carried: -4.0 dB at 224 Hz") != std::string::npos);

        // Tremolo: 0.5 -> 2.044 Hz as measured; depth is the same law in both (quietest point 1 - depth).
        auto trem = first(component("Tremolo", {{"Rate", 0.5}, {"Intensity", 0.75}, {"Sync", 0}}), text);
        CHECK(trem["type"] == "rack.autopan");
        CHECK(trem["params"]["mode"].get<int>() == 1);
        CHECK(trem["params"]["rate"].get<double>() == Approx(2.044).margin(0.001));
        CHECK(trem["params"]["depth"].get<double>() == Approx(75.0));
        CHECK(text.find("Rate 2.04 Hz") != std::string::npos);
        // Synced to tempo in the file: the knob isn't a rate. Faster than OpenRig's goes: said, not clamped.
        trem = first(component("Tremolo", {{"Rate", 0.5}, {"Sync", 1}}), text);
        CHECK_FALSE(trem["params"].contains("rate"));
        trem = first(component("Tremolo", {{"Rate", 1.0}, {"Sync", 0}, {"Pan", 1}}), text);
        CHECK_FALSE(trem["params"].contains("rate"));
        CHECK(trem["params"]["mode"].get<int>() == 0);
        CHECK(text.find("not carried: its rate of 16.35 Hz (faster than this one goes)") != std::string::npos);
    }

    // Laws read from the other program's code (not measured): gate threshold and release, noise reduction threshold,
    // the ensemble's and the phaser's speed.
    {
        const auto first = [&](const std::string& components, std::string& text) {
            presets::ImportedPreset p;
            REQUIRE(presets::ngrrToRig(rack(components + component("Plex", {})), scratch.dir, p, error));
            for (const auto& l : p.report.lines)
                if (l.source != "Plex" && l.kind == presets::ImportLine::Kind::Substituted)
                    text = l.text;
            return p.rig["zones"]["pre"][0];
        };
        std::string text;
        // 60 * 0.5 - 63 = -33 dB. Release: time constant 10^(4 * 0.25) = 10 ms, and OpenRig's knob is four of those.
        auto gate = first(
            component("Noise Gate", {{"Threshold", 0.5}, {"Release", 0.25}, {"Hold", 0.3}, {"Attack", 0.2}}), text);
        CHECK(gate["type"] == "gate");
        CHECK(gate["params"]["threshold"].get<double>() == Approx(-33.0));
        CHECK(gate["params"]["release"].get<double>() == Approx(40.0));
        CHECK(gate["params"].size() == 2);
        CHECK(text.find("carried over: Threshold -33.0 dB, Release 40 ms") != std::string::npos);
        // A release of 10^(4 * 0.9) * 4 = 15.9 s is longer than OpenRig's goes: said, not clamped.
        gate = first(component("Noise Gate", {{"Threshold", 0.0}, {"Release", 0.9}}), text);
        CHECK(gate["params"]["threshold"].get<double>() == Approx(-63.0));
        CHECK_FALSE(gate["params"].contains("release"));
        CHECK(text.find("not carried: its release of 15924 ms (longer than this one goes)") != std::string::npos);
        // Noise reduction: 90 * 0.91 - 80 = +1.9 dB is above full scale, where a gate's threshold can't sit.
        gate = first(component("Noise Reduction", {{"Threshold", 0.91}, {"Release", 0.6}}), text);
        CHECK(gate["params"].empty());
        CHECK(text.find("not carried: Threshold 1.9 dB (above full scale)") != std::string::npos);

        // Ensemble in chorus mode: Intensity is the speed (0.1 + 2.9 * 0.5 = 1.55 Hz, as measured) and nothing is a
        // depth.
        auto mod =
            first(component("Ensemble", {{"Mode", 0}, {"Intensity", 0.5}, {"Depth", 0.9}, {"Rate", 0.2}, {"Mix", 0.4}}),
                  text);
        CHECK(mod["type"] == "rack.ensemble");
        CHECK(mod["params"]["rate"].get<double>() == Approx(1.55));
        CHECK_FALSE(mod["params"].contains("depth"));
        CHECK(mod["params"]["mix"].get<double>() == Approx(40.0));
        // Vibrato mode: 8.1758 * 2^((22 * 0.2 - 16) / 12) = 4.18 Hz, and Depth is a depth again.
        mod = first(component("Ensemble", {{"Mode", 1}, {"Intensity", 0.5}, {"Depth", 0.9}, {"Rate", 0.2}}), text);
        CHECK(mod["params"]["rate"].get<double>() == Approx(4.184).margin(0.002));
        CHECK(mod["params"]["depth"].get<double>() == Approx(90.0));
        // Phaser Nine: at 0.5 one sweep takes 1.765 - 1.6625 * 0.5 = 0.934 s; at 0.05, 30 - 230 * 0.05 = 18.5 s.
        mod = first(component("Phaser Nine", {{"Rate", 0.5}}), text);
        CHECK(mod["type"] == "rack.phaser");
        CHECK(mod["params"]["rate"].get<double>() == Approx(1.071).margin(0.001));
        mod = first(component("Phaser Nine", {{"Rate", 0.05}}), text);
        CHECK(mod["params"]["rate"].get<double>() == Approx(0.054).margin(0.001));
        // Vintage Vibrato: 6 * 2^(5 * 0.6 - 3) = 6 Hz.
        mod = first(component("Vintage Vibrato", {{"Rate", 0.6}}), text);
        CHECK(mod["type"] == "chorus");
        CHECK(mod["params"]["rate"].get<double>() == Approx(6.0));
    }

    // Five effects that had no counterpart now have one.
    {
        const auto made = [&](const std::string& one) {
            presets::ImportedPreset p;
            REQUIRE(presets::ngrrToRig(rack(component("Plex", {}) + one), scratch.dir, p, error));
            CHECK(count(p.report, presets::ImportLine::Kind::Skipped) == 0);
            return p.rig["zones"]["b0.loop"][0];
        };
        const auto crusher = made(component("Digital LoFi", {{"Mix", 0.5}}));
        CHECK(crusher["type"] == "rack.crusher");
        CHECK(crusher["params"]["mix"].get<double>() == Approx(50.0));
        const auto shaper = made(component("Transient Master", {{"Attack", 0.75}, {"Sustain", 0.25}}));
        CHECK(shaper["type"] == "rack.transient");
        CHECK(shaper["params"]["attack"].get<double>() ==
              Approx(50.0)); // both are centred knobs: three quarters up is +50%
        CHECK(shaper["params"]["sustain"].get<double>() == Approx(-50.0));
        const auto gate = made(component("Gater", {{"Mix", 1.0}}));
        CHECK(gate["type"] == "rack.gater");
        CHECK(gate["params"]["depth"].get<double>() == Approx(100.0));
        CHECK(made(component("Noise Machine", {}))["type"] == "rack.noise");
        // The loop and grain effects, under the names both versions of the program give them.
        for (const auto& [name, type] :
             {std::pair{"Grain Delay", "rack.graindelay"}, std::pair{"Reverse Grain", "rack.scrub"},
              std::pair{"Traktor's Reverse Grain", "rack.scrub"}, std::pair{"Beat Slicer", "rack.slicer"},
              std::pair{"Traktor's Beat Slicer", "rack.slicer"}, std::pair{"Beatmasher", "rack.stutter"},
              std::pair{"Traktor's Beat Masher", "rack.stutter"}})
        {
            INFO(name);
            const auto block = made(component(name, {{"Mix", 0.4}}));
            CHECK(block["type"] == type);
            CHECK(block["params"]["mix"].get<double>() == Approx(40.0));
        }
        const auto resonator = made(component("Resochord", {{"Mix", 0.2}}));
        CHECK(resonator["type"] == "rack.resonator");
        CHECK(resonator["params"]["mix"].get<double>() == Approx(20.0));
    }

    // Nothing recognisable is an error, not an empty preset.
    presets::ImportedPreset none;
    CHECK_FALSE(presets::ngrrToRig(rack(component("Some Future Thing", {})), scratch.dir, none, error));
    CHECK_FALSE(presets::ngrrToRig("<something-else/>", scratch.dir, none, error));
    CHECK_FALSE(presets::ngrrToRig("not xml at all", scratch.dir, none, error));
}

TEST_CASE("A split rack becomes two paths, and an impulse response in the file becomes the cab", "[presets][ngrr]")
{
    test::ScopedJuce juce;
    Scratch scratch;
    const auto ir = decayingIr(600);
    const auto amp = component("Ultrasonic", {{"On/Off", 1}, {"Gain", 1.0}, {"Volume", 1.0}, {"Master", 0.4}});
    const auto xml =
        rack(component("Skreamer", {{"On/Off", 1}, {"Drive", 0.1}}) + component("Split", {}) + amp +
             convolution(ir, 0.0) + component("Split B", {}) +
             component("PsycheDelay", {{"On/Off", 1}, {"Wet", 1.0}, {"Feedback", 0.0}, {"Cross Feedback", 1.0}}) + amp +
             convolution(ir, 0.0) + component("Split Mix", {{"Pan A", 0.0}, {"Pan B", 1.0}, {"Crossfade", 0.5}}) +
             component("Studio Reverb", {{"On/Off", 1}, {"Mix", 0.3}}));
    presets::ImportedPreset out;
    std::string error;
    REQUIRE(presets::ngrrToRig(xml, scratch.dir, out, error));

    const auto& rig = out.rig;
    CHECK(rig["chainType"] == "split2");
    CHECK(types(rig, "pre") == std::vector<std::string>{"overdrive"});
    CHECK(types(rig, "b0.pre").empty());
    CHECK(types(rig, "b0.amp") == std::vector<std::string>{"amp.ironclad"});
    CHECK(types(rig, "b0.cab") == std::vector<std::string>{"ircab"});
    CHECK(types(rig, "b1.pre") == std::vector<std::string>{"rack.stereodelay"});
    CHECK(types(rig, "b1.amp") == std::vector<std::string>{"amp.ironclad"});
    CHECK(types(rig, "b1.cab") == std::vector<std::string>{"ircab"});
    CHECK(types(rig, "master") == std::vector<std::string>{"rack.hall"});
    CHECK(rig["mixer"]["params"]["a.pan"].get<float>() == Approx(-100.0f));
    CHECK(rig["mixer"]["params"]["b.pan"].get<float>() == Approx(100.0f));
    CHECK(rig["zones"]["b1.pre"][0]["params"]["mix"].get<float>() == Approx(100.0f));
    CHECK(rig["zones"]["b1.pre"][0]["params"]["cross"].get<float>() == Approx(100.0f));

    // One .wav for the IR both paths share, sample for sample what was in the file.
    const auto path = rig["zones"]["b0.cab"][0]["ir"].get<std::string>();
    CHECK(rig["zones"]["b1.cab"][0]["ir"].get<std::string>() == path);
    const juce::File wav{juce::String(path)};
    REQUIRE(wav.existsAsFile());
    CHECK(wav.getParentDirectory() == scratch.dir);
    CHECK(wav.getFileName() == juce::File::createLegalFileName("My / Cab: IR") + ".wav");
    CHECK(scratch.dir.getNumberOfChildFiles(juce::File::findFiles) == 1);
    CHECK(rig["zones"]["b0.cab"][0]["irSha256"].get<std::string>() == engine::sha256Of(wav));
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(wav));
        REQUIRE(reader != nullptr);
        CHECK(reader->sampleRate == 44100.0);
        REQUIRE(reader->lengthInSamples == 600);
        juce::AudioBuffer<float> read(1, 600);
        reader->read(&read, 0, 600, 0, true, false);
        bool same = true;
        for (int i = 0; i < 600; ++i)
            same = same && read.getSample(0, i) == ir[static_cast<std::size_t>(i)];
        CHECK(same);
    }
    CHECK(count(out.report, presets::ImportLine::Kind::Carried) == 2);

    // Importing again finds the same file; a different IR of the same name gets its own.
    presets::ImportedPreset again, other;
    REQUIRE(presets::ngrrToRig(xml, scratch.dir, again, error));
    CHECK(again.rig["zones"]["b0.cab"][0]["ir"] == rig["zones"]["b0.cab"][0]["ir"]);
    REQUIRE(presets::ngrrToRig(rack(amp + convolution(decayingIr(500), 0.0)), scratch.dir, other, error));
    CHECK(other.rig["zones"]["b0.cab"][0]["ir"] != rig["zones"]["b0.cab"][0]["ir"]);
    CHECK(scratch.dir.getNumberOfChildFiles(juce::File::findFiles) == 2);

    // With dry signal passing it's a reverb, not a cab; a damaged or absurd IR is skipped, not loaded.
    presets::ImportedPreset reverb, damaged;
    REQUIRE(presets::ngrrToRig(rack(amp + convolution(ir, 1.0)), scratch.dir, reverb, error));
    CHECK(types(reverb.rig, "b0.cab").empty());
    CHECK(types(reverb.rig, "b0.loop") == std::vector<std::string>{"rack.hall"});
    auto nan = ir;
    nan[10] = std::nanf("");
    REQUIRE(presets::ngrrToRig(rack(amp + convolution(nan, 0.0)), scratch.dir, damaged, error));
    CHECK(types(damaged.rig, "b0.cab").empty());
    REQUIRE(presets::ngrrToRig(rack(amp + convolution(ir, 0.0, 12.0)), scratch.dir, damaged, error));
    CHECK(types(damaged.rig, "b0.cab").empty());
    CHECK(scratch.dir.getNumberOfChildFiles(juce::File::findFiles) == 2);

    // An amp above the split goes on both paths.
    presets::ImportedPreset above;
    REQUIRE(presets::ngrrToRig(
        rack(amp + component("Split", {}) + component("Cabinets &amp; Mics", {}) + component("Split B", {}) +
             component("Matched Cabinet", {}) + component("Split Mix", {})),
        scratch.dir, above, error));
    CHECK(types(above.rig, "b0.amp") == std::vector<std::string>{"amp.ironclad"});
    CHECK(types(above.rig, "b1.amp") == std::vector<std::string>{"amp.ironclad"});
    CHECK(types(above.rig, "b0.cab") == std::vector<std::string>{"cab.modern412"});
    CHECK(types(above.rig, "b1.cab") == std::vector<std::string>{"cab.modern412"});
}
