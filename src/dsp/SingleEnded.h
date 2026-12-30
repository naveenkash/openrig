#pragma once

#include "dsp/Curve.h"
#include "dsp/SpeakerLoad.h"
#include "dsp/Tube.h"

#include <compare>
#include <memory>
#include <vector>

namespace openrig::dsp {

// The back half of a small amp with one power tube, as its drawing gives it: a triode whose cathode resistor
// has no capacitor across it, where a share of the speaker's voltage comes back; a capacitor from its plate to
// the power tube's grid; that tube standing on its own cathode resistor, all of its current through the
// whole primary of the output transformer; and the supply it draws on.
struct SingleEndedParts
{
    const Tube* driver = nullptr;
    double driverSupplyVolts = 0.0, driverPlateOhms = 0.0, driverCathodeOhms = 0.0;
    double driverSourceOhms = 0.0; // what its grid is fed through
    double feedbackOhms = 0.0;     // from the speaker to that cathode; none where this is left empty

    double couplingFarads = 0.0, leakOhms = 0.0;
    const Tube* tube = nullptr;
    double cathodeOhms = 0.0, cathodeFarads = 0.0;
    double supplyVolts = 0.0;
    // The screen's own supply: it rests this far under the plate's, through a resistor (so it falls further
    // when the screen draws more) and with a capacitor of its own.
    double screenDropVolts = 0.0, screenFeedOhms = 0.0, screenFarads = 0.0;
    // The transformer: its load on the plate, its primary's inductance (the tube's steady current runs
    // through it, so it is small, and it is what loses the lows), and the copper's own resistance.
    double primaryOhms = 0.0, primaryHenries = 0.0;
    double primaryWindingOhms = 0.0, secondaryWindingOhms = 0.0;
    double loadOhms = 8.0;  // what the transformer's tap is for
    SpeakerParts speaker{}; // what hangs on it; a plain resistor of that many ohms where this is left empty

    double supplyOhms = 0.0; // volts the supply loses for each amp more it gives
    double reservoirFarads = 0.0;

    auto operator<=>(const SingleEndedParts&) const = default;
};

// What that circuit does, worked out once from its parts, off the audio thread.
struct SingleEndedSolved
{
    explicit SingleEndedSolved(const SingleEndedParts& parts);

    SingleEndedParts parts;
    Curve driverSwing; // the driver's plate about its rest, by the swing on its grid less what comes back
    double driverGain = 0.0, driverOhms = 0.0, driverPlateVolts = 0.0, driverCathodeVolts = 0.0;
    double back = 0.0;         // the share of the speaker's voltage that lands under the driver
    double cathodeVolts = 0.0; // where the power tube's cathode rests
    double plateAmps = 0.0, screenAmps = 0.0, screenVolts = 0.0; // at rest; the screen against ground
    double turns = 0.0;                                          // of the primary to the secondary
    Curve gridDrop; // volts the power tube's grid loses once it takes current

    // What the grid and screen send towards the plate, and what the screen takes, by both their voltages
    // against the cathode.
    float sent(float grid, float screen) const noexcept { return read(sending, grid, screen); }
    float screenTakes(float grid, float screen) const noexcept { return read(taking, grid, screen); }
    // The share of that the plate takes at its own voltage, and how fast that grows with it.
    struct Share
    {
        float taken, slope;
    };
    Share share(float plate) const noexcept;

private:
    static constexpr std::size_t grids = 1024, screens = 17, plates = 4096;
    static constexpr float highestGrid = 10.0f;
    float read(const std::vector<float>& table, float grid, float screen) const noexcept;
    std::vector<float> sending, taking, shares;
    float lowestGrid = 0.0f, perGridVolt = 1.0f, lowestScreen = 0.0f, perScreenVolt = 1.0f, perPlateVolt = 1.0f;
};

// One channel of sound through it: what remembers is the coupling capacitor, the cathode's and the screen's
// capacitors, the supply, the transformer's inductance and the speaker.
class SingleEnded
{
public:
    void prepare(std::shared_ptr<const SingleEndedSolved> circuit, double sampleRate);
    void reset() noexcept;
    // Volts in at the far end of what feeds the driver's grid, volts across the speaker out.
    float process(float volts) noexcept;
    float supplyVolts() const noexcept { return supply; }
    float cathodeVolts() const noexcept { return static_cast<float>(circuit->cathodeVolts) + cathodeRise; }

private:
    struct Step
    {
        float speaker, charging, grid, screen, amps, across, through;
    };
    Step at(float drive, float from) const noexcept;

    std::shared_ptr<const SingleEndedSolved> circuit;
    float charge = 0.0f;                         // volts on the coupling capacitor beyond what it rests at
    float cathodeRise = 0.0f, screenLost = 0.0f; // volts beyond rest: the cathode up, the screen's supply down
    float supply = 0.0f, openVolts = 0.0f;
    float coilAmps = 0.0f, acrossBefore = 0.0f; // through the primary's inductance, and the volts across it
    float amps = 0.0f, ampsBefore = 0.0f;       // the plate's, the last two samples
    float heard = 0.0f, heardBefore = 0.0f, slope = 0.0f;
    float restDrawn = 0.0f, restScreenAmps = 0.0f; // as the tables give them, so rest is exactly rest
    SpeakerLoad speaker;
    float speakerHeld = 0.0f;
    // For a sample: the amps the primary's inductance takes for a volt across it, the same for all that
    // hangs on the plate, and the secondary's circuit in ohms.
    float coilPerVolt = 0.0f, loadPerVolt = 0.0f, secondaryOhms = 0.0f;
    float perCharge = 0.0f, perSupply = 0.0f, perCathode = 0.0f, perCathodeOhm = 0.0f, perScreen = 0.0f;
    float leakShare = 0.0f;
};

} // namespace openrig::dsp
