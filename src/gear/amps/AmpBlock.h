#pragma once

#include "dsp/Biquad.h"
#include "dsp/LampTremolo.h"
#include "dsp/LeadChannel.h"
#include "dsp/LeadControls.h"
#include "dsp/OneVolume.h"
#include "dsp/PlateMixer.h"
#include "dsp/PowerSection.h"
#include "dsp/SingleEnded.h"
#include "dsp/Smooth.h"
#include "dsp/ToneStack.h"
#include "dsp/Triode.h"
#include "dsp/TweedVolumes.h"
#include "dsp/TwoBandTone.h"
#include "dsp/TwoPathTone.h"
#include "dsp/TwoVolumes.h"
#include "dsp/Util.h"
#include "engine/Block.h"
#include "gear/amps/AmpSideChannels.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>
#include <numbers>
#include <vector>

namespace openrig::gear {

class SpringReverbPedal;

// Tone controls that aren't the classic passive stack: a shelf at each end
// and a peak between, each up or down by so many dB from noon.
struct ToneEq
{
    float lowHz, lowDb, midHz, midDb, highHz, highDb;
    float midCentreDb = 0.0f; // where Middle sits at noon
};

// A Cut knob: a capacitor and a pot in series between the two halves of the signal on its way to the
// power tubes. The more of the pot is turned out, the more treble the capacitor takes.
struct ToneCut
{
    double potOhms;
    double farads;
    double sourceOhms; // what the two of them hang between: one power tube's grid lead to the other's
};

// A switch before the volume knob that lifts the lows and dips the mids.
struct LowSwitch
{
    float liftDb, liftHz;
    float dipDb, dipHz;
};

// One gain stage of a preamp.
struct PreampStage
{
    float gainDb = 0.0f;
    float bias = 0.0f;       // operating point: sets asymmetry; well below 0 is a "cold" stage
    float couplingHz = 0.0f; // high-pass after it
    float darkHz = 20000.0f; // low-pass after it
    // Lows it amplifies less, below this: a small cathode capacitor, or a
    // bright capacitor across the resistor that feeds it.
    float shelfHz = 1000.0f, shelfDb = 0.0f;
    bool hard = false; // transistors or diodes: clips hard and evenly
    // The stage as its drawing has it. With a tube here the signal through it is in volts, and
    // `gainDb` and `bias` aren't used.
    dsp::TriodeStageParts valve{};
    float passes = 1.0f; // how much of its plate's swing reaches whatever follows
};

// The audio tapers CTS draws for its series 450G pots (SOURCES.md, Pots), named by the share of the track
// behind the wiper half way round. Fender's parts lists give each pot's.
enum class Taper { audio10, audio15, audio30, linear };

// A pot's share of the signal at `turned`, 0..1: nothing for the first seventh of the turn, a straight line
// to its half-way figure, then a curve to all of it just before the end.
inline float potTaper(float turned, Taper taper = Taper::audio10) noexcept
{
    // The share at 15% of the turn and every 5% after, to 95%, from the sheet's drawn curves.
    static constexpr std::array<std::array<float, 17>, 3> curves{{
        {0.003f, 0.017f, 0.031f, 0.044f, 0.058f, 0.072f, 0.086f, 0.102f, 0.157f, 0.22f, 0.29f, 0.37f, 0.462f, 0.569f,
         0.7f, 0.863f, 0.991f},
        {0.004f, 0.025f, 0.046f, 0.067f, 0.088f, 0.108f, 0.129f, 0.15f, 0.2f, 0.264f, 0.336f, 0.415f, 0.505f, 0.609f,
         0.73f, 0.875f, 0.991f},
        {0.008f, 0.05f, 0.092f, 0.133f, 0.175f, 0.217f, 0.258f, 0.3f, 0.35f, 0.412f, 0.479f, 0.55f, 0.626f, 0.709f,
         0.8f, 0.897f, 0.991f},
    }};
    if (taper == Taper::linear)
        return turned;
    const auto& curve = curves[static_cast<std::size_t>(taper)];
    if (turned <= 0.14f)
        return 0.0f;
    if (turned >= 0.97f)
        return 1.0f;
    if (turned < 0.15f)
        return curve[0] * (turned - 0.14f) / 0.01f;
    if (turned >= 0.95f)
        return curve[16] + (1.0f - curve[16]) * (turned - 0.95f) / 0.02f;
    const float at = (turned - 0.15f) / 0.05f;
    const auto below = std::min(static_cast<std::size_t>(at), std::size_t{15});
    return curve[below] + (curve[below + 1] - curve[below]) * (at - static_cast<float>(below));
}

// The circuit traits of one of OpenRig's amps.
// A tremolo's oscillator, worked out as a circuit at steps of its Speed pot (SOURCES.md, Tremolo).
struct TremoloSpeeds
{
    struct At
    {
        float potOhms, hz; // of the Speed pot left in
    };
    float speedPotOhms;
    std::array<At, 7> at; // from all of the pot to none of it
};

// A tremolo that sways the power tubes' bias: the grids' swing is close to a sine.
struct BiasTremolo
{
    std::array<float, 7> volts; // the swing's peak with Intensity at 10, at each step of the Speed pot
    // Of that swing, the share with a tenth, a quarter, a half and three quarters of Intensity's track
    // behind its wiper: the grid leaks hang on the wiper.
    std::array<float, 4> shares;
};

struct AmpModel
{
    static constexpr std::size_t maxStages = 6;

    const char* type;
    const char* name;
    const char* group;
    const char* description;
    const char* defaultCab;

    float gainMinDb = 0.0f, gainMaxDb = 0.0f; // gain knob range before the first stage
    float inputHighPassHz;                    // tightens the lows into the preamp
    // Of the lead's voltage, the share on the first grid, where the socket's resistors and the grid's leak
    // are known from the drawing.
    float inputPasses = 1.0f;
    float brightDb;            // bright switch boost (0 = the amp has no bright switch)
    float brightFarads = 0.0f; // or the capacitor across its volume pot, where the drawing has one
    int stages;                // preamp stages, 1..maxStages
    std::array<PreampStage, maxStages> preamp;
    int stackAfter;                  // how many of them the tone controls follow
    int volumeAfter = 0;             // how many of them the gain knob follows
    bool volumeFollowsStack = false; // where both follow the same stage, which comes first
    // Where two volumes' wipers each reach the next grid through a resistor: that resistor. Each pot is then
    // loaded by the other's, so what one passes depends on where both are set.
    double mixerOhms = 0.0;
    double mixerFarads = 0.0; // a capacitor across the first volume's mixing resistor, which lets its highs by
    std::array<double, 2> volumeFeedFarads{}; // from each first tube to the top of its volume
    // One volume alone with capacitors small enough to shape the sound (dsp::OneVolume): its pot, and the
    // capacitor from its wiper to its foot. The one above then feeds it.
    double volumeOhms = 1.0e6, volumeFootFarads = 0.0;
    // Where the tone controls reach the phase inverter through a mixing resistor, beside another channel's
    // volume through one like it: that resistor. The other channel's pot is then part of what loads them.
    double stackMixOhms = 0.0;
    double mixedGridFarads = 0.0; // what the grid the two volumes meet at looks like to them
    // Where the two volumes meet on that grid with no resistors between, and one Tone pot hangs on it too
    // (dsp::TweedVolumes): that pot, the capacitor on its top and the one under it. The Treble knob is then
    // that pot, and the amp has no other tone controls. With one volume, the Tone's wiper is on the volume's
    // top: the first capacitor then leads past the volume and the second to ground.
    double tonePotOhms = 0.0, toneTopFarads = 0.0, toneFootFarads = 0.0;
    // With mixing resistors as well (dsp::MixedToneParts), the Tone pot goes from the grid they lead to down to
    // ground, the second capacitor from its wiper to ground, and the bright capacitor is across the volume.
    // Where the Tone's wiper is at ground instead (dsp::GroundedToneParts): the resistor from the pot's foot to
    // the volume's top. The first capacitor then leads from the plate to the Tone pot's top.
    double toneLinkOhms = 0.0;
    // Where each volume's wiper is on a triode of its own and the two share a plate resistor: that pair.
    // The tone controls that follow it have the Master on them, and the last stage comes after the Master.
    dsp::PlateMixerParts pair{};
    dsp::TwoPathToneParts tones{};
    // Bass and Treble as two pots each between a way up and a way down, ending on the volume
    // (dsp::TwoBandTone): the Gain knob is then that volume, and they follow the first stage.
    dsp::TwoBandToneParts twoBand{};
    // A lead channel in the place of stage `leadStage` (dsp::LeadChannel), with a gain pot of its own kind
    // after the first stage and tone controls with the Master on them after the last: the stage before the
    // channel feeds it, and the knobs are Gain, the Lead Master, the tone controls and the Master.
    dsp::LeadChannelParts lead{};
    dsp::GainPotParts gainPot{};
    dsp::TandemToneParts tandem{};
    static constexpr int leadStage = 2;
    // For a panel with `lowcut`: the capacitors its six-way switch puts in a row with the one in the power
    // stage's lead (`power.inputFarads`), one more at each step.
    std::array<double, 5> lowCutFarads{};
    // A capacitor from the last stage's plate to the far end of the Presence pot, where there is one: turned
    // down, the pot takes that stage's treble to ground instead of the feedback's.
    double presenceLeadFarads = 0.0;
    // The second input's own first tube, where the drawing gives its half different parts from the first's.
    dsp::TriodeStageParts secondValve{};
    dsp::ToneStack::Components stack{}; // the tone controls, unless there's an eq
    const ToneEq* eq = nullptr;
    const LowSwitch* lowSwitch = nullptr;           // for a panel with `lowboost`
    const ToneCut* cut = nullptr;                   // for a panel with Cut
    const SecondInput* secondInput = nullptr;       // for a panel with `volume2`: it joins before the tubes
    const SecondChannel* secondChannel = nullptr;   // for a panel with `volume2`: it joins after them
    const VibratoChannel* vibratoChannel = nullptr; // for a panel with `volume3`, `vibspeed`, `vibmode`, `vibrato`
    std::array<float, 3> midSwitchHz{};             // for a panel with a switch that moves Middle (`midfrequency`)
    float powerGainDb = 0.0f;         // drive into the power stage: at Master 10, or always on an amp with no Master
    dsp::PowerParts power{};          // or the power stage itself, on an amp worked out from its drawing
    dsp::SingleEndedParts onePower{}; // or that, where the drawing has one power tube
    float sag = 0.0f;                 // supply sag, 0..1, where the power stage isn't worked out
    // Its volume, treble, bass and middle pots' tapers, on an amp worked out from its drawing.
    std::array<Taper, 4> pots{};
    Taper masterPot = Taper::audio10;
    // A Presence pot in series with its capacitor, turned round: reverse-log on most, linear on some.
    Taper presencePot = Taper::audio10;
    double masterPotOhms = 0.0; // where the Master hangs on the tone controls, which it then loads
    float presenceHz, depthHz;
    float outputDb; // level trim so every amp sits at a similar level

    // The panel, left to right: the knobs this amp has, each with its printed name where that isn't
    // ours ("gain=Volume treble bass", an underscore for a space). A knob it lacks stays where its
    // circuit has it. Bright is shown only by an amp whose circuit has the capacitor; where the
    // circuit has it and the panel has no switch, it is always in.
    const char* panel = "gain bass middle treble presence depth master bright";
    int reverbInto = -1;                   // the stage its spring tank returns into, for a panel with Reverb
    const TremoloSpeeds* speeds = nullptr; // its tremolo's oscillator, for a panel with Speed and Intensity
    // The tremolo's lamp and light-dependent resistor, where the amp has them: they pull this channel down
    // before it meets the others. Without, the tremolo sways the drive into the power stage.
    const dsp::LampTremoloParts* lamp = nullptr;
    const BiasTremolo* biasTremolo = nullptr; // or what sways the power tubes' bias instead

    bool hasBright() const noexcept { return brightDb > 0.0f || brightFarads > 0.0f; }
    // Worked out from its drawing, part by part: the signal inside it is in volts.
    bool drawn() const noexcept { return preamp[0].valve.tube != nullptr; }
    bool hasLead() const noexcept { return lead.valve.tube != nullptr; }
    // The volumes solved as one network with what hangs on the grid they lead to.
    bool volumesMeet() const noexcept { return mixerOhms > 0.0 || tonePotOhms > 0.0 || volumeFootFarads > 0.0; }
    // Tone controls that are a network of their own, not the classic stack.
    bool ownTones() const noexcept
    {
        return tonePotOhms > 0.0 || tones.treblePotOhms > 0.0 || twoBand.bassPotOhms > 0.0 || hasLead();
    }
    // The share of the signal its volume pot passes at `turned`, 0..1, against the pot full up.
    float volumeShare(float turned) const noexcept
    {
        return drawn() ? potTaper(turned, pots[0]) : dsp::dbToGain((turned - 1.0f) * (gainMaxDb - gainMinDb));
    }
};

// The volume pot of every amp here whose drawing has a capacitor across it.
inline constexpr double volumePotOhms = 1.0e6;

// An amp's bright circuit with its volume at `turned`, 0..1. Switched off, or no such circuit: flat.
inline void setBright(dsp::Biquad& filter, const AmpModel& amp, bool on, float turned, double sampleRate) noexcept
{
    const float shelfDb = amp.brightDb * (1.0f - 0.8f * turned); // it matters less as the pot opens up
    // The share of the signal the pot passes. A capacitor across its upper part lets the highs by whole.
    const double passed = amp.volumeShare(turned);
    if (on && amp.brightFarads > 0.0f && passed < 0.999)
    {
        const double zeroHz = 1.0 / (2.0 * std::numbers::pi * (1.0 - passed) * volumePotOhms * amp.brightFarads);
        filter.setStep(sampleRate, zeroHz, zeroHz / passed);
    }
    else if (on && amp.brightFarads == 0.0f && shelfDb > 0.05f)
        filter.set(dsp::Biquad::Type::HighShelf, sampleRate, brightHz, brightQ, shelfDb);
    else
        filter.setBypass();
}

// What each of an amp's stages does to the signal, and how much it amplifies a small one. Worked out
// when the block is made, off the audio thread.
struct AmpCurves
{
    std::array<dsp::Curve, AmpModel::maxStages> stage;
    std::array<float, AmpModel::maxStages> gain{};
    std::array<double, AmpModel::maxStages> outputOhms{}; // of a stage worked out from its drawing
    dsp::Curve second;                                    // the second input's own first tube, where it has one
    double secondOutputOhms = 0.0;
};
AmpCurves curvesOf(const AmpModel& amp);

const std::vector<AmpModel>& ampModels(); // all of them, in browser order
const std::vector<AmpModel>& cleanAmps();
const std::vector<AmpModel>& crunchAmps();
const std::vector<AmpModel>& leadAmps();
const std::vector<AmpModel>& bassAmps();

// A parametric amp: input filter and bright switch, 1-4 preamp stages (tubes, or
// hard, even transistors), the tone controls wherever the circuit has them,
// presence/depth, and a power stage with sag. The non-linear part runs at 4x
// oversampling.
class AmpBlock final : public engine::Block
{
public:
    // Every knob an amp can have. Which ones it has, and in what order, is its model's.
    enum Param {
        Gain,
        Bass,
        Middle,
        Treble,
        Presence,
        Depth,
        Master,
        Bright,
        Reverb,
        Speed,
        Intensity,
        Cut,
        MidFrequency,
        LowBoost,
        Volume2,
        Volume3,
        VibSpeed,
        VibMode,
        Vibrato,
        Treble2,
        Bass2,
        Middle2,
        Bright2,
        Input,
        LowCut,
        LeadMaster,
        numParams
    };

    explicit AmpBlock(const AmpModel& model);
    ~AmpBlock() override;

    void prepare(const engine::PrepareSpec& spec) override;
    void reset() noexcept override;
    void process(float* const* io, int numChannels, int numSamples) noexcept override;
    int latencySamples() const noexcept override { return latency; }
    double tailSeconds() const noexcept override;
    void describe(nlohmann::json& j) const override;

    const AmpModel& model() const noexcept { return amp; }

    static constexpr int oversamplingFactor = 4;

private:
    struct Channel;
    void updateFilters() noexcept;
    void setTremolo() noexcept;
    void setLowSwitch(Channel& ch) noexcept;
    // A knob's position, 0..1, or `without` on an amp that hasn't got it.
    float knob(Param p, float without = 0.0f) const noexcept;
    void springs(const float* dry, int numSamples) noexcept;
    // The lead into the amp, at the base rate: the input high-pass, and what the springs hear.
    void inputs(float* const* io, int numChannels, int numSamples) noexcept;
    float volume(Param p) const noexcept;
    void feedStack() noexcept;
    void setVolumes(bool bright) noexcept;
    void setMixedTone(bool bright) noexcept;
    void setTwoVolumes(bool bright) noexcept;
    void mixStack(double otherTurned) noexcept;
    void setCut() noexcept;
    dsp::OneVolumeParts oneVolume() const noexcept;
    // An amp with a pair of triodes on one plate: its volumes, its tone controls and its Presence.
    void setPair(bool toneChanged) noexcept;
    // An amp with tone controls that end on its volume and a power stage whose splitter has the stage in front
    // straight on its grid: all its knobs.
    void setDirect() noexcept;
    // An amp with a lead channel between its tubes: all its knobs but Presence.
    void setLead() noexcept;
    // Its plates' swings as the networks after them take them, and the channel itself.
    void prepareLead();
    // Such an amp's controls where they come after `st` of the stages: the first grid's own load, the gain pot
    // after the first tube, the tone controls after the last.
    float leadControls(Channel& ch, int st, float v) noexcept
    {
        return st == 0            ? ch.input.process(v, 0.0f)
               : st == 1          ? ch.volumes.process(v, 0.0f)
               : st == amp.stages ? ch.tones.process(v, 0.0f) * stackRecovery
                                  : v;
    }
    void workInVolts() noexcept;
    float springsAt(int i) const noexcept;
    // Where the tone knobs stand in the stack: the share of the bass and treble pots in circuit.
    double bassShare(float turned) const noexcept;
    double trebleShare(float turned) const noexcept;
    double middleShare(float turned) const noexcept;
    // The other channels, from the guitar as it came in, brought up to the tubes' rate.
    void otherChannels(float* const* io, int numChannels, int numSamples) noexcept;
    float plugged(bool normalChannel) const noexcept;
    void tubes(Channel& ch, float* d, const float* joining, int n, bool last) noexcept;
    // Made once for each kind, so that only such an amp (`setDirect`, `setLead`) does its work.
    enum { plainAmp, directAmp, leadAmp };
    template <int kind> void tubesAs(Channel& ch, float* d, const float* joining, int n, bool last) noexcept;
    float toned(Channel& ch, float v, dsp::Ramp& master) noexcept;
    float voiced(Channel& ch, float x) noexcept;
    float powered(Channel& ch, float volts) noexcept;
    // Where the volume knob sits: it and its bright capacitor, and the second input.
    float atVolume(Channel& ch, float x, float in, float turned, float other) noexcept;

    const AmpModel& amp;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling, sideOversampling;
    std::unique_ptr<SideChannels> side;
    std::array<const float*, 2> joining{};
    double sampleRate = 48000.0, osRate = 192000.0;
    int latency = 0;

    struct Channel
    {
        dsp::OnePole inputHighPass;
        dsp::Biquad bright;
        dsp::Network volumes; // both volumes and their mixing resistors, where the amp is drawn with them
        dsp::PlateMixer pair;
        dsp::LeadChannel lead;
        dsp::Network input; // the first grid behind its resistor, on an amp with a lead channel
        dsp::Network tones; // the tone controls after such a pair, or the ones that end on the volume
        std::array<dsp::Biquad, 3> second;
        std::array<dsp::Biquad, 2> lowSwitch;
        std::array<dsp::OnePole, AmpModel::maxStages> shelf, coupling, dark;
        dsp::ToneStack stack;
        std::array<dsp::Biquad, 3> eq;
        dsp::Biquad presence, depth;
        dsp::OnePole cut;
        dsp::OnePole outputDc;
        dsp::EnvelopeFollower sagEnvelope;
        dsp::PowerSection power;
        dsp::SingleEnded onePower;
    };
    std::array<Channel, 2> channels;
    // Both sides fed the same and coming out the same: for how long, and whether one side's tubes now stand
    // for both.
    int alikeSamples = 0;
    bool asOne = false;
    AmpCurves curves;
    std::array<float, AmpModel::maxStages> shelfCut{};
    dsp::Ramp preGain, secondGain, powerGain, outputGain, reverbGain, swayDepth, sendGain;
    dsp::Ramp masterGain;                        // a Master that sits on the tone controls with a stage after it
    std::array<dsp::StageAtRest, 2> leadFront{}; // the two stages in front of a lead channel
    float stackRecovery = 1.0f, pastCut = 1.0f;  // how much of the treble gets past Cut
    // A sample as the amp's first part takes it, the side channels as they join, and the level the
    // springs work at: in volts on an amp worked out from its drawing.
    dsp::ToneStack::Components stack{}; // the amp's, with what feeds and loads it where that is known
    float inScale = 1.0f, sideScale = 1.0f, tankVolts = 1.0f, returnScale = 1.0f, stackPasses = 1.0f;
    bool stackBeforeVolume() const noexcept
    {
        return amp.stackAfter < amp.volumeAfter || (amp.stackAfter == amp.volumeAfter && amp.volumeFollowsStack);
    }
    std::array<int, numParams> at{};
    std::array<float, numParams> lastKnobs{};

    // The tank is fed at the base rate and heard a sample late, so its return
    // can be drawn between two samples at the tubes' rate.
    std::unique_ptr<SpringReverbPedal> tank;
    std::vector<float> wet, wetRight;
    float wetBefore = 0.0f;
    // The tremolo's oscillator: a point going round a circle.
    float swayCos = 1.0f, swaySin = 0.0f, swayStepCos = 1.0f, swayStepSin = 0.0f;
    dsp::LampTremolo lamp;
    float lampOnAbove = 1.0f; // the lamp is lit while the oscillator's point is past this
};

} // namespace openrig::gear
