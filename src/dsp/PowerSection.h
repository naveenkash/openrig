#pragma once

#include "dsp/Curve.h"
#include "dsp/DirectDriver.h"
#include "dsp/SpeakerLoad.h"
#include "dsp/Tube.h"

#include <array>
#include <compare>
#include <memory>
#include <vector>

namespace openrig::dsp {

// The back half of a push-pull amp as its drawing gives it: a long-tailed pair that splits the signal,
// a capacitor from each of its plates to a power tube's grid, the power tubes into the two halves of the
// output transformer, a share of the speaker's voltage fed back to the pair, and the supply they draw on.
struct PowerParts
{
    const Tube* inverter = nullptr;
    double inverterSupplyVolts = 0.0;
    double inverterPlateOhms = 0.0, inverterOtherPlateOhms = 0.0; // the side the signal enters, then the other
    double inverterCathodeOhms = 0.0, tailOhms = 0.0;
    double inverterSourceOhms = 0.0; // what its grid is fed through
    // The capacitor in that lead and the grid's leak to the top of the tail resistor, where the drawing has
    // them between the last mixing resistors and the grid. With no capacitor, the voltage in is the grid's.
    double inputFarads = 0.0, inverterLeakOhms = 0.0;
    // The capacitor that ties the pair's other grid to the feedback, with a leak like the first grid's to the
    // same point. Below the pitch those two set, both grids ride the tail together.
    double otherGridFarads = 0.0;
    // Where both grids are held at a steady voltage made elsewhere, each through a leak of its own, and the
    // pair has only the tail under its cathodes: that voltage. The entering grid's leak then ends on
    // something that doesn't move, and the grid has only what the leak leaves of the lead.
    double inverterGridVolts = 0.0;
    // Some amps split the signal with one triode instead, a resistor on its plate and as much under its
    // cathode (`inverterPlateOhms`, then `inverterCathodeOhms` and `tailOhms` below it, the grid's leak to
    // where those two meet). The stage before it then takes both the signal and the feedback, which lands
    // on a small resistor under its bypassed cathode resistor: these are that stage, and the capacitor and
    // leak above are then the splitter's own. Left empty, the pair is long-tailed.
    const Tube* driver = nullptr;
    double driverSupplyVolts = 0.0, driverPlateOhms = 0.0, driverCathodeOhms = 0.0, driverFootOhms = 0.0;
    // Other amps have no splitter at all: the stage in front feeds the first power tube's grid straight from
    // its plate, and a second stage turns over a small share of what stands on that grid, taken where this
    // many ohms of the grid's leak are left under it, to feed the second power tube. The voltage in is then
    // the first plate's swing with nothing hung on it, `inverterSourceOhms` what that plate looks like, and
    // the second stage is `inverter` on `inverterOtherPlateOhms` and `inverterCathodeOhms`, no capacitor
    // across the last. What comes out of the two sides is only as even as those parts make it.
    double tapOhms = 0.0;
    // A plate that feeds a power tube's grid from a stage with a small capacitor across its cathode resistor
    // looks like `inverterSourceOhms` only above that capacitor's corner. Below it the plate looks like this
    // many ohms more, which is the same as these ohms standing in the plate's lead with this capacitor across
    // them: the coupling capacitor charges and drains through both.
    double sourceRiseOhms = 0.0, sourceRiseFarads = 0.0;

    // Where that stage's plate is straight on the splitter's grid instead, with no capacitor between, and the
    // feedback comes through `feedbackOhms` onto a cathode nothing holds still (dsp::DirectDriver): the
    // capacitor across its plate resistor, the resistor in its grid's lead (`inputFarads` is then the
    // capacitor before that) and that grid's leak to ground, and the pot beside its cathode resistor with the
    // capacitor from the pot's wiper to ground.
    double driverPlateFarads = 0.0, driverLeadOhms = 0.0, driverLeakOhms = 0.0;
    double driverGridFarads = 0.0; // the tube's own, from its grid to its plate
    double drivePotOhms = 0.0, driveFarads = 0.0;
    constexpr bool direct() const noexcept { return driver != nullptr && driverLeadOhms > 0.0; }
    double platesFarads = 0.0; // a capacitor from one of the pair's plates to the other, where there is one
    double couplingFarads = 0.0, leakOhms = 0.0, stopperOhms = 0.0;
    double otherLeakOhms = 0.0; // the second power tube's own leak, where the drawing gives it another
    double biasVolts = 0.0;     // on the power tubes' grids, negative
    // Where the power tubes bias themselves instead: the resistor all their cathodes share and the capacitor
    // across it. The bias is then what their own current drops across it, and it grows as they are driven.
    double cathodeOhms = 0.0, cathodeFarads = 0.0;

    const Tube* tube = nullptr;
    int perSide = 1;
    double supplyVolts = 0.0, screenOhms = 0.0;
    // The screens' own supply, where they have one: it rests this far under the plates', through a resistor
    // they share (so it falls further when they draw more) and with a capacitor of its own.
    // With no capacitor after that resistor, the screens' supply follows what they draw at once.
    double screenDropVolts = 0.0, screenFeedOhms = 0.0, screenFarads = 0.0;
    // Where the screens hang on taps of the output transformer instead: the share of each half of the
    // primary between its centre and the tap, so the screens follow that much of the plates' swing.
    double screenTap = 0.0;
    double plateLeadOhms = 0.0;                                  // a resistor in each plate's own lead
    double primaryOhms = 0.0;                                    // the load, plate to plate
    double primaryWindingOhms = 0.0, secondaryWindingOhms = 0.0; // the copper's own resistance
    double loadOhms = 8.0;                                       // what the transformer's tap is for
    SpeakerParts speaker{}; // what hangs on it; a plain resistor of that many ohms where this is left empty

    double feedback = 0.0; // the share of the speaker's voltage on the pair's other grid, or under the driver
    // Where the feedback lands on a resistor big enough to matter, under the pair's tail (a Presence pot):
    // that resistor, the one the feedback comes through, and the capacitor from the pot's wiper to ground.
    // The share above is then worked out from these.
    double tailFootOhms = 0.0, feedbackOhms = 0.0, presenceFarads = 0.0;
    // Where the Presence pot is in series with that capacitor, the two together across the resistor.
    double presencePotOhms = 0.0;
    // A resistor between that pot's wiper and ground, in series with whatever of the pot is left.
    double presenceStopOhms = 0.0;
    // A resistor and capacitor in a row from where the feedback lands to ground, always there.
    double feedbackShuntOhms = 0.0, feedbackShuntFarads = 0.0;
    // Volts on the winding the feedback is taken from for each one across the speaker.
    double feedbackTurns = 1.0;

    double supplyOhms = 0.0; // volts the supply loses for each amp more it gives
    double reservoirFarads = 0.0;

    double otherLeak() const noexcept { return otherLeakOhms > 0.0 ? otherLeakOhms : leakOhms; }

    auto operator<=>(const PowerParts&) const = default;
};

// What that circuit does, worked out once from its parts, off the audio thread.
struct PowerSolved
{
    explicit PowerSolved(const PowerParts& parts);

    // As given, but with tubes that bias themselves the bias and the supply are the ones their cathodes
    // see at rest: the supply less what the cathodes stand at, and as much on the grids, negative.
    PowerParts parts;
    double cathodeVolts = 0.0; // where the shared cathodes rest, where they have a resistor under them
    // The pair's two plates with nothing hung on them, for a swing at the far end of its source resistance.
    Curve inverterPlate, inverterOtherPlate;
    Curve inverterGridAmps; // what the entering grid takes, by the same swing
    // With one triode splitting: the plate's swing of the stage in front, by the swing on its grid. The
    // three curves above then go by what that plate asks of the splitter's grid, and the current is what
    // charges the capacitor between the two.
    Curve driverSwing;
    // Or, with that stage's plate straight on the splitter's grid, its tube: the three curves then go by the
    // grid's own volts beyond where that plate rests it.
    TriodeTable driverTube;
    // The grid's leak ends on the tail, which follows the grid most of the way: to a signal it is this big.
    double leakSeenOhms = 0.0;
    // With a resistor under the tail: the volts it rests at, and the resistor from the entering grid to its
    // top that the tail's current is the same as.
    double footVolts = 0.0, tailSeenOhms = 0.0;
    double inverterCathodeVolts = 0.0, inverterGain = 0.0; // at rest; of the entering side, as it drives the power tube
    double plateOhms = 0.0, otherPlateOhms = 0.0;          // what each plate looks like to what hangs on it
    // Volts a power tube's grid loses once it takes current, and the resistance it takes it through: for the
    // tube the entering plate feeds, then the other.
    Curve gridDrop, gridDropOther;
    double gridOhms = 0.0, gridOhmsOther = 0.0;

    // The two sides' plate currents, and the voltage across each half of the transformer's primary.
    struct Sides
    {
        float amps = 0.0f, otherAmps = 0.0f, across = 0.0f;
    };
    // Where they settle with these grids and this supply, when what hangs on the transformer looks to a
    // half of its primary like `ohms` with `held` volts in series. Found by steps from `from`, which is
    // where they were a moment ago. `screensFrom` is what the screens would be fed from at rest: the supply,
    // less whatever more their shared resistor has lost since.
    // `tries` bounds the work: one is enough for a first look that a second one refines.
    static constexpr int passes = 8;
    Sides pair(float grid, float otherGrid, float supply, float screensFrom, float ohms, float held, Sides from,
               int tries = passes) const noexcept;
    float tap = 0.0f; // the screens' share of a half of the primary, where they hang on its taps
    // What the screens of both sides take. With the screens on taps, each side's follow `across`.
    float screenAmps(float grid, float otherGrid, float screensFrom, float across = 0.0f) const noexcept;
    double turns = 0.0;                          // of a half of the primary to the secondary
    double idleAmps = 0.0, idleScreenAmps = 0.0; // drawn at rest: in all, and by the screens
    double powerGain = 0.0; // speaker volts for a volt between the grids, at rest, into a plain resistor

private:
    void solvePair();
    void solveSplit();
    void solveTurnedOver();
    void solveCathode();
    void solveGridDrop();
    void solvePowerTubes();
    template <bool tapped>
    Sides meet(float grid, float otherGrid, float supply, float screensFrom, float ohms, float held, Sides from,
               int tries) const noexcept;
    std::size_t supplies = 5;
    // The share of what a side's grid sends that gets through its plate and copper, by the voltage across
    // both (squeezed into 0..1 as x / (x + squeeze), x in knee voltages) and by how much is being sent.
    static constexpr std::size_t squeezed = 513, coppers = 49;
    static constexpr float squeeze = 4.0f;
    std::vector<float> taken;
    float perSent = 0.0f, perKnee = 0.0f; // steps of that table for an amp sent, and knee voltages for a volt
    struct Side
    {
        float amps, slope;
    };
    Side side(float sending, float volts) const noexcept;
    static constexpr float highestGrid = 10.0f; // a grid's own current holds it under this
    // A side's tubes by their grid's voltage (`steps` of it from `lowestGrid`) at each of the supply
    // voltages, the middle one the amp's own: what they send towards the plate, and what their screens
    // take through their resistors.
    static constexpr std::size_t steps = 2048;
    std::vector<float> sent, screens;
    // Where a grid and a supply fall in those tables.
    struct Place
    {
        std::size_t at;
        float along, alongSupply;
    };
    Place place(float grid, float supply) const noexcept;
    static float read(const std::vector<float>& table, Place p) noexcept;
    // The same, and how fast it rises with the supply.
    struct Reading
    {
        float amps, rise;
    };
    Reading reading(const std::vector<float>& table, Place p) const noexcept;
    float lowestGrid = 0.0f, perGridVolt = 1.0f, supplyFrom = 0.0f, supplyStep = 1.0f;
};

std::shared_ptr<const PowerSolved> solved(const PowerParts& parts);

// One channel of sound through it: what remembers is each coupling capacitor's charge and the supply.
class PowerSection
{
public:
    void prepare(std::shared_ptr<const PowerSolved> circuit, double sampleRate);
    void reset() noexcept;
    // Volts in at the far end of what feeds the pair's grid, volts across the speaker out.
    float process(float volts) noexcept;
    // The same for a pair whose grids are held from elsewhere (`inverterGridVolts`).
    float processHeld(float volts) noexcept;
    // For a splitter with the stage in front straight on its grid (`driverLeadOhms`): volts in are the swing
    // of the plate before that stage's lead. The lead's capacitor, and the resistance of the plate feeding it;
    // how far the pot beside its cathode is turned up.
    float processDirect(float volts) noexcept;
    void setLead(double farads, double sourceOhms) noexcept { direct.setLead(farads, sourceOhms); }
    void setDrive(double share) noexcept { direct.setDrive(share); }
    // For such a pair, where the Presence pot's wiper stood a sample ago for what the feedback does to it,
    // as the same volts `processHeld` takes: whatever else hangs on the pot's far end rides on this.
    float presenceWiper() const noexcept { return wiper; }
    // Moves the power tubes' bias by this much, as a tremolo wired to their grid leaks does.
    void swayBias(float volts) noexcept { biasMoved = volts; }
    // How much of the resistor under the tail the Presence capacitor is across: none of it to all of it.
    // With the pot in series with the capacitor: how much of the pot is turned out.
    void setPresence(double share) noexcept;
    float supplyVolts() const noexcept { return supply; }
    // The pair's grid leak as a signal sees it.
    double leakSeenOhms() const noexcept { return circuit->leakSeenOhms; }
    double inverterGain() const noexcept { return circuit->inverterGain; } // the entering side's, at rest
    // Where self-biased power tubes' cathodes stand now.
    float cathodeVolts() const noexcept { return static_cast<float>(circuit->cathodeVolts) + cathodeRise; }

private:
    struct Step
    {
        float speaker, charging, chargingOther;
        float into;            // what was asked of the splitter's grid
        float betweenPlates;   // where the capacitor from plate to plate is headed, in volts
        float grid, otherGrid; // of the two sides' power tubes
        PowerSolved::Sides sides;
    };
    Step at(float difference, PowerSolved::Sides from, int tries) const noexcept;
    Step past(float into, PowerSolved::Sides from, int tries) const noexcept;
    void settle(const Step& two) noexcept;
    template <bool held> float run(float volts) noexcept;
    void setHeldPresence(double share) noexcept;

    std::shared_ptr<const PowerSolved> circuit;
    float charge = 0.0f, chargeOther = 0.0f; // volts on each coupling capacitor beyond what it rests at
    // The capacitor in the grid's lead: its volts, the share of what is left that reaches the grid past the
    // leak, and how fast an amp charges it.
    float inputCharge = 0.0f, inputShare = 1.0f, perInput = 0.0f, perLeak = 0.0f;
    // The grid's own steady stand-off from the other grid, which the leak drains at its plain resistance:
    // those volts, how fast they follow, and the leak's extra current for each.
    float steadyGrid = 0.0f, perSteady = 0.0f, steadyLeak = 0.0f;
    // The feedback: the share of the speaker's voltage that comes back at once, and how much of the grid's
    // lead is left once the tail's own current has lifted the resistor under it. A Presence capacitor holds
    // the rest back for a while: those volts, how fast they follow, and what they follow.
    float backShare = 0.0f, inputGain = 1.0f, footLag = 0.0f, perFoot = 0.0f, lagPerSpeakerVolt = 0.0f,
          lagPerGridVolt = 0.0f;
    // With the grids held from elsewhere, two capacitors hang on the point the feedback lands on: the
    // Presence pot's and one that is always there. Each holds some volts back; what the pair of them keeps
    // from one sample to the next, and what the speaker's and the grid's volts add.
    float otherLag = 0.0f;
    std::array<float, 4> lagKept{}, lagGained{};
    float wiper = 0.0f;
    std::array<float, 4> wiperPer{};  // for the speaker's volts, the grid's, and the two capacitors' holds
    double rate = 0.0;                // samples a second
    PowerSolved::Sides sides, before; // where the power tubes were a sample ago, and the one before
    float supply = 0.0f, heard = 0.0f, heardBefore = 0.0f, slope = 0.0f;
    SpeakerLoad speaker;
    // The speaker this sample: so many volts for each amp between the two sides (`perAmp`), and `speakerHeld`
    // more from what it remembers. `seenOhms` is the first of those as a half of the primary sees it.
    float speakerHeld = 0.0f, seenOhms = 0.0f, perAmp = 0.0f;
    float perCharge = 0.0f, perSupply = 0.0f, openVolts = 0.0f;
    float biasMoved = 0.0f;
    // The capacitor from plate to plate: its volts beyond rest, how fast it gets where it is headed, and the
    // share of what it passes that each plate gives up.
    float plateCharge = 0.0f, perPlates = 0.0f, plateGives = 0.0f, otherPlateGives = 0.0f;
    float splitCharge = 0.0f, perSplit = 0.0f; // volts on the capacitor before the splitter's grid, beyond rest
    float screenLost = 0.0f, perScreen = 0.0f; // volts the screens' shared resistor has lost beyond rest
    // Volts the shared cathodes have risen beyond rest, how fast an amp lifts them, and their resistor.
    float cathodeRise = 0.0f, perCathode = 0.0f, perCathodeOhm = 0.0f;
    float leakShare = 0.0f, leakShareOther = 0.0f;
    DirectDriver direct;
    float loop = 0.0f;     // with it: how much more comes out of the speaker for each volt more taken to be there
    float tapShare = 0.0f; // of the first power tube's grid, what the stage that turns it over is given
    float rise = 0.0f, perRise = 0.0f, riseKept = 1.0f; // across `sourceRiseOhms`, and how it moves in a sample
};

} // namespace openrig::dsp
