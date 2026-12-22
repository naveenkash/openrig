#include "gear/cabs/BuiltInCab.h"

#include "dsp/RoomSynth.h"

#include <nlohmann/json.hpp>

#include <mutex>

namespace openrig::gear {

const std::vector<CabInfo>& builtInCabs()
{
    auto design = [](int cones, double inches, bool open, double res, double q, double dipHz, double dipDb,
                     double presHz, double presDb, double breakup, double ripple, double top, unsigned seed) {
        dsp::CabDesign d;
        d.cones = cones;
        d.coneInches = inches;
        d.openBack = open;
        d.resonanceHz = res;
        d.resonanceQ = q;
        d.midDipHz = dipHz;
        d.midDipDb = dipDb;
        d.presenceHz = presHz;
        d.presenceDb = presDb;
        d.breakupHz = breakup;
        d.rippleDb = ripple;
        d.topHz = top;
        d.seed = seed;
        return d;
    };
    static const std::vector<CabInfo> cabs{
        {"cab.open112", "Open 1x12", "1x12", "Open-back combo cab: airy and loose, with a wide sound.",
         design(1, 12, true, 95, 1.1, 450, -1.5, 2600, 4.5, 1800, 3.0, 5600, 11)},
        {"cab.studio212", "Studio 2x12", "2x12", "Closed 2x12: balanced and focused, a studio favourite.",
         design(2, 12, false, 90, 1.4, 500, -2.0, 2300, 4.0, 2000, 2.5, 5200, 23)},
        {"cab.vintage412", "Vintage 4x12", "4x12", "Classic closed 4x12 with a warm, mid-forward voice.",
         design(4, 12, false, 85, 1.6, 550, -2.5, 2000, 5.0, 1600, 3.5, 4600, 37)},
        {"cab.modern412", "Modern 4x12", "4x12", "Tight low end and a scooped, cutting top for high gain.",
         design(4, 12, false, 80, 1.9, 650, -4.0, 3200, 4.5, 2500, 3.0, 6200, 41)},
        {"cab.bass410", "Bass 4x10", "Bass", "Punchy bass cab with clear mids.",
         design(4, 10, false, 65, 1.3, 700, -2.0, 2200, 2.0, 2500, 2.0, 4500, 53)},
        {"cab.bass115", "Bass 1x15", "Bass", "Deep, round single 15-inch bass cab.",
         design(1, 15, false, 50, 1.2, 400, -1.0, 1500, 2.0, 1200, 2.5, 2800, 61)},
    };
    return cabs;
}

namespace {

// Per mic: model, cone, x, y, distance, 45 degrees, level, pan, mute, invert, solo.
constexpr int micParamCount = 11;
enum MicParam { Model, Cone, X, Y, Distance, Angle, Level, Pan, Mute, Invert, Solo };

std::vector<engine::ParamSpec> cabRoomParams(const dsp::CabDesign& cab)
{
    std::vector<engine::ParamSpec> p;
    std::vector<std::string> cones;
    for (int i = 0; i < cab.cones; ++i)
        cones.push_back("Cone " + std::to_string(i + 1));
    for (int m = 1; m <= 2; ++m)
    {
        const std::string id = "mic" + std::to_string(m) + ".", name = "Mic " + std::to_string(m) + " ";
        const bool first = m == 1;
        p.push_back(engine::choice(id + "model", name + "Model", dsp::micNames(), first ? 0 : 2));
        p.push_back(engine::choice(id + "cone", name + "Cone", cones, 0));
        p.push_back(engine::continuous(id + "x", name + "Offset", -10.0f, 10.0f, first ? 3.0f : -4.0f));
        p.push_back(engine::continuous(id + "y", name + "Height", -10.0f, 10.0f, 0.0f));
        for (auto it = p.end() - 3; it != p.end(); ++it)
        {
            it->editGroup = id + "position";
            it->editGroupName = name + "Position";
        }
        p.push_back(engine::continuous(id + "distance", name + "Distance", 0.0f, 10.0f, first ? 1.0f : 2.5f));
        p.push_back(engine::toggle(id + "angle", name + "45 Degrees", false));
        p.push_back(engine::continuous(id + "level", name + "Level", -60.0f, 12.0f, 0.0f, "dB", -12.0f));
        p.push_back(engine::continuous(id + "pan", name + "Pan", -100.0f, 100.0f, 0.0f, "%"));
        p.push_back(engine::toggle(id + "mute", name + "Mute", !first));
        p.push_back(engine::toggle(id + "invert", name + "Invert", false));
        p.push_back(engine::toggle(id + "solo", name + "Solo", false));
    }
    std::vector<std::string> speakerNames;
    for (const auto& sp : dsp::speakers())
        speakerNames.push_back(sp.name);
    for (int i = 0; i < cab.cones; ++i)
        p.push_back(
            engine::choice("speaker" + std::to_string(i + 1), "Speaker " + std::to_string(i + 1), speakerNames, 0));
    std::vector<std::string> roomNames;
    for (const auto& r : dsp::rooms())
        roomNames.push_back(r.name);
    p.push_back(engine::choice("room.type", "Room", roomNames, 1));
    p.push_back(engine::continuous("room.level", "Room Level", -60.0f, 12.0f, -12.0f, "dB", -12.0f));
    p.push_back(engine::continuous("room.width", "Room Width", 0.0f, 200.0f, 100.0f, "%"));
    p.push_back(engine::continuous("room.predelay", "Room Pre-delay", 0.0f, 50.0f, 0.0f, "ms"));
    p.push_back(engine::toggle("room.mute", "Room Mute", true));
    p.push_back(engine::toggle("room.solo", "Room Solo", false));
    return p;
}

constexpr double synthRate = 48000.0;
constexpr float offDb = -59.9f; // a level at the bottom of its range is off

} // namespace

CabRoomParts buildCabRoomParts(const CabRoomSetup& setup, RoomCache& cache)
{
    CabRoomParts parts;
    const bool anySolo = setup.roomSoloed || setup.mics[0].soloed || setup.mics[1].soloed;
    const bool roomOn = !setup.roomMuted && setup.roomLevelDb > offDb && (!anySolo || setup.roomSoloed);
    juce::AudioBuffer<float> room;
    if (roomOn)
    {
        std::lock_guard lock(cache.mutex);
        if (cache.room != setup.room || cache.speakers != setup.speakers)
        {
            // What the overheads hear: the room, excited by the whole cab
            // as heard from a metre or so away.
            dsp::MicPlacement far;
            far.mic = dsp::Mic::Condenser;
            far.x = far.y = 0.0;
            far.distance = 1.0;
            auto cabFar = dsp::synthesiseMic(setup.cab, setup.speakers, far, synthRate);
            auto ir = dsp::convolve(dsp::synthesiseRoom(setup.room, synthRate), cabFar);
            const double power = IrCabBlock::bandPower(ir, synthRate);
            if (power > 1.0e-12)
                ir.applyGain(static_cast<float>(1.0 / std::sqrt(power)));
            cache.ir = std::move(ir);
            cache.room = setup.room;
            cache.speakers = setup.speakers;
        }
        room.makeCopyOf(cache.ir);
    }

    const int micLength = static_cast<int>(std::lround(0.09 * synthRate));
    const int predelay = static_cast<int>(std::lround(setup.roomPredelayMs * 0.001 * synthRate));
    parts.length = std::max(micLength, roomOn ? room.getNumSamples() + predelay : 0);

    for (std::size_t m = 0; m < 2; ++m)
    {
        const auto& mic = setup.mics[m];
        if (mic.muted || mic.levelDb <= offDb || (anySolo && !mic.soloed))
            continue;
        auto ir = dsp::synthesiseMic(setup.cab, setup.speakers, mic.placement, synthRate);
        const double power = IrCabBlock::bandPower(ir, synthRate);
        if (power < 1.0e-12)
            continue;
        const float gain =
            static_cast<float>(std::pow(10.0, mic.levelDb / 20.0) / std::sqrt(power)) * (mic.inverted ? -1.0f : 1.0f);
        auto& part = parts.mics[m];
        // Balance pan, as in the mixer: the centre is unity on both sides.
        part.left = gain * std::min(1.0f, 1.0f - mic.pan);
        part.right = gain * std::min(1.0f, 1.0f + mic.pan);
        part.ir = std::move(ir);
        part.on = true;
    }

    if (roomOn)
    {
        parts.room.setSize(2, room.getNumSamples() + predelay);
        parts.room.clear();
        const float gain = std::pow(10.0f, setup.roomLevelDb / 20.0f);
        const float* l = room.getReadPointer(0);
        const float* r = room.getReadPointer(1);
        float* outL = parts.room.getWritePointer(0);
        float* outR = parts.room.getWritePointer(1);
        for (int i = 0; i < room.getNumSamples(); ++i)
        {
            // Width on the mid/side of the pair: 0 = mono, 1 = as recorded, 2 = wide.
            const float mid = 0.5f * (l[i] + r[i]), side = 0.5f * (l[i] - r[i]) * setup.roomWidth;
            outL[i + predelay] = gain * (mid + side);
            outR[i + predelay] = gain * (mid - side);
        }
    }
    return parts;
}

juce::AudioBuffer<float> CabRoomParts::mix() const
{
    juce::AudioBuffer<float> out(2, length);
    out.clear();
    for (const auto& mic : mics)
    {
        if (!mic.on)
            continue;
        out.addFrom(0, 0, mic.ir, 0, 0, mic.ir.getNumSamples(), mic.left);
        out.addFrom(1, 0, mic.ir, 0, 0, mic.ir.getNumSamples(), mic.right);
    }
    for (int ch = 0; ch < 2 && room.getNumSamples() > 0; ++ch)
        out.addFrom(ch, 0, room, ch, 0, room.getNumSamples());
    return out;
}

juce::AudioBuffer<float> buildCabRoom(const CabRoomSetup& setup, RoomCache& cache)
{
    return buildCabRoomParts(setup, cache).mix();
}

// One convolution per channel of the cab room, fed the cab's input, so each
// channel's meter is a measurement of that channel. They aren't heard.
struct BuiltInCabBlock::Taps
{
    explicit Taps(juce::dsp::ConvolutionMessageQueue& queue)
        : convolvers{{juce::dsp::Convolution(juce::dsp::Convolution::NonUniform{256}, queue),
                      juce::dsp::Convolution(juce::dsp::Convolution::NonUniform{256}, queue),
                      juce::dsp::Convolution(juce::dsp::Convolution::NonUniform{256}, queue),
                      juce::dsp::Convolution(juce::dsp::Convolution::NonUniform{256}, queue)}}
    {}

    std::array<juce::dsp::Convolution, 4> convolvers; // mic 1, mic 2, room left, room right
    std::array<std::atomic<bool>, 3> on{};            // mic 1, mic 2, room
    std::array<std::atomic<float>, 2> micLeft{}, micRight{};
    std::atomic<int> count{0}; // channels on
    std::atomic<int> only{-1}; // the channel, when exactly one is on

    std::mutex mutex;
    CabRoomParts parts;
    // What each convolver was last given; unused ones have no stamp.
    std::array<IrCabBlock::Stamp, 4> stamps;
    std::array<bool, 4> loaded{};

    // Loader thread, with the mutex held. The channels get the stretch
    // (Size) the cab's own IR gets, by the same gain, so they still sum to it.
    void install(float sizePercent)
    {
        const double factor = sizePercent / 100.0;
        const int channels = parts.channelsOn();
        // Only worked out when it is used: this runs on every step of a mic drag.
        const bool stretched = channels > 1 && std::abs(factor - 1.0) >= 1.0e-3;
        const auto gain =
            stretched ? static_cast<float>(IrCabBlock::stretchGain(parts.mix(), factor, synthRate)) : 1.0f;
        loaded.fill(false);
        const auto load = [&](std::size_t tap, const juce::AudioBuffer<float>& ir, int channel) {
            auto& c = convolvers[tap];
            juce::AudioBuffer<float> one(1, ir.getNumSamples());
            one.copyFrom(0, 0, ir, channel, 0, ir.getNumSamples());
            auto shaped = IrCabBlock::stretchShape(one, factor);
            shaped.applyGain(gain);
            shaped = stamps[tap].apply(shaped, synthRate);
            loaded[tap] = true;
            c.loadImpulseResponse(std::move(shaped), synthRate, juce::dsp::Convolution::Stereo::no,
                                  juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
        };
        int single = -1;
        for (std::size_t m = 0; m < 2; ++m)
        {
            const auto& mic = parts.mics[m];
            if (mic.on && channels > 1)
                load(m, mic.ir, 0);
            micLeft[m] = mic.left;
            micRight[m] = mic.right;
            on[m] = mic.on;
            if (mic.on)
                single = static_cast<int>(m);
        }
        const bool roomOn = parts.room.getNumSamples() > 0;
        if (roomOn && channels > 1)
        {
            load(2, parts.room, 0);
            load(3, parts.room, 1);
        }
        on[2] = roomOn;
        if (roomOn)
            single = 2;
        only = channels == 1 ? single : -1;
        count = channels;
    }
};

BuiltInCabBlock::BuiltInCabBlock(engine::Services services, std::string gearType, dsp::CabDesign design)
    : IrCabBlock(services, std::move(gearType), cabRoomParams(design)), cab(design),
      roomCache(std::make_shared<RoomCache>())
{
    firstParam = params().indexOf("mic1.model");
    if (services.convolutionQueue != nullptr)
        taps = std::make_shared<Taps>(*services.convolutionQueue);
}

BuiltInCabBlock::~BuiltInCabBlock() = default;

CabRoomSetup BuiltInCabBlock::setup() const
{
    const auto& p = params();
    CabRoomSetup s;
    s.cab = cab;
    for (int m = 0; m < 2; ++m)
    {
        const int base = firstParam + m * micParamCount;
        auto& mic = s.mics[static_cast<std::size_t>(m)];
        mic.placement.mic = static_cast<dsp::Mic>(p.getInt(base + Model));
        mic.placement.cone = p.getInt(base + Cone);
        mic.placement.x = p.get(base + X) / 10.0;
        mic.placement.y = p.get(base + Y) / 10.0;
        mic.placement.distance = p.get(base + Distance) / 10.0;
        mic.placement.angled = p.getBool(base + Angle);
        mic.levelDb = p.get(base + Level);
        mic.pan = p.get(base + Pan) / 100.0f;
        mic.muted = p.getBool(base + Mute);
        mic.inverted = p.getBool(base + Invert);
        mic.soloed = p.getBool(base + Solo);
    }
    const int speakers = firstParam + 2 * micParamCount;
    for (int i = 0; i < cab.cones; ++i)
        s.speakers.push_back(p.getInt(speakers + i));
    const int room = speakers + cab.cones;
    s.room = p.getInt(room);
    s.roomLevelDb = p.get(room + 1);
    s.roomWidth = p.get(room + 2) / 100.0f;
    s.roomPredelayMs = p.get(room + 3);
    s.roomMuted = p.getBool(room + 4);
    s.roomSoloed = p.getBool(room + 5);
    return s;
}

void BuiltInCabBlock::prepare(const engine::PrepareSpec& spec)
{
    tapInput.assign(static_cast<std::size_t>(spec.maxBlockSize), 0.0f);
    tapWork.assign(static_cast<std::size_t>(spec.maxBlockSize), 0.0f);
    tapWarmUpSamples = static_cast<int>(0.1 * spec.sampleRate);
    meterRate = spec.sampleRate;
    tapsRunning = false;
    if (taps)
    {
        const juce::dsp::ProcessSpec ps{spec.sampleRate, static_cast<juce::uint32>(spec.maxBlockSize), 1};
        for (auto& c : taps->convolvers)
            c.prepare(ps);
    }
    IrCabBlock::prepare(spec);
    regenerateIfChanged();
}

void BuiltInCabBlock::reset() noexcept
{
    IrCabBlock::reset();
    if (taps)
        for (auto& c : taps->convolvers)
            c.reset();
    for (auto& t : tapTone)
        t.reset();
}

double BuiltInCabBlock::tailSeconds() const noexcept { return maxTailSeconds; }

void BuiltInCabBlock::raise(std::size_t channel, float peak) noexcept
{
    auto& held = channelPeak[channel];
    float old = held.load(std::memory_order_relaxed);
    while (peak > old && !held.compare_exchange_weak(old, peak, std::memory_order_relaxed))
    {
    }
}

void BuiltInCabBlock::process(float* const* io, int numChannels, int numSamples) noexcept
{
    const int channelsOn = taps ? taps->count.load(std::memory_order_relaxed) : 0;
    const int watch = watchSamples.load(std::memory_order_relaxed);
    if (watch > 0)
        watchSamples.store(std::max(0, watch - numSamples), std::memory_order_relaxed);
    const bool measure = watch > 0 && channelsOn > 1 && numSamples <= static_cast<int>(tapInput.size());
    if (measure)
        juce::FloatVectorOperations::copy(tapInput.data(), io[0], numSamples);

    IrCabBlock::process(io, numChannels, numSamples);

    const auto peakOf = [numSamples](const float* d) {
        const auto range = juce::FloatVectorOperations::findMinAndMax(d, numSamples);
        return std::max(-range.getStart(), range.getEnd());
    };
    // What the cab's output has on top of the convolution; zero while it's off.
    const float gain = outputGain();
    if (!measure)
    {
        tapsRunning = false;
        // One channel on: it is the cab's output.
        const int only = taps ? taps->only.load(std::memory_order_relaxed) : -1;
        if (only >= 0 && gain > 0.0f)
        {
            float peak = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
                peak = std::max(peak, peakOf(io[ch]));
            raise(static_cast<std::size_t>(only), peak);
        }
        return;
    }

    if (!tapsRunning)
    {
        // Back after a rest: what they last heard is long gone, and a
        // response that changed meanwhile takes 50 ms to fade in. Nothing
        // is reported until it has.
        tapsRunning = true;
        tapWarmUp = tapWarmUpSamples;
        for (auto& c : taps->convolvers)
            c.reset();
        for (auto& t : tapTone)
            t.reset();
    }
    const bool stereo = numChannels > 1;
    const auto run = [&](std::size_t tap) {
        juce::FloatVectorOperations::copy(tapWork.data(), tapInput.data(), numSamples);
        float* chans[] = {tapWork.data()};
        juce::dsp::AudioBlock<float> block(chans, 1, static_cast<std::size_t>(numSamples));
        taps->convolvers[tap].process(juce::dsp::ProcessContextReplacing<float>(block));
        applyTone(tapTone[tap], tapWork.data(), numSamples);
        return peakOf(tapWork.data()) * gain;
    };
    const bool report = tapWarmUp <= 0;
    tapWarmUp = std::max(0, tapWarmUp - numSamples);
    for (std::size_t m = 0; m < 2; ++m)
    {
        if (!taps->on[m].load(std::memory_order_relaxed))
            continue;
        const float left = std::abs(taps->micLeft[m].load(std::memory_order_relaxed));
        const float right = std::abs(taps->micRight[m].load(std::memory_order_relaxed));
        const float peak = run(m) * (stereo ? std::max(left, right) : left);
        if (report)
            raise(m, peak);
    }
    if (taps->on[2].load(std::memory_order_relaxed))
    {
        float peak = run(2);
        if (stereo)
            peak = std::max(peak, run(3));
        if (report)
            raise(2, peak);
    }
}

std::array<float, 3> BuiltInCabBlock::takeChannelPeaks() noexcept
{
    watchSamples.store(96000, std::memory_order_relaxed); // half a second at the highest rate
    std::array<float, 3> peaks{};
    for (std::size_t i = 0; i < 3; ++i)
        peaks[i] = channelPeak[i].exchange(0.0f, std::memory_order_relaxed);
    return peaks;
}

bool BuiltInCabBlock::isSettled() const noexcept
{
    // Not while a change to a mic or the room still waits to be built (a
    // drag is rebuilt at most 25 times a second).
    if (canLoad() && !built.empty())
    {
        const auto& p = params();
        for (int i = firstParam; i < p.size(); ++i)
            if (p.get(i) != built[static_cast<std::size_t>(i - firstParam)])
                return false;
    }
    return IrCabBlock::isSettled();
}

bool BuiltInCabBlock::metersSettled() const noexcept
{
    if (!isSettled() || !taps)
        return false;
    std::lock_guard lock(taps->mutex);
    for (std::size_t i = 0; i < taps->convolvers.size(); ++i)
        if (taps->loaded[i] && !taps->stamps[i].runs(taps->convolvers[i], meterRate))
            return false;
    return true;
}

void BuiltInCabBlock::serviceMessageThread()
{
    IrCabBlock::serviceMessageThread();
    regenerateIfChanged();
    // The cab's IR is re-stretched when Size moves; so are the channels'.
    const float size = sizePercent();
    if (taps && std::abs(size - tapSize) > 0.05f)
    {
        tapSize = size;
        postToLoader([t = taps, size] {
            std::lock_guard lock(t->mutex);
            if (t->parts.length > 0)
                t->install(size);
        });
    }
}

void BuiltInCabBlock::regenerateIfChanged()
{
    if (!canLoad())
        return; // a throwaway instance (gear catalog) has no loader
    const auto& p = params();
    std::vector<float> now;
    for (int i = firstParam; i < p.size(); ++i)
        now.push_back(p.get(i));
    if (now == built)
        return;
    // While a mic moves, rebuild at most 25 times a second; each rebuild
    // crossfades, so the sweep stays smooth.
    const double ms = juce::Time::getMillisecondCounterHiRes();
    if (!built.empty() && ms - lastBuildMs < 40.0)
        return;
    lastBuildMs = ms;
    built = std::move(now);
    const float size = tapSize = sizePercent();
    loadGenerated(
        [setup = setup(), cache = roomCache, t = taps, size] {
            auto parts = buildCabRoomParts(setup, *cache);
            auto ir = parts.mix();
            std::lock_guard lock(t->mutex);
            t->parts = std::move(parts);
            t->install(size);
            return ir;
        },
        synthRate);
}

void BuiltInCabBlock::migrateParams(nlohmann::json& params) const
{
    // v0.5 cabs had one mic: "mic", "position" (centre to edge) and "distance".
    for (const auto& [from, to] :
         {std::pair{"mic", "mic1.model"}, {"position", "mic1.x"}, {"distance", "mic1.distance"}})
        if (auto it = params.find(from); it != params.end())
        {
            if (!params.contains(to))
                params[to] = *it;
            params.erase(it);
        }
}

void BuiltInCabBlock::describe(nlohmann::json& j) const
{
    IrCabBlock::describe(j);
    j["builtIn"] = true;
    j["cones"] = cab.cones;
    j["coneInches"] = cab.coneInches;
    j["openBack"] = cab.openBack;
    // The baffle, for the cab room view: cone centres and radius in inches.
    auto& centres = j["coneCentres"] = nlohmann::json::array();
    for (const auto& c : dsp::coneCentres(cab))
        centres.push_back({c.x, c.y});
    j["coneRadius"] = dsp::coneRadiusInches(cab);
    auto& speakers = j["speakers"] = nlohmann::json::array();
    for (const auto& sp : dsp::speakers())
        speakers.push_back({{"name", sp.name}, {"description", sp.description}});
    auto& rooms = j["rooms"] = nlohmann::json::array();
    for (const auto& r : dsp::rooms())
        rooms.push_back({{"name", r.name}, {"description", r.description}});
}

} // namespace openrig::gear
