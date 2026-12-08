// Offline DSP test for AUTO TUNE 007: renders synthetic vocals through TuneEngine and measures output pitch.
#include "../Source/DSP/TuneEngine.h"
#include <cstdio>
#include <vector>
#include <cmath>
#include <algorithm>
#include <limits>

using namespace aura;

static std::vector<float> makeVoice (double sr, double hz, double seconds, double vibratoCents)
{
    std::vector<float> x ((size_t) (sr * seconds));
    double phase = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        const double f = hz * std::pow (2.0, vibratoCents * std::sin (2 * kPi * 5.5 * t) / 1200.0);
        phase += 2 * kPi * f / sr;
        double s = 0.0;
        for (int k = 1; k <= 14; ++k)
        {
            const double hk = f * k;
            const double env = std::exp (-std::pow ((hk - 700) / 400, 2)) + 0.6 * std::exp (-std::pow ((hk - 1200) / 500, 2)) + 0.15;
            s += env * std::sin (phase * k) / k;
        }
        x[i] = (float) (0.3 * s);
    }
    return x;
}

static float measure (const std::vector<float>& x, double sr, size_t start)
{
    YinPitchDetector d;
    d.prepare (sr);
    std::vector<float> fs;
    for (size_t i = 0; i < x.size(); ++i)
        if (d.pushSample (x[i]) && i > start && d.getFrequency() > 0) fs.push_back (d.getFrequency());
    if (fs.empty()) return 0.0f;
    std::nth_element (fs.begin(), fs.begin() + (long) fs.size() / 2, fs.end());
    return fs[fs.size() / 2];
}

static int failures = 0;

static void run (const char* name, double sr, double inHz, TuneSettings s, double expectedHz, double vib = 0, TuneEngine* keep = nullptr)
{
    TuneEngine local;
    TuneEngine& e = keep ? *keep : local;
    e.prepare (sr, 2);
    e.setSettings (s);
    auto L = makeVoice (sr, inHz, 2.0, vib);
    auto R = L;
    bool bad = false;
    float peak = 0;
    for (size_t off = 0; off < L.size(); off += 512)
    {
        const int n = (int) std::min<size_t> (512, L.size() - off);
        float* ch[2] = { L.data() + off, R.data() + off };
        e.process (ch, 2, n);
    }
    for (float v : L) { if (! std::isfinite (v)) bad = true; peak = std::max (peak, std::abs (v)); }
    const float out = measure (L, sr, (size_t) (sr * 0.8));
    const double cents = out > 0 ? 1200.0 * std::log2 (out / expectedHz) : 9999;
    const bool ok = ! bad && std::abs (cents) < 15 && peak < 2.0f;
    if (! ok) ++failures;
    std::printf ("[%s] %-36s sr=%6.0f in=%7.2fHz out=%7.2fHz expected=%7.2fHz err=%+6.1fc latency=%dsmp\n",
                 ok ? "PASS" : "FAIL", name, sr, inHz, out, expectedHz, cents, e.getLatencySamples());
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        TuneSettings chrom; chrom.scale = ScaleQuantizer::Chromatic;
        run ("Chromatic 228Hz -> A#3", sr, 228, chrom, 233.08);

        TuneSettings cmaj; cmaj.scale = ScaleQuantizer::Major;
        run ("C Major 228Hz -> A3", sr, 228, cmaj, 220.0);
        run ("C Major male 105Hz -> A2", sr, 105, cmaj, 110.0);
        run ("C Major female 505Hz -> B4", sr, 505, cmaj, 493.88);

        TuneSettings fast = cmaj; fast.retuneMs = 0.0f;
        run ("Retune 0ms 228Hz -> A3", sr, 228, fast, 220.0);

        TuneSettings byp = cmaj; byp.bypass = true;
        run ("Bypass keeps 228Hz", sr, 228, byp, 228.0);

        TuneSettings a432 = cmaj; a432.a4 = 432.0f;
        run ("A4=432 220Hz -> A3@432", sr, 220, a432, 216.0);

        TuneSettings dmin; dmin.key = 2; dmin.scale = ScaleQuantizer::Minor; // D minor: A# allowed
        run ("D Minor 228Hz -> A#3", sr, 228, dmin, 233.08);

        TuneSettings man; man.scale = ScaleQuantizer::Manual; man.manualNotes.fill (false); man.manualNotes[7] = true;
        run ("Allowed notes (only G) -> G3", sr, 228, man, 196.0);

        TuneSettings hum = cmaj; hum.humanize = 1.0f;
        run ("Humanize 100% + vibrato -> A3", sr, 228, hum, 220.0, 30.0);

        TuneSettings ebmaj; ebmaj.key = 3; ebmaj.scale = ScaleQuantizer::Major; // Eb major: G, Ab, Bb
        run ("Eb Major 228Hz -> Bb3", sr, 228, ebmaj, 233.08);
        TuneSettings ebmin; ebmin.key = 3; ebmin.scale = ScaleQuantizer::Minor;  // Eb minor: Ab, Bb
        run ("Eb Minor 200Hz -> Ab3", sr, 200, ebmin, 207.65);
        TuneSettings dor; dor.key = 2; dor.scale = ScaleQuantizer::Dorian;       // D dorian = C major notes
        run ("D Dorian 228Hz -> A3", sr, 228, dor, 220.0);

        TuneSettings half = cmaj; half.amount = 0.5f;
        run ("Amount 50% 228Hz -> ~224Hz", sr, 228, half, 223.96);
        TuneSettings fmt = cmaj; fmt.formantSt = 4.0f;
        run ("Formant +4st keeps pitch A3", sr, 228, fmt, 220.0);
        TuneSettings mono = cmaj; mono.monitor = 1;
        run ("Monitor Original keeps 228Hz", sr, 228, mono, 228.0);
        TuneSettings gain = cmaj; gain.inGainDb = -12.0f; gain.outGainDb = 6.0f;
        run ("Gains + quiet input -> A3", sr, 228, gain, 220.0);
        TuneSettings tenor = cmaj; tenor.range = 2;
        run ("Range Tenor 228Hz -> A3", sr, 228, tenor, 220.0);

        TuneSettings flex = cmaj; flex.flexTune = 1.0f;
        run ("Flex 100% near note 222Hz -> ~A3", sr, 222, flex, 221.7); // 15c off -> 30% kept
        run ("Flex 100% far bend 233Hz kept", sr, 233.08, flex, 233.08);
    }

    {
        const double sr = 44100.0;
        TuneEngine engine;
        engine.prepare (sr, 2);
        TuneSettings settings;
        engine.setSettings (settings);
        auto left = makeVoice (sr, 220.0, 0.5, 0.0);
        auto right = left;
        left[6000] = std::numeric_limits<float>::quiet_NaN();
        right[9000] = std::numeric_limits<float>::infinity();
        left[12000] = -std::numeric_limits<float>::infinity();
        for (size_t offset = 0; offset < left.size(); offset += 64)
        {
            const int n = (int) std::min<size_t> (64, left.size() - offset);
            float* channels[] = { left.data() + offset, right.data() + offset };
            engine.process (channels, 2, n);
        }
        bool finite = true;
        for (size_t i = 0; i < left.size(); ++i)
            finite = finite && std::isfinite (left[i]) && std::isfinite (right[i]);
        if (! finite) ++failures;
        std::printf ("[%s] Non-finite input samples are contained\n", finite ? "PASS" : "FAIL");
    }

    // continuity: 30 ms gap inside a phrase must not cut the voice after it
    {
        const double sr = 48000;
        TuneEngine e; TuneSettings cm; e.prepare (sr, 2); e.setSettings (cm);
        auto L = makeVoice (sr, 228, 1.5, 0);
        for (size_t i = (size_t) (sr * 0.70); i < (size_t) (sr * 0.73); ++i) L[i] = 0.0f;
        auto R = L; auto in = L;
        for (size_t off = 0; off < L.size(); off += 256)
        {
            const int n = (int) std::min<size_t> (256, L.size() - off);
            float* ch[2] = { L.data() + off, R.data() + off };
            e.process (ch, 2, n);
        }
        const size_t lat = (size_t) e.getLatencySamples();
        auto rms = [] (const std::vector<float>& v, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += v[i] * v[i]; return std::sqrt (s / (b - a)); };
        double worst = 1e9;
        for (size_t t = (size_t) (sr * 0.74); t < (size_t) (sr * 1.2); t += (size_t) (sr * 0.01))
            worst = std::min (worst, rms (L, t + lat, t + lat + (size_t) (sr * 0.01)) / rms (in, t, t + (size_t) (sr * 0.01)));
        const bool ok = worst > 0.6;
        if (! ok) ++failures;
        std::printf ("[%s] Continuity after 30ms gap: min level ratio %.2f\n", ok ? "PASS" : "FAIL", worst);
    }

    // key detection: sing A, C#, E (A major triad) -> A major
    std::array<float, 12> h {}; h[9] = 3; h[1] = 2; h[4] = 2; h[11] = 1; h[2] = 1;
    int key = -1, scale = -1;
    TuneEngine::estimateKey (h, key, scale);
    const bool keyOk = key == 9 && scale == 1;
    if (! keyOk) ++failures;
    {
        std::array<float, 12> eb {}; // Eb major melody material
        eb[3] = 4; eb[5] = 2; eb[7] = 3; eb[8] = 1.5f; eb[10] = 3.5f; eb[0] = 1.5f; eb[2] = 1;
        const auto r = TuneEngine::estimateKey (eb);
        const bool ok1 = r.key == 3 && r.scale == 1 && r.reliable;
        std::array<float, 12> little {}; little[9] = 0.6f; little[4] = 0.3f;
        const auto r2 = TuneEngine::estimateKey (little);
        const bool ok2 = ! r2.reliable;
        if (! ok1) ++failures;
        if (! ok2) ++failures;
        std::printf ("[%s] Auto Key Eb major -> key=%d scale=%d conf=%.2f\n", ok1 ? "PASS" : "FAIL", r.key, r.scale, r.confidence);
        std::printf ("[%s] Auto Key little data flagged low confidence (conf=%.2f)\n", ok2 ? "PASS" : "FAIL", r2.confidence);
    }
    std::printf ("[%s] Key detection A major triad -> key=%d scale=%d\n", keyOk ? "PASS" : "FAIL", key, scale);

    std::printf (failures == 0 ? "\nALL TESTS PASSED\n" : "\n%d TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
