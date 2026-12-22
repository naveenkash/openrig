#pragma once

#include "app/commands/Command.h"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>

namespace openrig {

// The rig as the UI sees it: the full snapshot, sent when the structure
// changes, and the values that changed since the last look.
class RigView
{
public:
    explicit RigView(CommandContext& context) : ctx(context), core(context.core) {}

    // Every gear model with its parameter specs (computed once).
    static nlohmann::json gearCatalog();
    // What each slot takes, the slots of each chain type and the mixer's
    // controls: written to a file the UI reads (tests/test_generated.cpp).
    static nlohmann::json rigRules();

    nlohmann::json snapshot() const;
    // The snapshot, if the structure changed since it was last taken here.
    std::optional<nlohmann::json> changedStructure();
    // What changed in the values since the last call; empty if nothing did.
    nlohmann::json changedValues();
    // The UI has the whole state from now on.
    void markSent();
    // The UI already shows this value: it isn't a change to send.
    void alreadyShown(int nodeId, const std::string& param, float value);

private:
    nlohmann::json node(int nodeId) const;
    nlohmann::json values() const;
    // Preset name, A/B and undo state, sent with the rig and value updates.
    nlohmann::json session() const;

    CommandContext& ctx;
    AppCore& core;
    int sentRevision = -1;
    nlohmann::json lastValues;
};

} // namespace openrig
