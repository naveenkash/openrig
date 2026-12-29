#include "bench/BenchRigs.h"

#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/racks/Racks.h"
#include "plugin/PluginProcessor.h"

#include <cmath>
#include <thread>

namespace openrig::bench {

namespace {
juce::File exampleModel(const char* name)
{
    return juce::File(OPENRIG_SOURCE_DIR)
        .getChildFile("external/NeuralAmpModelerCore/example_models")
        .getChildFile(name);
}

// A 200 ms synthetic cabinet IR: a decaying band-limited burst.
juce::AudioBuffer<float> benchIr()
{
    juce::AudioBuffer<float> ir(1, 9600);
    for (int i = 0; i < ir.getNumSamples(); ++i)
        ir.setSample(0, i, std::exp(-static_cast<float>(i) / 400.0f) * std::sin(static_cast<float>(i) * 0.37f));
    return ir;
}

void waitForRig(juce::AudioProcessor& p)
{
    auto& proc = static_cast<OpenRigProcessor&>(p);
    juce::AudioBuffer<float> silence(2, 128);
    juce::MidiBuffer midi;
    for (int i = 0; i < 400; ++i)
    {
        proc.core().session().waitForLoads();
        silence.clear();
        proc.processBlock(silence, midi);
        proc.core().service();
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}
// One of each of these in a three-way split, all switched on.
Rig oneOfEach(const std::string& what, const std::vector<const char*>& types)
{
    return {"one of each: " + std::to_string(types.size()) + " " + what, 25.0,
            [types] {
                auto p = std::make_unique<OpenRigProcessor>();
                p->core().session().setChainType(engine::ChainType::Split3);
                auto& rig = p->core().session().rig();
                std::size_t next = 0;
                for (const char* zone : {"master", "b0.post", "b1.post", "b2.post", "b0.loop", "b1.loop", "b2.loop",
                                         "pre", "split", "di", "b0.pre", "b1.pre", "b2.pre"})
                    while (next < types.size() && rig.insert(zone, -1, p->core().session().createBlock(types[next])))
                        ++next;
                // The name says all of them: say so if that stops being true.
                if (next < types.size())
                    std::fprintf(stderr, "bench: only %zu of %zu placed\n", next, types.size());
                p->core().session().rigChanged();
                return p;
            },
            [](juce::AudioProcessor&) {}, waitForRig};
}

} // namespace

std::vector<Rig> rigs()
{
    std::vector<Rig> list;
    list.push_back({"pass-through", 15.0, [] {
                        auto p = std::make_unique<OpenRigProcessor>();
                        p->core().session().setChain({});
                        return p;
                    }});
    list.push_back({"NAM standard + 200 ms cab", 15.0,
                    [] {
                        auto p = std::make_unique<OpenRigProcessor>();
                        p->core().session().setChain(
                            {p->core().session().createBlock("nam"), p->core().session().createBlock("ircab")});
                        return p;
                    },
                    [](juce::AudioProcessor& p) {
                        auto& proc = static_cast<OpenRigProcessor&>(p);
                        auto amp = std::dynamic_pointer_cast<gear::NamAmpBlock>(proc.core().session().chain()[0]);
                        auto cab = std::dynamic_pointer_cast<gear::IrCabBlock>(proc.core().session().chain()[1]);
                        amp->loadModel(exampleModel("wavenet_a1_standard.nam"));
                        cab->loadIr(benchIr(), 48000.0, "bench");
                    },
                    waitForRig});
    // Every core stomp, active, with no amp or cab.
    list.push_back({"core stomps (9)", 15.0,
                    [] {
                        auto p = std::make_unique<OpenRigProcessor>();
                        std::vector<std::shared_ptr<engine::Block>> chain;
                        for (const char* type :
                             {"gate", "compressor", "overdrive", "eq5", "wah", "chorus", "delay", "reverb", "volume"})
                            chain.push_back(p->core().session().createBlock(type));
                        chain[3]->params().set("band3", 4.0f); // EQ not flat, so it runs
                        p->core().session().setChain(chain);
                        return p;
                    },
                    [](juce::AudioProcessor&) {}, waitForRig});
    // N3's "full chain": the stomps a typical rig uses, a standard NAM
    // capture and a 200 ms cabinet.
    list.push_back({"full chain", 15.0,
                    [] {
                        auto p = std::make_unique<OpenRigProcessor>();
                        std::vector<std::shared_ptr<engine::Block>> chain;
                        for (const char* type :
                             {"gate", "compressor", "overdrive", "eq5", "nam", "ircab", "chorus", "delay", "reverb"})
                            chain.push_back(p->core().session().createBlock(type));
                        chain[3]->params().set("band3", 4.0f);
                        p->core().session().setChain(chain);
                        return p;
                    },
                    [](juce::AudioProcessor& p) {
                        auto& proc = static_cast<OpenRigProcessor&>(p);
                        for (auto& block : proc.core().session().chain())
                        {
                            if (auto amp = std::dynamic_pointer_cast<gear::NamAmpBlock>(block))
                                amp->loadModel(exampleModel("wavenet_a1_standard.nam"));
                            if (auto cab = std::dynamic_pointer_cast<gear::IrCabBlock>(block))
                                cab->loadIr(benchIr(), 48000.0, "bench");
                        }
                    },
                    waitForRig});
    // The default kind of rig: stomps, a built-in high-gain amp (4x
    // oversampled, three stages) and a built-in cabinet.
    list.push_back(
        {"built-in amp + cab + stomps", 15.0,
         [] {
             auto p = std::make_unique<OpenRigProcessor>();
             std::vector<std::shared_ptr<engine::Block>> chain;
             for (const char* type : {"gate", "overdrive", "amp.ironclad", "cab.modern412", "delay", "reverb"})
                 chain.push_back(p->core().session().createBlock(type));
             p->core().session().setChain(chain);
             return p;
         },
         [](juce::AudioProcessor&) {}, waitForRig});
    // An amp worked out in volts from its drawing: each tube a table, the power tubes solved every sample.
    list.push_back({"amp from its drawing + cab", 15.0,
                    [] {
                        auto p = std::make_unique<OpenRigProcessor>();
                        p->core().session().setChain({p->core().session().createBlock("amp.porchlight"),
                                                      p->core().session().createBlock("cab.modern412")});
                        return p;
                    },
                    [](juce::AudioProcessor&) {}, waitForRig});
    // A cab room at its heaviest (M8): two close mics and the concert hall,
    // the longest room IR.
    list.push_back({"cab room: 2 mics + hall", 15.0,
                    [] {
                        auto p = std::make_unique<OpenRigProcessor>();
                        auto cab = p->core().session().createBlock("cab.vintage412");
                        auto& params = cab->params();
                        params.set("mic2.mute", 0.0f);
                        params.set("room.mute", 0.0f);
                        params.set("room.type", 5.0f);
                        p->core().session().setChain({p->core().session().createBlock("amp.redline"), cab});
                        return p;
                    },
                    [](juce::AudioProcessor&) {}, waitForRig});
    // M9's mix: two mics and a room, the DI, and rack inserts on the cab
    // bus, the DI and the master.
    list.push_back({"mixer: 2 mics + room + DI + 6 racks", 25.0,
                    [] {
                        auto p = std::make_unique<OpenRigProcessor>();
                        auto cab = p->core().session().createBlock("cab.vintage412");
                        auto& params = cab->params();
                        params.set("mic2.mute", 0.0f);
                        params.set("room.mute", 0.0f);
                        p->core().session().setChain({p->core().session().createBlock("amp.redline"), cab});
                        p->core().session().rig().mixer()->params().set("di.mute", 0.0f);
                        auto& rig = p->core().session().rig();
                        rig.insert("b0.post", -1, p->core().session().createBlock("rack.fet"));
                        rig.insert("b0.post", -1, p->core().session().createBlock("rack.parametric"));
                        rig.insert("di", -1, p->core().session().createBlock("rack.opto"));
                        rig.insert("master", -1, p->core().session().createBlock("rack.stereodelay"));
                        rig.insert("master", -1, p->core().session().createBlock("rack.hall"));
                        rig.insert("master", -1, p->core().session().createBlock("rack.limiter"));
                        p->core().session().rigChanged();
                        return p;
                    },
                    [](juce::AudioProcessor&) {}, waitForRig});
    // Every rack effect at once, and every pedal, in the slots that hold them.
    std::vector<const char*> pedals;
    for (const auto& info : gear::Registry::instance().all())
        if (info.category == gear::Category::Stomp)
            pedals.push_back(info.type.c_str());
    list.push_back(oneOfEach("racks", gear::racks::rackTypes()));
    // More pedals than one rig has slots for: half in each.
    const auto half = pedals.begin() + static_cast<std::ptrdiff_t>(pedals.size() / 2);
    list.push_back(oneOfEach("pedals, first half", {pedals.begin(), half}));
    list.push_back(oneOfEach("pedals, second half", {half, pedals.end()}));
    // A two-way split: two built-in amps and cabs, the reference app's dual-amp rig.
    list.push_back(
        {"two-way split, two amps", 25.0,
         [] {
             auto p = std::make_unique<OpenRigProcessor>();
             p->core().session().setChain(
                 {p->core().session().createBlock("gate"), p->core().session().createBlock("amp.redline"),
                  p->core().session().createBlock("cab.vintage412"), p->core().session().createBlock("reverb")});
             p->core().session().setChainType(engine::ChainType::Split2);
             auto& rig = p->core().session().rig();
             rig.replace("b1.amp", 0, p->core().session().createBlock("amp.clearwater"));
             rig.replace("b1.cab", 0, p->core().session().createBlock("cab.open112"));
             p->core().session().rigChanged();
             return p;
         },
         [](juce::AudioProcessor&) {}, waitForRig});
    // The largest rig the reference app allows (M7's "done when"): a three-way
    // split with every one of its 57 slots filled, every block active.
    list.push_back({"57 models (three-way split)", 30.0,
                    [] {
                        auto p = std::make_unique<OpenRigProcessor>();
                        p->core().session().setChain({});
                        p->core().session().setChainType(engine::ChainType::Split3);
                        auto& rig = p->core().session().rig();
                        const char* stomps[] = {
                            "gate", "compressor", "overdrive", "eq5", "chorus", "delay", "reverb", "volume", "wah"};
                        const char* amps[] = {"amp.amberline", "amp.redline", "amp.ironclad"};
                        const char* cabs[] = {"cab.vintage412", "cab.modern412", "cab.studio212"};
                        int next = 0;
                        for (const auto& spec : rig.zoneSpecs())
                            for (int i = 0; i < spec.capacity; ++i)
                            {
                                std::string type = stomps[next++ % 9];
                                if (spec.role == engine::ZoneRole::Amp)
                                    type = amps[spec.branch];
                                else if (spec.role == engine::ZoneRole::Cab)
                                    type = cabs[spec.branch];
                                auto block = p->core().session().createBlock(type);
                                if (type == "eq5")
                                    block->params().set("band3", 4.0f); // not flat, so it runs
                                rig.insert(spec.id, -1, block);
                            }
                        p->core().session().rigChanged();
                        return p;
                    },
                    [](juce::AudioProcessor&) {}, waitForRig});
    return list;
}

} // namespace openrig::bench

// The benchmark has no editor; the processor still needs a definition.
juce::AudioProcessorEditor* openrig::OpenRigProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor(*this);
}
