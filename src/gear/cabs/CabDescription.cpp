// What the interface is told about a cab room: its cones, and the speakers,
// mics and rooms to choose from.
#include "dsp/RoomSynth.h"
#include "gear/BasedOn.h"
#include "gear/cabs/BuiltInCab.h"

#include <nlohmann/json.hpp>

namespace openrig::gear {

namespace {
nlohmann::json listOf(const auto& things, const auto& describe)
{
    auto list = nlohmann::json::array();
    for (const auto& thing : things)
        list.push_back(describe(thing));
    return list;
}
} // namespace

void BuiltInCabBlock::describe(nlohmann::json& j) const
{
    IrCabBlock::describe(j);
    j["builtIn"] = true;
    j["cones"] = cab.cones;
    j["coneInches"] = cab.coneInches;
    j["openBack"] = cab.openBack;
    // The baffle, for the cab room view: cone centres and radius in inches.
    auto& centres = j["coneCentres"] = nlohmann::json::array();
    for (const auto& c : dsp::coneCentres(cab))
        centres.push_back({c.x, c.y});
    j["coneRadius"] = dsp::coneRadiusInches(cab);
    // The same for every cab, and asked for 30 times a second, so each list is made once.
    static const auto speakers = listOf(dsp::speakers(), [](const auto& s) {
        return nlohmann::json{{"name", s.name}, {"description", s.description}, {"basedOn", basedOn(s.name)}};
    });
    static const auto mics = listOf(dsp::micNames(), [](const auto& name) {
        return nlohmann::json{{"name", name}, {"basedOn", basedOn(name)}};
    });
    static const auto rooms = listOf(dsp::rooms(), [](const auto& r) {
        return nlohmann::json{{"name", r.name}, {"description", r.description}};
    });
    j["speakers"] = speakers;
    j["mics"] = mics;
    j["rooms"] = rooms;
}

} // namespace openrig::gear
