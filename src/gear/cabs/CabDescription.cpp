// What the interface is told about a cab room: its cones, and the speakers,
// mics and rooms to choose from.
#include "dsp/RoomSynth.h"
#include "gear/BasedOn.h"
#include "gear/cabs/BuiltInCab.h"

#include <nlohmann/json.hpp>

namespace openrig::gear {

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
    auto& speakers = j["speakers"] = nlohmann::json::array();
    for (const auto& sp : dsp::speakers())
        speakers.push_back({{"name", sp.name}, {"description", sp.description}, {"basedOn", basedOn(sp.name)}});
    auto& mics = j["mics"] = nlohmann::json::array();
    for (const auto& name : dsp::micNames())
        mics.push_back({{"name", name}, {"basedOn", basedOn(name)}});
    auto& rooms = j["rooms"] = nlohmann::json::array();
    for (const auto& r : dsp::rooms())
        rooms.push_back({{"name", r.name}, {"description", r.description}});
}

} // namespace openrig::gear
