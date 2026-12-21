#pragma once

#include "dsp/Biquad.h"
#include "dsp/DelayLine.h"
#include "dsp/Fdn.h"
#include "dsp/Smooth.h"
#include "dsp/Util.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace openrig::dsp {

// The processing a capture amp carries around its model (F25): a noise
// gate, a compressor, a five-band tone EQ and a reverb. All mono.
// prepare() allocates; nothing else does.

// Downward gate: below the threshold the signal drops by `depth`.
class CaptureGate
{
public:
    void prepare(double rate) noexcept
    {
        sampleRate = rate;
        detector.prepare(rate, 0.0005, 0.03);
        openCoeff = onePole(0.002);
        reset();
    }
    void reset() noexcept
    {
        detector.reset();
        gain = 1.0f;
    }
    void set(float thresholdDb, float releaseMs, float depthDb) noexcept
    {
        threshold = dbToGain(thresholdDb, -120.0f);
        floorGain = dbToGain(depthDb, -120.0f);
        if (releaseMs != lastRelease)
        {
            lastRelease = releaseMs;
            closeCoeff = onePole(releaseMs * 0.001);
        }
    }
    void process(float* x, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float target = detector.process(x[i]) >= threshold ? 1.0f : floorGain;
            gain += (target > gain ? openCoeff : closeCoeff) * (target - gain);
            x[i] *= gain;
        }
    }

private:
    float onePole(double seconds) const noexcept
    {
        return static_cast<float>(1.0 - std::exp(-1.0 / std::max(1.0, seconds * sampleRate)));
    }

    double sampleRate = 48000.0;
    EnvelopeFollower detector;
    float threshold = 0.0f, floorGain = 0.0f, gain = 1.0f;
    float openCoeff = 1.0f, closeCoeff = 1.0f, lastRelease = -1.0f;
};

// Feed-forward 4:1 compressor with a soft knee and make-up gain.
class CaptureCompressor
{
public:
    void prepare(double rate) noexcept
    {
        sampleRate = rate;
        lastAttack = -1.0f;
        reset();
    }
    void reset() noexcept
    {
        detector.reset();
    }
    void set(float thresholdDb, float gainDb, float attackMs) noexcept
    {
        threshold = thresholdDb;
        makeup = dbToGain(gainDb);
        if (attackMs != lastAttack)
        {
            lastAttack = attackMs;
            detector.prepare(sampleRate, attackMs * 0.001, 0.15);
        }
    }
    void process(float* x, int n) noexcept
    {
        constexpr float knee = 6.0f, slope = 1.0f - 1.0f / 4.0f;
        for (int i = 0; i < n; ++i)
        {
            const float over = gainToDb(detector.process(x[i]), -120.0f) - threshold;
            float reduction = 0.0f;
            if (over >= knee * 0.5f)
                reduction = slope * over;
            else if (over > -knee * 0.5f)
                reduction = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
            x[i] *= dbToGain(-reduction) * makeup;
        }
    }

private:
    double sampleRate = 48000.0;
    EnvelopeFollower detector;
    float threshold = 0.0f, makeup = 1.0f, lastAttack = -1.0f;
};

// Bass and treble shelves, a swept mid, presence and depth.
class CaptureEq
{
public:
    struct Settings
    {
        float bass = 0, bassHz = 150, mid = 0, midHz = 800, midQ = 0.7f, treble = 0, trebleHz = 2500, presence = 0, depth = 0;
        bool operator==(const Settings&) const = default;
    };

    void prepare(double rate) noexcept
    {
        sampleRate = rate;
        current = {};
        update();
        reset();
    }
    void reset() noexcept
    {
        for (auto& b : bands)
            b.reset();
    }
    // Once per block. Returns whether the EQ does anything.
    bool set(const Settings& s) noexcept
    {
        if (!(s == current))
        {
            current = s;
            update();
        }
        return active;
    }
    void process(float* x, int n) noexcept
    {
        for (auto& b : bands)
            b.process(x, n);
    }

private:
    void update() noexcept
    {
        const auto& s = current;
        bands[0].set(Biquad::Type::LowShelf, sampleRate, s.bassHz, 0.707, s.bass);
        bands[1].set(Biquad::Type::Peak, sampleRate, s.midHz, s.midQ, s.mid);
        bands[2].set(Biquad::Type::HighShelf, sampleRate, s.trebleHz, 0.707, s.treble);
        bands[3].set(Biquad::Type::Peak, sampleRate, 4200.0, 0.8, s.presence);
        bands[4].set(Biquad::Type::Peak, sampleRate, 95.0, 0.9, s.depth);
        active = s.bass != 0.0f || s.mid != 0.0f || s.treble != 0.0f || s.presence != 0.0f || s.depth != 0.0f;
    }

    double sampleRate = 48000.0;
    Settings current;
    std::array<Biquad, 5> bands;
    bool active = false;
};

// A spring tank: up to three springs, each a delay loop whose allpass chain
// smears every pass a little more, so echoes chirp the way springs do.
class SpringReverb
{
public:
    static constexpr int maxSprings = 3;
    static constexpr int maxStages = 14;

    void prepare(double rate)
    {
        sampleRate = rate;
        for (auto& s : springs)
            s.line.prepare(static_cast<int>(0.09 * rate) + 8);
        input.setLowPass(rate, 110.0);
        reset();
    }
    void reset() noexcept
    {
        for (auto& s : springs)
        {
            s.line.reset();
            s.damping.reset();
            s.x1.fill(0.0f);
            s.y1.fill(0.0f);
        }
        input.reset();
    }
    // Once per block. type 0..2: two short bright springs, three medium
    // ones, three long dark ones.
    void set(int type, double rt60, double dampingHz) noexcept
    {
        struct Tank
        {
            int count, stages;
            float coefficient, scale;
            std::array<float, maxSprings> ms;
        };
        static constexpr std::array<Tank, 3> tanks{{{2, 6, 0.58f, 1.0f, {31.3f, 37.9f, 0.0f}},
                                                   {3, 10, 0.64f, 1.0f, {33.1f, 40.7f, 46.3f}},
                                                   {3, 14, 0.70f, 1.35f, {37.3f, 44.9f, 52.1f}}}};
        const auto& t = tanks[static_cast<std::size_t>(std::clamp(type, 0, 2))];
        count = t.count;
        stages = t.stages;
        coefficient = t.coefficient;
        rt60 = std::max(0.1, rt60);
        for (int k = 0; k < count; ++k)
        {
            auto& s = springs[static_cast<std::size_t>(k)];
            const double seconds = t.ms[static_cast<std::size_t>(k)] * t.scale * 0.001;
            s.delay = static_cast<float>(seconds * sampleRate);
            // The allpasses add about (1+a)/(1-a) samples each at low
            // frequencies; count them in the loop time.
            const double loop = seconds + stages * ((1.0 + coefficient) / (1.0 - coefficient)) / sampleRate;
            s.feedback = static_cast<float>(std::pow(10.0, -3.0 * loop / rt60));
        }
        if (dampingHz != lastDamping)
        {
            lastDamping = dampingHz;
            for (auto& s : springs)
                s.damping.setLowPass(sampleRate, dampingHz);
        }
    }
    float process(float in) noexcept
    {
        const float x = input.highPass(in);
        float out = 0.0f;
        for (int k = 0; k < count; ++k)
        {
            auto& s = springs[static_cast<std::size_t>(k)];
            float v = s.line.read(s.delay - 1.0f);
            for (int a = 0; a < stages; ++a)
            {
                const auto i = static_cast<std::size_t>(a);
                const float y = -coefficient * v + s.x1[i] + coefficient * s.y1[i];
                s.x1[i] = v;
                s.y1[i] = y;
                v = y;
            }
            v = s.damping.lowPass(v);
            s.line.push(x + v * s.feedback * ((k & 1) != 0 ? -1.0f : 1.0f));
            out += v;
        }
        return out * 0.5f;
    }

private:
    struct Spring
    {
        DelayLine line;
        OnePole damping;
        std::array<float, maxStages> x1{}, y1{};
        float delay = 1000.0f, feedback = 0.0f;
    };

    double sampleRate = 48000.0;
    std::array<Spring, maxSprings> springs;
    OnePole input;
    int count = 2, stages = 6;
    float coefficient = 0.6f;
    double lastDamping = -1.0;
};

// The capture amp's reverb: three springs, a room or a plate. Wet only.
class CaptureReverb
{
public:
    enum Type
    {
        Off,
        Spring1,
        Spring2,
        Spring3,
        Room,
        Plate
    };
    static constexpr double maxPreDelayMs = 200.0;

    void prepare(double rate)
    {
        sampleRate = rate;
        FdnDesign roomDesign;
        roomDesign.lineMs = {17.3f, 20.9f, 23.3f, 26.1f, 29.9f, 33.7f, 37.1f, 41.3f};
        roomDesign.diffusion = 0.55f;
        FdnDesign plateDesign;
        plateDesign.lineMs = {11.3f, 13.7f, 15.1f, 17.9f, 19.3f, 22.1f, 23.9f, 27.7f};
        plateDesign.diffuserMs = {{{1.9f, 3.1f, 4.7f, 6.3f}, {2.1f, 3.4f, 5.1f, 6.9f}}};
        plateDesign.diffusion = 0.7f;
        room.prepare(rate, roomDesign, maxPreDelayMs);
        plate.prepare(rate, plateDesign, maxPreDelayMs);
        spring.prepare(rate);
        springPreDelay.prepare(static_cast<int>(maxPreDelayMs * 0.001 * rate) + 8);
        reset();
    }
    void reset() noexcept
    {
        room.reset();
        plate.reset();
        spring.reset();
        springPreDelay.reset();
        type = Off;
    }
    // Once per block. colour is -10 (dark) to +10 (bright).
    void set(int newType, float seconds, float preDelayMs, float colour) noexcept
    {
        newType = std::clamp(newType, static_cast<int>(Off), static_cast<int>(Plate));
        if (newType != type)
        {
            // Another tank starts silent, not with an old tail.
            if (newType == Room)
                room.reset();
            else if (newType == Plate)
                plate.reset();
            else if (newType != Off)
            {
                spring.reset();
                springPreDelay.reset();
            }
            type = newType;
        }
        if (type == Off)
            return; // nothing to set up, and this runs every block
        const double damping = 4000.0 * std::pow(2.0, std::clamp(colour, -10.0f, 10.0f) / 7.0);
        preDelaySamples = static_cast<float>(preDelayMs * 0.001 * sampleRate);
        if (type == Room)
            room.set(1.0f, seconds, 1.1, damping * 1.5, preDelayMs);
        else if (type == Plate)
            plate.set(1.0f, seconds, 0.9, damping * 2.0, preDelayMs);
        else if (type != Off)
            spring.set(type - Spring1, seconds, damping);
    }
    bool isOn() const noexcept { return type != Off; }
    float process(float x) noexcept
    {
        float l = 0.0f, r = 0.0f;
        switch (type)
        {
        case Room:
            room.process(x, x, l, r);
            return 0.5f * (l + r);
        case Plate:
            plate.process(x, x, l, r);
            return 0.5f * (l + r);
        case Off:
            return 0.0f;
        default:
            springPreDelay.push(x);
            return spring.process(springPreDelay.read(preDelaySamples));
        }
    }

private:
    double sampleRate = 48000.0;
    FdnReverb room, plate;
    SpringReverb spring;
    DelayLine springPreDelay;
    float preDelaySamples = 0.0f;
    int type = Off;
};

} // namespace openrig::dsp
