#pragma once

// MIDI control (F24): CC bindings to parameters, bypasses, global controls
// and commands, and program change to presets. The reference app responds to CC
// and Program Change only, and so does OpenRig.

#include "engine/Block.h"
#include "engine/Live.h"
#include "engine/LockFree.h"
#include "engine/Looper.h"
#include "engine/RetireBin.h"

#include <nlohmann/json.hpp>

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace openrig::engine {

class Rig;

// What a binding drives.
enum class MidiTarget {
    Param,   // a block's parameter: node + id
    Bypass,  // a block's on/off: node
    Global,  // an app-wide control: id is a global parameter id ("global.outputLevel")
    Command, // id: "preset.next", "preset.prev", "ab.toggle"
    Slot,    // the on/off of stomp slot `slot` (1-12), whatever sits there
    Pedal    // id: "wah" or "volume", the first such pedal in the rig
};

const char* midiTargetName(MidiTarget t) noexcept;

struct MidiBinding
{
    MidiTarget target = MidiTarget::Param;
    int node = 0;
    std::string id;
    int slot = 0;
    int cc = 0;      // 0-127
    int channel = 0; // 0 = any, else 1-16
    // The range the controller sweeps, as percentages of the target's
    // range; min above max reverses the control.
    float min = 0.0f, max = 100.0f;
    float curve = 5.0f; // 0-10: 5 is linear, below expands, above compresses
    bool latch = false; // footswitch: each press flips between min and max
    // The CC values the controller actually sends, end to end (an
    // expression pedal's calibration). Not saved: set by Live Mode.
    int inMin = 0, inMax = 127;

    bool operator==(const MidiBinding&) const = default;

    bool sameTarget(const MidiBinding& o) const noexcept
    {
        return target == o.target && node == o.node && id == o.id && slot == o.slot;
    }
};

nlohmann::json toJson(const MidiBinding& b);
bool fromJson(const nlohmann::json& j, MidiBinding& out);
nlohmann::json toJson(const std::vector<MidiBinding>& list);
std::vector<MidiBinding> bindingsFromJson(const nlohmann::json& j);

// A CC value (0-127) through a binding's curve and range: 0..1 of the target.
float mapCc(int value, const MidiBinding& b) noexcept;

// The global part of the MIDI setup, shared by every preset: bindings, the
// program-change table (program number to preset id) and its channel.
struct MidiSetup
{
    std::vector<MidiBinding> global;
    std::array<std::string, 128> programs{};
    int programChannel = 0; // 0 = any
    LiveProfile live;       // the footswitch controller for Live Mode

    nlohmann::json toJson() const;
    static MidiSetup fromJson(const nlohmann::json& j);
};

// What the audio thread hands to the message thread.
struct MidiEvent
{
    enum class Type : std::uint8_t {
        Learned,       // a CC arrived while learning: number, channel
        ProgramChange, // number, channel
        Global,        // code = global control, normalised value
        Command,       // code = command, value
        LiveSwitch,    // code = Live Mode switch 0-3, value
        LiveExpression // value: the expression pedal's raw CC
    };
    Type type = Type::Learned;
    std::uint8_t channel = 0; // 1-16
    std::uint8_t number = 0;  // CC or program number
    std::uint8_t value = 0;   // the CC value
    std::uint8_t code = 0;
    bool latch = false;
    float normalised = 0.0f;
    double time = 0.0; // when it arrived, ms (Time::getMillisecondCounterHiRes)
};

// The global controls and commands, as event codes.
enum class MidiGlobal : std::uint8_t { InputTrim, OutputLevel, Tuner, TunerMute, Count };
const char* midiGlobalId(MidiGlobal g) noexcept;
enum class MidiCommand : std::uint8_t {
    PresetNext,
    PresetPrev,
    AbToggle,
    TapTempo,
    MetronomeToggle,
    // Looper buttons: these act on the audio thread, timed to the block.
    LooperTrack1,
    LooperTrack2,
    LooperStop1,
    LooperStop2,
    LooperUndo1,
    LooperUndo2,
    LooperPlayStop,
    LooperClearAll,
    // The recorder's transport, also on the audio thread.
    RecorderPlayStop,
    RecorderRecord,
    RecorderStop,
    RecorderRewind,
    // Preset browsing from an endless encoder, one per way encoders send
    // their turns: two's complement (1 = right, 127 = left), binary
    // offset (65 = right, 63 = left) and sign bit (1 = right, 65 = left).
    PresetBrowse,
    PresetBrowseOffset,
    PresetBrowseSign,
    Count
};
// Which way a relative-encoder command's CC value turns: +1, -1 or 0.
int midiEncoderDirection(MidiCommand command, int value) noexcept;
const char* midiCommandId(MidiCommand c) noexcept;

// The transport the recorder commands drive; the recorder implements it.
class TransportControl
{
public:
    enum class Op : std::uint8_t { PlayStop, Record, Stop, Rewind };
    // Audio thread.
    virtual void control(Op op) noexcept = 0;

protected:
    ~TransportControl() = default;
};

// Applies CC to bindings on the audio thread, so an expression pedal moves
// its parameter with no extra latency. The message thread compiles the
// bindings against the rig and publishes them; the audio thread swaps them
// in at the next block and retires the old set.
class MidiRouter
{
public:
    struct Target
    {
        enum class Kind : std::uint8_t { Param, Bypass, Event, Looper };
        Kind kind = Kind::Param;
        ParamSet* params = nullptr;
        int index = -1;
        Block* block = nullptr;
        MidiEvent::Type eventType = MidiEvent::Type::Global;
        std::uint8_t code = 0;
        MidiBinding binding;
    };
    struct Map
    {
        std::array<std::vector<Target>, 128> byCc;
        std::vector<std::shared_ptr<Block>> keep; // the targets stay alive while the map is in use
    };

    MidiRouter(RetireBin& bin, Looper& looperToDrive, TransportControl& recorderToDrive)
        : retireBin(bin), looper(looperToDrive), recorderTransport(recorderToDrive)
    {}
    ~MidiRouter();

    // Message thread: builds the map for these bindings and this rig. With
    // a Live profile (Live Mode open), its switches and expression pedal
    // take over their CCs.
    static std::unique_ptr<Map> compile(const Rig& rig, const std::vector<MidiBinding>& global,
                                        const std::vector<MidiBinding>& preset, const LiveProfile* live = nullptr);
    // The block the Live expression pedal drives, if any.
    static std::shared_ptr<Block> expressionBlock(const Rig& rig, const LiveProfile& live);
    void publish(std::unique_ptr<Map> map);

    // Message thread: the next CC is learned instead of applied.
    void armLearn(bool on) noexcept { learning.store(on, std::memory_order_relaxed); }
    bool isLearning() const noexcept { return learning.load(std::memory_order_relaxed); }

    // Audio thread: once per block, before handle().
    void beginBlock() noexcept;
    // Audio thread: one short MIDI message.
    void handle(const std::uint8_t* data, int size) noexcept;

    // Message thread.
    bool popEvent(MidiEvent& e) noexcept { return events.pop(e); }
    std::uint32_t activity() const noexcept { return messages.load(std::memory_order_relaxed); }

private:
    void apply(Target& t, int value, int channel) noexcept;

    RetireBin& retireBin;
    Looper& looper;
    TransportControl& recorderTransport;
    Mailbox<Map> pending;
    Map* active = nullptr;
    Map* retiring = nullptr; // couldn't be retired yet (bin full)
    std::atomic<bool> learning{false};
    std::atomic<std::uint32_t> messages{0};
    SpscQueue<MidiEvent, 256> events;
};

} // namespace openrig::engine
