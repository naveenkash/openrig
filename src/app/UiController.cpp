#include "app/UiController.h"

#include "app/AppCore.h"
#include "gear/cabs/BuiltInCab.h"
#include "recorder/Session.h"

namespace openrig {

using nlohmann::json;

UiController::UiController(AppCore& c) : context(c), core(c)
{
    commands.add("getState", [this](const json&) {
        connected = true;
        view.markSent();
        return ok({{"rig", view.snapshot()}, {"gear", RigView::gearCatalog()}});
    });
}

UiController::~UiController()
{
    core.tuner().setWatched(false);
    core.scope().setWatched(false);
}

json UiController::handle(const std::string& command, const json& args) { return commands.run(command, args); }

std::vector<UiController::Event> UiController::poll()
{
    std::vector<Event> events;
    rig.checkCaptureCab();
    if (auto* session = core.recorderSession())
        if (auto message = session->takeMessage(); !message.empty())
            context.pendingError = std::move(message);
    if (auto structure = view.changedStructure())
        events.push_back({"rig", std::move(*structure)});
    else if (auto changes = view.changedValues(); !changes.empty())
        events.push_back({"values", std::move(changes)});
    // An async error is delivered once; the next poll sends it cleared.
    context.pendingError.clear();
    context.pendingImport = {};
    auto levels = meters();
    if (core.live().active())
        if (auto state = live.changed())
            events.push_back({"live", std::move(*state)});
    events.push_back({"meters", std::move(levels)});
    if (auto project = recorder.changed())
        events.push_back({"recorder", std::move(*project)});
    if (auto match = toneMatch.changed())
        events.push_back({"toneMatch", std::move(*match)});
    if (auto setup = midi.changed())
        events.push_back({"midi", std::move(*setup)});
    return events;
}

json UiController::meters()
{
    const auto m = core.meters().take();
    json levels{{"in", {m.inL, m.inR}}, {"out", {m.outL, m.outR}}};
    // The mixer's strips, post-fader: branches A..C, then the DI.
    {
        auto& mixer = *core.session().rig().mixer();
        auto& strips = levels["mixer"] = json::array();
        for (int ch = 0; ch <= engine::MixerBlock::maxBranches; ++ch)
            strips.push_back(mixer.takePeak(ch));
    }
    // Each cab room's mic 1, mic 2 and room, by the cab's node id.
    {
        auto& cabs = levels["cabs"] = json::object();
        for (const char* zone : {"b0.cab", "b1.cab", "b2.cab"})
            for (const auto& block : core.session().rig().zone(zone))
                if (auto* cab = dynamic_cast<gear::BuiltInCabBlock*>(block.get()))
                    cabs[std::to_string(cab->nodeId)] = cab->takeChannelPeaks();
    }
    if (core.tunerOn() || core.tuner().isWatched())
        levels["tuner"] = app.tuner();
    if (core.scope().isWatched())
        levels["scope"] = app.scope();
    levels["midi"] = core.midi().activity();
    if (core.looper().engine().hasStorage())
        levels["looper"] = looper.state();
    if (core.recorderSession() != nullptr)
        levels["recorder"] = recorder.meters();
    if (core.live().active())
        levels["live"] = live.meters();
    return levels;
}

} // namespace openrig
