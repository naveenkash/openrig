#pragma once

#include <complex>
#include <string>
#include <vector>

namespace openrig::dsp {

// McLeod Pitch Method (McLeod & Wyvill, "A smarter way to find pitch",
// 2005): the normalised square difference function, computed through an
// FFT autocorrelation, then the first key maximum above 0.9 of the highest
// one, refined by parabolic interpolation. Off the audio thread only: it
// allocates in prepare() and takes about a millisecond per window.
class PitchDetector
{
public:
    struct Result
    {
        double hz = 0.0;      // 0 when no pitch was found
        double clarity = 0.0; // 0..1, how periodic the window is
        double rms = 0.0;
    };

    // Window length in samples (a power of two is fastest); finds pitches
    // from minHz to maxHz.
    void prepare(double sampleRate, int windowSize, double minHz = 25.0, double maxHz = 1600.0);
    int windowSize() const noexcept { return size; }

    // Analyses exactly windowSize() samples.
    Result analyse(const float* samples);

private:
    double rate = 48000.0;
    int size = 0;
    int minLag = 2, maxLag = 2;
    std::vector<std::complex<double>> spectrum;
    std::vector<double> nsdf;
};

// Turns a stream of detector results into a steady tuner reading: rejects
// unclear frames, takes the median of recent ones, smooths in log
// frequency, needs two frames in agreement before changing note (so one
// stray octave doesn't flicker), and holds the note briefly after the
// string stops.
//
// Mains hum is a clear, steady pitch too: 50 Hz reads as a sharp G1 and
// 60 Hz as a flat B1, and under a string it pulls the reading off the note
// once the string has died down to about 13 dB above it. Its pitch can't
// tell it from a bass string; its level can. A string decays and hum does
// not, so a mains-pitched signal that holds its level for a second is taken
// for hum. From then on hum is not a note, and a frame counts only while it
// is well above the hum.
class PitchTracker
{
public:
    struct Reading
    {
        bool pitched = false;
        double hz = 0.0;
    };

    Reading update(const PitchDetector::Result& r, double secondsSinceLast) noexcept;
    void reset() noexcept;

    static constexpr double minClarity = 0.85;
    static constexpr double minRms = 0.0005; // about -66 dBFS
    static constexpr double holdSeconds = 0.5;
    // Hum: within 1% of 50 or 60 Hz (a grid holds its frequency far closer),
    // its level inside half a decibel for a second. The detector's window
    // alone moves a steady 60 Hz tone's level by 0.17 dB.
    static constexpr double humBand = 0.01;
    static constexpr double humSteadyRatio = 1.0593; // 0.5 dB
    static constexpr double humLearnSeconds = 1.0;
    // A frame has to be this far above the hum to count: 15 dB. Windows
    // that read a wrong note were measured up to 12.7 dB above it
    // (tests/test_tuner_hum.cpp prints the figure).
    static constexpr double humMargin = 5.62;
    // A level 3 dB under the hum, for a second, means the hum has gone.
    // Not sooner: a string close to mains pitch beats with the hum, and the
    // troughs go under it for a few tenths of a second at a time.
    static constexpr double humGoneRatio = 1.41;
    static constexpr double humGoneSeconds = 1.0;

private:
    bool pitched = false;
    double logHz = 0.0; // smoothed, log2(Hz)
    double history[5]{};
    int historyCount = 0, historyNext = 0;
    double candidate = 0.0; // a different note waiting for confirmation (log2 Hz)
    int candidateFrames = 0;
    double silentFor = 0.0;
    double humRms = 0.0;                      // the hum's level, 0 when none is known
    double steadyLow = 0.0, steadyHigh = 0.0; // the level's range while mains-pitched
    double steadyFor = -1.0;                  // seconds it has stayed in that range, -1 when not mains-pitched
    double underHumFor = 0.0;                 // seconds the level has been below the hum's

    void restart(double log2Hz) noexcept;
    void dropNote() noexcept;
    bool hearsHum(const PitchDetector::Result& r, double secondsSinceLast) noexcept;
};

// Note naming for tuners.
struct NoteReading
{
    int midi = 0;     // nearest equal-tempered note
    double cents = 0; // offset from it, -50..+50
    std::string name; // "C", "C#", ... "B"
    int octave = 0;   // scientific pitch notation: A4 = 440 Hz
};

NoteReading noteFor(double hz, double referenceA4 = 440.0);

// Temperaments (F20 Advanced): equal, Pythagorean, just major, quarter-comma
// meantone, Kirnberger III, Werckmeister III, Young and Kellner, as cent
// offsets from equal temperament for a root of C (the commonly published
// tables). Rotated to any root, then shifted so A stays at the reference.
inline constexpr int temperamentCount = 8;
const char* temperamentName(int temperament) noexcept;
double temperamentOffset(int temperament, int root, int pitchClass) noexcept;

struct TemperedReading : NoteReading
{
    double targetHz = 0; // the note's exact pitch in the temperament
    int concertMidi = 0; // the note sounding, before transposition
};

// The nearest note in a temperament and the offset from it in cents. The
// name is transposed: with transpose -1 (a guitar tuned a half step down)
// an E flat reads as E.
TemperedReading temperedNoteFor(double hz, double referenceA4, int temperament, int root, int transpose);

} // namespace openrig::dsp
