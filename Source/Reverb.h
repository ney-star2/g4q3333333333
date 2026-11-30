// Small smooth reverb used by the Console's room. JUCE-free.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>
#include "DSP.h"

namespace bbc
{
using namespace bb;

enum VerbType { kRoom = 0, kPlate = 1, kChamber = 2 };

// Reverb: 8-line feedback delay network with Hadamard mixing, input diffusion, damping. Small and smooth.
class Reverb
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const double sc = fs / 44100.0;
        static const int base[8] = { 1117, 1237, 1399, 1571, 1693, 1823, 1951, 2083 };
        for (int i = 0; i < 8; ++i) { baseLen[i] = (int) std::lround (base[i] * sc); }
        int mx = 0; for (int i = 0; i < 8; ++i) mx = std::max (mx, (int) std::lround (baseLen[i] * 1.5)) ;
        for (int i = 0; i < 8; ++i) { buf[i].assign ((size_t) mx + 8, 0.0); }
        const int pd = (int) std::lround (0.018 * fs);
        pre.assign ((size_t) pd + 1, 0.0); preLen = pd;
        static const int ap[3] = { 142, 107, 379 };
        for (int i = 0; i < 3; ++i) { apLen[i] = std::max (8, (int) std::lround (ap[i] * sc)); apBuf[i].assign ((size_t) apLen[i], 0.0); }
        setType (kPlate);
        hp.c = makeHighpass (fs, 280.0, 0.7071);
        lp.c = lp2.c = makeLowpass (fs, std::min (4000.0, 0.45 * fs), 0.7071);
        reset();
    }
    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0);
        std::fill (pre.begin(), pre.end(), 0.0);
        for (auto& b : apBuf) std::fill (b.begin(), b.end(), 0.0);
        for (int i = 0; i < 8; ++i) { pos[i] = 0; dmp[i] = 0.0; }
        prePos = 0; for (int i = 0; i < 3; ++i) apPos[i] = 0;
        hp.reset(); lp.reset(); lp2.reset();
    }

    void setType (int type)
    {
        if (type == curType) return;
        curType = type;
        double size, rt60, damp;
        switch (type) { case kRoom: size = 0.8; rt60 = 0.55; damp = 0.25; break;
                        case kChamber: size = 1.25; rt60 = 1.05; damp = 0.45; break;
                        default: size = 1.0; rt60 = 1.5; damp = 0.18; break; }
        for (int i = 0; i < 8; ++i)
        {
            len[i] = std::max (16, (int) std::lround (baseLen[i] * size));
            g[i] = std::pow (10.0, -3.0 * (double) len[i] / (rt60 * fs));
        }
        dampCoef = damp;
        rt = rt60;
    }
    double rt60() const { return rt; }

    inline void process (double in, double& outL, double& outR)
    {
        double x = lp2.process (lp.process (hp.process (in)));
        pre[(size_t) prePos] = x; prePos = (prePos + 1) % (preLen + 1);
        x = pre[(size_t) prePos];                                   // oldest sample = pre-delay
        for (int i = 0; i < 3; ++i)                                  // Schroeder all-pass diffusers
        {
            const double d = apBuf[i][(size_t) apPos[i]];
            const double y = d - 0.6 * x;
            apBuf[i][(size_t) apPos[i]] = x + 0.6 * y;
            apPos[i] = (apPos[i] + 1) % apLen[i];
            x = y;
        }
        double v[8];
        for (int i = 0; i < 8; ++i) v[i] = buf[i][(size_t) pos[i]];
        // 8x8 Hadamard mix (fast Walsh-Hadamard), normalised
        for (int s = 1; s < 8; s <<= 1)
            for (int i = 0; i < 8; i += 2 * s)
                for (int j = i; j < i + s; ++j) { const double a = v[j], b = v[j + s]; v[j] = a + b; v[j + s] = a - b; }
        const double nrm = 0.35355339059327373;                     // 1/sqrt(8)
        double l = 0.0, r = 0.0;
        for (int i = 0; i < 8; ++i)
        {
            const double raw = buf[i][(size_t) pos[i]];
            ((i & 1) ? r : l) += ((i & 2) ? -raw : raw);
            double s = v[i] * nrm * g[i];
            dmp[i] += (1.0 - dampCoef) * (s - dmp[i]);               // low-pass in the loop: highs die first
            buf[i][(size_t) pos[i]] = x * ((i & 1) ? 0.5 : -0.5) + dmp[i];
            pos[i] = (pos[i] + 1) % len[i];
        }
        outL = 0.5 * l; outR = 0.5 * r;
    }

private:
    double fs = 44100.0, dampCoef = 0.2, rt = 1.0;
    int baseLen[8] {}, len[8] {}, pos[8] {}, preLen = 1, prePos = 0, apLen[3] {}, apPos[3] {}, curType = -1;
    double g[8] {}, dmp[8] {};
    std::vector<double> buf[8], pre, apBuf[3];
    Biquad hp, lp, lp2;
};
} // namespace bbc
