#pragma once

// Making .at5p files.

#include "gear/Registry.h"
#include "presets/PresetLibrary.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace openrig::test {

const char* const kEmpty = "773b8ea7-b54a-4a3c-99df-ffbbf6d29271";

const char* const kOverScream = "fa1de2e2-102b-4edf-b3b5-23ceaeddedf0";

const char* const kDigitalDelay = "1189979a-db5d-4dc1-9228-7bd974d8a8c5";

struct Slot
{
    std::string model;
    std::string settings; // attributes of its <SlotN>
};

// An effect section with `size` slots, the first ones filled.
inline std::string section(const std::string& tag, const std::vector<Slot>& slots, int size = 6,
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

inline std::string amp(char path, const std::string& model, const std::string& settings,
                       const std::string& attributes = "Bypass=\"0\" Mute=\"0\"")
{
    const std::string tag = std::string("Amp") + path;
    return "<" + tag + " " + attributes + " OutputVolume=\"1\" Model=\"" + model + "\"><Amp " + settings + "/></" +
           tag + ">";
}

inline std::string cab(char path, const std::string& attributes = "Bypass=\"0\" Mute=\"0\"")
{
    const std::string tag = std::string("Cab") + path;
    return "<" + tag + " " + attributes +
           " CabModel=\"72b72d5c-a977-4921-8ed9-d342ddfe964d\"><Cab Mic0Distance=\"0.1\"/></" + tag + ">";
}

inline std::string preset(const std::string& chain, const std::string& body, const std::string& format = "at5p")
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<Preset Version=\"2\" Format=\"" + format +
           "\" PresetBPM=\"120\"><Chain Preset=\"" + chain + "\" DIBeforeAmp=\"0\"/><Input Input=\"1\"/>" + body +
           "<Output Output=\"1\"/><MetaInfo SoundCharacter=\"None\"/></Preset>\n";
}

// The report is sent both as a sentence and in parts (file name, OpenRig gear, settings). The two must say the same.
inline void checkParts(const presets::ImportReport& report)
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

} // namespace openrig::test
