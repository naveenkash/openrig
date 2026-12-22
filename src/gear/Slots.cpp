#include "gear/Slots.h"

namespace openrig::gear {

bool accepts(engine::ZoneRole role, engine::ZoneStage stage, Category category)
{
    const bool effect = category == Category::Stomp || category == Category::Rack || category == Category::Utility;
    switch (role)
    {
    case engine::ZoneRole::Amp:
        return category == Category::Amp || category == Category::Capture;
    case engine::ZoneRole::Cab:
        return category == Category::Cab;
    case engine::ZoneRole::Stomps:
        return effect;
    case engine::ZoneRole::Inserts:
        return effect || (category == Category::Capture && stage != engine::ZoneStage::Di);
    }
    return false;
}

bool zoneAccepts(const engine::Rig& rig, const std::string& zone, const std::string& type)
{
    const auto* spec = rig.zoneSpec(zone);
    const auto* info = Registry::instance().find(type);
    return spec != nullptr && info != nullptr && accepts(spec->role, spec->stage, info->category);
}

} // namespace openrig::gear
