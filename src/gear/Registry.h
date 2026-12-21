#pragma once

#include "engine/Block.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace openrig::gear {

// Gear categories, matching the browser tabs (features doc §4).
enum class Category
{
    Stomp,
    Amp,
    Cab,
    Rack,
    Capture,
    Utility
};

const char* categoryName(Category c) noexcept;

struct GearInfo
{
    std::string type;        // stable ID stored in presets
    std::string name;        // shown in the UI
    Category category = Category::Stomp;
    std::string group;       // browser sub-group ("Drive", "Delay"...)
    std::string description;
    std::function<std::shared_ptr<engine::Block>(engine::Services)> make;
};

// Every gear model OpenRig ships. Filled once at start-up; read-only after.
class Registry
{
public:
    static const Registry& instance();

    const std::vector<GearInfo>& all() const noexcept { return items; }
    const GearInfo* find(const std::string& type) const noexcept;
    std::shared_ptr<engine::Block> create(const std::string& type, engine::Services services) const;

    void add(GearInfo info) { items.push_back(std::move(info)); }

private:
    std::vector<GearInfo> items;
};

// Defined in GearCatalog.cpp: registers all gear.
void registerAllGear(Registry& registry);

} // namespace openrig::gear
