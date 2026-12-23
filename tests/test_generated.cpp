// What the UI knows of the engine without asking it: files under
// src/ui/src/bridge/generated, written from the C++ that decides. After
// changing gear, slots, chain types or the mixer:
//   OPENRIG_UPDATE_CATALOG=1 ./build/tests/openrig_tests "[generated]"
#include "app/RigView.h"
#include "dsp/CabSynth.h"
#include "engine/Rig.h"
#include "gear/BasedOn.h"
#include "gear/Registry.h"
#include "presets/RigState.h"

#include <juce_core/juce_core.h>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdlib>

using namespace openrig;
using nlohmann::json;

namespace {

void checkGenerated(const char* name, const json& content, int indent = 2)
{
    const auto file = juce::File(OPENRIG_SOURCE_DIR).getChildFile("src/ui/src/bridge/generated").getChildFile(name);
    const auto expected = content.dump(indent) + "\n";
    if (std::getenv("OPENRIG_UPDATE_CATALOG") != nullptr)
        file.replaceWithText(expected, false, false, "\n");
    CHECK(file.loadFileAsString().toStdString() == expected);
}

// A rig with something in every zone, and more than fits elsewhere.
json fullRig(engine::ChainType type)
{
    json rig{{"chainType", engine::chainTypeName(type)}, {"mixer", {{"params", {{"a.level", -3.0f}}}}}};
    int id = 0;
    for (const auto& zone : engine::Rig::zonesFor(type))
        for (int i = 0; i < zone.capacity; ++i)
            rig["zones"][zone.id].push_back({{"type", zone.id + "." + std::to_string(i)}, {"id", ++id}});
    return rig;
}

} // namespace

TEST_CASE("The UI's mock gear catalog matches the engine", "[ui][generated]")
{
    checkGenerated("catalog.json", RigView::gearCatalog());
}

TEST_CASE("The UI's slot rules, chain types and mixer match the engine", "[ui][generated]")
{
    checkGenerated("rig.json", RigView::rigRules());
}

// The mock engine has its own port of convertChainType; routing.test.ts holds
// it to these.
TEST_CASE("The UI's examples of changing chain type match the engine", "[ui][generated]")
{
    using engine::ChainType;
    auto examples = json::array();
    for (const auto from : {ChainType::Single, ChainType::Split2, ChainType::Split3, ChainType::Parallel})
        for (const auto to : {ChainType::Single, ChainType::Split2, ChainType::Split3, ChainType::Parallel})
            if (from != to)
                examples.push_back({{"from", fullRig(from)},
                                    {"to", engine::chainTypeName(to)},
                                    {"result", presets::convertChainType(fullRig(from), to)}});
    checkGenerated("chainTypeExamples.json", examples, -1);
}

TEST_CASE("Everything in the based-on list is something OpenRig has", "[gear]")
{
    const auto known = [](const std::string& name) {
        return gear::Registry::instance().find(name) != nullptr ||
               std::ranges::find(dsp::micNames(), name) != dsp::micNames().end() ||
               std::ranges::any_of(dsp::speakers(), [&](const auto& speaker) { return speaker.name == name; });
    };
    for (const auto& [ours, theirs] : gear::basedOnList())
    {
        CAPTURE(ours, theirs);
        CHECK(known(std::string(ours)));
    }
}
