// Boom Bap Console: put it on every channel. Two independent parts, each on/off:
//   CONSOLE  a little analog-desk character per channel: soft saturation, warm tilt, and per-channel "component tolerances"
//            (tiny level, tone and crosstalk differences that are different on every channel, so a mix of many channels
//            is never perfectly identical, like a real desk).
//   ROOM     one tiny shared space. Far below the level where it is heard as reverb: it is felt as depth and glue.
//            "On the track" adds it in place; "On a send bus" outputs only the room, for one bus that every channel feeds.
// Zero latency. JUCE-free.
#pragma once

#include "DSP.h"
#include "Reverb.h"

namespace bbc
{
using namespace bb;

enum RoomType { kTight = 0, kStudio = 1, kPlateRoom = 2 };
enum RoomMode { kOnTrack = 0, kSendBus = 1 };

struct Params
{
    bool   consoleOn = true;
    double drive = 0.4;          // saturation and warmth
    double tolerance = 0.5;      // how different each channel is
    double channel = 1.0;        // 1..99: which set of tolerances this channel gets

    bool   roomOn = true;
    int    roomType = kStudio;
    int    roomMode = kOnTrack;
    double roomAmount = 0.5;

    double outGainDb = 0.0;
};

class ConsoleChain
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        room.prepare (fs);
        consoleSm.setup (15.0, fs); roomSm.setup (30.0, fs); dryBusSm.setup (30.0, fs); satSm.setup (30.0, fs);
        reset();
    }
    void reset()
    {
        for (auto* b : { &lsL, &lsR, &hsL, &hsR }) b->reset();
        satL.reset(); satR.reset(); room.reset();
        consoleSm.v = P.consoleOn ? 1.0 : 0.0; roomSm.v = P.roomOn ? 1.0 : 0.0;
        dryBusSm.v = (P.roomOn && P.roomMode == kSendBus) ? 0.0 : 1.0; satSm.v = P.drive;
        wetRms = 0;
    }

    void setParams (const Params& p)
    {
        const bool seedChanged = (int) std::lround (p.channel) != (int) std::lround (P.channel) || ! init;
        P = p; init = true;
        if (seedChanged) drawTolerances ((int) std::lround (P.channel));

        const double tol = P.tolerance;
        chGainDb = gainRaw * 0.30 * tol;
        chLowDb = lowRaw * 0.60 * tol;
        chHighDb = highRaw * 0.70 * tol;
        driveVar = 1.0 + 0.15 * driveRaw * tol;
        biasVar = 1.0 + 0.5 * biasRaw * tol;
        xtalk = dbToLin (-46.0) * (1.0 + 0.4 * (2.0 * xtRaw - 1.0) * tol);
        chGainLin = dbToLin (chGainDb);

        // desk character: a little weight below, a little softness above, then this channel's own tilt
        const double warm = P.drive;
        const double lowDb = 0.6 * warm + chLowDb, highDb = -0.5 * warm + chHighDb;
        lsL.c = lsR.c = makeLowShelf (fs, 110.0, lowDb);
        hsL.c = hsR.c = makeHighShelf (fs, std::min (10000.0, 0.42 * fs), highDb);

        room.setType (P.roomType == kTight ? kRoom : P.roomType == kPlateRoom ? kPlate : kChamber);
        const bool bus = P.roomMode == kSendBus;
        roomGain = bus ? dbToLin (-12.0 + 12.0 * P.roomAmount) : dbToLin (-36.0 + 18.0 * P.roomAmount);
        outLin = dbToLin (P.outGainDb);
    }

    inline void processFrame (double& l, double& r)
    {
        const double dl = l, dr = r;

        // ---- console path
        double cl = l, cr = r;
        {
            const double a = satSm.next (P.drive);
            if (a > 0.002)
            {
                const double drv = (1.0 + 0.9 * a) * driveVar, bias = 0.03 * a * biasVar;
                cl = satL.process (cl, drv, bias); cr = satR.process (cr, drv, bias);
            }
            cl = hsL.process (lsL.process (cl)); cr = hsR.process (lsR.process (cr));
            const double xl = cl + xtalk * (cr - cl), xr = cr + xtalk * (cl - cr);
            cl = xl * chGainLin; cr = xr * chGainLin;
        }
        const double cm = consoleSm.next (P.consoleOn ? 1.0 : 0.0);
        l = dl + cm * (cl - dl); r = dr + cm * (cr - dr);

        // ---- room
        const double rm = roomSm.next (P.roomOn ? 1.0 : 0.0);
        double wl = 0, wr = 0;
        room.process (0.5 * (dl + dr), wl, wr);
        wl *= roomGain * rm; wr *= roomGain * rm;
        const double dryBus = dryBusSm.next ((P.roomOn && P.roomMode == kSendBus) ? 0.0 : 1.0);
        l = l * dryBus + wl; r = r * dryBus + wr;
        wetRms += 0.0005 * (0.5 * (wl * wl + wr * wr) - wetRms);

        l *= outLin; r *= outLin;
    }

    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i) { double l = L[i], r = R[i]; processFrame (l, r); L[i] = (float) l; R[i] = (float) r; }
    }

    int latencySamples() const { return 0; }

    // read-outs (this channel's own character)
    double channelGainDb() const { return chGainDb; }
    double channelLowDb() const { return chLowDb; }
    double channelHighDb() const { return chHighDb; }
    double crosstalkDb() const { return linToDb (xtalk); }
    double roomLevelDb() const { return 10.0 * std::log10 (wetRms + 1.0e-12); }

private:
    void drawTolerances (int ch)
    {
        Rng g; g.seed ((uint32_t) (ch * 2654435761u + 12345u));
        for (int i = 0; i < 4; ++i) g.nextU();                       // warm up the generator
        gainRaw = g.bi(); lowRaw = g.bi(); highRaw = g.bi(); driveRaw = g.bi(); biasRaw = g.bi(); xtRaw = g.uni();
    }

    double fs = 44100.0;
    Params P;
    bool init = false;
    double gainRaw = 0, lowRaw = 0, highRaw = 0, driveRaw = 0, biasRaw = 0, xtRaw = 0;
    double chGainDb = 0, chLowDb = 0, chHighDb = 0, chGainLin = 1.0, driveVar = 1.0, biasVar = 1.0, xtalk = 0, roomGain = 0, outLin = 1.0, wetRms = 0;
    Biquad lsL, lsR, hsL, hsR;
    Saturator satL, satR;
    Reverb room;
    Smooth consoleSm, roomSm, dryBusSm, satSm;
};
} // namespace bbc
