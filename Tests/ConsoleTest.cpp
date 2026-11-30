// Boom Bap Console tests: bypass, unity level, per-channel tolerances, crosstalk, saturation, room, send-bus mode, latency, clicks, CPU.
// Build: g++ -std=c++17 -O2 -I../Source -I. ConsoleTest.cpp -o consoletest
#include <chrono>
#include <string>
#include <memory>
#include "TestUtil.h"
#include "ConsoleParamTable.h"
#include "VoiceGen.h"
using namespace tu;

struct Stereo { std::vector<double> l, r; };

static Stereo run (const bbc::Params& p, double fs, const std::vector<double>& inL, const std::vector<double>& inR)
{
    std::unique_ptr<bbc::ConsoleChain> c (new bbc::ConsoleChain());
    c->setParams (p); c->prepare (fs); c->setParams (p); c->reset();
    Stereo o; o.l.resize (inL.size()); o.r.resize (inL.size());
    for (size_t i = 0; i < inL.size(); ++i) { double l = inL[i], r = inR[i]; c->processFrame (l, r); o.l[i] = l; o.r[i] = r; }
    return o;
}
static double rmsDb (const std::vector<double>& x, size_t s, size_t n)
{
    double e = 0; size_t c = 0; for (size_t i = 0; i < n && s + i < x.size(); ++i, ++c) e += x[s + i] * x[s + i];
    return 10.0 * std::log10 (e / (double) std::max<size_t> (1, c) + 1e-20);
}
static double diffDb (const std::vector<double>& a, const std::vector<double>& b, size_t s0)
{
    double e = 0, r = 0; for (size_t i = s0; i < a.size(); ++i) { const double d = a[i] - b[i]; e += d * d; r += b[i] * b[i]; }
    return 10.0 * std::log10 ((e + 1e-30) / (r + 1e-30));
}
static double harmonic (const std::vector<double>& x, size_t s, size_t n, double f, double fs)
{
    double a = 0, b = 0;
    for (size_t i = 0; i < n; ++i) { const double ph = 2.0 * kPi * f * (double) i / fs; a += x[s + i] * std::cos (ph); b += x[s + i] * std::sin (ph); }
    return 2.0 * std::hypot (a, b) / (double) n;
}

int main (int argc, char** argv)
{
    const double fs = argc > 1 ? std::atof (argv[1]) : 44100.0;
    size_t n = 0;
    const bcp::Def* defs = bcp::defs (n);

    // ---------------------------------------------------------------- table
    {
        std::vector<std::string> ids; bool uniq = true;
        for (size_t i = 0; i < n; ++i) { for (auto& s : ids) uniq &= s != defs[i].id; ids.push_back (defs[i].id); }
        CHECK (uniq, "parameter ids are unique (%zu parameters)", n);
        const bbc::Params def; int bad = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const auto& d = defs[i];
            if (((d.d != nullptr) + (d.b != nullptr) + (d.i != nullptr)) != 1) { ++bad; continue; }
            float v = 0; if (d.d) v = (float) (def.*(d.d)); else if (d.b) v = (def.*(d.b)) ? 1.f : 0.f; else v = (float) (def.*(d.i));
            if (d.kind == bcp::kFloat) { if (std::fabs (v - d.def) > 1e-4f || d.def < d.lo || d.def > d.hi) { std::printf ("  %s default\n", d.id); ++bad; } }
            else if (d.kind == bcp::kBool) { if ((v > 0.5f) != (d.def > 0.5f)) ++bad; }
            else if ((int) v != (int) d.def || (int) d.def >= bcp::choiceCount (d.choices)) ++bad;
        }
        CHECK (bad == 0, "every table default equals the Params default and lies inside its range");
    }

    // test material: a stereo vocal-like signal (R slightly different)
    vg::Opts o;
    o.scaleDb = -8.0;                                   // channel-like level: the synthetic voice peaks at -0.7 dBFS at 0 dB
    const auto mono = vg::make (fs, 14.0, o);
    std::vector<double> L = mono, R (mono.size());
    for (size_t i = 0; i < mono.size(); ++i) R[i] = 0.85 * mono[(i + 9) % mono.size()];
    const size_t s0 = (size_t) (2.0 * fs), nn = L.size() - s0;
    bbc::Params off; off.consoleOn = false; off.roomOn = false;

    // ---------------------------------------------------------------- bypass
    {
        const auto out = run (off, fs, L, R);
        double mx = 0; for (size_t i = 0; i < L.size(); ++i) mx = std::max (mx, std::max (std::fabs (out.l[i] - L[i]), std::fabs (out.r[i] - R[i])));
        CHECK (mx < 1e-9, "both parts off: output equals input (max error %.2e)", mx);
    }

    // ---------------------------------------------------------------- level stays the same
    for (double drive : { 0.4, 1.0 })
        for (double tol : { 0.0, 1.0 })
        {
            bbc::Params p = off; p.consoleOn = true; p.drive = drive; p.tolerance = tol; p.channel = 17;
            const auto out = run (p, fs, L, R);
            const double d = rmsDb (out.l, s0, nn) - rmsDb (L, s0, nn);
            CHECK (std::fabs (d) < (drive > 0.9 ? 1.5 : 1.0), "console, drive %.1f, variation %.1f: level change %.2f dB (stays the same)", drive, tol, d);
        }

    // ---------------------------------------------------------------- per-channel tolerances
    {
        auto go = [&] (double ch, double tol) { bbc::Params p = off; p.consoleOn = true; p.tolerance = tol; p.channel = ch; return run (p, fs, L, R); };
        const auto a = go (1, 0.5), a2 = go (1, 0.5), b = go (2, 0.5);
        const double same = diffDb (a.l, a2.l, s0), diff = diffDb (a.l, b.l, s0);
        CHECK (same < -120.0, "same channel number gives the identical sound (%.0f dB)", same);
        CHECK (diff > -60.0 && diff < -20.0, "channels 1 and 2 differ slightly: %.1f dB (audible only as cohesion, never as a different sound)", diff);
        const auto z1 = go (1, 0.0), z2 = go (2, 0.0);
        const double zd = diffDb (z1.l, z2.l, s0);
        CHECK (zd < -120.0, "variation 0: every channel is identical (%.0f dB)", zd);

        // spread of the tolerances over all 99 channels
        double gmin = 1e9, gmax = -1e9, lmin = 1e9, lmax = -1e9, hmin = 1e9, hmax = -1e9;
        for (int ch = 1; ch <= 99; ++ch)
        {
            bbc::ConsoleChain c; bbc::Params p; p.tolerance = 1.0; p.channel = ch; c.prepare (fs); c.setParams (p);
            gmin = std::min (gmin, c.channelGainDb()); gmax = std::max (gmax, c.channelGainDb());
            lmin = std::min (lmin, c.channelLowDb());  lmax = std::max (lmax, c.channelLowDb());
            hmin = std::min (hmin, c.channelHighDb()); hmax = std::max (hmax, c.channelHighDb());
        }
        std::printf ("  tolerances over 99 channels (variation 100 %%): gain %.2f..%.2f dB, low %.2f..%.2f dB, high %.2f..%.2f dB\n", gmin, gmax, lmin, lmax, hmin, hmax);
        CHECK (gmax - gmin > 0.4 && gmax <= 0.31 && gmin >= -0.31, "channel gain spreads over about +/-0.3 dB");
        CHECK (lmax - lmin > 0.8 && hmax - hmin > 0.9, "channel tone tilt spreads over about +/-0.6 / 0.7 dB");
    }

    // ---------------------------------------------------------------- crosstalk
    {
        std::vector<double> z (L.size(), 0.0);
        bbc::Params p = off; p.consoleOn = true; p.drive = 0.0; p.tolerance = 1.0; p.channel = 5;
        const auto out = run (p, fs, L, z);
        const double xt = rmsDb (out.r, s0, nn) - rmsDb (out.l, s0, nn);
        std::printf ("  crosstalk L->R: %.1f dB\n", xt);
        CHECK (xt < -38.0 && xt > -62.0, "crosstalk is tiny but present (%.1f dB)", xt);
    }

    // ---------------------------------------------------------------- saturation
    {
        const size_t N = (size_t) fs;
        std::vector<double> sine (N + (size_t) fs), z (sine.size(), 0.0);
        for (size_t i = 0; i < sine.size(); ++i) sine[i] = 0.5 * std::sin (2.0 * kPi * 1000.0 * (double) i / fs);
        for (double drive : { 0.0, 0.4, 1.0 })
        {
            bbc::Params p = off; p.consoleOn = true; p.drive = drive; p.tolerance = 0.0;
            const auto out = run (p, fs, sine, sine);
            const double f1 = harmonic (out.l, (size_t) fs, N, 1000.0, fs);
            double h = 0; for (int k = 2; k <= 5; ++k) { const double a = harmonic (out.l, (size_t) fs, N, 1000.0 * k, fs); h += a * a; }
            const double thd = 100.0 * std::sqrt (h) / f1;
            std::printf ("  drive %.1f: THD at -6 dBFS = %.2f %%\n", drive, thd);
            if (drive == 0.0) CHECK (thd < 0.05, "drive 0: no distortion (%.3f %%)", thd);
            else if (drive == 0.4) CHECK (thd > 0.3 && thd < 6.0, "drive 40 %%: subtle colour (%.2f %%)", thd);
            else CHECK (thd > 1.0 && thd < 15.0, "drive 100 %%: clear colour, not crushed (%.2f %%)", thd);
        }
    }

    // ---------------------------------------------------------------- room
    {
        bbc::Params p = off; p.roomOn = true; p.roomMode = bbc::kOnTrack; p.roomAmount = 0.5;
        const auto out = run (p, fs, L, R);
        const double wet = diffDb (out.l, L, s0);
        std::printf ("  room on the track at 50 %%: %.1f dB below the signal\n", wet);
        CHECK (wet < -22.0 && wet > -50.0, "room on the track is felt, not heard (%.1f dB below the signal)", wet);
        p.roomAmount = 1.0;
        const double wetMax = diffDb (run (p, fs, L, R).l, L, s0);
        CHECK (wetMax > wet + 8.0 && wetMax < -10.0, "room amount 100 %% is louder but still a room, not a reverb (%.1f dB)", wetMax);

        // types differ
        double prev = 0; int ok = 0;
        for (int t = 0; t < 3; ++t) { p.roomType = t; p.roomAmount = 0.5; const double d = diffDb (run (p, fs, L, R).l, out.l, s0); if (t != bbc::kStudio && d > -60.0) ++ok; prev = d; }
        (void) prev;
        CHECK (ok == 2, "the three room types sound different");

        // send bus: only the room comes out, dry is gone; with the room off the bus passes the signal
        bbc::Params b = off; b.roomOn = true; b.roomMode = bbc::kSendBus; b.roomAmount = 0.5;
        const auto bus = run (b, fs, L, R);
        const double busRel = rmsDb (bus.l, s0, nn) - rmsDb (L, s0, nn);
        CHECK (busRel < -12.0 && busRel > -45.0, "send bus: only the room is output (%.1f dB re the input)", busRel);
        double c = 0, ee = 0, ff = 0; for (size_t i = s0; i < L.size(); ++i) { c += bus.l[i] * L[i]; ee += bus.l[i] * bus.l[i]; ff += L[i] * L[i]; }
        CHECK (std::fabs (c) / std::sqrt (ee * ff) < 0.5, "send bus output is a diffuse room, not a copy of the input (correlation %.2f)", std::fabs (c) / std::sqrt (ee * ff));
        b.roomOn = false;
        const auto bypass = run (b, fs, L, R);
        CHECK (diffDb (bypass.l, L, s0) < -100.0, "send bus with the room off passes the signal");

        // tail
        std::vector<double> burst ((size_t) (4.0 * fs), 0.0), z (burst.size(), 0.0);
        for (size_t i = 0; i < (size_t) (0.05 * fs); ++i) burst[i] = 0.5 * std::sin (2.0 * kPi * 600.0 * (double) i / fs) * (1.0 - (double) i / (0.05 * fs));
        b.roomOn = true; b.roomType = bbc::kStudio;
        const auto t = run (b, fs, burst, z);
        const double e1 = rmsDb (t.l, (size_t) (0.1 * fs), (size_t) (0.2 * fs)), e2 = rmsDb (t.l, (size_t) (3.0 * fs), (size_t) (0.5 * fs));
        CHECK (e2 < e1 - 25.0, "room tail dies away naturally (%.1f dB -> %.1f dB)", e1, e2);
    }

    // ---------------------------------------------------------------- latency, clicks, silence, extremes, CPU
    {
        std::vector<double> click ((size_t) (0.2 * fs), 0.0), z (click.size(), 0.0); click[100] = 0.2;
        bbc::Params p = off; p.consoleOn = true;
        const auto out = run (p, fs, click, z);
        size_t pk = 0; for (size_t i = 0; i < out.l.size(); ++i) if (std::fabs (out.l[i]) > std::fabs (out.l[pk])) pk = i;
        CHECK (std::abs ((int) pk - 100) <= 1 && bbc::ConsoleChain().latencySamples() == 0, "zero latency (click moves by %d samples)", (int) pk - 100);
    }
    {
        // switching on/off in the middle of a signal makes no click
        std::vector<double> sine ((size_t) (2.0 * fs));
        for (size_t i = 0; i < sine.size(); ++i) sine[i] = 0.3 * std::sin (2.0 * kPi * 220.0 * (double) i / fs);
        std::unique_ptr<bbc::ConsoleChain> c (new bbc::ConsoleChain());
        bbc::Params p; c->prepare (fs); c->setParams (p); c->reset();
        double worst = 0, prev = 0;
        for (size_t i = 0; i < sine.size(); ++i)
        {
            if (i == sine.size() / 3) { p.consoleOn = false; p.roomOn = false; c->setParams (p); }
            if (i == 2 * sine.size() / 3) { p.consoleOn = true; p.roomOn = true; c->setParams (p); }
            double l = sine[i], r = sine[i]; c->processFrame (l, r);
            if (i > 1000) { worst = std::max (worst, std::fabs (l - prev)); }
            prev = l;
        }
        const double natural = 0.3 * 2.0 * kPi * 220.0 / fs;
        CHECK (worst < natural * 1.6 + 0.002, "switching parts on and off does not click (largest step %.4f, natural %.4f)", worst, natural);
    }
    {
        std::vector<double> z ((size_t) (3.0 * fs), 0.0);
        bbc::Params p; const auto out = run (p, fs, z, z);
        double mx = 0; for (double v : out.l) mx = std::max (mx, std::fabs (v));
        CHECK (mx < 1e-6, "silence in, silence out (%.2e)", mx);
        bbc::Params x; x.drive = 1; x.tolerance = 1; x.roomAmount = 1; x.outGainDb = 12; x.roomMode = bbc::kSendBus;
        std::vector<double> loud = L; for (auto& v : loud) v *= 6.0;
        const auto hot = run (x, fs, loud, loud);
        bool fin = true; for (double v : hot.l) fin &= std::isfinite (v);
        CHECK (fin, "extreme settings: finite");
    }
    {
        bbc::Params p; std::unique_ptr<bbc::ConsoleChain> c (new bbc::ConsoleChain());
        c->prepare (fs); c->setParams (p); c->reset();
        std::vector<float> a (L.begin(), L.end()), b (R.begin(), R.end());
        const auto t0 = std::chrono::steady_clock::now();
        c->process (a.data(), b.data(), (int) a.size());
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double load = 100.0 * sec / 14.0;
        CHECK (load < 3.0, "CPU load %.2f %% of one core (it goes on every channel)", load);
    }

    // ---------------------------------------------------------------- every parameter changes the sound
    {
        bbc::Params base; base.channel = 9;
        const auto ref = run (base, fs, L, R);
        for (size_t k = 0; k < n; ++k)
        {
            const auto& d = defs[k];
            float cur = 0; if (d.d) cur = (float) (base.*(d.d)); else if (d.b) cur = (base.*(d.b)) ? 1.f : 0.f; else cur = (float) (base.*(d.i));
            std::vector<float> trials;
            if (d.kind == bcp::kBool) trials.push_back (cur > 0.5f ? 0.f : 1.f);
            else if (d.kind == bcp::kChoice) { for (int c = 0; c < bcp::choiceCount (d.choices); ++c) if (c != (int) cur) trials.push_back ((float) c); }
            else { trials.push_back (d.lo); trials.push_back (d.hi); }
            double worst = -300;
            for (float t : trials)
            {
                if (d.kind == bcp::kFloat && std::fabs (t - cur) < 1e-6f) continue;
                bbc::Params p = base; bcp::applyValue (p, d, t);
                worst = std::max (worst, diffDb (run (p, fs, L, R).l, ref.l, s0));
            }
            CHECK (worst > -70.0, "%s changes the sound (difference %.1f dB)", d.id, worst);
        }
    }

    std::printf ("%s (%d failure%s)\n", failures ? "FAILED" : "ALL PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
