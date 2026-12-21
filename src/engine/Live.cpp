#include "engine/Live.h"

#include <algorithm>

namespace openrig::engine {

using json = nlohmann::json;

namespace {
constexpr std::array<const char*, 5> modeNames{"preset", "stomp", "tuner", "tap", "looper"};

int clampInt(const json& j, const char* key, int fallback, int lo, int hi)
{
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number())
        return fallback;
    return std::clamp(it->get<int>(), lo, hi);
}
} // namespace

const char* liveModeName(LiveMode m) noexcept { return modeNames[static_cast<std::size_t>(m)]; }

bool liveModeFromName(const std::string& name, LiveMode& out) noexcept
{
    for (std::size_t i = 0; i < modeNames.size(); ++i)
        if (name == modeNames[i])
        {
            out = static_cast<LiveMode>(i);
            return true;
        }
    return false;
}

json LiveProfile::toJson() const
{
    auto list = json::array();
    for (const auto& s : switches)
        list.push_back({{"kind", s.kind == Kind::Cc ? "cc" : "program"}, {"number", s.number}});
    return {{"switches", std::move(list)},
            {"channel", channel},
            {"momentary", momentary},
            {"holds", holds},
            {"holdMs", holdMs},
            {"expressionCc", expressionCc},
            {"expressionMin", expressionMin},
            {"expressionMax", expressionMax},
            {"expressionTarget", expressionTarget}};
}

LiveProfile LiveProfile::fromJson(const json& j)
{
    LiveProfile p;
    if (!j.is_object())
        return p;
    if (const auto it = j.find("switches"); it != j.end() && it->is_array())
        for (std::size_t i = 0; i < std::min<std::size_t>(liveSwitches, it->size()); ++i)
        {
            const auto& s = (*it)[i];
            if (!s.is_object())
                continue;
            p.switches[i].kind = s.value("kind", std::string("cc")) == "program" ? Kind::Program : Kind::Cc;
            p.switches[i].number = clampInt(s, "number", p.switches[i].number, 0, 127);
        }
    p.channel = clampInt(j, "channel", p.channel, 0, 16);
    if (const auto it = j.find("momentary"); it != j.end() && it->is_boolean())
        p.momentary = it->get<bool>();
    if (const auto it = j.find("holds"); it != j.end() && it->is_boolean())
        p.holds = it->get<bool>();
    p.holdMs = clampInt(j, "holdMs", p.holdMs, 250, 2000);
    p.expressionCc = clampInt(j, "expressionCc", p.expressionCc, -1, 127);
    p.expressionMin = clampInt(j, "expressionMin", p.expressionMin, 0, 126);
    p.expressionMax = clampInt(j, "expressionMax", p.expressionMax, p.expressionMin + 1, 127);
    if (const auto it = j.find("expressionTarget"); it != j.end() && it->is_string())
    {
        const auto t = it->get<std::string>();
        if (t == "auto" || t == "wah" || t == "volume" || t == "off")
            p.expressionTarget = t;
    }
    return p;
}

// ---------------------------------------------------------------- controller

void LiveController::configure(bool gestures, double holdMs) noexcept
{
    if (gestures != useGestures)
        releaseAll();
    useGestures = gestures;
    holdTime = holdMs;
}

void LiveController::releaseAll() noexcept { state = {}; }

std::vector<LiveAction> LiveController::enter(LiveMode m)
{
    if (m == current)
        return {};
    if (current == LiveMode::Preset || current == LiveMode::Stomp)
        base = current;
    if (m == LiveMode::Preset || m == LiveMode::Stomp)
        base = m;
    current = m;
    return {{LiveAction::Kind::Mode, static_cast<int>(m)}};
}

std::vector<LiveAction> LiveController::setMode(LiveMode m)
{
    releaseAll(); // a gesture in progress would act on the wrong mode
    return enter(m);
}

std::vector<LiveAction> LiveController::tap(int sw)
{
    using K = LiveAction::Kind;
    if (sw < 0 || sw >= liveSwitches)
        return {};
    switch (current)
    {
    case LiveMode::Preset:
        return {{K::LoadSlot, sw}};
    case LiveMode::Stomp:
        return {{K::Stomp, sw}};
    case LiveMode::Tuner:
        return enter(base);
    case LiveMode::Tap:
        return {{K::TapTempo, 0}};
    case LiveMode::Looper:
        if (sw < 2)
        {
            lastLooperTrack = sw;
            return {{K::LooperTrack, sw}};
        }
        if (sw == 2)
            return {{K::LooperPlayStop, 0}};
        return {{K::LooperUndo, lastLooperTrack}};
    }
    return {};
}

std::vector<LiveAction> LiveController::hold(int sw)
{
    using K = LiveAction::Kind;
    switch (current)
    {
    case LiveMode::Tuner:
        return sw == 2 ? enter(base) : std::vector<LiveAction>{};
    case LiveMode::Tap:
        return enter(base);
    case LiveMode::Preset:
    case LiveMode::Stomp:
    case LiveMode::Looper:
        if (sw == 2)
            return enter(LiveMode::Tuner);
        if (sw == 3)
            return enter(LiveMode::Tap);
        if (current == LiveMode::Preset)
            return {{K::Bank, sw == 0 ? -1 : 1}};
        if (current == LiveMode::Stomp)
            return {{K::Preset, sw == 0 ? -1 : 1}};
        return {{K::LooperUndo, sw}};
    }
    return {};
}

std::vector<LiveAction> LiveController::combo(int pair)
{
    switch (current)
    {
    case LiveMode::Preset:
    case LiveMode::Stomp:
        return enter(pair == 0 ? LiveMode::Looper : (current == LiveMode::Preset ? LiveMode::Stomp : LiveMode::Preset));
    case LiveMode::Looper:
        return enter(pair == 0 ? base : (base == LiveMode::Preset ? LiveMode::Stomp : LiveMode::Preset));
    case LiveMode::Tuner:
    case LiveMode::Tap:
        return enter(base);
    }
    return {};
}

std::vector<LiveAction> LiveController::press(int sw, double ms)
{
    if (sw < 0 || sw >= liveSwitches)
        return {};
    if (!useGestures)
        return tap(sw);
    auto& s = state[static_cast<std::size_t>(sw)];
    if (s.down)
        return {}; // a repeated press without a release
    s = {true, false, false, ms};
    return {};
}

std::vector<LiveAction> LiveController::release(int sw, double)
{
    if (!useGestures || sw < 0 || sw >= liveSwitches)
        return {};
    auto& s = state[static_cast<std::size_t>(sw)];
    if (!s.down)
        return {};
    s.down = false;
    if (s.used)
        return {};
    return tap(sw);
}

std::vector<LiveAction> LiveController::tick(double ms)
{
    if (!useGestures)
        return {};
    // Both switches of a pair held: the pair's gesture, timed from the
    // later press.
    for (int pair = 0; pair < 2; ++pair)
    {
        auto& a = state[static_cast<std::size_t>(pair * 2)];
        auto& b = state[static_cast<std::size_t>(pair * 2 + 1)];
        if (a.down && b.down && !a.used && !b.used && ms - std::max(a.since, b.since) >= holdTime)
        {
            a.used = b.used = true;
            return combo(pair);
        }
    }
    // One switch held, its partner up (a pair waits to see if it's a combo).
    for (int sw = 0; sw < liveSwitches; ++sw)
    {
        auto& s = state[static_cast<std::size_t>(sw)];
        const auto& partner = state[static_cast<std::size_t>(sw ^ 1)];
        if (!s.down || s.used || s.checked || (partner.down && !partner.used) || ms - s.since < holdTime)
            continue;
        auto actions = hold(sw);
        if (actions.empty())
            s.checked = true; // nothing to hold for: the release still taps
        else
        {
            s.used = true;
            return actions;
        }
    }
    return {};
}

} // namespace openrig::engine
