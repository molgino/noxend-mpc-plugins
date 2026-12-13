// s1_map.h - the S-1's MIDI control map, as published in Roland's S-1 owner's manual v1.02 ("MIDI
// implementation chart" / "Control change list"). Every CC listed there is one plugin parameter (0..127),
// appended after the bridge's own parameters, in this order (the order is permanent once released).
// Defaults: synth part on channel 3, program change (pattern select, 0..63 = 1-01..4-16) on channel 16.
// Original NOXED code, GPL-3.0-or-later.
#pragma once

#include <cstdio>

namespace s1 {

struct Control
{
    int cc;
    const char* id;      // parameter id (permanent)
    const char* name;    // parameter name shown by the MPC (short)
    const char* label;   // caption in the skin
    int def;             // plugin default 0..127 (the S-1 is not asked for its values; SEND ALL pushes these)
};

// Main panel (page SYNTH, in the order of the hardware's sections: LFO, OSCILLATOR, FILTER, ENV, EFFECTS)
// first, then the SHIFT / MENU functions (pages SHIFT 1 and 2).
static constexpr Control kControls[] = {
    // LFO
    {3,   "cc3",   "LFO Rate",     "RATE",       64},
    {12,  "cc12",  "LFO Wave",     "WAVE",       0},
    // OSCILLATOR
    {13,  "cc13",  "OSC LFO",      "LFO",        0},
    {14,  "cc14",  "OSC Range",    "RANGE",      64},
    {19,  "cc19",  "Square Lvl",   "SQUARE",     0},
    {20,  "cc20",  "Saw Lvl",      "SAW",        100},
    {21,  "cc21",  "Sub Lvl",      "SUB",        0},
    {23,  "cc23",  "Noise Lvl",    "NOISE",      0},
    // FILTER
    {74,  "cc74",  "Filter Freq",  "FREQ",       100},
    {71,  "cc71",  "Filter Reso",  "RESO",       0},
    {24,  "cc24",  "Filter Env",   "ENV",        0},
    {25,  "cc25",  "Filter LFO",   "LFO",        0},
    // ENV
    {73,  "cc73",  "Env Attack",   "ATTACK",     0},
    {75,  "cc75",  "Env Decay",    "DECAY",      64},
    {30,  "cc30",  "Env Sustain",  "SUSTAIN",    100},
    {72,  "cc72",  "Env Release",  "RELEASE",    20},
    // EFFECTS
    {91,  "cc91",  "Reverb Lvl",   "REVERB",     0},
    {89,  "cc89",  "Reverb Time",  "REV TIME",   64},
    {92,  "cc92",  "Delay Lvl",    "DELAY",      0},
    {90,  "cc90",  "Delay Time",   "DLY TIME",   64},
    {93,  "cc93",  "Chorus",       "CHORUS",     0},
    // SHIFT functions: oscillator
    {15,  "cc15",  "Pulse Width",  "PW",         64},
    {16,  "cc16",  "PWM Source",   "PWM SRC",    0},
    {22,  "cc22",  "Sub Oct",      "SUB OCT",    0},
    {78,  "cc78",  "Noise Mode",   "NOISE MD",   0},
    {76,  "cc76",  "Fine Tune",    "FINE",       64},
    {18,  "cc18",  "OSC Bend",     "OSC BEND",   64},
    {102, "cc102", "Draw Mult",    "DRAW MUL",   0},
    {107, "cc107", "Draw Sw",      "DRAW SW",    0},
    {103, "cc103", "Chop Overt",   "CHOP OVT",   0},
    {104, "cc104", "Chop Comb",    "CHOP CMB",   0},
    // SHIFT functions: LFO, filter, amp/env
    {17,  "cc17",  "LFO Depth",    "LFO DPTH",   0},
    {79,  "cc79",  "LFO Mode",     "LFO MODE",   0},
    {105, "cc105", "LFO Key Trg",  "KEY TRG",    0},
    {106, "cc106", "LFO Sync",     "LFO SYNC",   0},
    {26,  "cc26",  "Filter Kybd",  "KYBD",       0},
    {27,  "cc27",  "Filter Bend",  "FLT BEND",   0},
    {28,  "cc28",  "Amp Env Mode", "AMP MODE",   0},
    {29,  "cc29",  "Env Trigger",  "ENV TRG",    0},
    // SHIFT functions: voice
    {80,  "cc80",  "Poly Mode",    "POLY",       0},
    {81,  "cc81",  "Chord V2",     "CHORD 2",    0},
    {82,  "cc82",  "Chord V3",     "CHORD 3",    0},
    {83,  "cc83",  "Chord V4",     "CHORD 4",    0},
    {85,  "cc85",  "V2 Shift",     "V2 SHIFT",   64},
    {86,  "cc86",  "V3 Shift",     "V3 SHIFT",   64},
    {87,  "cc87",  "V4 Shift",     "V4 SHIFT",   64},
    {5,   "cc5",   "Porta Time",   "PORTA T",    0},
    {31,  "cc31",  "Porta Mode",   "PORTA MD",   0},
    {65,  "cc65",  "Porta On",     "PORTA ON",   0},
    {77,  "cc77",  "Transpose Sw", "TRANSP",     0},
    // Performance controllers (received by the S-1, not sent by it)
    {1,   "cc1",   "Mod Wheel",    "MOD",        0},
    {10,  "cc10",  "Pan",          "PAN",        64},
    {11,  "cc11",  "Expression",   "EXPR",       127},
    {64,  "cc64",  "Damper",       "DAMPER",     0},
};
static constexpr int kNumControls = (int)(sizeof(kControls) / sizeof(kControls[0]));
static constexpr int kMainCount = 21;    // the first 21 are the main panel (page SYNTH)

// Pattern number 0..63 as the S-1 shows it: bank-number, "1-01" .. "4-16".
inline void patternName(int p, char* out, int size)
{
    if (p < 0) p = 0;
    if (p > 63) p = 63;
    std::snprintf(out, (size_t)size, "%d-%02d", p / 16 + 1, p % 16 + 1);
}

} // namespace s1
