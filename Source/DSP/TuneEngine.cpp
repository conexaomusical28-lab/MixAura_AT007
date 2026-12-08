#include "TuneEngine.h"
#include <algorithm>
#include <cmath>

namespace aura
{
namespace
{
struct RangeHz { float lo, hi; };
// Bass, Baritone, Tenor, Alto, Mezzo, Soprano, Generic - generous margins so the voice is never cut off,
// but the lag search can no longer lock onto a harmonic or sub-harmonic far outside the singer's range.
constexpr RangeHz ranges[] = { { 60.f, 420.f }, { 70.f, 520.f }, { 85.f, 700.f }, { 120.f, 900.f },
                               { 140.f, 1000.f }, { 160.f, 1100.f }, { 60.f, 1100.f } };
float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
}

void TuneEngine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    detector.prepare (sr, minFrequency, 1100.0f);
    hopSeconds = detector.getHopSeconds();
    corrector.prepare (sr);
    for (auto& s : shifters) s.prepare (sr, minFrequency, maxFormant);
    for (auto& d : dryDelay) d.setSize (getLatencySamples() * 2 + 16);

    periodCoeff = (float) (1.0 - std::exp (-1.0 / (0.004 * sr)));
    gainCoeff = (float) (1.0 - std::exp (-1.0 / (0.015 * sr)));
    restPeriod = (float) (sr * 0.005);
    recentDecay = (float) std::exp (-hopSeconds / 15.0);
    rangeIdx = -1;
    reset();
}

void TuneEngine::reset()
{
    detector.reset();
    corrector.reset();
    for (auto& s : shifters) s.reset();
    for (auto& d : dryDelay) d.clear();
    pos = 0;
    targetPeriod = currentPeriod = restPeriod;
    lastHz = clarity = 0.0f;
    wetSmoothed = wetTarget;
    inGainSm = inGain; outGainSm = outGain; formantSm = formant;
    telemetry = {};
}

void TuneEngine::setSettings (const TuneSettings& s) noexcept
{
    if (s.midiMask != 0)
    {
        for (int i = 0; i < 12; ++i) activeMask[(size_t) i] = (s.midiMask >> i) & 1;
    }
    else
        activeMask = ScaleQuantizer::buildMask (s.key, s.scale, s.manualNotes);
    corrector.setMask (activeMask);
    CorrectorParams p;
    p.speedMs = s.retuneMs; p.transitionMs = s.transitionMs; p.amount = s.amount; p.humanize = s.humanize;
    p.vibrato = s.vibrato; p.vibratoOn = s.vibratoOn; p.enabled = s.correction;
    p.toleranceCents = s.toleranceCents; p.toleranceMs = s.toleranceMs; p.flex = s.flexTune; p.a4 = s.a4;
    corrector.setParameters (p);
    a4 = s.a4;
    wetTarget = s.bypass ? 0.0f : 1.0f;
    inGain = dbToGain (std::clamp (s.inGainDb, -24.0f, 24.0f));
    outGain = dbToGain (std::clamp (s.outGainDb, -24.0f, 24.0f));
    formant = std::clamp (std::exp2 (s.formantSt / 12.0f), 1.0f / maxFormant, maxFormant);
    monitor = std::clamp (s.monitor, 0, 2);
    mix = std::clamp (s.mix, 0.0f, 1.0f);
    formantMode = std::clamp (s.formantMode, 0, 1);

    const int r = std::clamp (s.range, 0, 6);
    if (r != rangeIdx) { rangeIdx = r; detector.setSearchRange (ranges[r].lo, ranges[r].hi); }
}

void TuneEngine::process (float* const* channelData, int numChannels, int numSamples) noexcept
{
    const int chans = std::clamp (numChannels, 0, maxChannels);
    if (chans == 0) return;
    const int latency = getLatencySamples();
    const float invCh = 1.0f / (float) chans;

    for (int i = 0; i < numSamples; ++i)
    {
        inGainSm += (inGain - inGainSm) * gainCoeff;
        outGainSm += (outGain - outGainSm) * gainCoeff;
        formantSm += (formant - formantSm) * gainCoeff;
        wetSmoothed += (wetTarget - wetSmoothed) * gainCoeff;
        mixSm += (mix - mixSm) * gainCoeff;

        float mono = 0.0f;
        for (int ch = 0; ch < chans; ++ch)
        {
            auto& sample = channelData[ch][i];
            if (! std::isfinite (sample)) sample = 0.0f;
            mono += sample;
        }
        mono *= invCh * inGainSm;

        if (detector.pushSample (mono))
        {
            lastHz = detector.getFrequency();
            for (auto& r : recent) r *= recentDecay;
            corrector.onPitchEstimate (lastHz, hopSeconds);
            clarity += ((lastHz > 0.0f ? detector.getConfidence() : 0.0f) - clarity) * 0.05f;
            if (lastHz > 0.0f) targetPeriod = (float) (sr / lastHz);

            if (detector.hadEnergy())
            {
                ++energeticHops;
                if (lastHz > 0.0f)
                {
                    ++voicedHops;
                    const float m = corrector.getDetectedMidi();
                    // only stable, clearly periodic notes count toward the key
                    if (detector.getConfidence() > 0.8f && std::abs (m - std::round (m)) < 0.35f)
                    {
                        const int pc = ((int) std::lround (m) % 12 + 12) % 12;
                        histogram[(size_t) pc] += (float) hopSeconds;
                        recent[(size_t) pc] += (float) hopSeconds;
                    }
                }
            }
        }

        // Period always stays defined -> no switch between "voiced" and "unvoiced" modes (no clicks/cuts).
        // After a long gap it relaxes toward a neutral grain size; ratio already glides back to 1.
        if (! corrector.isVoiced() && corrector.getTargetMidi() < 0) targetPeriod = restPeriod;
        currentPeriod += (targetPeriod - currentPeriod) * periodCoeff;
        const float ratio = corrector.nextRatio();
        const bool voiceActive = corrector.isVoiced() && lastHz > 0.0f;
        // Preserved: grains keep their spectral envelope. Follows Pitch: grains are resampled with the ratio.
        const float fmt = formantMode == 1 ? formantSm * ratio : formantSm;

        for (int ch = 0; ch < chans; ++ch)
        {
            const float raw = channelData[ch][i];
            const float x = raw * inGainSm;
            const float wet = shifters[(size_t) ch].processSample (x, currentPeriod, ratio, fmt, voiceActive);
            dryDelay[(size_t) ch].write (pos, raw);
            const float rawDelayed = dryDelay[(size_t) ch].read (pos - latency); // same latency -> clean A/B
            const float dryIn = rawDelayed * inGainSm;

            const float mixed = dryIn + mixSm * (wet - dryIn); // Dry/Wet (phase-aligned: same latency)
            float mon = mixed;
            if (monitor == (int) Monitor::Original) mon = dryIn;
            else if (monitor == (int) Monitor::Delta) mon = mixed - dryIn;
            const float processed = mon * outGainSm;
            channelData[ch][i] = rawDelayed + wetSmoothed * (processed - rawDelayed);
        }
        ++pos;
    }

    telemetry.voiced = corrector.isVoiced() && lastHz > 0.0f;
    telemetry.frequencyHz = telemetry.voiced ? lastHz : 0.0f;
    telemetry.detectedMidi = corrector.getDetectedMidi();
    telemetry.targetMidi = telemetry.voiced ? corrector.getTargetMidi() : -1;
    telemetry.correctionCents = corrector.getCorrectionSemitones() * 100.0f * wetTarget;
    telemetry.clarity = clarity;
}

KeyEstimate TuneEngine::estimateKey (const std::array<float, 12>& h) noexcept
{
    static const float major[12] = { 6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f };
    static const float minor[12] = { 6.33f, 2.68f, 3.52f, 5.38f, 2.60f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f };

    KeyEstimate e;
    float total = 0.0f; int distinct = 0;
    for (float v : h) { total += v; if (v > 0.05f) ++distinct; }
    e.seconds = total;
    if (total <= 0.0f) return e;

    auto corr = [&h] (const float* prof, int k)
    {
        float mx = 0, my = 0;
        for (int i = 0; i < 12; ++i) { mx += h[(size_t) ((i + k) % 12)]; my += prof[i]; }
        mx /= 12; my /= 12;
        float sxy = 0, sxx = 0, syy = 0;
        for (int i = 0; i < 12; ++i)
        {
            const float dx = h[(size_t) ((i + k) % 12)] - mx, dy = prof[i] - my;
            sxy += dx * dy; sxx += dx * dx; syy += dy * dy;
        }
        return (sxx > 0 && syy > 0) ? sxy / std::sqrt (sxx * syy) : 0.0f;
    };

    float best = -2.0f, second = -2.0f;
    for (int k = 0; k < 12; ++k)
        for (int m = 0; m < 2; ++m)
        {
            const float r = corr (m == 0 ? major : minor, k);
            const int sc = m == 0 ? 1 : 2;
            if (r > best) { second = best; e.altKey = e.key; e.altScale = e.scale; best = r; e.key = k; e.scale = sc; }
            else if (r > second) { second = r; e.altKey = k; e.altScale = sc; }
        }

    const float margin = std::clamp ((best - second) / 0.12f, 0.0f, 1.0f);
    const float fit = std::clamp ((best - 0.3f) / 0.5f, 0.0f, 1.0f);
    const float amountOfData = std::clamp (total / 8.0f, 0.0f, 1.0f);
    const float variety = std::clamp ((float) (distinct - 2) / 3.0f, 0.0f, 1.0f);
    e.confidence = std::clamp (0.45f * margin + 0.55f * fit, 0.0f, 1.0f) * amountOfData * variety;
    e.reliable = e.confidence >= 0.45f && total >= 3.0f;
    return e;
}

void TuneEngine::estimateKey (const std::array<float, 12>& h, int& key, int& scale) noexcept
{
    const auto e = estimateKey (h);
    key = e.key;
    scale = e.scale;
}
} // namespace aura
