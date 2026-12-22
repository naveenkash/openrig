// The list of every gear model OpenRig ships, in browser order.
#include "gear/IrCabBlock.h"
#include "gear/NamAmpBlock.h"
#include "gear/Registry.h"
#include "gear/amps/AmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "gear/racks/RackSynth.h"
#include "gear/racks/RackTone.h"
#include "gear/racks/Racks.h"
#include "gear/stomps/DrivePedals.h"
#include "gear/stomps/EchoPedals.h"
#include "gear/stomps/ModPedals.h"
#include "gear/stomps/Stomps.h"
#include "gear/stomps/VoicePedals.h"

namespace openrig::gear {

namespace {
template <typename T> GearInfo stomp(std::string name, std::string group, std::string description)
{
    return {T::typeName,      std::move(name),        Category::Stomp,
            std::move(group), std::move(description), [](engine::Services) { return std::make_shared<T>(); }};
}

template <typename T> GearInfo rack(std::string name, std::string group, std::string description)
{
    return {T::typeName,      std::move(name),        Category::Rack,
            std::move(group), std::move(description), [](engine::Services) { return std::make_shared<T>(); }};
}

// Every pedal of one circuit, from its table of models.
template <typename Pedal, typename Model>
void addPedals(Registry& r, const std::vector<Model>& models, const char* group)
{
    for (const auto& m : models)
        r.add({m.type, m.name, Category::Stomp, group, m.description,
               [&m](engine::Services) { return std::make_shared<Pedal>(m); }});
}

// Stomps, in the reference app's browser order: dynamics, drive, EQ, filter,
// modulation, pitch, delay, reverb, volume.
void registerStomps(Registry& r)
{
    r.add(stomp<NoiseGateBlock>("Noise Gate", "Dynamics", "Silences hum and hiss between notes."));
    r.add(stomp<CompressorBlock>("Compressor", "Dynamics", "Evens out dynamics and adds sustain."));
    r.add(stomp<OverdriveBlock>("Overdrive", "Distortion", "Warm, mid-forward drive that stacks well into an amp."));
    addPedals<DrivePedal>(r, driveModels(), "Distortion");
    r.add(stomp<GraphicEqBlock>("Graphic EQ", "EQ", "Five-band graphic EQ with level."));
    r.add(stomp<AcousticPedal>("Acoustic Body", "EQ", "Turns an electric guitar's pickup into a wooden body."));
    r.add(stomp<WahBlock>("Wah", "Filter", "Classic swept wah, played by pedal or by your picking (Auto)."));
    r.add(stomp<EnvelopeFilterPedal>(
        "Envelope Filter", "Filter", "A filter that opens or closes with how hard you pick."));
    r.add(stomp<ChorusBlock>("Chorus", "Modulation", "Lush stereo chorus."));
    addPedals<SweptDelayPedal>(r, sweptDelayModels(), "Modulation");
    addPedals<PhaserPedal>(r, phaserModels(), "Modulation");
    r.add(stomp<TremoloPedal>("Tremolo", "Modulation", "Smooth, lopsided or choppy tremolo, free or in time."));
    r.add(stomp<OctaverPedal>("Octaver", "Pitch", "One and two octaves below, and a rough one above."));
    r.add(stomp<HarmonyPedal>("Harmony", "Pitch", "Two harmony voices that stay in your key."));
    r.add(stomp<PitchBendPedal>("Pitch Bend", "Pitch", "Bends the pitch under your foot, up or down two octaves."));
    r.add(stomp<DelayBlock>("Delay", "Delay", "Echo with tempo sync, tone and ping-pong."));
    addPedals<EchoPedal>(r, echoModels(), "Delay");
    r.add(stomp<ReverbBlock>("Reverb", "Reverb", "Stereo room-to-hall reverb."));
    r.add(stomp<SpringReverbPedal>("Spring Reverb", "Reverb", "The splash and boing of an amp's spring tank."));
    r.add(stomp<VolumePedalBlock>("Volume Pedal", "Volume", "Volume pedal with audio or linear taper."));
    r.add(stomp<SwellPedal>("Swell", "Volume", "Fades each note in, like a bow instead of a pick."));
}

// Studio rack effects (F19), in browser order.
void registerRacks(Registry& r)
{
    using namespace racks;
    r.add(rack<FetCompressor>(
        "FET Compressor", "Dynamics", "Fast, punchy compressor with fixed threshold and an all-ratios mode."));
    r.add(rack<OptoLeveler>("Opto Leveler", "Dynamics", "Smooth optical leveling with a program-dependent release."));
    r.add(rack<TubeCompressor>("Vari-Mu Compressor", "Dynamics", "Tube bus compressor whose ratio rises as it works."));
    r.add(rack<BusLimiter>("Bus Limiter", "Dynamics", "Look-ahead brickwall limiter for the master bus."));
    r.add(rack<ParametricEq>("Parametric EQ", "EQ", "Four bands plus low and high cut filters."));
    r.add(rack<GraphicEq10>("Graphic EQ 10", "EQ", "Ten-band octave graphic EQ."));
    r.add(rack<ProgramEq>("Program EQ", "EQ", "Passive tube program EQ: boost and cut the same lows at once."));
    r.add(rack<MultiFilter>("Multi Filter", "Filter", "Resonant multimode filter swept by an LFO or your playing."));
    r.add(rack<Phaser>("Studio Phaser", "Modulation", "Four to twelve stage stereo phaser with feedback."));
    r.add(rack<Flanger>("Studio Flanger", "Modulation",
                        "Stereo through-zero style flanger with positive or negative feedback."));
    r.add(rack<Ensemble>("Ensemble", "Modulation", "Multi-voice stereo chorus ensemble."));
    r.add(rack<Rotary>("Rotary Speaker", "Modulation", "Spinning horn and drum with slow, fast and brake."));
    r.add(rack<AutoPan>("Auto-Pan", "Modulation", "Auto-pan or tremolo, free or synced to tempo."));
    r.add(rack<RingModulator>("Ring Modulator", "Modulation", "Ring modulation with a swept carrier."));
    r.add(rack<StereoDelay>("Stereo Delay", "Delay", "Independent left and right delays with cross-feedback."));
    r.add(rack<TapeEcho>("Tape Echo", "Delay", "Three-head tape echo with wow, flutter and saturation."));
    r.add(rack<PlateReverb>("Plate Reverb", "Reverb", "Dense, bright studio plate."));
    r.add(rack<HallReverb>("Hall Reverb", "Reverb", "Large concert hall with bass multiplier and width."));
    r.add(rack<RoomReverb>("Room Reverb", "Reverb", "Small to medium room with early reflections."));
    r.add(rack<ShimmerReverb>("Shimmer Reverb", "Reverb", "Long reverb whose tail climbs in pitch."));
    r.add(rack<ReverseReverb>("Reverse Reverb", "Reverb", "A swell of reflections that stops dead."));
    r.add(rack<PitchShift>("Pitch Shifter", "Pitch", "Shift up or down two octaves, with feedback."));
    r.add(rack<TapeSaturator>("Tape Machine", "Colour", "Tape saturation, head bump and roll-off by tape speed."));
    r.add(rack<StereoEnhancer>("Stereo Enhancer", "Colour", "Width, mono lows and Haas widening."));
    r.add(rack<BitCrusher>(
        "Bit Crusher", "Colour", "Lowers the sample rate and the word length for a gritty, digital sound."));
    r.add(rack<TransientShaper>("Transient Shaper", "Dynamics",
                                "Louder or softer pick attack, longer or shorter tails, at any playing level."));
    r.add(rack<RhythmGate>("Rhythm Gate", "Modulation", "Chops the sound in time with the tempo."));
    r.add(rack<NoiseFloor>("Noise Floor", "Colour", "Adds hiss and mains hum at a level you set."));
    r.add(rack<Resonator>("Resonator", "Filter", "Six tuned resonators that ring at the notes of a chord."));
    r.add(rack<GrainDelay>(
        "Grain Delay", "Delay", "A delay whose repeats are cut into grains: pitched, scattered, reversed or frozen."));
    r.add(rack<GrainScrub>("Grain Scrub", "Pitch",
                           "Hold the last moment and play it over, backwards or forwards, at any speed and pitch."));
    r.add(
        rack<Slicer>("Slicer", "Modulation", "Plays each bar's eight steps in another order, in time with the tempo."));
    r.add(rack<Stutter>("Stutter", "Modulation",
                        "Catches the next beat when switched on and repeats it until switched off."));
    r.add(rack<ConsoleEq>("Console EQ", "EQ", "A mixing desk's channel: stepped, broad curves and a warm drive."));
    r.add(rack<StepFilter>("Step Filter", "Filter", "A filter that jumps through eight cutoffs in time."));
    r.add(rack<FormantFilter>("Formant Filter", "Filter", "Makes the sound talk, from one vowel to another."));
    r.add(rack<AudioModulator>("Audio Modulator", "Modulation",
                               "Amplitude or frequency modulation at audio rates: bells, growls and robots."));
    r.add(rack<Saturator>("Saturator", "Colour", "Tube, transistor, transformer or folded harmonics."));
    r.add(rack<CassetteDeck>("Cassette Deck", "Colour", "A worn tape deck: narrow, wavering, with hiss and dropouts."));
}
} // namespace

void registerAllGear(Registry& r)
{
    registerStomps(r);

    // Amps, grouped by type as in the reference app: clean, crunch, lead, bass.
    for (const auto& m : ampModels())
        r.add({m.type, m.name, Category::Amp, m.group, m.description,
               [&m](engine::Services) { return std::make_shared<AmpBlock>(m); }});
    r.add({NamAmpBlock::typeName, "Capture Amp", Category::Capture, "Captures",
           "Plays any Neural Amp Modeler (.nam) capture of an amp or pedal.",
           [](engine::Services s) { return std::make_shared<NamAmpBlock>(s); }});
    for (const auto& c : builtInCabs())
        r.add({c.type, c.name, Category::Cab, c.group, c.description,
               [&c](engine::Services s) { return std::make_shared<BuiltInCabBlock>(s, c.type, c.design); }});
    r.add({IrCabBlock::typeName, "IR Loader", Category::Cab, "Custom IR",
           "Loads your own cabinet impulse responses (.wav).",
           [](engine::Services s) { return std::make_shared<IrCabBlock>(s); }});

    registerRacks(r);
}

} // namespace openrig::gear
