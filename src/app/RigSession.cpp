#include "app/RigSession.h"

#include "engine/FileRef.h"
#include "gear/Registry.h"
#include "presets/RigState.h"

#include <algorithm>

namespace openrig {

RigSession::RigSession() : rigEngine(services())
{
    // The default rig plays straight away: a crunch amp into a 4x12.
    setChain({createBlock("amp.amberline"), createBlock("cab.vintage412")});
    preset.info.name = "Default Rig";
}

RigSession::~RigSession()
{
    // Jobs refer to blocks; finish them before anything is torn down.
    loader.stop();
}

void RigSession::prepare(double sampleRate, int maximumBlockSize)
{
    rigEngine.prepare({sampleRate, std::max(16, maximumBlockSize)});
}

bool RigSession::areBlocksSettled() const
{
    const auto blocks = rigDoc.allBlocks();
    return std::all_of(blocks.begin(), blocks.end(), [](const auto& b) { return b->isSilenced() || b->isSettled(); });
}

std::shared_ptr<engine::Block> RigSession::createBlock(const std::string& type)
{
    return gear::Registry::instance().create(type, services());
}

void RigSession::applyCabBypass()
{
    for (const char* zone : {"b0.cab", "b1.cab", "b2.cab"})
        for (const auto& cab : rigDoc.zone(zone))
            cab->forcedOff.store(cabsOff, std::memory_order_relaxed);
}

void RigSession::setCabsBypassed(bool off)
{
    cabsOff = off;
    applyCabBypass();
}

void RigSession::rigChanged()
{
    applyCabBypass();
    rigEngine.setSchedule(rigDoc.compile());
    if (onRigChanged)
        onRigChanged();
    else
        service();
}

void RigSession::setChain(std::vector<std::shared_ptr<engine::Block>> blocks)
{
    rigDoc.clear();
    for (auto& b : blocks)
    {
        if (b == nullptr)
            continue;
        const auto* info = gear::Registry::instance().find(b->typeId());
        const auto category = info != nullptr ? info->category : gear::Category::Stomp;
        std::string zone = "pre";
        if ((category == gear::Category::Amp || category == gear::Category::Capture) && rigDoc.zone("b0.amp").empty())
            zone = "b0.amp";
        else if (category == gear::Category::Cab)
            zone = "b0.cab";
        else if (category == gear::Category::Rack)
            zone = "b0.post";
        if (!rigDoc.insert(zone, -1, b))
            rigDoc.insert("pre", -1, b);
    }
    rigChanged();
}

void RigSession::service()
{
    rigEngine.serviceMessageThread();
    // A block's latency changed (a capture at another sample rate) or the
    // DI tap moved: compile again so the branches stay aligned.
    if (rigEngine.alignmentStale())
        rigEngine.setSchedule(rigDoc.compile());
}

nlohmann::json RigSession::captureRig() const { return presets::saveRig(rigDoc); }

bool RigSession::restoreRig(const nlohmann::json& json)
{
    if (presets::applyRigValues(json, rigDoc))
        return true; // same blocks: values only, nothing rebuilt
    // Blocks that survive (same node id and gear) are kept running.
    if (!presets::loadRig(json, services(), rigDoc, &rigDoc))
        return false;
    rigChanged();
    return true;
}

bool RigSession::setChainType(engine::ChainType type)
{
    if (type == rigDoc.chainType())
        return true;
    auto before = captureRig();
    if (!presets::loadRig(presets::convertChainType(before, type), services(), rigDoc, &rigDoc))
        return false;
    recordEdit(std::move(before), {}, "Chain type");
    rigChanged();
    return true;
}

nlohmann::json RigSession::captureTrackRig() const
{
    return {{"rig", captureRig()},
            {"preset", {{"id", preset.id}, {"info", presets::infoToJson(preset.info)}, {"modified", preset.modified}}}};
}

bool RigSession::restoreTrackRig(const nlohmann::json& trackRig)
{
    if (!trackRig.is_object() || !restoreRig(trackRig.value("rig", nlohmann::json())))
        return false;
    const auto meta = trackRig.value("preset", nlohmann::json::object());
    preset.id = meta.value("id", std::string());
    preset.info = presets::infoFromJson(meta.value("info", nlohmann::json::object()));
    preset.modified = meta.value("modified", false);
    abSlots = {};
    abActive = 0;
    return true;
}

nlohmann::json RigSession::captureStep() const
{
    return {{"rig", captureRig()}, {"abActive", abActive}, {"abSlots", {abSlots[0], abSlots[1]}}};
}

void RigSession::restoreStep(const nlohmann::json& session)
{
    restoreRig(session["rig"]);
    abActive = std::clamp(session.value("abActive", 0), 0, 1);
    abSlots = {session["abSlots"][0], session["abSlots"][1]};
}

void RigSession::beginEdit(const std::string& mergeKey, const std::string& label)
{
    recordEdit(captureRig(), mergeKey, label);
}

void RigSession::recordEdit(nlohmann::json before, const std::string& mergeKey, const std::string& label)
{
    auto session = captureStep();
    session["rig"] = std::move(before);
    undoHistory.record(std::move(session), mergeKey, label, juce::Time::getMillisecondCounterHiRes());
    preset.modified = true;
}

bool RigSession::undo()
{
    auto session = undoHistory.undo(captureStep());
    if (!session)
        return false;
    restoreStep(*session);
    preset.modified = true;
    return true;
}

bool RigSession::redo()
{
    auto session = undoHistory.redo(captureStep());
    if (!session)
        return false;
    restoreStep(*session);
    preset.modified = true;
    return true;
}

void RigSession::presetLoaded(CurrentPreset loaded, nlohmann::json before)
{
    undoHistory.record(std::move(before), {}, "Load " + loaded.info.name, juce::Time::getMillisecondCounterHiRes());
    if (presetTempo && loaded.info.tempo > 0.0)
        setTempo(loaded.info.tempo);
    preset = std::move(loaded);
    abSlots = {};
    abActive = 0;
}

bool RigSession::loadPreset(const std::string& id, std::string& error)
{
    presets::PresetInfo info;
    nlohmann::json rig;
    if (!library.read(id, info, rig, error))
        return false;
    // Files a preset refers to may sit next to it after being shared.
    auto roots = engine::fileSearchRoots();
    if (std::find(roots.begin(), roots.end(), library.userDir()) == roots.end())
    {
        roots.push_back(library.userDir());
        engine::setFileSearchRoots(roots);
    }
    auto before = captureStep();
    if (!restoreRig(rig))
    {
        error = "The preset's rig couldn't be loaded";
        return false;
    }
    presetLoaded({id, info, false}, std::move(before));
    return true;
}

bool RigSession::loadPresetJson(const nlohmann::json& json, std::string& error)
{
    presets::PresetInfo info;
    nlohmann::json rig;
    if (!presets::parsePreset(json, info, rig, error))
        return false;
    auto before = captureStep();
    if (!restoreRig(rig))
    {
        error = "The preset's rig couldn't be loaded";
        return false;
    }
    presetLoaded({{}, info, true}, std::move(before));
    if (preset.info.name.empty())
        preset.info.name = "Imported Rig";
    return true;
}

std::string RigSession::savePreset(const presets::PresetInfo& info, bool overwrite, std::string& error)
{
    const bool isUser = preset.id.rfind("user/", 0) == 0;
    auto id = library.save(info, captureRig(), overwrite && isUser ? preset.id : std::string(), error);
    if (id.empty())
        return {};
    preset = {id, info, false};
    preset.info.name = juce::String(info.name).trim().toStdString();
    return id;
}

bool RigSession::stepPreset(int delta, std::string& error)
{
    const auto list = library.list();
    if (list.empty())
        return false;
    int index = -1;
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].id == preset.id)
            index = static_cast<int>(i);
    const int n = static_cast<int>(list.size());
    // From an unsaved rig, next is the first preset and previous the last.
    const int next = index < 0 ? (delta > 0 ? 0 : n - 1) : ((index + delta) % n + n) % n;
    return loadPreset(list[static_cast<std::size_t>(next)].id, error);
}

void RigSession::selectAb(int slot)
{
    slot = std::clamp(slot, 0, 1);
    if (slot == abActive)
        return;
    const auto current = captureRig();
    beginEdit({}, slot == 0 ? "Switch to A" : "Switch to B");
    auto& target = abSlots[static_cast<std::size_t>(slot)];
    if (target.is_null())
        target = current; // first visit: B starts as a copy of A
    else
        restoreRig(target);
    abSlots[static_cast<std::size_t>(abActive)] = current;
    target = nullptr; // the active slot lives in the rig itself
    abActive = slot;
}

void RigSession::copyAb() { abSlots[static_cast<std::size_t>(1 - abActive)] = captureRig(); }

nlohmann::json RigSession::savePresetState() const
{
    return {{"id", preset.id},
            {"info", presets::infoToJson(preset.info)},
            {"modified", preset.modified},
            {"abActive", abActive},
            {"abOther", abSlots[static_cast<std::size_t>(1 - abActive)]}};
}

void RigSession::restoreState(const nlohmann::json& rig, const nlohmann::json& presetState)
{
    if (presets::loadRig(rig, services(), rigDoc))
        rigChanged();
    undoHistory.clear();
    preset = {};
    abSlots = {};
    abActive = 0;
    if (!presetState.is_object())
    {
        preset.info.name = "Default Rig";
        return;
    }
    preset.id = presetState.value("id", std::string());
    preset.info = presets::infoFromJson(presetState.value("info", nlohmann::json::object()));
    preset.modified = presetState.value("modified", false);
    abActive = std::clamp(presetState.value("abActive", 0), 0, 1);
    if (auto other = presetState.find("abOther"); other != presetState.end() && other->is_object())
        abSlots[static_cast<std::size_t>(1 - abActive)] = *other;
}

void RigSession::setTempo(double bpm) noexcept
{
    tempoBpm.store(std::clamp(bpm, 40.0, 300.0), std::memory_order_relaxed);
}

void RigSession::tapTempo(double timeMs)
{
    // A gap of more than two seconds starts a new run of taps.
    if (!taps.empty() && timeMs - taps.back() > 2000.0)
        taps.clear();
    taps.push_back(timeMs);
    if (taps.size() > 6)
        taps.erase(taps.begin());
    if (taps.size() >= 4)
        setTempo(60000.0 * static_cast<double>(taps.size() - 1) / (taps.back() - taps.front()));
}

} // namespace openrig
