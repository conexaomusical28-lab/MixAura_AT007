#include "YinPitchDetector.h"
#include <cmath>
#include <algorithm>

namespace aura
{
void YinPitchDetector::prepare (double sampleRate, float minHz, float maxHz)
{
    sr = sampleRate;
    decim = std::max (1, (int) std::lround (sr / 22050.0));
    decSr = sr / decim;

    aa1.setLowpass (sr, decSr * 0.42);
    aa2.setLowpass (sr, decSr * 0.42);

    minLag = std::max (2, (int) std::floor (decSr / maxHz));
    maxLag = (int) std::ceil (decSr / minHz);
    windowSize = std::max (maxLag, (int) (decSr * 0.012));
    frameLen = windowSize + maxLag + 2;
    hopSize = std::max (32, (int) (decSr * 0.005));
    searchMin = minLag;
    searchMax = maxLag;

    history.assign ((size_t) frameLen, 0.0f);
    frame.assign ((size_t) frameLen, 0.0f);
    diff.assign ((size_t) maxLag + 2, 1.0f);
    reset();
}

void YinPitchDetector::setSearchRange (float minHz, float maxHz) noexcept
{
    searchMin = std::clamp ((int) std::floor (decSr / std::max (maxHz, 1.0f)), minLag, maxLag - 2);
    searchMax = std::clamp ((int) std::ceil (decSr / std::max (minHz, 1.0f)), searchMin + 2, maxLag);
}

void YinPitchDetector::reset()
{
    std::fill (history.begin(), history.end(), 0.0f);
    aa1.reset(); aa2.reset();
    histPos = decimCounter = hopCounter = 0;
    frequency = confidence = 0.0f;
    energetic = false;
}

bool YinPitchDetector::pushSample (float x) noexcept
{
    const float y = aa2.process (aa1.process (x));
    if (++decimCounter < decim) return false;
    decimCounter = 0;

    history[(size_t) histPos] = y;
    histPos = (histPos + 1) % frameLen;

    if (++hopCounter >= hopSize)
    {
        hopCounter = 0;
        analyse();
        return true;
    }
    return false;
}

void YinPitchDetector::analyse() noexcept
{
    for (int i = 0; i < frameLen; ++i)
        frame[(size_t) i] = history[(size_t) ((histPos + i) % frameLen)];

    // Window sized to the search range: low voices get long windows, high voices react faster.
    const int win = std::clamp (std::max (searchMax, (int) (decSr * 0.010)), 32, windowSize);

    double energy = 0.0;
    for (int j = 0; j < win; ++j) energy += (double) frame[(size_t) j] * frame[(size_t) j];
    energetic = std::sqrt (energy / win) >= silenceRms;
    if (! energetic)
    {
        frequency = confidence = 0.0f;
        return;
    }

    // Difference function + cumulative mean normalisation (only up to the search range)
    diff[0] = 1.0f;
    double running = 0.0;
    const float* f = frame.data();
    const int top = std::min (searchMax + 1, maxLag);
    for (int tau = 1; tau <= top; ++tau)
    {
        double s = 0.0;
        for (int j = 0; j < win; ++j)
        {
            const float d = f[j] - f[j + tau];
            s += (double) d * d;
        }
        running += s;
        diff[(size_t) tau] = running > 0.0 ? (float) (s * tau / running) : 1.0f;
    }

    int best = -1;
    for (int tau = searchMin; tau <= searchMax; ++tau)
    {
        if (diff[(size_t) tau] < threshold)
        {
            while (tau + 1 <= searchMax && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
            best = tau;
            break;
        }
    }

    if (best < 0) // fallback: global minimum, if still clearly periodic
    {
        int gm = searchMin;
        for (int tau = searchMin + 1; tau <= searchMax; ++tau)
            if (diff[(size_t) tau] < diff[(size_t) gm]) gm = tau;
        if (diff[(size_t) gm] < fallbackThreshold) best = gm;
    }

    if (best < 0)
    {
        frequency = confidence = 0.0f;
        return;
    }

    double shift = 0.0;
    if (best > 1 && best < top)
    {
        const double a = diff[(size_t) best - 1], b = diff[(size_t) best], c = diff[(size_t) best + 1];
        const double den = a + c - 2.0 * b;
        if (std::abs (den) > 1e-12) shift = std::clamp (0.5 * (a - c) / den, -1.0, 1.0);
    }

    frequency = (float) (decSr / (best + shift));
    confidence = std::clamp (1.0f - diff[(size_t) best], 0.0f, 1.0f);
}
} // namespace aura
