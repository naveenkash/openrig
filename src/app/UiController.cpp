#include "app/UiController.h"

#include "app/AudioFiles.h"
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/Registry.h"
#include "gear/amps/AmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "plugin/PluginProcessor.h"
#include "presets/Preset.h"
#include "presets/RigState.h"
#include "recorder/Session.h"

#include <set>

#include <cmath>

namespace openrig {

using nlohmann::json;

namespace {

const char* roleName(engine::ZoneRole r)
{
    switch (r)
    {
    case engine::ZoneRole::Stomps:
        return "stomps";
    case engine::ZoneRole::Amp:
        return "amp";
    case engine::ZoneRole::Cab:
        return "cab";
    case engine::ZoneRole::Inserts:
        return "inserts";
    }
    return "stomps";
}

const char* kindName(engine::ParamKind k)
{
    switch (k)
    {
    case engine::ParamKind::Continuous:
        return "continuous";
    case engine::ParamKind::Toggle:
        return "toggle";
    case engine::ParamKind::Choice:
        return "choice";
    }
    return "continuous";
}

json ok(json extra = json::object())
{
    extra["ok"] = true;
    return extra;
}

json fail(const std::string& message) { return {{"ok", false}, {"error", message}}; }

int intArg(const json& args, const char* key, int fallback = 0)
{
    auto it = args.find(key);
    return it != args.end() && it->is_number() ? it->get<int>() : fallback;
}

std::string stringArg(const json& args, const char* key)
{
    auto it = args.find(key);
    return it != args.end() && it->is_string() ? it->get<std::string>() : std::string();
}

// Which gear a zone takes (features doc §3.1): amps and amp captures in the
// amp slot, cabinets in the cab slot, effects everywhere else. A rack in a
// stomp zone becomes a "stomp-in-rack" and the other way round [M 2.4].
//
// A capture is as often a whole amp as a pedal, so it goes where an amp
// could: the amp slot, or a rack after it (FX loop, rack, master). It stays
// off the stomp boards, and off the DI path, which is the guitar's own
// signal beside the amp's.
bool accepts(engine::ZoneRole role, engine::ZoneStage stage, gear::Category category)
{
    const bool effect =
        category == gear::Category::Stomp || category == gear::Category::Rack || category == gear::Category::Utility;
    switch (role)
    {
    case engine::ZoneRole::Amp:
        return category == gear::Category::Amp || category == gear::Category::Capture;
    case engine::ZoneRole::Cab:
        return category == gear::Category::Cab;
    case engine::ZoneRole::Stomps:
        return effect;
    case engine::ZoneRole::Inserts:
        return effect || (category == gear::Category::Capture && stage != engine::ZoneStage::Di);
    }
    return false;
}

bool zoneAccepts(const engine::Rig& rig, const std::string& zone, const std::string& type)
{
    const auto* spec = rig.zoneSpec(zone);
    const auto* info = gear::Registry::instance().find(type);
    return spec != nullptr && info != nullptr && accepts(spec->role, spec->stage, info->category);
}

juce::RangedAudioParameter* globalParam(OpenRigProcessor& p, const std::string& id)
{
    return p.getParameters().getParameter(juce::String(id));
}

} // namespace

UiController::UiController(OpenRigProcessor& p) : processor(p) {}

UiController::~UiController() { processor.tuner().setWatched(false); }

json UiController::gearCatalog()
{
    static const json cached = [] {
        json list = json::array();
        // Throwaway instances report the parameter specs. Constructors must
        // not use the loader or retire bin, so none are supplied.
        juce::dsp::ConvolutionMessageQueue queue;
        engine::Services none;
        none.convolutionQueue = &queue;
        for (const auto& g : gear::Registry::instance().all())
            list.push_back(describeGear(g, none));
        return list;
    }();
    return cached;
}

json UiController::describeGear(const gear::GearInfo& g, engine::Services services)
{
    {
        json params = json::array();
        // Fixed facts about the model (a cab's cone count...), from a fresh
        // block's status, so the browser can draw it before it's added.
        json traits = json::object();
        auto block = g.make(services);
        if (block)
        {
            block->describe(traits);
            for (const auto& s : block->params().allSpecs())
            {
                json p{{"id", s.id},
                       {"name", s.name},
                       {"min", s.min},
                       {"max", s.max},
                       {"default", s.defaultValue},
                       {"unit", s.unit},
                       {"kind", kindName(s.kind)},
                       {"skew", s.skewCentre}};
                if (!s.choices.empty())
                    p["choices"] = s.choices;
                params.push_back(std::move(p));
            }
        }
        return {{"type", g.type},
                {"name", g.name},
                {"category", gear::categoryName(g.category)},
                {"group", g.group},
                {"description", g.description},
                {"params", std::move(params)},
                {"traits", std::move(traits)}};
    }
}

json UiController::nodeJson(int nodeId) const
{
    auto block = processor.rig().find(nodeId);
    if (block == nullptr)
        return nullptr;
    const auto* info = gear::Registry::instance().find(block->typeId());
    json j;
    j["id"] = nodeId;
    j["type"] = block->typeId();
    const bool mixer = block == processor.rig().mixer();
    j["name"] = info != nullptr ? info->name : mixer ? "Mixer" : block->typeId();
    j["category"] = info != nullptr ? gear::categoryName(info->category) : mixer ? "utility" : "stomp";
    j["group"] = info != nullptr ? info->group : mixer ? "System" : "";
    j["bypass"] = block->isBypassed();
    auto& params = j["params"] = json::array();
    const auto& set = block->params();
    for (int i = 0; i < set.size(); ++i)
    {
        const auto& s = set.spec(i);
        json p{{"id", s.id},
               {"name", s.name},
               {"min", s.min},
               {"max", s.max},
               {"default", s.defaultValue},
               {"value", set.get(i)},
               {"unit", s.unit},
               {"kind", kindName(s.kind)},
               {"skew", s.skewCentre}};
        if (!s.choices.empty())
            p["choices"] = s.choices;
        params.push_back(std::move(p));
    }
    json status = json::object();
    block->describe(status);
    j["status"] = std::move(status);
    return j;
}

json UiController::snapshot() const
{
    const auto& rig = processor.rig();
    json j;
    j["revision"] = rig.revision();
    j["chainType"] = engine::chainTypeName(rig.chainType());
    auto& zones = j["zones"] = json::array();
    auto& nodes = j["nodes"] = json::object();
    for (const auto& spec : rig.zoneSpecs())
    {
        json ids = json::array();
        for (const auto& b : rig.zone(spec.id))
        {
            ids.push_back(b->nodeId);
            nodes[std::to_string(b->nodeId)] = nodeJson(b->nodeId);
        }
        zones.push_back({{"id", spec.id},
                         {"label", spec.label},
                         {"role", roleName(spec.role)},
                         {"capacity", spec.capacity},
                         {"branch", spec.branch},
                         {"stage", engine::zoneStageName(spec.stage)},
                         {"lane", spec.lane},
                         {"nodes", ids}});
    }
    const int mixerId = rig.mixer()->nodeId;
    nodes[std::to_string(mixerId)] = nodeJson(mixerId);
    j["mixer"] = {{"id", mixerId}, {"type", rig.mixer()->typeId()}};
    auto& globals = j["globals"] = json::array();
    for (auto* p : processor.getParameters().processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
        {
            const auto& range = ranged->getNormalisableRange();
            globals.push_back({{"id", ranged->getParameterID().toStdString()},
                               {"name", ranged->getName(64).toStdString()},
                               {"min", range.start},
                               {"max", range.end},
                               {"default", range.convertFrom0to1(ranged->getDefaultValue())},
                               {"value", ranged->convertFrom0to1(ranged->getValue())},
                               {"unit", ranged->getLabel().toStdString()}});
        }
    j["latency"] = processor.getLatencySamples();
    j["tempo"] = processor.appTempo();
    j["sampleRate"] = processor.getSampleRate();
    j["isStandalone"] = processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    j["session"] = sessionJson();
    return j;
}

json UiController::valuesJson() const
{
    json j;
    auto& nodes = j["nodes"] = json::object();
    auto blocks = processor.rig().allBlocks();
    blocks.push_back(processor.rig().mixer());
    for (const auto& b : blocks)
    {
        json n;
        n["bypass"] = b->isBypassed();
        auto& params = n["params"] = json::object();
        const auto& set = b->params();
        for (int i = 0; i < set.size(); ++i)
            params[set.spec(i).id] = set.get(i);
        json status = json::object();
        b->describe(status);
        n["status"] = std::move(status);
        nodes[std::to_string(b->nodeId)] = std::move(n);
    }
    auto& globals = j["globals"] = json::object();
    for (auto* p : processor.getParameters().processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(p))
            globals[ranged->getParameterID().toStdString()] = ranged->convertFrom0to1(ranged->getValue());
    j["latency"] = processor.getLatencySamples();
    j["tempo"] = processor.appTempo();
    j["session"] = sessionJson();
    return j;
}

void UiController::diff(const json& before, const json& after, json& out)
{
    for (const auto& [key, value] : after.items())
    {
        auto it = before.find(key);
        if (it == before.end())
            out[key] = value;
        else if (value.is_object() && it->is_object())
        {
            json sub = json::object();
            diff(*it, value, sub);
            if (!sub.empty())
                out[key] = std::move(sub);
        }
        else if (*it != value)
            out[key] = value;
    }
}

void UiController::linkCab(const std::string& zone, const std::string& ampType)
{
    static const std::string suffix = ".amp";
    if (!processor.cabLink() || zone.size() <= suffix.size() ||
        zone.compare(zone.size() - suffix.size(), suffix.size(), suffix) != 0)
        return;
    std::string wanted;
    for (const auto& amp : gear::ampModels())
        if (ampType == amp.type)
            wanted = amp.defaultCab;
    if (wanted.empty())
        return; // a capture: it may carry its own cab
    auto& rig = processor.rig();
    const auto cabZone = zone.substr(0, zone.size() - suffix.size()) + ".cab";
    const auto& cabs = rig.zone(cabZone);
    if (cabs.empty())
    {
        if (auto cab = processor.createBlock(wanted))
            rig.insert(cabZone, 0, cab);
        return;
    }
    // Only a built-in cab is swapped; a loaded IR is the player's choice.
    const auto& current = *cabs.front();
    if (current.typeId() == wanted || current.typeId().rfind("cab.", 0) != 0)
        return;
    if (auto cab = processor.createBlock(wanted))
    {
        cab->setBypassed(current.isBypassed());
        cab->bypassMix = current.bypassMix;
        rig.replace(cabZone, 0, cab);
    }
}

void UiController::checkCaptureCab()
{
    if (cabCheckNode < 0)
        return;
    auto& rig = processor.rig();
    auto* amp = dynamic_cast<gear::NamAmpBlock*>(rig.find(cabCheckNode).get());
    if (amp == nullptr || amp->status() == gear::LoadStatus::Failed || amp->status() == gear::LoadStatus::Empty)
    {
        cabCheckNode = -1;
        return;
    }
    if (amp->status() != gear::LoadStatus::Ready)
        return;
    const auto zone = rig.locate(cabCheckNode).first;
    cabCheckNode = -1;
    const auto info = amp->modelInfo();
    const auto suffix = std::string(".amp");
    if (!info || juce::String(info->gearType).toLowerCase().contains("cab") == false || zone.size() <= suffix.size() ||
        zone.compare(zone.size() - suffix.size(), suffix.size(), suffix) != 0)
        return;
    // No new undo step: it belongs to the load.
    for (const auto& cab : rig.zone(zone.substr(0, zone.size() - suffix.size()) + ".cab"))
        cab->setBypassed(true);
}

std::vector<UiController::Event> UiController::poll()
{
    std::vector<Event> events;
    checkCaptureCab();
    if (auto* session = processor.recorderSession())
        if (auto message = session->takeMessage(); !message.empty())
            pendingError = std::move(message);
    const auto& rig = processor.rig();
    if (rig.revision() != sentRevision)
    {
        sentRevision = rig.revision();
        events.push_back({"rig", snapshot()});
        lastValues = valuesJson();
    }
    else
    {
        auto now = valuesJson();
        json changes = json::object();
        diff(lastValues, now, changes);
        if (!changes.empty())
            events.push_back({"values", std::move(changes)});
        lastValues = std::move(now);
    }
    // An async error is delivered once; the next poll sends it cleared.
    pendingError.clear();
    pendingImport = {};
    const auto m = processor.takeMeters();
    json meters{{"in", {m.inL, m.inR}}, {"out", {m.outL, m.outR}}};
    // The mixer's strips, post-fader: branches A..C, then the DI.
    {
        auto& mixer = *processor.rig().mixer();
        auto& strips = meters["mixer"] = json::array();
        for (int ch = 0; ch <= engine::MixerBlock::maxBranches; ++ch)
            strips.push_back(mixer.takePeak(ch));
    }
    // Each cab room's mic 1, mic 2 and room, by the cab's node id.
    {
        auto& cabs = meters["cabs"] = json::object();
        for (const char* zone : {"b0.cab", "b1.cab", "b2.cab"})
            for (const auto& block : rig.zone(zone))
                if (auto* cab = dynamic_cast<gear::BuiltInCabBlock*>(block.get()))
                    cabs[std::to_string(cab->nodeId)] = cab->takeChannelPeaks();
    }
    if (processor.tunerOn() || processor.tuner().isWatched())
        meters["tuner"] = tunerJson();
    meters["midi"] = processor.midiActivity();
    if (processor.looperEngine().hasStorage())
        meters["looper"] = looperJson();
    if (processor.recorderSession() != nullptr)
        meters["recorder"] = recorderStatus();
    if (processor.liveActive())
    {
        auto& c = processor.liveController();
        meters["live"] = {{"down", {c.isDown(0), c.isDown(1), c.isDown(2), c.isDown(3)}},
                          {"expression", processor.liveExpression()}};
        // The whole Live state when anything in it changed.
        if (auto now = liveJson(); now != sentLive)
        {
            sentLive = now;
            events.push_back({"live", std::move(now)});
        }
    }
    events.push_back({"meters", std::move(meters)});
    if (auto* session = processor.recorderSession(); session != nullptr && session->revision() != sentRecorderRevision)
    {
        sentRecorderRevision = session->revision();
        events.push_back({"recorder", recorderJson()});
    }
    if (processor.midiRevision() != sentMidiRevision)
    {
        sentMidiRevision = processor.midiRevision();
        events.push_back({"midi", midiJson()});
    }
    return events;
}

json UiController::tunerJson()
{
    const auto r = processor.tuner().reading();
    json t{{"on", processor.tunerOn()},
           {"mute", processor.tunerMuted()},
           {"active", r.active},
           {"pitched", r.pitched},
           {"level", r.level}};
    if (r.pitched)
    {
        t["hz"] = r.hz;
        t["note"] = r.note.name;
        t["octave"] = r.note.octave;
        t["cents"] = r.note.cents;
        t["target"] = r.note.targetHz;
        auto strobe = json::array();
        for (const float v : r.strobe)
            strobe.push_back(std::round(v * 1000.0f) / 1000.0f);
        t["strobe"] = std::move(strobe);
    }
    return t;
}

json UiController::looperJson()
{
    auto& looper = processor.looperEngine();
    const auto s = looper.status();
    auto& cfg = looper.settings();
    auto tracks = json::array();
    for (int k = 0; k < engine::Looper::numTracks; ++k)
    {
        const auto& t = s.tracks[static_cast<std::size_t>(k)];
        tracks.push_back({{"state", engine::looperStateName(t.state)},
                          {"mode", t.mode == engine::Looper::Mode::RecOdPlay ? "recOdPlay" : "recPlayOd"},
                          {"length", t.length / s.sampleRate},
                          {"position", t.position / s.sampleRate},
                          {"canUndo", t.canUndo},
                          {"canRedo", t.canRedo},
                          {"stopPending", t.stopPending},
                          {"peak", looper.takePeak(k)},
                          {"volume", t.volume}});
    }
    return {{"ready", s.ready},
            {"tracks", std::move(tracks)},
            {"cycle", s.cycle / s.sampleRate},
            {"beat", s.beat},
            {"beatCount", s.beatCount},
            {"countIn", s.countInBeats},
            {"loopBpm", s.loopBpm},
            {"maxSeconds", processor.looperMaxSeconds()},
            {"master", cfg.master.load()},
            {"stopMode", cfg.stopMode.load() == 0 ? "atEnd" : "sudden"},
            {"metronome", cfg.metronome.load()},
            {"metronomeMute", cfg.metronomeMute.load()},
            {"metronomeVolume", cfg.metronomeVolume.load()},
            {"countInBars", cfg.countInBars.load()},
            {"beatsPerBar", cfg.beatsPerBar.load()}};
}

void UiController::applyLooperSettings(const json& j)
{
    auto& cfg = processor.looperEngine().settings();
    const auto num = [&](const char* key) -> std::optional<double> {
        const auto it = j.find(key);
        if (it != j.end() && it->is_number())
            return it->get<double>();
        if (it != j.end() && it->is_boolean())
            return it->get<bool>() ? 1.0 : 0.0;
        return std::nullopt;
    };
    if (auto v = j.find("volume"); v != j.end() && v->is_array())
        for (std::size_t k = 0; k < std::min<std::size_t>(v->size(), engine::Looper::numTracks); ++k)
            if ((*v)[k].is_number())
                cfg.volume[k] = std::clamp((*v)[k].get<float>(), 0.0f, 2.0f);
    if (auto m = j.find("modes"); m != j.end() && m->is_array())
        for (std::size_t k = 0; k < std::min<std::size_t>(m->size(), engine::Looper::numTracks); ++k)
            if ((*m)[k].is_string())
                cfg.mode[k] = static_cast<std::uint8_t>((*m)[k] == "recPlayOd" ? engine::Looper::Mode::RecPlayOd
                                                                               : engine::Looper::Mode::RecOdPlay);
    if (auto s = j.find("stopMode"); s != j.end() && s->is_string())
        cfg.stopMode = static_cast<std::uint8_t>(*s == "sudden" ? 1 : 0);
    if (auto v = num("master"))
        cfg.master = std::clamp(static_cast<float>(*v), 0.0f, 2.0f);
    if (auto v = num("metronome"))
        cfg.metronome = *v > 0.5;
    if (auto v = num("metronomeMute"))
        cfg.metronomeMute = *v > 0.5;
    if (auto v = num("metronomeVolume"))
        cfg.metronomeVolume = std::clamp(static_cast<float>(*v), 0.0f, 1.0f);
    if (auto v = num("countInBars"))
        cfg.countInBars = std::clamp(static_cast<int>(*v), 0, 2);
    if (auto v = num("beatsPerBar"))
        cfg.beatsPerBar = std::clamp(static_cast<int>(*v), 1, 12);
}

// ---------------------------------------------------------------- one model

// A model's presets: Presets/Models/<gear type>/<name>.openrigmodel. The
// extension keeps them out of the rig preset library.
juce::File UiController::modelPresetDir(const std::string& type) const
{
    return processor.presetLibrary().userDir().getChildFile("Models").getChildFile(
        juce::File::createLegalFileName(juce::String(type)));
}

json UiController::handleModel(const std::string& command, const json& args)
{
    static const char* const extension = ".openrigmodel";
    const auto names = [&](const std::string& type) {
        juce::StringArray found;
        for (const auto& f :
             modelPresetDir(type).findChildFiles(juce::File::findFiles, false, juce::String("*") + extension))
            found.add(f.getFileNameWithoutExtension());
        found.sortNatural();
        auto list = json::array();
        for (const auto& n : found)
            list.push_back(n.toStdString());
        return list;
    };
    // The settings without what belongs to the slot: its id and on/off.
    const auto settingsOf = [](const engine::Block& block) {
        auto j = presets::saveBlock(block);
        j.erase("id");
        j.erase("bypass");
        return j;
    };
    if (command == "modelPresets")
        return ok({{"presets", names(stringArg(args, "type"))}});
    if (command == "modelPresetDelete")
    {
        const auto name = juce::File::createLegalFileName(juce::String(stringArg(args, "name")));
        const auto type = stringArg(args, "type");
        if (name.isEmpty() || !modelPresetDir(type).getChildFile(name + extension).deleteFile())
            return fail("Can't delete that preset");
        return ok({{"presets", names(type)}});
    }

    auto block = processor.rig().find(intArg(args, "node"));
    if (block == nullptr || block == processor.rig().mixer())
        return fail("No such block");
    const auto type = block->typeId();
    if (command == "copyNode")
    {
        nodeClipboard = settingsOf(*block);
        return ok({{"type", type}});
    }
    if (command == "pasteNode")
    {
        if (!nodeClipboard.is_object() || nodeClipboard.value("type", std::string()) != type)
            return fail("Settings can only be pasted onto the same model");
        processor.beginEdit({}, "Paste Settings");
        presets::applyBlock(*block, nodeClipboard);
        return ok();
    }
    if (command == "modelPresetSave")
    {
        const auto name =
            juce::File::createLegalFileName(juce::String(stringArg(args, "name")).trim()).substring(0, 60);
        if (name.isEmpty())
            return fail("Give the preset a name");
        const auto dir = modelPresetDir(type);
        if (!dir.createDirectory() ||
            !dir.getChildFile(name + extension).replaceWithText(juce::String(settingsOf(*block).dump(2))))
            return fail("Can't write to " + dir.getFullPathName().toStdString());
        return ok({{"presets", names(type)}});
    }
    if (command == "modelPresetLoad")
    {
        const auto file = modelPresetDir(type).getChildFile(
            juce::File::createLegalFileName(juce::String(stringArg(args, "name"))) + extension);
        auto saved = json::parse(file.loadFileAsString().toStdString(), nullptr, false);
        if (!saved.is_object() || saved.value("type", std::string()) != type)
            return fail("That preset can't be read");
        saved.erase("bypass");
        processor.beginEdit({}, "Load Model Preset");
        presets::applyBlock(*block, saved);
        return ok();
    }
    return fail("Unknown command");
}

// ---------------------------------------------------------------- Live Mode

json UiController::liveJson()
{
    std::map<std::string, std::string> names;
    for (const auto& e : processor.presetLibrary().list())
        names[e.id] = e.info.name;
    const auto& programs = processor.midiSetup().programs;
    const auto& current = processor.currentPreset();
    const int bank = processor.liveBank();
    auto slots = json::array();
    for (int i = 0; i < engine::liveSwitches; ++i)
    {
        const int program = bank * engine::liveSwitches + i;
        const auto& id = programs[static_cast<std::size_t>(program)];
        const auto name = names.find(id);
        slots.push_back({{"program", program},
                         {"id", id},
                         {"name", id.empty()            ? ""
                                  : name != names.end() ? name->second
                                                        : "(missing preset)"},
                         {"missing", !id.empty() && name == names.end()},
                         {"current", !id.empty() && id == current.id}});
    }
    const auto nameOf = [](const engine::Block& b) {
        const auto* info = gear::Registry::instance().find(b.typeId());
        return info != nullptr ? info->name : b.typeId();
    };
    auto stomps = json::array();
    for (const auto& b : processor.liveStomps())
        stomps.push_back({{"node", b->nodeId}, {"name", nameOf(*b)}, {"type", b->typeId()}, {"on", !b->isBypassed()}});
    // The chain at a glance: every block in order, on or off.
    auto chain = json::array();
    for (const auto& b : processor.rig().allBlocks())
    {
        const auto* info = gear::Registry::instance().find(b->typeId());
        chain.push_back({{"node", b->nodeId},
                         {"name", nameOf(*b)},
                         {"category", info != nullptr ? gear::categoryName(info->category) : "stomp"},
                         {"on", !b->isBypassed()}});
    }
    const auto& profile = processor.midiSetup().live;
    json expression = nullptr;
    if (const auto block = engine::MidiRouter::expressionBlock(processor.rig(), profile))
    {
        const auto& params = block->params();
        const auto index = params.indexOf(block->typeId() == "wah" ? "pedal" : "position");
        expression = {{"node", block->nodeId},
                      {"name", nameOf(*block)},
                      {"value", index >= 0 ? params.spec(index).toNormalised(params.get(index)) : 0.0f}};
    }
    auto& c = processor.liveController();
    return {{"mode", engine::liveModeName(c.mode())},
            {"baseMode", engine::liveModeName(c.baseMode())},
            {"gestures", c.gestures()},
            {"bank", bank},
            {"banks", processor.liveBanks()},
            {"setList", processor.liveSetList().size()},
            {"slots", std::move(slots)},
            {"stomps", std::move(stomps)},
            {"chain", std::move(chain)},
            {"expression", std::move(expression)},
            {"presetName", current.info.name},
            {"modified", current.modified},
            {"learning", processor.liveLearning()},
            {"calibrating", processor.liveCalibrating()},
            {"tempo", processor.appTempo()}};
}

json UiController::handleLive(const std::string& command, const json& args)
{
    if (command == "setFullScreen")
    {
        if (!fullScreen)
            return fail("Full screen isn't available here");
        fullScreen(args.value("on", false));
        return ok();
    }
    if (command == "liveView")
    {
        processor.setLiveActive(args.value("open", false));
        sentLive = processor.liveActive() ? liveJson() : json();
        return ok({{"live", sentLive}});
    }
    if (!processor.liveActive())
        return fail("Live Mode isn't open");
    const auto op = stringArg(args, "op");
    using K = engine::LiveAction::Kind;
    const auto index = [&](const char* key, int hi) { return std::clamp(args.value(key, 0), 0, hi); };
    if (op == "slot")
        processor.liveApply({{K::LoadSlot, index("slot", engine::liveSwitches - 1)}});
    else if (op == "stomp")
        processor.liveApply({{K::Stomp, index("stomp", engine::liveSwitches - 1)}});
    else if (op == "bank")
        processor.liveApply({{K::Bank, args.value("step", 1) < 0 ? -1 : 1}});
    else if (op == "preset")
        processor.liveApply({{K::Preset, args.value("step", 1) < 0 ? -1 : 1}});
    else if (op == "tap")
        processor.liveApply({{K::TapTempo, 0}});
    else if (op == "looper")
    {
        const auto what = stringArg(args, "what");
        const auto track = index("track", 1);
        if (what == "track")
            processor.liveApply({{K::LooperTrack, track}});
        else if (what == "undo")
            processor.liveApply({{K::LooperUndo, track}});
        else if (what == "playStop")
            processor.liveApply({{K::LooperPlayStop, 0}});
        else
            return fail("Unknown looper button");
    }
    else if (op == "mode")
    {
        engine::LiveMode m;
        if (!engine::liveModeFromName(stringArg(args, "mode"), m))
            return fail("Unknown mode");
        processor.setLiveMode(m);
    }
    // The set list: the program change table.
    else if (op == "assign")
    {
        const int program = index("program", 127);
        auto id = stringArg(args, "preset");
        if (id == "current")
            id = processor.currentPreset().id;
        const auto list = processor.presetLibrary().list();
        if (!id.empty() && std::none_of(list.begin(), list.end(), [&](const auto& e) { return e.id == id; }))
            return fail("Save the preset first: only saved presets can go in the set list");
        auto setup = processor.midiSetup();
        setup.programs[static_cast<std::size_t>(program)] = id;
        processor.setMidiSetup(std::move(setup));
    }
    else if (op == "fill")
    {
        auto setup = processor.midiSetup();
        setup.programs = {};
        const auto list = processor.presetLibrary().list();
        for (std::size_t i = 0; i < std::min<std::size_t>(128, list.size()); ++i)
            setup.programs[i] = list[i].id;
        processor.setMidiSetup(std::move(setup));
    }
    else if (op == "learn")
        processor.startLiveLearn(std::clamp(args.value("what", -1), -1, engine::liveSwitches));
    else if (op == "calibrate")
    {
        if (args.value("on", false))
            processor.startLiveCalibration();
        else
            processor.finishLiveCalibration(args.value("keep", true));
    }
    else
        return fail("Unknown Live command");
    return ok();
}

// ---------------------------------------------------------------- recorder

json UiController::recorderJson()
{
    auto& session = *processor.recorderSession();
    const auto& doc = session.project();
    const auto region = [](const recorder::Region& r) {
        return json{{"start", r.start}, {"end", r.end}, {"on", r.on}};
    };
    auto tracks = json::array();
    std::set<std::string> used;
    for (const auto& t : doc.tracks)
    {
        auto clips = json::array();
        for (const auto& c : t.clips)
        {
            clips.push_back(recorder::Project::clipJson(c));
            used.insert(c.source);
        }
        const auto rigName =
            t.rig.is_object()
                ? t.rig.value("preset", json::object()).value("info", json::object()).value("name", std::string())
                : std::string();
        tracks.push_back({{"name", t.name},
                          {"volumeDb", t.volumeDb},
                          {"pan", t.pan},
                          {"mute", t.mute},
                          {"solo", t.solo},
                          {"arm", t.arm},
                          {"input", recorder::Project::inputName(t.input)},
                          {"eq", t.eq},
                          {"rigBypass", t.rigBypass},
                          {"rigName", rigName.empty() ? "Untitled Rig" : rigName},
                          {"clips", std::move(clips)}});
    }
    auto sources = json::object();
    for (const auto& id : used)
        if (const auto* s = doc.source(id))
            sources[id] = {{"name", s->name},
                           {"length", s->length()},
                           {"channels", s->audio != nullptr ? s->audio->getNumChannels() : 1}};
    const auto& st = doc.settings;
    return {{"name", doc.name},
            {"modified", session.modified()},
            {"saved", session.folder() != juce::File()},
            {"folder", session.folder().getFullPathName().toStdString()},
            {"sampleRate", doc.sampleRate},
            {"rateOk", session.rateMatches()},
            {"deviceRate", processor.getSampleRate()},
            {"tempo", doc.tempo},
            {"beatsPerBar", doc.beatsPerBar},
            {"selected", doc.selected},
            {"loop", region(doc.loop)},
            {"punch", region(doc.punch)},
            {"settings",
             {{"metronome", st.metronome},
              {"metronomeVolume", st.metronomeVolume},
              {"countInBars", st.countInBars},
              {"speed", st.speed},
              {"pitch", st.pitch},
              {"masterDb", st.masterDb},
              {"returnToStart", st.returnToStart},
              {"snap", st.snap}}},
            {"tracks", std::move(tracks)},
            {"sources", std::move(sources)},
            {"length", doc.length()},
            {"canUndo", doc.canUndo()},
            {"canRedo", doc.canRedo()},
            {"undoLabel", doc.undoLabel()},
            {"redoLabel", doc.redoLabel()},
            {"hasClipboard", doc.hasClipboard()}};
}

json UiController::recorderStatus()
{
    auto& session = *processor.recorderSession();
    auto& engine = processor.recorderEngine();
    const auto s = engine.status();
    auto peaks = json::array();
    auto frozen = json::array();
    for (int k = 0; k < recorder::numTracks; ++k)
    {
        peaks.push_back(engine.takePeak(k));
        frozen.push_back(std::round(session.frozen(k) * 100.0f) / 100.0f);
    }
    return {{"transport", recorder::transportName(s.transport)},
            {"recording", s.recording},
            {"practice", s.practice},
            {"position", s.position},
            {"countIn", s.countIn},
            {"beat", s.beat},
            {"beatCount", s.beatCount},
            {"peaks", std::move(peaks)},
            {"frozen", std::move(frozen)}};
}

void UiController::rememberProject()
{
    if (auto* session = processor.recorderSession(); session != nullptr && session->folder() != juce::File())
        settings.set("recorder.lastProject", session->folder().getFullPathName().toStdString());
}

json UiController::handleRecorder(const std::string& command, const json& args)
{
    if (command == "recorderEnable")
    {
        const bool fresh = processor.recorderSession() == nullptr;
        auto& session = processor.enableRecorder();
        if (fresh)
        {
            // Carry on with the last project.
            const auto last = settings.all().value("recorder.lastProject", std::string());
            const auto file = juce::File(juce::String(last)).getChildFile("project.json");
            std::string error;
            if (!last.empty() && juce::File::isAbsolutePath(juce::String(last)) && file.existsAsFile() &&
                !session.open(file, error))
                pendingError = "Couldn't reopen the last project: " + error;
        }
        session.setViewOpen(true);
        sentRecorderRevision = session.revision();
        return ok({{"project", recorderJson()}});
    }
    auto* session = processor.recorderSession();
    if (session == nullptr)
        return fail("The recorder isn't on");
    auto& doc = session->project();
    auto& engine = processor.recorderEngine();
    const auto trackArg = [&](const char* key) {
        return std::clamp(args.value(key, doc.selected), 0, recorder::numTracks - 1);
    };
    const auto clipArg = [&]() { return args.value("clip", 0u); };
    const auto pos = [&](const char* key) { return std::max<std::int64_t>(0, args.value(key, std::int64_t{0})); };

    if (command == "recorderView")
    {
        session->setViewOpen(args.value("open", false));
        return ok();
    }
    if (command == "recorder")
    {
        static const std::map<std::string, recorder::Recorder::Op> ops{
            {"play", recorder::Recorder::Op::Play},     {"stop", recorder::Recorder::Op::Stop},
            {"record", recorder::Recorder::Op::Record}, {"playStop", recorder::Recorder::Op::PlayStop},
            {"rewind", recorder::Recorder::Op::Rewind}, {"locate", recorder::Recorder::Op::Locate}};
        const auto op = ops.find(stringArg(args, "op"));
        if (op == ops.end())
            return fail("Unknown transport command");
        if (!session->rateMatches())
            return fail("The project is at " + juce::String(doc.sampleRate / 1000.0, 1).toStdString() +
                        " kHz: set the audio device to that rate to play it");
        engine.post({op->second, pos("position")});
        return ok();
    }
    if (command == "recorderSet")
    {
        const auto region = [&](const char* key, recorder::Region& r) {
            if (const auto it = args.find(key); it != args.end() && it->is_object())
            {
                r.start = std::max<std::int64_t>(0, it->value("start", r.start));
                r.end = std::max<std::int64_t>(r.start, it->value("end", r.end));
                r.on = it->value("on", r.on) && r.valid();
            }
        };
        region("loop", doc.loop);
        region("punch", doc.punch);
        auto& st = doc.settings;
        st.metronome = args.value("metronome", st.metronome);
        st.metronomeVolume = std::clamp(args.value("metronomeVolume", st.metronomeVolume), 0.0f, 1.0f);
        st.countInBars = std::clamp(args.value("countInBars", st.countInBars), 0, 2);
        st.speed = std::clamp(args.value("speed", st.speed), 0.5f, 2.0f);
        st.pitch = std::clamp(args.value("pitch", st.pitch), -12.0f, 12.0f);
        st.masterDb = std::clamp(args.value("masterDb", st.masterDb), -60.0f, 6.0f);
        st.returnToStart = args.value("returnToStart", st.returnToStart);
        st.snap = args.value("snap", st.snap);
        doc.beatsPerBar = std::clamp(args.value("beatsPerBar", doc.beatsPerBar), 1, 12);
        if (args.contains("name") && args["name"].is_string())
            doc.name = juce::String(args["name"].get<std::string>()).trim().substring(0, 80).toStdString();
        session->changed();
        return ok();
    }
    if (command == "recorderTrack")
    {
        auto& t = doc.tracks[static_cast<std::size_t>(trackArg("track"))];
        if (const auto it = args.find("name"); it != args.end() && it->is_string())
        {
            const auto name = juce::String(it->get<std::string>()).trim().substring(0, 40);
            if (name.isNotEmpty())
                t.name = name.toStdString();
        }
        t.volumeDb = std::clamp(args.value("volumeDb", t.volumeDb), -60.0f, 6.0f);
        t.pan = std::clamp(args.value("pan", t.pan), -1.0f, 1.0f);
        t.mute = args.value("mute", t.mute);
        t.solo = args.value("solo", t.solo);
        t.arm = args.value("arm", t.arm);
        t.rigBypass = args.value("rigBypass", t.rigBypass);
        if (const auto it = args.find("input"); it != args.end() && it->is_string())
            t.input = recorder::Project::inputFromName(it->get<std::string>());
        if (const auto it = args.find("eq"); it != args.end() && it->is_array())
            for (std::size_t b = 0; b < std::min<std::size_t>(3, it->size()); ++b)
                if ((*it)[b].is_number())
                    t.eq[b] = std::clamp((*it)[b].get<float>(), -15.0f, 15.0f);
        session->changed();
        return ok();
    }
    if (command == "recorderSelect")
    {
        session->selectTrack(trackArg("track"));
        return ok();
    }
    if (command == "recorderUndo" || command == "recorderRedo")
    {
        if (!(command == "recorderUndo" ? doc.undo() : doc.redo()))
            return fail("Nothing to " + std::string(command == "recorderUndo" ? "undo" : "redo"));
        session->changed();
        return ok();
    }
    if (command == "recorderEdit")
    {
        const auto op = stringArg(args, "op");
        std::vector<std::uint32_t> ids;
        if (const auto it = args.find("clips"); it != args.end() && it->is_array())
            for (const auto& id : *it)
                if (id.is_number_unsigned())
                    ids.push_back(id.get<std::uint32_t>());
        if (op == "copy")
            return doc.copy(ids) ? ok() : fail("Nothing selected to copy");
        static const std::map<std::string, std::string> labels{
            {"move", "Move Clip"},      {"trim", "Trim Clip"}, {"split", "Split Clip"},
            {"delete", "Delete"},       {"gain", "Clip Gain"}, {"fades", "Fades"},
            {"duplicate", "Duplicate"}, {"cut", "Cut"},        {"paste", "Paste"}};
        const auto label = labels.find(op);
        if (label == labels.end())
            return fail("Unknown edit");
        doc.checkpoint(label->second);
        bool done = false;
        json extra = json::object();
        if (op == "move")
            done = doc.move(clipArg(), trackArg("track"), pos("start"));
        else if (op == "trim")
        {
            std::optional<std::int64_t> start, end;
            if (args.contains("start"))
                start = pos("start");
            if (args.contains("end"))
                end = pos("end");
            done = doc.trim(clipArg(), start, end);
        }
        else if (op == "split")
        {
            std::uint32_t right = 0;
            done = doc.split(clipArg(), pos("at"), &right);
            extra["clip"] = right;
        }
        else if (op == "delete")
            for (const auto id : ids)
                done = doc.remove(id) || done;
        else if (op == "gain")
            done = doc.setGain(clipArg(), args.value("db", 0.0f));
        else if (op == "fades")
        {
            std::optional<std::int64_t> in, out;
            std::optional<recorder::FadeCurve> curve;
            if (args.contains("fadeIn"))
                in = pos("fadeIn");
            if (args.contains("fadeOut"))
                out = pos("fadeOut");
            if (const auto it = args.find("curve"); it != args.end() && it->is_string())
                curve = recorder::Project::curveFromName(it->get<std::string>());
            done = doc.setFades(clipArg(), in, out, curve);
        }
        else if (op == "duplicate")
        {
            const auto id = doc.duplicate(clipArg());
            done = id != 0;
            extra["clip"] = id;
        }
        else if (op == "cut")
            done = doc.cut(ids);
        else if (op == "paste")
        {
            const auto pasted = doc.paste(trackArg("track"), pos("at"));
            done = !pasted.empty();
            extra["clips"] = pasted;
        }
        if (!done)
        {
            doc.discardCheckpoint();
            return fail("That edit can't be made here");
        }
        session->changed();
        return ok(extra);
    }
    if (command == "recorderPeaks")
    {
        const auto* peaks = session->peaks(stringArg(args, "source"));
        if (peaks == nullptr)
            return fail("No such audio");
        return ok({{"step", recorder::Session::peakStep},
                   {"peaks", juce::Base64::toBase64(peaks->data(), peaks->size()).toStdString()}});
    }
    if (command == "recorderNew")
    {
        session->newProject();
        return ok();
    }
    if (command == "recorderOpen")
    {
        if (!fileChooser)
            return fail("No file dialog");
        fileChooser("Open a project", "project.json", {}, [this](const std::string& path) {
            auto* s = processor.recorderSession();
            if (path.empty() || s == nullptr)
                return;
            std::string error;
            if (!s->open(juce::File(juce::String(path)), error))
                pendingError = error;
            else
                rememberProject();
        });
        return ok();
    }
    if (command == "recorderSave")
    {
        if (session->folder() != juce::File() && !args.value("as", false))
        {
            std::string error;
            if (!session->save(session->folder(), error))
                return fail(error);
            rememberProject();
            return ok();
        }
        if (!fileChooser)
            return fail("No file dialog");
        recorder::Session::defaultFolder().createDirectory();
        const auto suggested =
            recorder::Session::defaultFolder().getChildFile(juce::String(doc.name)).getFullPathName();
        fileChooser("Save the project as", "*", suggested.toStdString(), [this](const std::string& path) {
            auto* s = processor.recorderSession();
            if (path.empty() || s == nullptr)
                return;
            // The chosen name becomes the project's folder.
            auto file = juce::File(juce::String(path));
            const auto folder = file.getParentDirectory().getChildFile(file.getFileNameWithoutExtension());
            std::string error;
            if (!s->save(folder, error))
                pendingError = error;
            else
                rememberProject();
        });
        return ok();
    }
    if (command == "recorderImport")
    {
        if (!fileChooser)
            return fail("No file dialog");
        const int track = trackArg("track");
        const auto at = pos("at");
        fileChooser("Import audio", "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a", {},
                    [this, track, at](const std::string& path) {
                        auto* s = processor.recorderSession();
                        std::string error;
                        if (!path.empty() && s != nullptr &&
                            !s->import(juce::File(juce::String(path)), track, at, error))
                            pendingError = error;
                    });
        return ok();
    }
    // A file dropped on the timeline, sent in base64 pieces.
    if (command == "recorderUploadBegin")
    {
        auto name = juce::File::createLegalFileName(juce::String(stringArg(args, "name")));
        if (name.isEmpty())
            name = "audio.wav";
        const auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("OpenRig Imports");
        dir.createDirectory();
        const auto token = std::to_string(++uploadCount);
        const auto file = dir.getChildFile(juce::String(token) + "-" + name);
        file.deleteFile();
        uploads[token] = file;
        return ok({{"token", token}});
    }
    if (command == "recorderUploadChunk")
    {
        const auto it = uploads.find(stringArg(args, "token"));
        if (it == uploads.end())
            return fail("Unknown upload");
        juce::MemoryOutputStream decoded;
        if (!juce::Base64::convertFromBase64(decoded, juce::String(stringArg(args, "data"))))
            return fail("The file didn't arrive intact");
        if (it->second.getSize() + static_cast<juce::int64>(decoded.getDataSize()) > 1024ll * 1024 * 1024)
            return fail("The file is over 1 GB");
        if (!it->second.appendData(decoded.getData(), decoded.getDataSize()))
            return fail("Can't write a temporary file");
        return ok();
    }
    if (command == "recorderUploadEnd")
    {
        const auto it = uploads.find(stringArg(args, "token"));
        if (it == uploads.end())
            return fail("Unknown upload");
        const auto file = it->second;
        uploads.erase(it);
        std::string error;
        const bool imported = session->import(file, trackArg("track"), pos("at"), error);
        file.deleteFile();
        return imported ? ok() : fail(error);
    }
    if (command == "recorderBounce")
    {
        std::string error;
        auto mix = session->bounce(error);
        if (mix.getNumSamples() == 0)
            return fail(error);
        if (!fileChooser)
            return fail("No file dialog");
        const bool aiff = args.value("format", std::string("wav")) == "aiff";
        const int bits = args.value("bits", 24);
        const auto name = (doc.name.empty() ? std::string("Mix") : doc.name + " Mix") + (aiff ? ".aif" : ".wav");
        const double rate = doc.sampleRate;
        fileChooser("Bounce the mix", aiff ? "*.aif;*.aiff" : "*.wav", name,
                    [this, mix = std::move(mix), rate, bits](const std::string& path) {
                        if (path.empty())
                            return;
                        std::string error;
                        if (!writeAudioFile(juce::File(juce::String(path)), mix, rate, bits, error))
                            pendingError = error;
                    });
        return ok();
    }
    return fail("Unknown recorder command");
}

json UiController::midiJson() const
{
    auto j = processor.midiSetup().toJson();
    j["preset"] = engine::toJson(processor.rig().midiBindings());
    j["automation"] = engine::toJson(processor.rig().hostBindings());
    // Only a plugin has a host to automate it.
    j["hosted"] = processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone;
    j["learning"] = processor.midiLearning();
    return j;
}

json UiController::handle(const std::string& command, const json& args)
{
    auto& rig = processor.rig();

    if (command == "getState")
    {
        connected = true;
        sentRevision = rig.revision();
        lastValues = valuesJson();
        return ok({{"rig", snapshot()}, {"gear", gearCatalog()}});
    }

    if (command == "getSettings")
        return ok({{"settings", settings.all()}});

    // The standalone app's audio and MIDI settings. A plugin has none.
    if (command == "getAudio" || command == "setAudio")
    {
        auto* audio = processor.audioSetup();
        if (audio == nullptr)
            return fail("The host owns the audio settings");
        std::string error;
        if (command == "setAudio")
            error = audio->apply(args);
        auto state = audio->state();
        // The rig's own delay, which the host (here, nobody) would make up for.
        state["rigLatency"] = processor.getLatencySamples();
        if (!error.empty())
            return {{"ok", false}, {"error", error}, {"audio", std::move(state)}};
        return ok({{"audio", std::move(state)}});
    }

    if (command == "setSetting")
    {
        const auto key = args.value("key", std::string());
        if (key.empty() || !args.contains("value"))
            return fail("setSetting needs a key and a value");
        const auto& value = args["value"];
        settings.set(key, value);
        // Preferences the engine acts on.
        if (key == "cabBypass" && value.is_boolean())
            processor.setCabsBypassed(value.get<bool>());
        else if (key == "cabLink" && value.is_boolean())
            processor.setCabLink(value.get<bool>());
        else if (key == "tempoSource" && value.is_string())
            processor.setTempoFromPreset(value.get<std::string>() == "preset");
        return ok();
    }

    if (command == "setParam")
    {
        auto block = rig.find(intArg(args, "node"));
        if (block == nullptr)
            return fail("No such block");
        auto v = args.find("value");
        const auto param = stringArg(args, "param");
        const int index = block->params().indexOf(param);
        if (v == args.end() || !v->is_number() || index < 0)
            return fail("No such parameter");
        const auto& spec = block->params().spec(index);
        processor.beginEdit("param:" + std::to_string(block->nodeId) + ":" +
                                (spec.editGroup.empty() ? param : spec.editGroup),
                            spec.editGroup.empty() ? spec.name : spec.editGroupName);
        block->params().set(param, v->get<float>());
        // The window already shows this value. Sending it back on the next poll would pull a control that is still
        // being dragged back to where it was a moment ago. A value the block changed (clamped, stepped) still goes.
        if (const float stored = block->params().get(index); stored == v->get<float>())
            if (auto nodes = lastValues.find("nodes"); nodes != lastValues.end())
                if (auto node = nodes->find(std::to_string(block->nodeId));
                    node != nodes->end() && node->contains("params"))
                    (*node)["params"][param] = stored;
        return ok();
    }

    if (command == "setBypass")
    {
        auto block = rig.find(intArg(args, "node"));
        if (block == nullptr)
            return fail("No such block");
        if (block == rig.mixer())
            return fail("The mixer can't be bypassed");
        processor.beginEdit({}, "Bypass");
        block->setBypassed(args.value("bypass", false));
        return ok();
    }

    if (command == "copyNode" || command == "pasteNode" || command.rfind("modelPreset", 0) == 0)
        return handleModel(command, args);

    if (command == "resetNode")
    {
        auto block = rig.find(intArg(args, "node"));
        if (block == nullptr)
            return fail("No such block");
        processor.beginEdit({}, "Reset");
        block->params().resetToDefaults();
        return ok();
    }

    if (command == "setGlobal" || command == "beginGesture" || command == "endGesture")
    {
        auto* p = globalParam(processor, stringArg(args, "id"));
        if (p == nullptr)
            return fail("No such parameter");
        if (command == "beginGesture")
            p->beginChangeGesture();
        else if (command == "endGesture")
            p->endChangeGesture();
        else
            p->setValueNotifyingHost(p->convertTo0to1(args.value("value", 0.0f)));
        return ok();
    }

    if (command == "loadFile" || command == "browseFile")
    {
        const int nodeId = intArg(args, "node");
        auto block = rig.find(nodeId);
        if (block == nullptr)
            return fail("No such block");
        auto* amp = dynamic_cast<gear::NamAmpBlock*>(block.get());
        auto* cab = dynamic_cast<gear::IrCabBlock*>(block.get());
        if (amp == nullptr && cab == nullptr)
            return fail("This block does not load files");

        auto load = [this, nodeId](const std::string& path) {
            if (path.empty())
                return;
            auto b = processor.rig().find(nodeId);
            if (b != nullptr)
                processor.beginEdit({}, "Load file");
            if (auto* a = dynamic_cast<gear::NamAmpBlock*>(b.get()))
            {
                a->loadModel(juce::File(juce::String(path)));
                cabCheckNode = nodeId;
            }
            else if (auto* c = dynamic_cast<gear::IrCabBlock*>(b.get()))
                c->loadIr(juce::File(juce::String(path)));
        };
        if (command == "loadFile")
        {
            load(stringArg(args, "path"));
            return ok();
        }
        if (!fileChooser)
            return fail("No file chooser available");
        fileChooser(amp != nullptr ? "Load a NAM capture" : "Load a cabinet IR",
                    amp != nullptr ? "*.nam" : "*.wav;*.aif;*.aiff;*.flac", {}, load);
        return ok();
    }

    if (command == "clearFile")
    {
        auto block = rig.find(intArg(args, "node"));
        if (block != nullptr)
            processor.beginEdit({}, "Clear file");
        if (auto* a = dynamic_cast<gear::NamAmpBlock*>(block.get()))
            a->clearModel();
        else if (auto* c = dynamic_cast<gear::IrCabBlock*>(block.get()))
            c->clearIr();
        else
            return fail("This block does not load files");
        return ok();
    }

    if (command == "setChainType")
    {
        const auto name = stringArg(args, "type");
        const auto type = engine::chainTypeFromName(name);
        if (name != engine::chainTypeName(type))
            return fail("Unknown chain type");
        if (!processor.setChainType(type))
            return fail("Couldn't change the chain type");
        return ok();
    }

    if (command == "addGear")
    {
        const auto type = stringArg(args, "type");
        const auto zone = stringArg(args, "zone");
        auto block = processor.createBlock(type);
        if (block == nullptr)
            return fail("Unknown gear");
        if (!zoneAccepts(rig, zone, type))
            return fail("That slot does not take this kind of gear");
        auto before = processor.captureRig();
        if (!rig.insert(zone, intArg(args, "index", -1), block))
            return fail("That slot is full or does not accept this gear");
        linkCab(zone, type);
        processor.recordEdit(std::move(before), {}, "Add gear");
        processor.rigChanged();
        return ok({{"node", block->nodeId}});
    }

    if (command == "replaceGear")
    {
        const int nodeId = intArg(args, "node");
        const auto [zone, index] = rig.locate(nodeId);
        if (index < 0)
            return fail("No such block");
        const auto type = stringArg(args, "type");
        auto block = processor.createBlock(type);
        if (block == nullptr)
            return fail("Unknown gear");
        if (!zoneAccepts(rig, zone, type))
            return fail("That slot does not take this kind of gear");
        auto old = rig.find(nodeId);
        block->setBypassed(old->isBypassed());
        block->bypassMix = old->bypassMix;
        processor.beginEdit({}, "Swap gear");
        rig.replace(zone, index, block);
        linkCab(zone, type);
        processor.rigChanged();
        return ok({{"node", block->nodeId}});
    }

    if (command == "removeGear")
    {
        auto before = processor.captureRig();
        if (rig.remove(intArg(args, "node")) == nullptr)
            return fail("No such block");
        processor.recordEdit(std::move(before), {}, "Remove gear");
        processor.rigChanged();
        return ok();
    }

    if (command == "moveGear")
    {
        auto block = rig.find(intArg(args, "node"));
        if (block == nullptr || !zoneAccepts(rig, stringArg(args, "zone"), block->typeId()))
            return fail("That slot does not take this kind of gear");
        auto before = processor.captureRig();
        if (!rig.move(block->nodeId, stringArg(args, "zone"), intArg(args, "index", -1)))
            return fail("Cannot move there");
        processor.recordEdit(std::move(before), {}, "Move gear");
        processor.rigChanged();
        return ok();
    }

    // ---- presets, undo, A/B

    if (command == "listPresets")
        return ok({{"presets", presetList()},
                   {"vocabulary",
                    {{"instrument", presets::instrumentTags()},
                     {"style", presets::styleTags()},
                     {"character", presets::characterTags()}}}});

    if (command == "loadPreset")
    {
        std::string error;
        if (!processor.loadPreset(stringArg(args, "id"), error))
            return fail(error);
        return ok();
    }

    if (command == "savePreset")
    {
        auto info = presets::infoFromJson(args.value("info", json::object()));
        // With the tempo coming from presets, they have to carry one.
        if (processor.tempoFromPreset() && info.tempo <= 0.0)
            info.tempo = processor.appTempo();
        std::string error;
        const auto id = processor.savePreset(info, args.value("overwrite", false), error);
        if (id.empty())
            return fail(error);
        return ok({{"id", id}});
    }

    if (command == "deletePreset")
    {
        const auto id = stringArg(args, "id");
        std::string error;
        if (!processor.presetLibrary().remove(id, error))
            return fail(error);
        processor.presetRemoved(id);
        return ok();
    }

    if (command == "importPreset")
    {
        if (!fileChooser)
            return fail("No file chooser available");
        fileChooser("Import a preset", "*.openrig;*.json;*.ngrr;*.at5p", {}, [this](const std::string& path) {
            if (path.empty())
                return;
            std::string error;
            presets::ImportReport report;
            const auto id = processor.presetLibrary().importFile(juce::File(juce::String(path)), error, &report);
            if (!id.empty() && processor.loadPreset(id, error))
                pendingImport = std::move(report);
            pendingError = error;
        });
        return ok();
    }

    if (command == "exportPreset")
    {
        if (!fileChooser)
            return fail("No file chooser available");
        // Export what's playing, including unsaved changes.
        const auto doc = presets::makePreset(processor.currentPreset().info, processor.captureRig());
        const auto name = processor.currentPreset().info.name.empty() ? std::string("OpenRig Preset")
                                                                      : processor.currentPreset().info.name;
        fileChooser("Export preset", "*.openrig", name + presets::PresetLibrary::kExtension,
                    [this, doc](const std::string& path) {
                        if (path.empty())
                            return;
                        auto file = juce::File(juce::String(path));
                        if (!file.hasFileExtension(presets::PresetLibrary::kExtension))
                            file = file.withFileExtension(presets::PresetLibrary::kExtension);
                        if (!file.replaceWithText(juce::String(doc.dump(2)), false, false, "\n"))
                            pendingError = "Couldn't write the file";
                    });
        return ok();
    }

    if (command == "undo" || command == "redo")
    {
        const bool done = command == "undo" ? processor.undo() : processor.redo();
        return done ? ok() : fail(command == "undo" ? "Nothing to undo" : "Nothing to redo");
    }

    // The tuner view is open (or closed): analyse while it's on screen,
    // even with the tuner switched off, so the display is live.
    if (command == "setTunerView")
    {
        processor.tuner().setWatched(args.value("open", false));
        return ok();
    }

    if (command == "getTunerSettings")
        return ok({{"settings", processor.tuner().settings().toJson()}});

    if (command == "setTunerSettings")
    {
        processor.setTunerSettings(engine::TunerSettings::fromJson(args));
        return ok({{"settings", processor.tuner().settings().toJson()}});
    }

    // ---- MIDI (F24)
    if (command == "getMidi")
    {
        sentMidiRevision = processor.midiRevision();
        return ok({{"midi", midiJson()}});
    }

    // Replaces the global bindings, the program table or its channel (any
    // of them), and/or the preset's bindings.
    if (command == "setMidi")
    {
        if (args.contains("global") || args.contains("programs") || args.contains("programChannel") ||
            args.contains("live"))
        {
            auto current = processor.midiSetup().toJson();
            for (const char* key : {"global", "programs", "programChannel", "live"})
                if (args.contains(key))
                    current[key] = args[key];
            processor.setMidiSetup(engine::MidiSetup::fromJson(current));
        }
        if (args.contains("preset"))
            processor.setPresetMidi(engine::bindingsFromJson(args["preset"]), "Edit MIDI");
        if (args.contains("automation"))
            processor.setHostBindings(engine::hostBindingsFromJson(args["automation"]), "Edit Automation");
        return ok({{"midi", midiJson()}});
    }

    // Learn: {scope: "global" | "preset", binding: {target, node, id, slot}}.
    if (command == "midiLearn")
    {
        engine::MidiBinding b;
        if (!engine::fromJson(args.value("binding", json::object()), b))
            return fail("Unknown MIDI target");
        processor.startMidiLearn(args.value("scope", std::string("preset")) == "global", b);
        return ok();
    }

    if (command == "cancelMidiLearn")
    {
        processor.cancelMidiLearn();
        return ok();
    }

    if (command == "diAutoAlign")
    {
        const double ms = processor.measureDiAlignment();
        if (ms <= -2.0)
            return fail("Couldn't measure: the rig is still loading. Try again in a moment");
        if (ms < 0.0)
            return fail("Couldn't measure: the DI or the amp path is silent");
        processor.beginEdit({}, "Auto-align DI");
        rig.mixer()->params().set("di.delay", static_cast<float>(ms));
        return ok({{"delay", ms}});
    }

    // ---- Tempo
    if (command == "setTempo")
    {
        processor.setAppTempo(args.value("bpm", processor.appTempo()));
        return ok({{"tempo", processor.appTempo()}});
    }
    if (command == "tapTempo")
    {
        processor.tapTempo(juce::Time::getMillisecondCounterHiRes());
        return ok({{"tempo", processor.appTempo()}});
    }

    if (command.rfind("recorder", 0) == 0)
        return handleRecorder(command, args);
    if (command == "live" || command == "liveView" || command == "setFullScreen")
        return handleLive(command, args);

    // ---- Looper (F21)
    if (command == "looperEnable")
    {
        // The settings the user left it with; the buffers on first use.
        const auto saved = settings.all().value("looper", json::object());
        if (auto max = saved.find("maxSeconds");
            max != saved.end() && max->is_number() && !processor.looperEngine().hasStorage())
            processor.setLooperMaxSeconds(max->get<double>());
        processor.enableLooper();
        applyLooperSettings(saved);
        return ok({{"looper", looperJson()}});
    }
    if (command == "looper")
    {
        static const std::map<std::string, engine::Looper::Op> ops{
            {"press", engine::Looper::Op::Press},      {"stop", engine::Looper::Op::Stop},
            {"undo", engine::Looper::Op::Undo},        {"redo", engine::Looper::Op::Redo},
            {"clear", engine::Looper::Op::Clear},      {"clearAll", engine::Looper::Op::ClearAll},
            {"playAll", engine::Looper::Op::PlayAll},  {"stopAll", engine::Looper::Op::StopAll},
            {"playStop", engine::Looper::Op::PlayStop}};
        const auto op = ops.find(stringArg(args, "op"));
        if (op == ops.end())
            return fail("Unknown looper command");
        if (!processor.looperEngine().hasStorage())
            return fail("The looper isn't on");
        processor.looperEngine().post({op->second, static_cast<std::int8_t>(std::clamp(intArg(args, "track"), 0, 1))});
        return ok();
    }
    if (command == "setLooper")
    {
        if (auto max = args.find("maxSeconds"); max != args.end() && max->is_number())
            processor.setLooperMaxSeconds(max->get<double>());
        applyLooperSettings(args);
        auto saved = settings.all().value("looper", json::object());
        if (!saved.is_object())
            saved = json::object();
        for (const auto& [key, value] : args.items())
            saved[key] = value;
        settings.set("looper", saved);
        return ok({{"looper", looperJson()}});
    }
    // Export a loop or the mix as a WAV file.
    if (command == "exportLoop")
    {
        const auto which = args.value("which", std::string("mix"));
        const auto& looper = processor.looperEngine();
        auto audio = which == "mix" ? looper.renderMix() : looper.render(which == "2" ? 1 : 0);
        if (audio.getNumSamples() == 0)
            return fail("There's no loop to export (or one is still recording)");
        if (!fileChooser)
            return fail("No file dialog");
        const double rate = looper.status().sampleRate;
        const auto name = std::string(which == "mix" ? "Loop Mix" : "Loop Track " + which) + ".wav";
        fileChooser("Export loop", "*.wav;*.aif;*.aiff", name, [this, audio, rate](const std::string& path) {
            if (path.empty())
                return;
            std::string error;
            if (!writeAudioFile(juce::File(juce::String(path)), audio, rate, 24, error))
                pendingError = error;
        });
        return ok();
    }

    if (command == "selectAb")
    {
        processor.selectAb(intArg(args, "slot"));
        return ok();
    }

    if (command == "copyAb")
    {
        processor.copyAb();
        return ok();
    }

    return fail("Unknown command: " + command);
}

json UiController::presetList()
{
    json list = json::array();
    for (const auto& e : processor.presetLibrary().list())
    {
        auto j = presets::infoToJson(e.info);
        j["id"] = e.id;
        j["factory"] = e.factory;
        j["gear"] = e.gear;
        list.push_back(std::move(j));
    }
    return list;
}

json UiController::sessionJson() const
{
    const auto& p = processor.currentPreset();
    const auto& h = processor.history();
    return {{"preset",
             {{"id", p.id}, {"name", p.info.name}, {"modified", p.modified}, {"info", presets::infoToJson(p.info)}}},
            {"ab", processor.activeAbSlot()},
            {"undo", {{"can", h.canUndo()}, {"label", h.undoLabel()}}},
            {"redo", {{"can", h.canRedo()}, {"label", h.redoLabel()}}},
            {"error", pendingError},
            // What a translated import (.ngrr, .at5p) became: sent once, like an error.
            {"imported", pendingImport.toJson()}};
}

} // namespace openrig
