// dn2_map.h - the per-track MIDI CCs of the Elektron Digitone II (user manual OS 1.00A, appendix C
// "MIDI", cross-checked with midi.guide). One plugin instance controls one device track: everything here
// is sent on the plugin's MIDI channel (= that track's channel on the device). The send FX and mixer
// (FX channel) are not included. Every entry is one plugin parameter, appended after the bridge's own
// parameters in this order (permanent once released). Original NOXED code, GPL-3.0-or-later.
//
// The SYN pages are machine dependent (FM Tone, FM Drum, Wavetone, Swarmer): the CC is the same data-entry
// knob A-H of SYN page 1-4, only its meaning changes. The skin shows the names of the machine chosen with
// the plugin's MACHINE switch; the values are sent as they are.
#pragma once

namespace dn2 {

enum Page { kTrig, kSyn1, kSyn2, kSyn3, kSyn4, kFilter, kAmp, kFx, kLfo, kNumPages };

struct Control
{
    int cc;
    const char* id;     // parameter id (permanent)
    const char* name;   // parameter name in MPC lists
    int max;            // highest value the device uses (0..max is sent as is)
    int def;            // plugin default (sent only when changed or with SEND ALL)
    int page;
};

static constexpr Control kControls[] = {
    // TRIG / track
    {3,   "dn_note",    "Note",        127, 60,  kTrig},
    {4,   "dn_vel",     "Velocity",    127, 100, kTrig},
    {5,   "dn_len",     "Length",      127, 30,  kTrig},
    {9,   "dn_portat",  "Porta Time",  127, 0,   kTrig},
    {65,  "dn_portaon", "Porta On",    1,   0,   kTrig},
    {13,  "dn_ftrig",   "Filter Trig", 1,   1,   kTrig},
    {14,  "dn_ltrig",   "LFO Trig",    1,   1,   kTrig},
    {95,  "dn_tlevel",  "Track Level", 127, 100, kTrig},
    {94,  "dn_mute",    "Mute",        1,   0,   kTrig},
    // SYN page 1-4, data-entry knobs A-H
    {40, "dn_s1a", "Syn1 A", 127, 0, kSyn1}, {41, "dn_s1b", "Syn1 B", 127, 0, kSyn1},
    {42, "dn_s1c", "Syn1 C", 127, 0, kSyn1}, {43, "dn_s1d", "Syn1 D", 127, 0, kSyn1},
    {44, "dn_s1e", "Syn1 E", 127, 0, kSyn1}, {45, "dn_s1f", "Syn1 F", 127, 0, kSyn1},
    {46, "dn_s1g", "Syn1 G", 127, 0, kSyn1}, {47, "dn_s1h", "Syn1 H", 127, 0, kSyn1},
    {48, "dn_s2a", "Syn2 A", 127, 0, kSyn2}, {49, "dn_s2b", "Syn2 B", 127, 0, kSyn2},
    {50, "dn_s2c", "Syn2 C", 127, 0, kSyn2}, {51, "dn_s2d", "Syn2 D", 127, 0, kSyn2},
    {52, "dn_s2e", "Syn2 E", 127, 0, kSyn2}, {53, "dn_s2f", "Syn2 F", 127, 0, kSyn2},
    {54, "dn_s2g", "Syn2 G", 127, 0, kSyn2}, {55, "dn_s2h", "Syn2 H", 127, 0, kSyn2},
    {56, "dn_s3a", "Syn3 A", 127, 0, kSyn3}, {57, "dn_s3b", "Syn3 B", 127, 0, kSyn3},
    {58, "dn_s3c", "Syn3 C", 127, 0, kSyn3}, {59, "dn_s3d", "Syn3 D", 127, 0, kSyn3},
    {60, "dn_s3e", "Syn3 E", 127, 0, kSyn3}, {61, "dn_s3f", "Syn3 F", 127, 0, kSyn3},
    {62, "dn_s3g", "Syn3 G", 127, 0, kSyn3}, {63, "dn_s3h", "Syn3 H", 127, 0, kSyn3},
    {70, "dn_s4a", "Syn4 A", 127, 0, kSyn4}, {71, "dn_s4b", "Syn4 B", 127, 0, kSyn4},
    {72, "dn_s4c", "Syn4 C", 127, 0, kSyn4}, {73, "dn_s4d", "Syn4 D", 127, 0, kSyn4},
    {74, "dn_s4e", "Syn4 E", 127, 0, kSyn4}, {75, "dn_s4f", "Syn4 F", 127, 0, kSyn4},
    {76, "dn_s4g", "Syn4 G", 127, 0, kSyn4}, {77, "dn_s4h", "Syn4 H", 127, 0, kSyn4},
    // FILTER (F and G depend on the filter type: resonance / type, feedback / LPF, gain / Q)
    {20, "dn_fatk",   "Flt Attack",  127, 0,   kFilter},
    {21, "dn_fdec",   "Flt Decay",   127, 64,  kFilter},
    {22, "dn_fsus",   "Flt Sustain", 127, 0,   kFilter},
    {23, "dn_frel",   "Flt Release", 127, 64,  kFilter},
    {16, "dn_ffreq",  "Flt Freq",    127, 127, kFilter},
    {17, "dn_ff",     "Flt Reso/F",  127, 0,   kFilter},
    {18, "dn_fg",     "Flt Type/G",  127, 0,   kFilter},
    {24, "dn_fenv",   "Flt Env",     127, 64,  kFilter},
    {19, "dn_fdly",   "Flt Env Dly", 127, 0,   kFilter},
    {26, "dn_fkey",   "Flt KeyTrk",  100, 0,   kFilter},
    {27, "dn_fbase",  "Flt Base",    127, 0,   kFilter},
    {28, "dn_fwidth", "Flt Width",   127, 127, kFilter},
    {25, "dn_freset", "Flt Env Rst", 1,   1,   kFilter},
    // AMP
    {84, "dn_aatk",   "Amp Attack",  127, 0,   kAmp},
    {85, "dn_ahold",  "Amp Hold",    127, 0,   kAmp},
    {86, "dn_adec",   "Amp Decay",   127, 64,  kAmp},
    {87, "dn_asus",   "Amp Sustain", 127, 127, kAmp},
    {88, "dn_arel",   "Amp Release", 127, 32,  kAmp},
    {92, "dn_areset", "Amp Env Rst", 1,   1,   kAmp},
    {91, "dn_amode",  "Amp Mode",    1,   0,   kAmp},
    {89, "dn_apan",   "Pan",         127, 64,  kAmp},
    {90, "dn_avol",   "Volume",      127, 100, kAmp},
    // FX (track)
    {78, "dn_bitr",   "Bit Reduce",  127, 0,   kFx},
    {79, "dn_srr",    "SR Reduce",   127, 0,   kFx},
    {80, "dn_srrr",   "SRR Route",   1,   0,   kFx},
    {81, "dn_ovr",    "Overdrive",   127, 0,   kFx},
    {82, "dn_ovrr",   "OD Route",    1,   0,   kFx},
    {30, "dn_dsend",  "Delay Send",  127, 0,   kFx},
    {31, "dn_rsend",  "Reverb Send", 127, 0,   kFx},
    {29, "dn_csend",  "Chorus Send", 127, 0,   kFx},
    // LFO 1 and 2 (LFO 3 is NRPN only)
    {102, "dn_l1spd",  "LFO1 Speed",  127, 64, kLfo},
    {103, "dn_l1mul",  "LFO1 Mult",   23,  0,  kLfo},
    {104, "dn_l1fade", "LFO1 Fade",   127, 64, kLfo},
    {105, "dn_l1dst",  "LFO1 Dest",   127, 0,  kLfo},
    {106, "dn_l1wav",  "LFO1 Wave",   6,   0,  kLfo},
    {107, "dn_l1sph",  "LFO1 Phase",  127, 0,  kLfo},
    {108, "dn_l1mode", "LFO1 Mode",   4,   0,  kLfo},
    {109, "dn_l1dep",  "LFO1 Depth",  127, 64, kLfo},
    {111, "dn_l2spd",  "LFO2 Speed",  127, 64, kLfo},
    {112, "dn_l2mul",  "LFO2 Mult",   23,  0,  kLfo},
    {113, "dn_l2fade", "LFO2 Fade",   127, 64, kLfo},
    {114, "dn_l2dst",  "LFO2 Dest",   127, 0,  kLfo},
    {115, "dn_l2wav",  "LFO2 Wave",   6,   0,  kLfo},
    {116, "dn_l2sph",  "LFO2 Phase",  127, 0,  kLfo},
    {117, "dn_l2mode", "LFO2 Mode",   4,   0,  kLfo},
    {118, "dn_l2dep",  "LFO2 Depth",  127, 64, kLfo},
};
static constexpr int kNumControls = (int)(sizeof(kControls) / sizeof(kControls[0]));

} // namespace dn2
