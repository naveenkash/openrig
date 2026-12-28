#pragma once

#include "gear/amps/AmpBlock.h"

#include <algorithm>
#include <string_view>

namespace openrig::test {

// One of the built-in amps' models, by its type ("amp.chimewood").
inline const gear::AmpModel& ampNamed(std::string_view type)
{
    return *std::ranges::find(gear::ampModels(), type, [](const gear::AmpModel& m) {
        return std::string_view(m.type);
    });
}

} // namespace openrig::test
