#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace openrig::engine {

enum class ParamKind { Continuous, Toggle, Choice };

// Describes one control on a block. IDs are stable strings: never rename one
// after a release, because presets store them.
struct ParamSpec
{
    std::string id;
    std::string name;
    float min = 0.0f;
    float max = 1.0f;
    float defaultValue = 0.0f;
    std::string unit;
    ParamKind kind = ParamKind::Continuous;
    float skewCentre = 0.0f;          // value shown at the middle of a knob; outside min..max means linear
    std::vector<std::string> choices; // for ParamKind::Choice
    // Parameters moved together by one gesture (a mic's position) share a
    // group, so the undo history makes one step of the whole move.
    std::string editGroup, editGroupName;

    float clamp(float v) const noexcept
    {
        if (kind == ParamKind::Toggle)
            return v >= 0.5f ? 1.0f : 0.0f;
        if (kind == ParamKind::Choice)
            return std::clamp(std::round(v), 0.0f, static_cast<float>(choices.empty() ? 0 : choices.size() - 1));
        return std::clamp(v, min, max);
    }

    // Normalised 0..1 position on a knob, honouring the skew.
    float toNormalised(float v) const noexcept
    {
        const float x = (clamp(v) - min) / (max - min);
        if (skewCentre <= min || skewCentre >= max || kind != ParamKind::Continuous)
            return x;
        const float skew = std::log(0.5f) / std::log((skewCentre - min) / (max - min));
        return std::pow(x, skew);
    }

    float fromNormalised(float n) const noexcept
    {
        n = std::clamp(n, 0.0f, 1.0f);
        if (kind == ParamKind::Continuous && skewCentre > min && skewCentre < max)
        {
            const float skew = std::log(0.5f) / std::log((skewCentre - min) / (max - min));
            n = std::pow(n, 1.0f / skew);
        }
        return clamp(min + n * (max - min));
    }
};

inline ParamSpec continuous(std::string id, std::string name, float min, float max, float def, std::string unit = {},
                            float skewCentre = 0.0f)
{
    ParamSpec s;
    s.id = std::move(id);
    s.name = std::move(name);
    s.min = min;
    s.max = max;
    s.defaultValue = def;
    s.unit = std::move(unit);
    s.skewCentre = skewCentre;
    return s;
}

inline ParamSpec toggle(std::string id, std::string name, bool def)
{
    ParamSpec s;
    s.id = std::move(id);
    s.name = std::move(name);
    s.kind = ParamKind::Toggle;
    s.defaultValue = def ? 1.0f : 0.0f;
    return s;
}

inline ParamSpec choice(std::string id, std::string name, std::vector<std::string> choices, int def = 0)
{
    ParamSpec s;
    s.id = std::move(id);
    s.name = std::move(name);
    s.kind = ParamKind::Choice;
    s.max = static_cast<float>(choices.empty() ? 0 : choices.size() - 1);
    s.choices = std::move(choices);
    s.defaultValue = static_cast<float>(def);
    return s;
}

// The live values of a block's controls. Written by the message thread (UI,
// presets, undo) or by the audio thread (macros, MIDI), read by the audio
// thread. All access is lock-free.
class ParamSet
{
public:
    ParamSet() = default;
    explicit ParamSet(std::vector<ParamSpec> specList)
        : specs(std::move(specList)), values(std::make_unique<std::atomic<float>[]>(specs.size()))
    {
        for (std::size_t i = 0; i < specs.size(); ++i)
            values[i].store(specs[i].defaultValue, std::memory_order_relaxed);
    }

    int size() const noexcept { return static_cast<int>(specs.size()); }
    const ParamSpec& spec(int index) const noexcept { return specs[static_cast<std::size_t>(index)]; }
    std::span<const ParamSpec> allSpecs() const noexcept { return specs; }

    int indexOf(std::string_view id) const noexcept
    {
        for (std::size_t i = 0; i < specs.size(); ++i)
            if (specs[i].id == id)
                return static_cast<int>(i);
        return -1;
    }

    float get(int index) const noexcept
    {
        return values[static_cast<std::size_t>(index)].load(std::memory_order_relaxed);
    }
    bool getBool(int index) const noexcept { return get(index) >= 0.5f; }
    int getInt(int index) const noexcept { return static_cast<int>(std::lround(get(index))); }

    void set(int index, float v) noexcept
    {
        values[static_cast<std::size_t>(index)].store(specs[static_cast<std::size_t>(index)].clamp(v),
                                                      std::memory_order_relaxed);
    }

    bool set(std::string_view id, float v) noexcept
    {
        const int i = indexOf(id);
        if (i < 0)
            return false;
        set(i, v);
        return true;
    }

    void resetToDefaults() noexcept
    {
        for (std::size_t i = 0; i < specs.size(); ++i)
            values[i].store(specs[i].defaultValue, std::memory_order_relaxed);
    }

private:
    std::vector<ParamSpec> specs;
    std::unique_ptr<std::atomic<float>[]> values;
};

} // namespace openrig::engine
