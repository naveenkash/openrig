#include "app/commands/Command.h"

namespace openrig {

using nlohmann::json;

json CommandTable::run(const std::string& name, const json& args) const
{
    const auto it = handlers.find(name);
    return it != handlers.end() ? it->second(args) : fail("Unknown command: " + name);
}

json ok(json extra)
{
    extra["ok"] = true;
    return extra;
}

json fail(const std::string& message) { return {{"ok", false}, {"error", message}}; }

int intArg(const json& args, const char* key, int fallback)
{
    auto it = args.find(key);
    return it != args.end() && it->is_number() ? it->get<int>() : fallback;
}

std::string stringArg(const json& args, const char* key)
{
    auto it = args.find(key);
    return it != args.end() && it->is_string() ? it->get<std::string>() : std::string();
}

} // namespace openrig
