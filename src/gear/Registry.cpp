#include "gear/Registry.h"

namespace openrig::gear {

const char* categoryName(Category c) noexcept
{
    switch (c)
    {
    case Category::Stomp:
        return "stomp";
    case Category::Amp:
        return "amp";
    case Category::Cab:
        return "cab";
    case Category::Rack:
        return "rack";
    case Category::Capture:
        return "capture";
    case Category::Utility:
        return "utility";
    }
    return "stomp";
}

const Registry& Registry::instance()
{
    static const Registry registry = [] {
        Registry r;
        registerAllGear(r);
        return r;
    }();
    return registry;
}

const GearInfo* Registry::find(const std::string& type) const noexcept
{
    for (const auto& item : items)
        if (item.type == type)
            return &item;
    return nullptr;
}

std::shared_ptr<engine::Block> Registry::create(const std::string& type, engine::Services services) const
{
    if (const auto* info = find(type))
        return info->make(services);
    return nullptr;
}

} // namespace openrig::gear
