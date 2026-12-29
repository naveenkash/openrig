// The UI protocol (M2): commands from React and the events sent back.
#include "app/UiController.h"
#include "plugin/PluginProcessor.h"
#include "support/Env.h"
#include "support/Signals.h"
#include "support/TestHost.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cmath>
#include <cstdlib>
#include <tuple>
#include <utility>

using namespace openrig;
using nlohmann::json;

namespace {
const UiController::Event* findEvent(const std::vector<UiController::Event>& events, const std::string& name)
{
    for (const auto& e : events)
        if (e.name == name)
            return &e;
    return nullptr;
}

int firstNode(const json& rig, const std::string& zone)
{
    for (const auto& z : rig["zones"])
        if (z["id"] == zone && !z["nodes"].empty())
            return z["nodes"][0].get<int>();
    return 0;
}
} // namespace

TEST_CASE("getState describes the rig, its zones and the gear catalog", "[ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    UiController ui(proc.core());
    auto result = ui.handle("getState", json::object());
    REQUIRE(result["ok"] == true);
    const auto& rig = result["rig"];
    CHECK(rig["chainType"] == "single");
    REQUIRE(rig["zones"].size() == 7);
    CHECK(rig["zones"][0]["id"] == "pre");
    CHECK(rig["zones"][0]["capacity"] == 12);
    CHECK(rig["zones"][0]["stage"] == "pre");
    CHECK(rig["zones"][1]["id"] == "di");
    CHECK(rig["zones"][1]["stage"] == "di");
    // The mixer is a node of its own, outside the zones.
    REQUIRE(rig.contains("mixer"));
    CHECK(rig["mixer"]["type"] == "sys.mixer");
    CHECK(rig["nodes"].contains(rig["mixer"]["id"].dump()));

    const int amp = firstNode(rig, "b0.amp");
    REQUIRE(amp > 0);
    const auto& node = rig["nodes"][std::to_string(amp)];
    CHECK(node["type"] == "amp.amberline");
    CHECK(node["category"] == "amp");
    CHECK(node["status"]["model"] == "Amberline");
    CHECK(node["params"].size() == 6); // the knobs of the amp it follows

    bool hasInputTrim = false;
    for (const auto& g : rig["globals"])
        hasInputTrim |= g["id"] == "global.inputTrim";
    CHECK(hasInputTrim);

    CHECK(result["gear"].size() >= 2);
    CHECK(result["gear"][0].contains("params"));
}

TEST_CASE("Parameter edits from the UI reach the block, and only what the block changed comes back", "[ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    UiController ui(proc.core());
    const auto rig = ui.handle("getState", json::object())["rig"];
    ui.poll();
    const int cab = firstNode(rig, "b0.cab");

    CHECK(ui.handle("setParam", {{"node", cab}, {"param", "lowCut"}, {"value", 150.0}})["ok"] == true);
    auto block = proc.core().session().rig().find(cab);
    CHECK(block->params().get(block->params().indexOf("lowCut")) == Catch::Approx(150.0f));

    // The window set it, so the window isn't told: an echo arriving mid-drag would pull the control back.
    const auto paramsIn = [&](const std::vector<UiController::Event>& events) {
        const auto* values = findEvent(events, "values");
        const auto id = std::to_string(cab);
        if (values == nullptr || !values->payload.contains("nodes") || !values->payload["nodes"].contains(id) ||
            !values->payload["nodes"][id].contains("params"))
            return json(json::object());
        return values->payload["nodes"][id]["params"];
    };
    CHECK_FALSE(paramsIn(ui.poll()).contains("lowCut"));

    // A value the block had to change does come back, as what it became.
    const auto& spec = block->params().spec(block->params().indexOf("lowCut"));
    CHECK(ui.handle("setParam", {{"node", cab}, {"param", "lowCut"}, {"value", spec.max + 1000.0f}})["ok"] == true);
    auto params = paramsIn(ui.poll());
    REQUIRE(params.contains("lowCut"));
    CHECK(params["lowCut"] == Catch::Approx(spec.max));
    CHECK_FALSE(params.contains("highCut")); // unchanged values are not repeated

    // A change that didn't come from the window (undo, a preset, automation) is still sent.
    block->params().set("lowCut", 90.0f);
    params = paramsIn(ui.poll());
    REQUIRE(params.contains("lowCut"));
    CHECK(params["lowCut"] == Catch::Approx(90.0));

    CHECK(ui.handle("setParam", {{"node", cab}, {"param", "nope"}, {"value", 1}})["ok"] == false);
    CHECK(ui.handle("setParam", {{"node", 999}, {"param", "lowCut"}, {"value", 1}})["ok"] == false);
}

TEST_CASE("Clearing a capture tells the window there is none", "[ui][nam]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    UiController ui(proc.core());
    const auto rig = ui.handle("getState", json::object())["rig"];
    const auto swapped = ui.handle("replaceGear", {{"node", firstNode(rig, "b0.amp")}, {"type", "nam"}});
    REQUIRE(swapped["ok"] == true);
    const int amp = swapped["node"].get<int>();
    const auto id = std::to_string(amp);
    ui.poll();

    REQUIRE(ui.handle("loadFile",
                      {{"node", amp},
                       {"path", test::exampleModel("wavenet.nam").getFullPathName().toStdString()}})["ok"] == true);
    proc.core().session().waitForLoads();
    auto events = ui.poll();
    const auto* loaded = findEvent(events, "values");
    REQUIRE(loaded != nullptr);
    REQUIRE(loaded->payload["nodes"][id]["status"]["model"].is_object());

    // The window merges each update into what it has, so the capture must be named as gone: if `model` were only
    // left out of the update, its name would stay on the amp and Clear would look as if it did nothing.
    REQUIRE(ui.handle("clearFile", {{"node", amp}})["ok"] == true);
    events = ui.poll();
    const auto* cleared = findEvent(events, "values");
    REQUIRE(cleared != nullptr);
    const auto& status = cleared->payload["nodes"][id]["status"];
    REQUIRE(status.contains("model"));
    CHECK(status["model"].is_null());
    CHECK(status["status"] == "empty");
    CHECK(status["file"] == "");
}

TEST_CASE("Host automation of global parameters reaches the UI", "[ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    UiController ui(proc.core());
    ui.handle("getState", json::object());
    ui.poll();

    // The host moves a parameter (automation), not the UI.
    auto* trim = proc.getParameters().getParameter("global.inputTrim");
    trim->setValueNotifyingHost(trim->convertTo0to1(-6.0f));
    const auto events = ui.poll();
    const auto* values = findEvent(events, "values");
    REQUIRE(values != nullptr);
    CHECK(values->payload["globals"]["global.inputTrim"] == Catch::Approx(-6.0).margin(0.01));

    // And the UI can set it.
    CHECK(ui.handle("setGlobal", {{"id", "global.outputLevel"}, {"value", -3.0}})["ok"] == true);
    CHECK(proc.getParameters().getRawParameterValue("global.outputLevel")->load() == Catch::Approx(-3.0f));
}

TEST_CASE("Gear can be added, moved, swapped and removed from the UI", "[ui]")
{
    test::ScopedJuce juce;
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    UiController ui(proc.core());
    ui.handle("getState", json::object());
    ui.poll();

    // An amp capture is not a cabinet.
    CHECK(ui.handle("addGear", {{"zone", "b0.cab"}, {"type", "nam"}})["ok"] == false);
    // The amp slot holds one amp.
    CHECK(ui.handle("addGear", {{"zone", "b0.amp"}, {"type", "nam"}})["ok"] == false);

    auto added = ui.handle("addGear", {{"zone", "pre"}, {"type", "overdrive"}, {"index", 0}});
    REQUIRE(added["ok"] == true);
    const int id = added["node"].get<int>();
    const auto events = ui.poll();
    const auto* rigEvent = findEvent(events, "rig");
    REQUIRE(rigEvent != nullptr);
    CHECK(firstNode(rigEvent->payload, "pre") == id);

    CHECK(ui.handle("moveGear", {{"node", id}, {"zone", "master"}, {"index", 0}})["ok"] == true);
    CHECK(session.rig().locate(id).first == "master");

    CHECK(ui.handle("setBypass", {{"node", id}, {"bypass", true}})["ok"] == true);
    CHECK(session.rig().find(id)->isBypassed());

    CHECK(ui.handle("removeGear", {{"node", id}})["ok"] == true);
    CHECK(session.rig().find(id) == nullptr);
    const auto afterRemove = ui.poll();
    CHECK(findEvent(afterRemove, "rig") != nullptr);

    CHECK(ui.handle("bogus", json::object())["ok"] == false);
}

namespace {
// Points the settings store at a fresh folder for one test.
struct ScopedSettingsDir
{
    juce::File dir = juce::File::createTempFile("openrig-settings");

    ScopedSettingsDir()
    {
        dir.createDirectory();
#if JUCE_WINDOWS
        _putenv_s("OPENRIG_SETTINGS_DIR", dir.getFullPathName().toRawUTF8());
#else
        test::setEnv("OPENRIG_SETTINGS_DIR", dir.getFullPathName().toRawUTF8());
#endif
    }

    ~ScopedSettingsDir()
    {
#if JUCE_WINDOWS
        _putenv_s("OPENRIG_SETTINGS_DIR", "");
#else
        test::unsetEnv("OPENRIG_SETTINGS_DIR");
#endif
        dir.deleteRecursively();
    }
};
} // namespace

TEST_CASE("Settings persist to disk and are shared between instances", "[ui][settings]")
{
    test::ScopedJuce juce;
    ScopedSettingsDir scoped;
    const auto file = scoped.dir.getChildFile("settings.json");
    CHECK(Settings::defaultFile() == file);

    Settings a(file), b(file);
    CHECK(a.all().empty());
    a.set("browser.favorites", json::array({"amp.redline", "overdrive"}));
    a.set("browser.sortBy", "collection");
    REQUIRE(file.existsAsFile());

    // Another instance sees the change without restarting.
    const auto seen = b.all();
    CHECK(seen["browser.sortBy"] == "collection");
    CHECK(seen["browser.favorites"].size() == 2);

    // A damaged file is ignored rather than crashing or wiping memory.
    file.replaceWithText("{ not json");
    CHECK(b.all()["browser.sortBy"] == "collection");
}

TEST_CASE("The UI reads and writes settings through the bridge", "[ui][settings]")
{
    test::ScopedJuce juce;
    ScopedSettingsDir scoped;
    OpenRigProcessor proc;
    UiController ui(proc.core());

    CHECK(ui.handle("getSettings", json::object())["settings"].empty());
    CHECK(ui.handle("setSetting", {{"key", "browser.tab"}, {"value", "amps"}})["ok"] == true);
    CHECK(ui.handle("setSetting", {{"value", 1}})["ok"] == false);
    CHECK(ui.handle("getSettings", json::object())["settings"]["browser.tab"] == "amps");

    // A second editor (another plugin instance) shares them.
    UiController other(proc.core());
    CHECK(other.handle("getSettings", json::object())["settings"]["browser.tab"] == "amps");
}

TEST_CASE("Giving the interface's input level brings the guitar to the level the gear expects", "[ui][settings]")
{
    test::ScopedJuce juce;
    ScopedSettingsDir scoped;
    OpenRigProcessor proc;
    proc.core().session().setChain({}); // straight through, so only the input level acts
    UiController ui(proc.core());
    test::TestHost host(proc);
    host.prepare(48000.0, 4800);
    // What comes out of a steady 0.1 once the gain has settled.
    const auto through = [&] {
        float last = 0.0f;
        for (int block = 0; block < 4; ++block)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 4800; ++i)
                    host.buffer.setSample(ch, i, 0.1f);
            proc.processBlock(host.buffer, host.midi);
            last = host.buffer.getSample(0, 4799);
        }
        return last;
    };
    CHECK(through() == 0.1f); // nothing given: as it comes

    // An input that takes 18 dBu at full scale shows a guitar 6 dB smaller than one that takes 12.
    REQUIRE(ui.handle("setSetting", {{"key", "interfaceInputDbu"}, {"value", 18.0}})["ok"] == true);
    CHECK(through() == Catch::Approx(0.1 * std::pow(10.0, 6.0 / 20.0)).epsilon(1.0e-4));
    REQUIRE(ui.handle("setSetting", {{"key", "interfaceInputDbu"}, {"value", 6.0}})["ok"] == true);
    CHECK(through() == Catch::Approx(0.1 * std::pow(10.0, -6.0 / 20.0)).epsilon(1.0e-4));

    // Not a level any interface has: refused, and nothing changes.
    CHECK(ui.handle("setSetting", {{"key", "interfaceInputDbu"}, {"value", 80.0}})["ok"] == false);
    CHECK(ui.handle("setSetting", {{"key", "interfaceInputDbu"}, {"value", "loud"}})["ok"] == false);
    CHECK(ui.handle("getSettings", json::object())["settings"]["interfaceInputDbu"] == 6.0);
    CHECK(through() == Catch::Approx(0.1 * std::pow(10.0, -6.0 / 20.0)).epsilon(1.0e-4));

    // Cleared again.
    REQUIRE(ui.handle("setSetting", {{"key", "interfaceInputDbu"}, {"value", nullptr}})["ok"] == true);
    CHECK(through() == 0.1f);
}

TEST_CASE("The gear catalog carries fixed traits such as cone counts", "[ui]")
{
    for (const auto& g : RigView::gearCatalog())
    {
        if (g["type"] == "cab.vintage412")
        {
            CHECK(g["traits"]["builtIn"] == true);
            CHECK(g["traits"]["cones"] == 4);
        }
        if (g["type"] == "cab.open112")
            CHECK(g["traits"]["cones"] == 1);
    }
}

TEST_CASE("The window's input and output meters read the sound going in and coming out", "[ui][meters]")
{
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc.core());
    ui.handle("getState", json::object());
    proc.core().service();
    proc.core().session().waitForLoads();

    const auto read = [&] {
        const auto events = ui.poll();
        const auto* m = findEvent(events, "meters");
        REQUIRE(m != nullptr);
        return std::pair{m->payload["in"].get<std::array<float, 2>>(), m->payload["out"].get<std::array<float, 2>>()};
    };

    // Half a second of noise peaking at 0.25: the input meter reads that peak, and the rig puts something out.
    host.runNoise(256, 94);
    read(); // what was held from before
    host.runNoise(256, 94);
    auto [in, out] = read();
    for (const float v : in)
    {
        CHECK(v > 0.24f);
        CHECK(v <= 0.25f);
    }
    for (const float v : out)
    {
        CHECK(std::isfinite(v));
        CHECK(v > 0.003f); // above -50 dBFS: a level a player would see on the bar
    }

    // Silence in: the input meter falls to nothing on the next reading.
    host.runNoise(256, 94, 0.0f);
    read();
    host.runNoise(256, 94, 0.0f);
    std::tie(in, out) = read();
    CHECK(in[0] == 0.0f);
    CHECK(in[1] == 0.0f);
}

TEST_CASE("A capture, which may be a whole amp, goes in no stomp board", "[ui][di]")
{
    OpenRigProcessor proc;
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc.core());
    ui.handle("getState", json::object());

    CHECK(ui.handle("addGear", {{"zone", "pre"}, {"type", "nam"}})["ok"] == false);
    // Nor by swapping a pedal for one, or by moving one in from a rack.
    const auto pedal = ui.handle("addGear", {{"zone", "pre"}, {"type", "overdrive"}});
    REQUIRE(pedal["ok"] == true);
    CHECK(ui.handle("replaceGear", {{"node", pedal["node"]}, {"type", "nam"}})["ok"] == false);
    const auto inLoop = ui.handle("addGear", {{"zone", "b0.loop"}, {"type", "nam"}});
    REQUIRE(inLoop["ok"] == true);
    CHECK(ui.handle("moveGear", {{"node", inLoop["node"]}, {"zone", "pre"}})["ok"] == false);
    CHECK(proc.core().session().rig().zone("pre").size() == 1);
    CHECK(proc.core().session().rig().locate(inLoop["node"].get<int>()).first == "b0.loop");
}

TEST_CASE("The DI path takes effects but no capture, which may be a whole amp", "[ui][di]")
{
    OpenRigProcessor proc;
    auto& session = proc.core().session();
    test::TestHost host(proc);
    host.prepare(48000.0, 256);
    UiController ui(proc.core());
    ui.handle("getState", json::object());
    REQUIRE(session.rig().zoneSpec("di") != nullptr);

    CHECK(ui.handle("addGear", {{"zone", "di"}, {"type", "nam"}})["ok"] == false);
    CHECK(session.rig().zone("di").empty());
    // An effect goes there, and a capture still goes in the other racks.
    const auto fx = ui.handle("addGear", {{"zone", "di"}, {"type", "rack.opto"}});
    REQUIRE(fx["ok"] == true);
    CHECK(ui.handle("addGear", {{"zone", "master"}, {"type", "nam"}})["ok"] == true);
    // Nor by swapping what is there for one, or by moving one in.
    CHECK(ui.handle("replaceGear", {{"node", fx["node"]}, {"type", "nam"}})["ok"] == false);
    const auto cap = session.rig().zone("master").front()->nodeId;
    CHECK(ui.handle("moveGear", {{"node", cap}, {"zone", "di"}})["ok"] == false);
    CHECK(session.rig().zone("di").size() == 1);
}
