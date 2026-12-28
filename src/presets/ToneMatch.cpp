#include "presets/ToneMatch.h"

#include "dsp/Biquad.h"
#include "gear/amps/AmpBlock.h"
#include "gear/cabs/BuiltInCab.h"
#include "gear/racks/Racks.h"
#include "presets/ToneFeatures.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iterator>
#include <limits>
#include <string_view>
#include <thread>

namespace openrig::presets {

namespace {

using gear::racks::GraphicEq10;

constexpr std::array<float, 5> gains{1.0f, 3.0f, 5.0f, 7.0f, 9.0f};
constexpr std::array<float, 3> micOffsets{1.0f, 3.0f, 6.0f};
// How big a difference counts as much as the others.
constexpr double curveScale = 3.0, fillScale = 2.0, spreadScale = 3.0; // dB

bool isForGuitar(const char* group) { return std::string_view(group).find("Bass") == std::string_view::npos; }

// Runs work(0..count-1) on all but one of the cores.
void inParallel(std::size_t count, const std::atomic<bool>& cancelled, const std::function<void(std::size_t)>& work)
{
    std::atomic<std::size_t> next{0};
    std::vector<std::thread> threads;
    const auto cores = std::clamp(std::thread::hardware_concurrency(), 2u, 9u) - 1u;
    for (unsigned int t = 0; t < cores; ++t)
        threads.emplace_back([&] {
            juce::ScopedNoDenormals noDenormals;
            for (std::size_t i = next++; i < count && !cancelled.load(); i = next++)
                work(i);
        });
    for (auto& t : threads)
        t.join();
}

// listen() with the pitch, which is slow enough to share out.
std::vector<ToneMoment> listenClosely(std::span<const float> audio, const std::atomic<bool>& cancelled)
{
    if (audio.size() < toneMomentSize)
        return {};
    constexpr std::size_t share = 16;
    std::vector<ToneMoment> moments((audio.size() - toneMomentSize) / toneMomentHop + 1);
    inParallel((moments.size() + share - 1) / share, cancelled, [&](std::size_t i) {
        const std::size_t first = i * share, count = std::min(share, moments.size() - first);
        const auto heard =
            listen(audio.subspan(first * toneMomentHop, (count - 1) * toneMomentHop + toneMomentSize), true);
        std::copy(heard.begin(), heard.end(), moments.begin() + static_cast<std::ptrdiff_t>(first));
    });
    return moments;
}

ToneCurve centred(ToneCurve curve)
{
    double mean = 0.0;
    for (const double v : curve)
        mean += v / toneBands;
    for (double& v : curve)
        v -= mean;
    return curve;
}

double rms(const ToneCurve& a, const ToneCurve& b)
{
    double sum = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i)
        sum += (a[i] - b[i]) * (a[i] - b[i]);
    return std::sqrt(sum / toneBands);
}

ToneCurve plus(ToneCurve a, const ToneCurve& b)
{
    for (std::size_t i = 0; i < a.size(); ++i)
        a[i] += b[i];
    return a;
}

// What a curve adds to the level, dB.
double levelOf(const ToneCurve& bands)
{
    double power = 0.0;
    for (std::size_t b = 0; b < bands.size(); ++b)
        power += std::pow(10.0, bands[b] / 10.0);
    return 10.0 * std::log10(power);
}

// ---------------------------------------------------------------- the cabs

struct CabChoice
{
    const char* type;
    float micOffset;
    ToneCurve response; // levelled, as the cab plays it
};

std::vector<CabChoice> hearCabs()
{
    std::vector<CabChoice> choices;
    for (const auto& cab : gear::builtInCabs())
    {
        if (!isForGuitar(cab.group))
            continue;
        for (const float offset : micOffsets)
        {
            dsp::MicPlacement mic;
            mic.x = offset / 10.0;
            const auto ir = dsp::synthesiseMic(
                cab.design, std::vector<int>(static_cast<std::size_t>(cab.design.cones)), mic, toneMatchRate);
            const double level = 10.0 * std::log10(gear::IrCabBlock::bandPower(ir, toneMatchRate) + 1.0e-12);
            auto response = bandResponse({ir.getReadPointer(0), static_cast<std::size_t>(ir.getNumSamples())});
            for (double& v : response)
                v -= level;
            choices.push_back({cab.type, offset, response});
        }
    }
    return choices;
}

// ------------------------------------------------------------- the playing

struct Playing
{
    std::vector<std::vector<float>> pieces;
    std::vector<std::vector<double>> weights; // of each piece's moments
};

// How much of each dry moment the recording has: the share of its sounding
// moments near the same pitch.
std::vector<double> likeness(const std::vector<ToneMoment>& dry, const std::vector<ToneMoment>& recording)
{
    constexpr double nearOctaves = 0.1;
    const auto dryOn = sounding(dry), recordingOn = sounding(recording);
    std::vector<double> weights(dry.size(), 0.0);
    std::vector<double> near(dry.size());
    for (std::size_t r = 0; r < recording.size(); ++r)
    {
        if (!recordingOn[r])
            continue;
        double total = 1.0e-3;
        for (std::size_t d = 0; d < dry.size(); ++d)
        {
            const double octaves =
                std::log2(std::max(dry[d].pitchHz, 50.0) / std::max(recording[r].pitchHz, 50.0)) / nearOctaves;
            near[d] = dryOn[d] ? std::exp(-0.5 * octaves * octaves) : 0.0;
            total += near[d];
        }
        for (std::size_t d = 0; d < dry.size(); ++d)
            weights[d] += near[d] / total;
    }
    for (std::size_t d = 0; d < dry.size(); ++d)
        weights[d] += dryOn[d] ? 1.0e-6 : 0.0;
    return weights;
}

// The parts of the dry playing most like the recording, about eight seconds
// of them: trying them through every amp takes long enough. Short ones, so
// that each is mostly the notes wanted.
Playing choosePlaying(const std::vector<std::vector<float>>& clips, const std::vector<ToneMoment>& recording,
                      const std::atomic<bool>& cancelled)
{
    constexpr std::size_t moments = 9, most = 20; // of a piece; pieces
    struct Piece
    {
        std::vector<float> audio;
        std::vector<ToneMoment> heard;
    };
    std::vector<Piece> pieces;
    std::vector<ToneMoment> all;
    constexpr std::size_t hop = moments * toneMomentHop, length = hop + toneMomentHop;
    for (const auto& clip : clips)
        for (std::size_t at = 0; at + toneMomentSize <= clip.size(); at += hop)
        {
            Piece p;
            p.audio.assign(clip.begin() + static_cast<std::ptrdiff_t>(at),
                           clip.begin() + static_cast<std::ptrdiff_t>(std::min(at + length, clip.size())));
            p.heard = listenClosely(p.audio, cancelled);
            all.insert(all.end(), p.heard.begin(), p.heard.end());
            pieces.push_back(std::move(p));
        }
    const auto weights = likeness(all, recording);
    std::vector<std::pair<double, std::size_t>> order;
    std::vector<std::size_t> starts;
    std::size_t at = 0;
    for (std::size_t p = 0; p < pieces.size(); ++p)
    {
        double total = 0.0;
        starts.push_back(at);
        for (std::size_t i = 0; i < pieces[p].heard.size(); ++i)
            total += weights[at++];
        order.emplace_back(-total, p);
    }
    std::sort(order.begin(), order.end());
    Playing playing;
    std::vector<ToneMoment> chosen;
    for (std::size_t k = 0; k < std::min(most, order.size()); ++k)
    {
        auto& piece = pieces[order[k].second];
        chosen.insert(chosen.end(), piece.heard.begin(), piece.heard.end());
        playing.pieces.push_back(std::move(piece.audio));
    }
    const auto chosenWeights = likeness(chosen, recording);
    at = 0;
    for (const auto& piece : playing.pieces)
    {
        const auto count = (piece.size() - toneMomentSize) / toneMomentHop + 1;
        playing.weights.emplace_back(chosenWeights.begin() + static_cast<std::ptrdiff_t>(at),
                                     chosenWeights.begin() + static_cast<std::ptrdiff_t>(at + count));
        at += count;
    }
    return playing;
}

// The stretch of a long recording with the most in it.
std::span<const float> loudestStretch(const std::vector<float>& audio, std::size_t length)
{
    if (audio.size() <= length)
        return audio;
    constexpr std::size_t step = 24000;
    double best = -1.0;
    std::size_t from = 0;
    for (std::size_t at = 0; at + length <= audio.size(); at += step)
    {
        double energy = 0.0;
        for (std::size_t i = at; i < at + length; i += 16)
            energy += static_cast<double>(audio[i]) * static_cast<double>(audio[i]);
        if (energy > best * 1.02)
        {
            best = energy;
            from = at;
        }
    }
    return std::span(audio).subspan(from, length);
}

// ---------------------------------------------------------------- the amps

struct AmpChoice
{
    const gear::AmpModel* model;
    float gain;
    ToneSummary heard;
    double level = 0.0; // dB, of the weighted moments
};

void playAmp(AmpChoice& choice, const Playing& playing)
{
    gear::AmpBlock amp(*choice.model);
    constexpr int block = 512;
    amp.prepare({toneMatchRate, block});
    amp.params().set("gain", choice.gain);
    amp.params().set("reverb", 0.0f); // an amp with springs is heard without them: the recording's room isn't the amp's
    std::vector<ToneMoment> moments;
    std::vector<double> weights;
    for (std::size_t p = 0; p < playing.pieces.size(); ++p)
    {
        auto audio = playing.pieces[p];
        amp.reset();
        for (std::size_t at = 0; at < audio.size(); at += block)
        {
            float* io = audio.data() + at;
            amp.process(&io, 1, static_cast<int>(std::min<std::size_t>(block, audio.size() - at)));
        }
        const auto heard = listen(audio, false);
        moments.insert(moments.end(), heard.begin(), heard.end());
        weights.insert(weights.end(), playing.weights[p].begin(), playing.weights[p].end());
    }
    choice.heard = summarise(moments, weights);
    double power = 0.0, total = 1.0e-12;
    for (std::size_t i = 0; i < moments.size(); ++i)
    {
        power += weights[i] * std::pow(10.0, moments[i].level / 10.0);
        total += weights[i];
    }
    choice.level = 10.0 * std::log10(power / total + 1.0e-12);
}

// What one band of the Graphic EQ does to the curve at a gain.
ToneCurve eqBand(std::size_t band, double gainDb)
{
    dsp::Biquad filter;
    filter.set(dsp::Biquad::Type::Peak, toneMatchRate, GraphicEq10::bandHz[band], GraphicEq10::bandQ, gainDb);
    ToneCurve curve{};
    for (int b = 0; b < toneBands; ++b)
        curve[static_cast<std::size_t>(b)] = 20.0 * std::log10(filter.magnitudeAt(toneBandHz(b), toneMatchRate));
    return curve;
}

// Graphic EQ settings that turn `from` into `to`: least squares over the
// bands both have (125 Hz to 8 kHz), held back so neighbours don't fight.
std::array<float, 10> equalise(const ToneCurve& from, const ToneCurve& to)
{
    constexpr std::size_t first = 2, last = 8;
    std::array<float, 10> eq{};
    std::array<ToneCurve, 10> lift{}; // per dB
    for (std::size_t k = first; k <= last; ++k)
        for (std::size_t b = 0; const double db : eqBand(k, 6.0))
            lift[k][b++] = db / 6.0;
    std::array<double, 10> gain{};
    ToneCurve left{};
    for (std::size_t b = 0; b < left.size(); ++b)
        left[b] = to[b] - from[b];
    for (int pass = 0; pass < 50; ++pass)
        for (std::size_t k = first; k <= last; ++k)
        {
            double along = -gain[k], size = 1.0;
            for (std::size_t b = 0; b < left.size(); ++b)
            {
                along += lift[k][b] * left[b];
                size += lift[k][b] * lift[k][b];
            }
            const double next = std::clamp(gain[k] + along / size, -9.0, 9.0);
            for (std::size_t b = 0; b < left.size(); ++b)
                left[b] -= (next - gain[k]) * lift[k][b];
            gain[k] = next;
        }
    for (std::size_t k = first; k <= last; ++k)
        eq[k] = std::round(static_cast<float>(gain[k]) * 2.0f) / 2.0f;
    return eq;
}

// ------------------------------------------------------------- the choice

// Which notes are played changes the tone by up to 10 dB in the bands the
// notes themselves are in, below 300 Hz, and by about 4 dB above. So those
// bands count for less when the recording is of something else.
double curveDifference(const ToneCurve& a, const ToneCurve& b, bool samePart)
{
    constexpr std::size_t noteBands = 5;
    const auto weight = [&](std::size_t band) { return band < noteBands && !samePart ? 0.2 : 1.0; };
    double total = 0.0, mean = 0.0, sum = 0.0;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        total += weight(i);
        mean += weight(i) * (a[i] - b[i]);
    }
    mean /= total;
    for (std::size_t i = 0; i < a.size(); ++i)
        sum += weight(i) * (a[i] - b[i] - mean) * (a[i] - b[i] - mean);
    return std::sqrt(sum / total);
}

double difference(const AmpChoice& amp, const CabChoice& cab, const ToneSummary& recording, bool samePart)
{
    const double curve = curveDifference(plus(amp.heard.bands, cab.response), recording.bands, samePart) / curveScale;
    const double fill = (amp.heard.fill - recording.fill) / fillScale;
    const double spread = (amp.heard.spread - recording.spread) / spreadScale;
    return curve * curve + fill * fill + spread * spread;
}

ToneMatch describe(const AmpChoice& amp, const CabChoice& cab, const ToneSummary& recording, bool useEq)
{
    // How loud the default rig is with the same kind of playing.
    constexpr double loudnessDb = -16.0;

    ToneMatch m;
    m.amp = amp.model->type;
    m.gain = amp.gain;
    m.cab = cab.type;
    m.micOffset = cab.micOffset;
    const auto wanted = centred(recording.bands);
    auto curve = plus(amp.heard.bands, cab.response);
    if (useEq)
    {
        m.eq = equalise(centred(curve), wanted);
        for (std::size_t k = 0; k < m.eq->size(); ++k)
            curve = plus(curve, eqBand(k, static_cast<double>((*m.eq)[k])));
    }
    m.volumeDb = static_cast<float>(std::clamp(loudnessDb - amp.level - levelOf(curve), -12.0, 6.0));
    curve = centred(curve);
    const auto narrow = [](double db) { return static_cast<float>(db); };
    std::ranges::transform(wanted, std::back_inserter(m.recording), narrow);
    std::ranges::transform(curve, std::back_inserter(m.rig), narrow);
    m.differenceDb = static_cast<float>(rms(curve, wanted));
    return m;
}

} // namespace

nlohmann::json ToneMatch::toRig() const
{
    const auto block = [](const std::string& type, nlohmann::json params) {
        return nlohmann::json::array({{{"type", type}, {"bypass", false}, {"params", std::move(params)}}});
    };
    nlohmann::json knobs{{"gain", gain}};
    // An amp with springs was compared with them off.
    for (const auto& model : gear::ampModels())
        if (amp == model.type && std::string_view(model.panel).find("reverb") != std::string_view::npos)
            knobs["reverb"] = 0.0f;
    nlohmann::json zones{{"b0.amp", block(amp, std::move(knobs))},
                         {"b0.cab", block(cab, {{"mic1.x", micOffset}, {"volume", volumeDb}})}};
    if (eq)
    {
        auto params = nlohmann::json::object();
        for (std::size_t k = 0; k < eq->size(); ++k)
            params["band" + std::to_string(k + 1)] = (*eq)[k];
        zones["b0.post"] = block(GraphicEq10::typeName, std::move(params));
    }
    return {{"chainType", "single"}, {"zones", std::move(zones)}};
}

std::optional<ToneMatch> matchTone(const ToneMatchJob& job, std::string& error, std::atomic<float>& progress,
                                   const std::atomic<bool>& cancelled)
{
    // Half a minute tells as much as the whole of a long recording.
    constexpr std::size_t mostMoments = 700, fewestMoments = 40;
    const auto recording = listenClosely(loudestStretch(job.recording, mostMoments * toneMomentHop), cancelled);
    if (cancelled)
        return std::nullopt;
    const auto on = sounding(recording);
    if (std::count(on.begin(), on.end(), true) < static_cast<std::ptrdiff_t>(fewestMoments))
    {
        error = "There's too little guitar in this recording: use at least two seconds of it";
        return std::nullopt;
    }
    const auto playing = choosePlaying(job.playing, recording, cancelled);
    const auto wanted = summarise(recording, std::vector<double>(on.begin(), on.end()));
    progress = 0.1f;

    std::vector<AmpChoice> amps;
    for (const auto& model : gear::ampModels())
        if (isForGuitar(model.group))
            for (const float gain : gains)
                amps.push_back({&model, gain, {}});
    std::atomic<std::size_t> done{0};
    inParallel(amps.size(), cancelled, [&](std::size_t i) {
        playAmp(amps[i], playing);
        progress = 0.1f + 0.85f * static_cast<float>(++done) / static_cast<float>(amps.size());
    });
    if (cancelled)
        return std::nullopt;

    const auto cabs = hearCabs();
    const AmpChoice* bestAmp = nullptr;
    const CabChoice* bestCab = nullptr;
    double least = std::numeric_limits<double>::max();
    for (const auto& amp : amps)
        for (const auto& cab : cabs)
            if (const double d = difference(amp, cab, wanted, job.samePart); d < least)
            {
                least = d;
                bestAmp = &amp;
                bestCab = &cab;
            }
    progress = 1.0f;
    return describe(*bestAmp, *bestCab, wanted, job.samePart);
}

} // namespace openrig::presets
