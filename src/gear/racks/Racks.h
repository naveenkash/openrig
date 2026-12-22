#pragma once

// Studio rack effects (F19): the dynamics, EQs, filters, modulation, delays,
// reverbs, pitch and colour processors the reference app's rack section covers, each
// an original OpenRig design. Any of them can sit in a rack, FX loop, cab
// bus, DI or master slot.

#include "dsp/Biquad.h"
#include "dsp/DelayLine.h"
#include "dsp/Fdn.h"
#include "dsp/PitchShift.h"
#include "dsp/Smooth.h"
#include "engine/Block.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace openrig::gear::racks {

// Every rack type id, in browser order (for tests and the catalog).
const std::vector<const char*>& rackTypes();

// ------------------------------------------------------------- dynamics

// Fast, punchy FET-style compressor: input drives a fixed threshold,
// ratios from 4:1 to "all buttons", parallel mix.
class FetCompressor final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.fet";
    enum Param { Input, Output, Attack, Release, Ratio, Mix };
    FetCompressor();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    float gainReductionDb() const noexcept { return reduction; }

private:
    double sampleRate = 48000.0;
    float reduction = 0.0f;
    dsp::Ramp input, output, mix;
};

// Optical leveler: one peak-reduction knob, a smooth knee and a release
// that slows down the longer it has been working.
class OptoLeveler final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.opto";
    enum Param { PeakReduction, Gain, Mode, Mix };
    OptoLeveler();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0;
    float reduction = 0.0f, envelope = 0.0f, held = 0.0f;
    dsp::Ramp gain, mix;
};

// Variable-mu tube compressor: the ratio rises with the gain reduction,
// with a little tube colour.
class TubeCompressor final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.varimu";
    enum Param { Threshold, Attack, Release, Output, Drive, Mix };
    TubeCompressor();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0;
    float reduction = 0.0f;
    std::array<dsp::OnePole, 2> dcBlock;
    dsp::Ramp output, mix, drive;
};

// Look-ahead brickwall limiter for the master bus.
class BusLimiter final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.limiter";
    static constexpr double lookaheadMs = 1.5;
    enum Param { Input, Ceiling, Release };
    BusLimiter();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return lookahead; }
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }

private:
    double sampleRate = 48000.0;
    int lookahead = 72;
    std::array<dsp::DelayLine, 2> delay;
    std::vector<float> required; // per-sample gain needed, a ring of lookahead + 1
    int ringPos = 0;
    float gain = 1.0f;
    dsp::Ramp input;
};

// ------------------------------------------------------------------ EQ

class ParametricEq final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.parametric";
    enum Param {
        LowCut,
        LowFreq,
        LowGain,
        Mid1Freq,
        Mid1Gain,
        Mid1Q,
        Mid2Freq,
        Mid2Gain,
        Mid2Q,
        HighFreq,
        HighGain,
        HighCut,
        Output
    };
    ParametricEq();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    static constexpr int stages = 6;
    double sampleRate = 48000.0;
    std::array<std::array<dsp::Biquad, 2>, stages> filters;
    std::array<bool, stages> active{};
    std::array<float, 13> last{};
    dsp::Ramp output;
};

class GraphicEq10 final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.graphic10";
    static constexpr std::array<float, 10> bandHz{31.0f,   62.0f,   125.0f,  250.0f,  500.0f,
                                                  1000.0f, 2000.0f, 4000.0f, 8000.0f, 16000.0f};
    GraphicEq10();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0;
    std::array<std::array<dsp::Biquad, 2>, 10> bands;
    std::array<float, 10> lastGain{};
    std::array<bool, 10> active{};
    dsp::Ramp level;
};

// Passive tube program EQ: boost and cut on the same low frequency (the
// famous bump-and-dip), a high peak with bandwidth, a high shelf cut.
class ProgramEq final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.programeq";
    enum Param { LowFreq, LowBoost, LowAtten, HighFreq, HighBoost, Bandwidth, AttenFreq, HighAtten, Output, Drive };
    ProgramEq();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0;
    std::array<std::array<dsp::Biquad, 2>, 4> filters;
    std::array<bool, 4> active{};
    std::array<float, 8> last{};
    dsp::Ramp output, drive;
};

// Multimode resonant filter swept by an LFO or the playing dynamics.
class MultiFilter final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.filter";
    enum Param { Type, Cutoff, Resonance, Modulation, Rate, Depth, Mix };
    MultiFilter();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0, phase = 0.0;
    std::array<dsp::Svf, 2> filters;
    dsp::EnvelopeFollower envelope;
    dsp::Ramp mix;
};

// ----------------------------------------------------------- modulation

class Phaser final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.phaser";
    static constexpr int maxStages = 12;
    enum Param { Stages, Rate, Depth, Centre, Feedback, Stereo, Mix };
    Phaser();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }

private:
    double sampleRate = 48000.0, phase = 0.0;
    std::array<std::array<float, maxStages>, 2> state{};
    std::array<float, 2> fb{};
    dsp::Ramp mix;
};

class Flanger final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.flanger";
    enum Param { Rate, Depth, Delay, Feedback, Stereo, Mix };
    Flanger();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }

private:
    double sampleRate = 48000.0, phase = 0.0;
    std::array<dsp::DelayLine, 2> lines;
    std::array<float, 2> fb{};
    dsp::Ramp mix;
};

// Rotary speaker: a horn and a drum spinning at their own speeds, with
// inertia between slow and fast, heard by two mics.
class Rotary final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.rotary";
    enum Param { Speed, Acceleration, Balance, Drive, Spread, Mix };
    Rotary();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    float hornHz() const noexcept { return hornSpeed; }

private:
    double sampleRate = 48000.0, hornAngle = 0.0, drumAngle = 0.0;
    float hornSpeed = 0.8f, drumSpeed = 0.67f;
    dsp::Svf crossover;
    dsp::DelayLine hornLine;
    dsp::Ramp mix;
};

// Auto-pan or tremolo, free or synced to the host tempo.
class AutoPan final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.autopan";
    enum Param { Mode, Rate, Sync, Depth, Shape, Mix };
    AutoPan();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    void setContext(const engine::ProcessContext& c) noexcept override { bpm = c.bpm; }
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }

private:
    double sampleRate = 48000.0, phase = 0.0, bpm = 120.0;
    dsp::Ramp depth, mix;
};

// Multi-voice stereo chorus ensemble.
class Ensemble final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.ensemble";
    enum Param { Voices, Rate, Depth, Delay, Width, Mix };
    Ensemble();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }

private:
    double sampleRate = 48000.0, phase = 0.0;
    dsp::DelayLine line;
    dsp::Ramp mix;
};

class RingModulator final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.ringmod";
    enum Param { Frequency, Shape, LfoRate, LfoDepth, Mix };
    RingModulator();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0, carrier = 0.0, lfo = 0.0;
    dsp::Ramp mix;
};

// ----------------------------------------------------------------- time

class StereoDelay final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.stereodelay";
    static constexpr double maxMs = 2000.0;
    enum Param { TimeL, TimeR, Feedback, Cross, LowCut, HighCut, Modulation, Mix };
    StereoDelay();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    double tailSeconds() const noexcept override;

private:
    double sampleRate = 48000.0, phase = 0.0;
    std::array<dsp::DelayLine, 2> lines;
    std::array<dsp::OnePole, 2> lowCut, highCut;
    std::array<float, 2> time{};
    dsp::Ramp feedback, cross, mix;
};

// Tape echo: three playback heads on one loop of tape, wow and flutter,
// and a feedback path that saturates instead of running away.
class TapeEcho final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.tapeecho";
    static constexpr double maxRepeatMs = 700.0;
    enum Param { Heads, Time, Feedback, Wow, Tone, Drive, Mix };
    TapeEcho();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    double tailSeconds() const noexcept override { return 8.0; }

private:
    double sampleRate = 48000.0, wowPhase = 0.0, flutterPhase = 0.0;
    dsp::DelayLine tape;
    dsp::OnePole toneFilter, lowCut;
    float spacing = 0.0f;
    dsp::Ramp feedback, mix;
};

// ---------------------------------------------------------------- reverb

class PlateReverb final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.plate";
    enum Param { Decay, PreDelay, Damping, LowCut, Modulation, Mix };
    PlateReverb();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    double tailSeconds() const noexcept override;

private:
    dsp::FdnReverb reverb;
    std::array<dsp::OnePole, 2> lowCut;
    double sampleRate = 48000.0;
    dsp::Ramp mix;
};

class HallReverb final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.hall";
    enum Param { Size, Decay, PreDelay, Bass, Damping, Width, Mix };
    HallReverb();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    double tailSeconds() const noexcept override;

private:
    dsp::FdnReverb reverb;
    double sampleRate = 48000.0;
    dsp::Ramp mix, width;
};

class RoomReverb final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.room";
    enum Param { Size, Decay, PreDelay, Early, Damping, Mix };
    RoomReverb();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    double tailSeconds() const noexcept override;

private:
    dsp::FdnReverb reverb;
    double sampleRate = 48000.0;
    dsp::Ramp mix, early;
};

// A long reverb whose tail is pitch-shifted back into itself.
class ShimmerReverb final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.shimmer";
    enum Param { Decay, Shimmer, Interval, Tone, PreDelay, Mix };
    ShimmerReverb();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    double tailSeconds() const noexcept override;

private:
    dsp::FdnReverb reverb;
    dsp::PitchShifter shifter;
    dsp::OnePole shimmerLowCut;
    double sampleRate = 48000.0;
    float lastWet = 0.0f;
    dsp::Ramp mix, amount;
};

// Reverse ("inverse") reverb: a swell of reflections that grows louder and
// stops dead.
class ReverseReverb final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.reverse";
    static constexpr int taps = 28;
    enum Param { Length, PreDelay, Tone, Mix };
    ReverseReverb();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    double tailSeconds() const noexcept override;

private:
    struct Allpass
    {
        dsp::DelayLine line;
        int length = 1;
        float process(float x) noexcept
        {
            const float delayed = line.readInteger(length - 1);
            // Light diffusion: the swell must still stop dead.
            const float w = x + 0.5f * delayed;
            line.push(w);
            return delayed - 0.5f * w;
        }
    };
    double sampleRate = 48000.0;
    dsp::DelayLine line;
    std::array<std::array<float, taps>, 2> tapPos{}, tapGain{};
    std::array<std::array<Allpass, 3>, 2> diffusers;
    std::array<dsp::OnePole, 2> tone;
    float lastLength = -1.0f;
    dsp::Ramp mix;
};

// ------------------------------------------------------- pitch and colour

class PitchShift final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.pitch";
    enum Param { Shift, Fine, Feedback, Mix };
    PitchShift();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    std::array<dsp::PitchShifter, 2> shifters;
    std::array<float, 2> fb{};
    dsp::Ramp mix;
};

// Tape machine colour: saturation at 2x oversampling, head bump and
// high-frequency loss that depend on the tape speed.
class TapeSaturator final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.tape";
    enum Param { Drive, Speed, Bias, Output, Mix };
    TapeSaturator();
    ~TapeSaturator() override;
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return latency; }

private:
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    double sampleRate = 48000.0;
    int latency = 0, lastSpeed = -1;
    std::array<dsp::Biquad, 2> bump, rolloff, emphasis, deEmphasis;
    std::array<dsp::DelayLine, 2> dryDelay; // the dry path, aligned with the oversampler
    dsp::Ramp drive, output, mix;
};

// Width (mid/side), mono lows, and a short Haas delay for mono sources.
class StereoEnhancer final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.enhancer";
    enum Param { Width, BassMono, Haas, Output };
    StereoEnhancer();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }

private:
    double sampleRate = 48000.0;
    dsp::Biquad sideHighPass;
    dsp::DelayLine haas;
    float lastBass = -1.0f;
    bool sideFiltered = false;
    dsp::Ramp width, haasSamples, output;
};

// ------------------------------------------------------------- creative

// Lowers the sample rate (sample and hold) and the word length.
class BitCrusher final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.crusher";
    enum Param { Rate, Bits, Smooth, Mix };
    BitCrusher();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;

private:
    double sampleRate = 48000.0, phase = 1.0;
    std::array<float, 2> held{}, smoothed{};
    dsp::Ramp mix;
};

// Makes the start of each note louder or softer, and its tail longer or
// shorter, whatever the level it is played at.
class TransientShaper final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.transient";
    enum Param { Attack, Sustain, Output };
    TransientShaper();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    // The most either control can add or take away, in dB.
    static constexpr float rangeDb = 12.0f;

private:
    double sampleRate = 48000.0;
    float fast = 0.0f, slow = 0.0f, body = 0.0f, tail = 0.0f, gainDb = 0.0f;
    float fastDown = 0.0f, slowUp = 0.0f, bodyDown = 0.0f, tailDown = 0.0f, gainCoef = 0.0f;
    dsp::Ramp output;
};

// Chops the sound in time: open for part of each step, shut for the rest.
class RhythmGate final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.gater";
    enum Param { Rate, Sync, Gate, Shape, Depth };
    RhythmGate();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    void setContext(const engine::ProcessContext& c) noexcept override { bpm = c.bpm; }

private:
    double sampleRate = 48000.0, phase = 0.0, bpm = 120.0;
    float level = 1.0f;
    dsp::Ramp depth;
};

// Adds hiss and mains hum under the signal. Each level is the RMS level of
// what is added, in dBFS.
class NoiseFloor final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.noise";
    enum Param { HissOn, Hiss, Colour, HumOn, Hum, Mains };
    NoiseFloor();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }

private:
    struct Voice
    {
        std::uint32_t seed = 1;
        std::array<float, 3> pink{};
        float dark = 0.0f;
        float next(int colour, float darkCoef) noexcept;
    };
    double sampleRate = 48000.0, humPhase = 0.0;
    std::array<Voice, 2> voices;
    std::array<float, 3> colourGain{1.0f, 1.0f, 1.0f}; // brings each colour to an RMS of 1
    float darkCoef = 0.0f;
    dsp::Ramp hiss, hum;
};

// Six tuned comb filters: the sound rings at the notes of a chord.
class Resonator final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.resonator";
    static constexpr int voiceCount = 6;
    enum Param { Key, Octave, Chord, Decay, Bright, Spread, Mix };
    Resonator();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    // The note voice `voice` rings at, in Hz, for these settings.
    static double voiceHz(int key, int octave, int chord, int voice) noexcept;

private:
    double sampleRate = 48000.0;
    std::array<dsp::DelayLine, voiceCount> lines;
    std::array<float, voiceCount> damp{};
    float blockIn = 0.0f, blockOut = 0.0f;
    dsp::Ramp mix;
};

// The last few seconds of both sides, kept so any moment in them can be
// played again. prepare() allocates; nothing else does.
class Tape
{
public:
    void prepare(int samples);
    void clear() noexcept;
    int capacity() const noexcept { return mask - 1; }
    // How much has been recorded since it was cleared, up to what it holds.
    int recorded() const noexcept { return static_cast<int>(std::min<std::int64_t>(written, capacity())); }
    void push(float left, float right) noexcept
    {
        const auto i = static_cast<std::size_t>(written & mask);
        data[0][i] = left;
        data[1][i] = right;
        ++written;
    }
    // The sample `ago` samples before the newest one (0 is the newest).
    float at(int channel, int ago) const noexcept
    {
        return data[static_cast<std::size_t>(channel)]
                   [static_cast<std::size_t>((written - 1 - std::clamp(ago, 0, capacity())) & mask)];
    }
    // The same between samples, by a straight line from one to the next.
    float at(int channel, double ago) const noexcept
    {
        ago = std::clamp(ago, 0.0, static_cast<double>(capacity() - 1));
        const int whole = static_cast<int>(ago);
        const auto frac = static_cast<float>(ago - whole);
        const float newer = at(channel, whole);
        return frac == 0.0f ? newer : newer + frac * (at(channel, whole + 1) - newer);
    }

private:
    std::array<std::vector<float>, 2> data;
    std::int64_t mask = 0, written = 0;
};

// A delay whose repeats are cut into short overlapping grains, each of which
// can be played faster, slower or backwards, and scattered in time.
class GrainDelay final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.graindelay";
    enum Param { Time, Size, Pitch, Spray, Feedback, Reverse, Freeze, Mix };
    GrainDelay();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }

private:
    struct Grain
    {
        double ago = 0.0; // where it is reading, in samples before the newest
        double rate = 1.0;
        int age = 0, length = 0; // length 0: not playing
    };
    double sampleRate = 48000.0;
    Tape tape;
    std::array<Grain, 2> grains;
    int untilNext = 0, nextGrain = 0;
    std::uint32_t seed = 0x2545f491u;
    dsp::Ramp mix, feedback;
};

// Holds the last moment of the sound and plays it over in grains: backwards
// or forwards, at any speed, at any pitch. Lets the sound through untouched
// until Hold is switched on.
class GrainScrub final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.scrub";
    enum Param { Hold, Length, Speed, Size, Pitch, Mix };
    GrainScrub();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }

private:
    struct Grain
    {
        double ago = 0.0, rate = 1.0;
        int age = 0, length = 0;
    };
    double sampleRate = 48000.0, scan = 0.0;
    Tape tape;
    std::array<Grain, 2> grains;
    int untilNext = 0, nextGrain = 0, region = 0;
    bool held = false;
    float shown = 0.0f; // how far the held sound has faded in
    dsp::Ramp amount;
};

// Plays each bar's eight steps in another order: a step is either what is
// being played now, or an earlier step played again.
class Slicer final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.slicer";
    static constexpr int steps = 8, patternCount = 7;
    enum Param { Pattern, Step, Gate, Mix };
    Slicer();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    void setContext(const engine::ProcessContext& c) noexcept override { bpm = c.bpm; }
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    // Which step of the bar is heard on step `step` (the same number: what is being played now).
    static int source(int pattern, int step) noexcept;
    // One step in samples, at this tempo.
    static int stepSamples(int choice, double bpm, double sampleRate) noexcept;

private:
    double sampleRate = 48000.0, bpm = 120.0;
    Tape tape;
    int inStep = 0, step = 0, delay = 0, lastDelay = 0, fade = 0, fadeLength = 1;
    float level = 1.0f;
    dsp::Ramp mix;
};

// Catches the next beat (or part of one) when switched on and repeats it
// until switched off.
class Stutter final : public engine::Block
{
public:
    static constexpr const char* typeName = "rack.stutter";
    enum Param { On, Length, Gate, Reverse, Mix };
    Stutter();
    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    void setContext(const engine::ProcessContext& c) noexcept override { bpm = c.bpm; }
    engine::ChannelMode channelMode() const noexcept override { return engine::ChannelMode::Stereo; }
    // The length of one repeat in samples, at this tempo.
    static int repeatSamples(int choice, double bpm, double sampleRate) noexcept;

private:
    double sampleRate = 48000.0, bpm = 120.0;
    Tape tape;
    int length = 0, position = 0; // length 0: not catching or repeating
    bool caught = false;
    dsp::Ramp amount;
};

} // namespace openrig::gear::racks
