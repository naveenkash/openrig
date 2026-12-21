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

private:
    bool pitched = false;
    double logHz = 0.0; // smoothed, log2(Hz)
    double history[5]{};
    int historyCount = 0, historyNext = 0;
    double candidate = 0.0; // a different note waiting for confirmation (log2 Hz)
    int candidateFrames = 0;
    double silentFor = 0.0;

    void restart(double log2Hz) noexcept;
};

// Note naming for tuners.
struct NoteReading
{
    int midi = 0;      // nearest equal-tempered note
    double cents = 0;  // offset from it, -50..+50
    std::string name;  // "C", "C#", ... "B"
    int octave = 0;    // scientific pitch notation: A4 = 440 Hz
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
