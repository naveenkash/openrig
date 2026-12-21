#pragma once

#include "engine/Block.h"
#include "engine/Rig.h"

#include <nlohmann/json.hpp>

#include <memory>
#include <optional>
#include <string>

namespace openrig::presets {

// One block as JSON: {"type", "id", "bypass", "params": {id: value}, ...extra}.
nlohmann::json saveBlock(const engine::Block& block);
// Applies saved values to an existing block of the same type. Unknown
// parameter IDs are ignored; missing ones keep their current value.
void applyBlock(engine::Block& block, const nlohmann::json& json);
// Creates a block from JSON. Returns nullptr for unknown gear types.
std::shared_ptr<engine::Block> loadBlock(const nlohmann::json& json, engine::Services services);

// The rig document: {"chainType", "zones": {zoneId: [block...]}, "mixer": block}.
nlohmann::json saveRig(const engine::Rig& rig);
// Returns false (and leaves out untouched) if json is not a rig document.
// With `reuse`, blocks of the live rig whose node id and type match a
// saved block are kept (and given the saved values in place) instead of
// being built again, so they don't reload files or drop out. A rig saved
// without a mixer gets a mixer at its defaults.
bool loadRig(const nlohmann::json& json, engine::Services services, engine::Rig& out,
             const engine::Rig* reuse = nullptr);

// The same rig in another chain type, following the reference app [M 3.7]: the
// main path (branch A) is kept, new branches start as copies of it (as new
// blocks), and branches the new type lacks are dropped. Stomps that don't
// fit the new shared zone move to the start of each branch. Message thread.
nlohmann::json convertChainType(const nlohmann::json& rig, engine::ChainType to);

// Whether json describes the same blocks (chain type, zones, node ids and
// gear types, in order) as the live rig.
bool sameStructure(const nlohmann::json& json, const engine::Rig& rig);
// Applies a saved rig with the same structure to the live blocks: values,
// bypass and files, without rebuilding anything, so undo and A/B are
// instant and click-free. Returns false (changing nothing) if the structure
// differs; then use loadRig instead. Message thread.
bool applyRigValues(const nlohmann::json& json, engine::Rig& rig);

} // namespace openrig::presets
