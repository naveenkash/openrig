#pragma once

#include <nlohmann/json.hpp>

#include <deque>
#include <optional>
#include <string>

namespace openrig::presets {

// Undo/redo for rig edits (F13): a stack of whole-rig snapshots, which are
// small (a few kB) and make every kind of edit undoable the same way.
// Message thread.
class History
{
public:
    explicit History(std::size_t maxSteps = 100) : limit(maxSteps) {}

    // Call before a change, with the rig as it is now. Edits with the same
    // non-empty key less than mergeMs apart become one step, so dragging a
    // knob is undone in one go. Clears the redo stack.
    void record(nlohmann::json before, const std::string& key, std::string label, double nowMs);

    bool canUndo() const noexcept { return !undoStack.empty(); }
    bool canRedo() const noexcept { return !redoStack.empty(); }
    // What the next undo or redo would revert, for tooltips ("Drive").
    std::string undoLabel() const { return undoStack.empty() ? std::string() : undoStack.back().label; }
    std::string redoLabel() const { return redoStack.empty() ? std::string() : redoStack.back().label; }

    // Returns the rig to restore and keeps `current` for the opposite move.
    std::optional<nlohmann::json> undo(nlohmann::json current);
    std::optional<nlohmann::json> redo(nlohmann::json current);

    void clear();

    static constexpr double mergeMs = 1500.0;

private:
    struct Step
    {
        nlohmann::json rig;
        std::string label;
    };

    std::size_t limit;
    std::deque<Step> undoStack, redoStack;
    std::string lastKey;
    double lastMs = -1.0e9;
};

} // namespace openrig::presets
