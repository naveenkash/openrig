#include "presets/History.h"

namespace openrig::presets {

void History::record(nlohmann::json before, const std::string& key, std::string label, double nowMs)
{
    const bool merge = !key.empty() && key == lastKey && nowMs - lastMs < mergeMs && !undoStack.empty();
    lastKey = key;
    lastMs = nowMs;
    redoStack.clear();
    if (merge)
        return; // the first snapshot of this gesture is already stored
    undoStack.push_back({std::move(before), std::move(label)});
    while (undoStack.size() > limit)
        undoStack.pop_front();
}

std::optional<nlohmann::json> History::undo(nlohmann::json current)
{
    if (undoStack.empty())
        return std::nullopt;
    auto step = std::move(undoStack.back());
    undoStack.pop_back();
    redoStack.push_back({std::move(current), step.label});
    lastKey.clear(); // the next edit starts a new step
    return std::move(step.rig);
}

std::optional<nlohmann::json> History::redo(nlohmann::json current)
{
    if (redoStack.empty())
        return std::nullopt;
    auto step = std::move(redoStack.back());
    redoStack.pop_back();
    undoStack.push_back({std::move(current), step.label});
    lastKey.clear();
    return std::move(step.rig);
}

void History::clear()
{
    undoStack.clear();
    redoStack.clear();
    lastKey.clear();
}

} // namespace openrig::presets
