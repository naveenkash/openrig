// CPU benchmark (PRD N3): measures how much of one core the processor needs
// at 48 kHz / 128 samples, for each benchmark rig. Prints one line per rig and
// exits non-zero if any rig exceeds its budget. The budgets are for the
// machine they were set on (an Apple Silicon laptop): with
// OPENRIG_BENCH_REPORT_ONLY=1 the figures are printed and nothing fails,
// which is what a shared build machine several times slower needs.
#include "bench/BenchRigs.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    const double sampleRate = 48000.0;
    const int blockSize = 128;
    const double seconds = argc > 1 ? std::atof(argv[1]) : 10.0;
    const int numBlocks = static_cast<int>(seconds * sampleRate / blockSize);
    const char* reportEnv = std::getenv("OPENRIG_BENCH_REPORT_ONLY");
    const bool reportOnly = reportEnv != nullptr && std::strcmp(reportEnv, "1") == 0;

    bool ok = true;
    for (const auto& rig : openrig::bench::rigs())
    {
        auto proc = rig.make();
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add(juce::AudioChannelSet::stereo());
        layout.outputBuses.add(juce::AudioChannelSet::stereo());
        proc->setBusesLayout(layout);
        proc->setRateAndBufferSizeDetails(sampleRate, blockSize);
        proc->prepareToPlay(sampleRate, blockSize);
        rig.configure(*proc);

        juce::AudioBuffer<float> buffer(2, blockSize);
        juce::MidiBuffer midi;
        std::mt19937 rng(42);
        std::uniform_real_distribution<float> dist(-0.3f, 0.3f);

        auto fill = [&] {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < blockSize; ++i)
                    buffer.setSample(ch, i, dist(rng));
        };

        // Let background loaders finish and the rig settle before timing.
        rig.waitUntilReady(*proc);
        for (int b = 0; b < 200; ++b)
        {
            fill();
            proc->processBlock(buffer, midi);
        }

        double busy = 0.0;
        for (int b = 0; b < numBlocks; ++b)
        {
            fill();
            const auto t0 = std::chrono::steady_clock::now();
            proc->processBlock(buffer, midi);
            busy += std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        }
        const double audio = numBlocks * blockSize / sampleRate;
        const double percent = 100.0 * busy / audio;
        const bool pass = percent <= rig.budgetPercent;
        ok = ok && (pass || reportOnly);
        std::printf("%-28s %6.2f%% of one core (budget %.0f%%) %s\n", rig.name.c_str(), percent, rig.budgetPercent,
                    pass         ? "PASS"
                    : reportOnly ? "over (not enforced here)"
                                 : "FAIL");
        proc->releaseResources();
    }
    return ok ? 0 : 1;
}
