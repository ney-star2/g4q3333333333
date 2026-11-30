// Single source of truth for every parameter of Boom Bap Console (JUCE-free).
#pragma once

#include <cmath>
#include <cstddef>
#include "ConsoleDSP.h"

namespace bcp
{
enum Kind { kFloat = 0, kBool = 1, kChoice = 2 };

struct Def
{
    const char* id;
    const char* name;
    const char* caption;
    const char* section;
    Kind        kind;
    float       lo, hi, step, skew, def;
    const char* unit;
    int         decimals;
    const char* choices;
    double bbc::Params::* d;
    bool   bbc::Params::* b;
    int    bbc::Params::* i;
    const char* tip;
};

#define BCP_F(id, name, cap, sec, member, lo, hi, step, def, unit, dec, tip) \
    { id, name, cap, sec, bcp::kFloat, lo, hi, step, 1.f, def, unit, dec, nullptr, &bbc::Params::member, nullptr, nullptr, tip }
#define BCP_B(id, name, cap, sec, member, def, tip) \
    { id, name, cap, sec, bcp::kBool, 0, 1, 1, 1, def ? 1.0f : 0.0f, "", 0, nullptr, nullptr, &bbc::Params::member, nullptr, tip }
#define BCP_C(id, name, cap, sec, member, choices, def, tip) \
    { id, name, cap, sec, bcp::kChoice, 0, 0, 1, 1, (float) (def), "", 0, choices, nullptr, nullptr, &bbc::Params::member, tip }

inline const Def* defs (size_t& count)
{
    static const Def table[] =
    {
        BCP_B ("consoleOn", "Console On",   "Console",   "CONSOLE", consoleOn, true,
               "Analog-desk character on this channel: soft saturation, a little warm tilt, and this channel's own tolerances."),
        BCP_F ("drive",     "Console Drive", "Warmth",   "CONSOLE", drive, 0.f, 1.f, 0.01f, 0.4f, "%", 0,
               "How much desk colour. 20-50 % is the 'finished record' range; the level stays the same."),
        BCP_F ("tolerance", "Variation",    "Variation", "CONSOLE", tolerance, 0.f, 1.f, 0.01f, 0.5f, "%", 0,
               "How different each channel is from the others (tiny level, tone and crosstalk differences). 0 = every channel identical."),
        BCP_F ("channel",   "Channel",      "Channel",   "CONSOLE", channel, 1.f, 99.f, 1.f, 1.f, "", 0,
               "Which set of tolerances this channel gets. A new copy picks a random one; give every channel a different number."),

        BCP_B ("roomOn",    "Room On",      "Room",      "ROOM", roomOn, true,
               "A tiny shared space, far below the level where it is heard as reverb. Felt as depth and glue."),
        BCP_C ("roomType",  "Room Type",    "Type",      "ROOM", roomType, "Tight room|Studio|Plate", 1,
               "Tight room: close and dry. Studio: a normal live room. Plate: a little more shimmer."),
        BCP_C ("roomMode",  "Room Mode",    "Mode",      "ROOM", roomMode, "On the track|On a send bus", 0,
               "On the track: a little room is added to this channel. On a send bus: only the room is output, for one bus that every channel sends to."),
        BCP_F ("roomAmt",   "Room Amount",  "Amount",    "ROOM", roomAmount, 0.f, 1.f, 0.01f, 0.5f, "%", 0,
               "How much room. On the track the default is very low on purpose."),

        BCP_F ("outGain",   "Output",       "Output",    "OUTPUT", outGainDb, -12.f, 12.f, 0.1f, 0.f, "dB", 1,
               "Final trim."),
    };
    count = sizeof (table) / sizeof (table[0]);
    return table;
}

inline void applyValue (bbc::Params& p, const Def& d, float v)
{
    if (d.d) p.*(d.d) = (double) v;
    else if (d.b) p.*(d.b) = v > 0.5f;
    else if (d.i) p.*(d.i) = (int) std::lround (v);
}

inline int choiceCount (const char* choices)
{
    int n = 1;
    for (const char* c = choices; *c; ++c) if (*c == '|') ++n;
    return n;
}
} // namespace bcp
