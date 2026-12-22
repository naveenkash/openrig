#pragma once

#include <string>
#include <string_view>

namespace openrig::gear {

// The real product a model's circuit follows, or "" for OpenRig's own designs.
// Takes a gear type, or the name of a cab's speaker or mic.
//
// These are other companies' trademarks, named only to say what was studied.
// They never appear in a model's own name, its artwork or its type.
std::string basedOn(std::string_view gear);

} // namespace openrig::gear
