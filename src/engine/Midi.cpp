#include "engine/Midi.h"

#include "engine/Rig.h"

#include <cmath>

namespace openrig::engine {

using nlohmann::json;

namespace {
constexpr std::array<const char*, 6> targetNames{"param", "bypass", "global", "command", "slot", "pedal"};
constexpr std::array<const char*, static_cast<std::size_t>(MidiGlobal::Count)> globalIds{
    "global.inputTrim", "global.outputLevel", "global.tuner", "global.tunerMute"};
constexpr std::array<const char*, static_cast<std::size_t>(MidiCommand::Count)> commandIds{"preset.next",
                                                                                           "preset.prev",
                                                                                           "ab.toggle",
                                                                                           "tempo.tap",
                                                                                           "metronome.toggle",
                                                                                           "looper.track1",
                                                                                           "looper.track2",
                                                                                           "looper.stop1",
                                                                                           "looper.stop2",
                                                                                           "looper.undo1",
                                                                                           "looper.undo2",
                                                                                           "looper.playStop",
                                                                                           "looper.clearAll",
                                                                                           "recorder.playStop",
                                                                                           "recorder.record",
                                                                                           "recorder.stop",
                                                                                           "recorder.rewind",
                                                                                           "preset.browse",
                                                                                           "preset.browse.offset",
                                                                                           "preset.browse.sign"};

// The recorder's part.
bool recorderCommand(std::uint8_t code, recorder::Recorder::Command& out) noexcept
{
    using C = MidiCommand;
    using Op = recorder::Recorder::Op;
    switch (static_cast<C>(code))
    {
    case C::RecorderPlayStop:
        out = {Op::PlayStop, 0};
        return true;
    case C::RecorderRecord:
        out = {Op::Record, 0};
        return true;
    case C::RecorderStop:
        out = {Op::Stop, 0};
        return true;
    case C::RecorderRewind:
        out = {Op::Rewind, 0};
        return true;
    default:
        return false;
    }
}

// The looper's part of the commands.
bool looperCommand(std::uint8_t code, Looper::Command& out) noexcept
{
    using C = MidiCommand;
    using Op = Looper::Op;
    switch (static_cast<C>(code))
    {
    case C::LooperTrack1:
    case C::LooperTrack2:
        out = {Op::Press, static_cast<std::int8_t>(code == static_cast<std::uint8_t>(C::LooperTrack2))};
        return true;
    case C::LooperStop1:
    case C::LooperStop2:
        out = {Op::Stop, static_cast<std::int8_t>(code == static_cast<std::uint8_t>(C::LooperStop2))};
        return true;
    case C::LooperUndo1:
    case C::LooperUndo2:
        out = {Op::Undo, static_cast<std::int8_t>(code == static_cast<std::uint8_t>(C::LooperUndo2))};
        return true;
    case C::LooperPlayStop:
        out = {Op::PlayStop, 0};
        return true;
    case C::LooperClearAll:
        out = {Op::ClearAll, 0};
        return true;
    default:
        return false;
    }
}
constexpr int stompSlots = 12;
} // namespace

const char* midiTargetName(MidiTarget t) noexcept { return targetNames[static_cast<std::size_t>(t)]; }
const char* midiGlobalId(MidiGlobal g) noexcept { return globalIds[static_cast<std::size_t>(g)]; }
const char* midiCommandId(MidiCommand c) noexcept { return commandIds[static_cast<std::size_t>(c)]; }

int midiEncoderDirection(MidiCommand command, int value) noexcept
{
    value &= 127;
    switch (command)
    {
    case MidiCommand::PresetBrowse:
        return value == 0 || value == 64 ? 0 : (value < 64 ? 1 : -1);
    case MidiCommand::PresetBrowseOffset:
        return value == 64 ? 0 : (value > 64 ? 1 : -1);
    case MidiCommand::PresetBrowseSign:
        return (value & 63) == 0 ? 0 : (value < 64 ? 1 : -1);
    default:
        return 0;
    }
}

json toJson(const MidiBinding& b)
{
    json j{{"target", midiTargetName(b.target)},
           {"cc", b.cc},
           {"channel", b.channel},
           {"min", b.min},
           {"max", b.max},
           {"curve", b.curve},
           {"latch", b.latch}};
    if (b.target == MidiTarget::Param || b.target == MidiTarget::Bypass)
        j["node"] = b.node;
    if (!b.id.empty())
        j["id"] = b.id;
    if (b.target == MidiTarget::Slot)
        j["slot"] = b.slot;
    return j;
}

bool fromJson(const json& j, MidiBinding& out)
{
    if (!j.is_object())
        return false;
    MidiBinding b;
    const auto target = j.value("target", std::string("param"));
    bool known = false;
    for (std::size_t i = 0; i < targetNames.size(); ++i)
        if (target == targetNames[i])
        {
            b.target = static_cast<MidiTarget>(i);
            known = true;
        }
    if (!known)
        return false;
    const auto number = [&](const char* key, float fallback) {
        const auto it = j.find(key);
        return it != j.end() && it->is_number() ? it->get<float>() : fallback;
    };
    b.node = static_cast<int>(number("node", 0.0f));
    b.id = j.value("id", std::string());
    b.slot = std::clamp(static_cast<int>(number("slot", 0.0f)), 0, stompSlots);
    b.cc = std::clamp(static_cast<int>(number("cc", 0.0f)), 0, 127);
    b.channel = std::clamp(static_cast<int>(number("channel", 0.0f)), 0, 16);
    b.min = std::clamp(number("min", 0.0f), 0.0f, 100.0f);
    b.max = std::clamp(number("max", 100.0f), 0.0f, 100.0f);
    b.curve = std::clamp(number("curve", 5.0f), 0.0f, 10.0f);
    b.latch = j.value("latch", false);
    out = b;
    return true;
}

json toJson(const std::vector<MidiBinding>& list)
{
    auto a = json::array();
    for (const auto& b : list)
        a.push_back(toJson(b));
    return a;
}

std::vector<MidiBinding> bindingsFromJson(const json& j)
{
    std::vector<MidiBinding> out;
    if (j.is_array())
        for (const auto& item : j)
        {
            MidiBinding b;
            if (fromJson(item, b))
                out.push_back(std::move(b));
        }
    return out;
}

float mapCc(int value, const MidiBinding& b) noexcept
{
    const int lo = std::clamp(b.inMin, 0, 126), hi = std::clamp(b.inMax, lo + 1, 127);
    float x = static_cast<float>(std::clamp(value, lo, hi) - lo) / static_cast<float>(hi - lo);
    // Curve 5 is linear; 0 expands (x^4: slow at first), 10 compresses
    // (x^0.25: fast at first).
    const float exponent = std::exp2((5.0f - b.curve) * 0.4f);
    if (exponent != 1.0f)
        x = std::pow(x, exponent);
    return (b.min + (b.max - b.min) * x) * 0.01f;
}

json MidiSetup::toJson() const
{
    auto table = json::object();
    for (std::size_t i = 0; i < programs.size(); ++i)
        if (!programs[i].empty())
            table[std::to_string(i)] = programs[i];
    return {{"global", engine::toJson(global)},
            {"programs", table},
            {"programChannel", programChannel},
            {"live", live.toJson()}};
}

MidiSetup MidiSetup::fromJson(const json& j)
{
    MidiSetup s;
    if (!j.is_object())
        return s;
    s.global = bindingsFromJson(j.value("global", json::array()));
    if (auto t = j.find("programs"); t != j.end() && t->is_object())
        for (const auto& [key, value] : t->items())
        {
            const int n = std::atoi(key.c_str());
            if (n >= 0 && n < 128 && value.is_string())
                s.programs[static_cast<std::size_t>(n)] = value.get<std::string>();
        }
    s.programChannel = std::clamp(j.value("programChannel", 0), 0, 16);
    s.live = LiveProfile::fromJson(j.value("live", json::object()));
    return s;
}

// ---------------------------------------------------------------- router

MidiRouter::~MidiRouter()
{
    delete active;
    delete retiring;
}

std::shared_ptr<Block> MidiRouter::expressionBlock(const Rig& rig, const LiveProfile& live)
{
    if (live.expressionCc < 0 || live.expressionTarget == "off")
        return nullptr;
    for (const auto& b : rig.allBlocks())
    {
        const auto& type = b->typeId();
        if ((live.expressionTarget == "auto" && (type == "wah" || type == "volume")) || type == live.expressionTarget)
            return b;
    }
    return nullptr;
}

std::unique_ptr<MidiRouter::Map> MidiRouter::compile(const Rig& rig, const std::vector<MidiBinding>& global,
                                                     const std::vector<MidiBinding>& preset, const LiveProfile* live)
{
    auto map = std::make_unique<Map>();
    // The stomp slots, in signal order: the blocks of the stomp zones.
    std::vector<std::shared_ptr<Block>> stomps;
    for (const auto& z : rig.zoneSpecs())
        if (z.role == ZoneRole::Stomps)
            for (const auto& b : rig.zone(z.id))
                stomps.push_back(b);
    const auto firstOfType = [&](const char* type) -> std::shared_ptr<Block> {
        for (const auto& b : rig.allBlocks())
            if (b->typeId() == type)
                return b;
        return nullptr;
    };

    const auto add = [&](const MidiBinding& b) {
        Target t;
        t.binding = b;
        std::shared_ptr<Block> block;
        switch (b.target)
        {
        case MidiTarget::Param:
        case MidiTarget::Pedal:
        {
            block = b.target == MidiTarget::Param ? rig.find(b.node) : firstOfType(b.id == "wah" ? "wah" : "volume");
            if (block == nullptr)
                return;
            // Pedals drive the wah's position or the volume pedal's.
            const std::string id = b.target == MidiTarget::Param ? b.id : (b.id == "wah" ? "pedal" : "position");
            t.index = block->params().indexOf(id);
            if (t.index < 0)
                return;
            t.kind = Target::Kind::Param;
            t.params = &block->params();
            break;
        }
        case MidiTarget::Bypass:
        case MidiTarget::Slot:
            block = b.target == MidiTarget::Bypass ? rig.find(b.node)
                                                   : (b.slot >= 1 && b.slot <= static_cast<int>(stomps.size())
                                                          ? stomps[static_cast<std::size_t>(b.slot - 1)]
                                                          : nullptr);
            if (block == nullptr || block->nodeId == MixerBlock::fixedNodeId)
                return;
            t.kind = Target::Kind::Bypass;
            t.block = block.get();
            break;
        case MidiTarget::Global:
        case MidiTarget::Command:
        {
            t.kind = Target::Kind::Event;
            const bool isGlobal = b.target == MidiTarget::Global;
            t.eventType = isGlobal ? MidiEvent::Type::Global : MidiEvent::Type::Command;
            const std::size_t count = isGlobal ? globalIds.size() : commandIds.size();
            bool found = false;
            for (std::size_t i = 0; i < count; ++i)
                if (b.id == (isGlobal ? globalIds[i] : commandIds[i]))
                {
                    t.code = static_cast<std::uint8_t>(i);
                    found = true;
                }
            if (!found)
                return;
            Looper::Command unused;
            recorder::Recorder::Command unusedToo;
            if (!isGlobal && (looperCommand(t.code, unused) || recorderCommand(t.code, unusedToo) ||
                              t.code == static_cast<std::uint8_t>(MidiCommand::MetronomeToggle)))
                t.kind = Target::Kind::Looper;
            break;
        }
        }
        if (block != nullptr)
            map->keep.push_back(block);
        map->byCc[static_cast<std::size_t>(b.cc)].push_back(std::move(t));
    };
    // Live Mode's CCs are its own while it's open.
    std::array<bool, 128> taken{};
    if (live != nullptr)
    {
        for (int i = 0; i < liveSwitches; ++i)
        {
            const auto& sw = live->switches[static_cast<std::size_t>(i)];
            if (sw.kind != LiveProfile::Kind::Cc)
                continue;
            taken[static_cast<std::size_t>(sw.number)] = true;
            Target t;
            t.kind = Target::Kind::Event;
            t.eventType = MidiEvent::Type::LiveSwitch;
            t.code = static_cast<std::uint8_t>(i);
            t.binding.cc = sw.number;
            t.binding.channel = live->channel;
            map->byCc[static_cast<std::size_t>(sw.number)].push_back(std::move(t));
        }
        if (live->expressionCc >= 0)
        {
            const auto cc = static_cast<std::size_t>(live->expressionCc);
            // The raw value, for the screen and calibration.
            Target raw;
            raw.kind = Target::Kind::Event;
            raw.eventType = MidiEvent::Type::LiveExpression;
            raw.binding.cc = live->expressionCc;
            raw.binding.channel = live->channel;
            map->byCc[cc].push_back(raw);
            if (const auto block = expressionBlock(rig, *live))
            {
                const auto index = block->params().indexOf(block->typeId() == "wah" ? "pedal" : "position");
                if (index >= 0)
                {
                    taken[cc] = true;
                    Target t;
                    t.kind = Target::Kind::Param;
                    t.params = &block->params();
                    t.index = index;
                    t.binding.cc = live->expressionCc;
                    t.binding.channel = live->channel;
                    t.binding.inMin = live->expressionMin;
                    t.binding.inMax = live->expressionMax;
                    map->keep.push_back(block);
                    map->byCc[cc].push_back(std::move(t));
                }
            }
        }
    }
    for (const auto& b : global)
        if (!taken[static_cast<std::size_t>(b.cc)])
            add(b);
    for (const auto& b : preset)
        if (!taken[static_cast<std::size_t>(b.cc)])
            add(b);
    return map;
}

void MidiRouter::publish(std::unique_ptr<Map> map)
{
    // A map the audio thread never took can be freed here.
    delete pending.publish(map.release());
}

void MidiRouter::beginBlock() noexcept
{
    if (retiring != nullptr && retireBin.retire(retiring))
        retiring = nullptr;
    if (retiring != nullptr || !pending.hasPending())
        return;
    if (auto* next = pending.take())
    {
        if (!retireBin.retire(active))
            retiring = active;
        active = next;
    }
}

void MidiRouter::handle(const std::uint8_t* data, int size) noexcept
{
    if (size < 1)
        return;
    messages.fetch_add(1, std::memory_order_relaxed);
    const std::uint8_t status = data[0] & 0xF0;
    const int channel = (data[0] & 0x0F) + 1;
    if (status == 0xC0 && size >= 2)
    {
        MidiEvent e;
        e.type = MidiEvent::Type::ProgramChange;
        e.channel = static_cast<std::uint8_t>(channel);
        e.number = data[1] & 0x7F;
        events.push(e);
        return;
    }
    if (status != 0xB0 || size < 3)
        return;
    const int cc = data[1] & 0x7F, value = data[2] & 0x7F;
    if (learning.exchange(false, std::memory_order_relaxed))
    {
        MidiEvent e;
        e.type = MidiEvent::Type::Learned;
        e.channel = static_cast<std::uint8_t>(channel);
        e.number = static_cast<std::uint8_t>(cc);
        e.value = static_cast<std::uint8_t>(value);
        events.push(e);
        return;
    }
    if (active == nullptr)
        return;
    for (auto& t : active->byCc[static_cast<std::size_t>(cc)])
        apply(t, value, channel);
}

void MidiRouter::apply(Target& t, int value, int channel) noexcept
{
    const auto& b = t.binding;
    if (b.channel != 0 && b.channel != channel)
        return;
    // A latched footswitch acts on the press (value 64 and up) and ignores
    // the release, so a momentary switch flips once per press.
    if (b.latch && value < 64)
        return;
    const float lo = b.min * 0.01f, hi = b.max * 0.01f;
    switch (t.kind)
    {
    case Target::Kind::Param:
    {
        const auto& spec = t.params->spec(t.index);
        float n = mapCc(value, b);
        if (b.latch)
        {
            // Flip to whichever end the control is further from.
            const float now = spec.toNormalised(t.params->get(t.index));
            n = std::abs(now - hi) < std::abs(now - lo) ? lo : hi;
        }
        t.params->set(t.index, spec.fromNormalised(n));
        break;
    }
    case Target::Kind::Bypass:
        if (b.latch)
            t.block->setBypassed(!t.block->isBypassed());
        else
            t.block->setBypassed(mapCc(value, b) < 0.5f);
        break;
    case Target::Kind::Event:
    {
        MidiEvent e;
        e.type = t.eventType;
        e.code = t.code;
        e.channel = static_cast<std::uint8_t>(channel);
        e.number = static_cast<std::uint8_t>(b.cc);
        e.value = static_cast<std::uint8_t>(value);
        e.latch = b.latch;
        e.normalised = mapCc(value, b);
        e.time = juce::Time::getMillisecondCounterHiRes();
        events.push(e);
        break;
    }
    case Target::Kind::Looper:
    {
        if (value < 64)
            break; // buttons act on the press
        Looper::Command c;
        recorder::Recorder::Command rc;
        if (looperCommand(t.code, c))
            looper.apply(c);
        else if (recorderCommand(t.code, rc))
            recorderEngine.apply(rc);
        else // the metronome switch
            looper.settings().metronome.store(!looper.settings().metronome.load(std::memory_order_relaxed),
                                              std::memory_order_relaxed);
        break;
    }
    }
}

} // namespace openrig::engine
