#pragma once

#include <span>
#include <string>
#include <string_view>
#include <utility>

namespace openrig::gear {

// The real product a model's circuit follows, or "" for OpenRig's own designs.
// Takes a gear type, or the name of a cab's speaker or mic.
//
// These are other companies' trademarks, named only to say what was studied.
// They never appear in a model's own name, its artwork or its type.
std::string basedOn(std::string_view gear);

// The whole list: ours, then theirs.
std::span<const std::pair<std::string_view, std::string_view>> basedOnList() noexcept;

} // namespace openrig::gear
