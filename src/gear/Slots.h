#pragma once

#include "engine/Rig.h"
#include "gear/Registry.h"

#include <string>

namespace openrig::gear {

// Which gear a zone takes (features doc §3.1): amps and amp captures in the
// amp slot, cabinets in the cab slot, effects everywhere else. A rack in a
// stomp zone becomes a "stomp-in-rack" and the other way round [M 2.4].
//
// A capture is as often a whole amp as a pedal, so it goes where an amp
// could: the amp slot, or a rack after it (FX loop, rack, master). It stays
// off the stomp boards, and off the DI path, which is the guitar's own
// signal beside the amp's.
bool accepts(engine::ZoneRole role, engine::ZoneStage stage, Category category);
bool zoneAccepts(const engine::Rig& rig, const std::string& zone, const std::string& type);

} // namespace openrig::gear
