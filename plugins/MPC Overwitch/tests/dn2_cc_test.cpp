// Desktop test of the Digitone II track controls: nothing sent while MIDI Ch is Off or after a load,
// turning a control sends its CC on MIDI Ch once, a track CC moves the control, SEND ALL, notes still pass.
// OB_MIDI_DEV = file that receives what the plugin sends.
#include "mpc_plugin.h"
#undef MPC_PLUGIN_ENTRY
#define MPC_PLUGIN_ENTRY(x)
#include "../src/MPCOverwitch.cpp"

#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>
#include <vector>

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL " __VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static std::vector<uint8_t> readAll(const char* p)
{
    std::vector<uint8_t> v;
    if (FILE* f = std::fopen(p, "rb")) { int c; while ((c = std::fgetc(f)) != EOF) v.push_back((uint8_t)c); std::fclose(f); }
    return v;
}
static int count(const std::vector<uint8_t>& v, std::vector<uint8_t> m)
{
    int n = 0;
    for (size_t i = 0; i + m.size() <= v.size(); ++i) if (std::equal(m.begin(), m.end(), v.begin() + (long)i)) ++n;
    return n;
}
static int find(int cc) { for (int i = 0; i < dn2::kNumControls; ++i) if (dn2::kControls[i].cc == cc) return kCcFirst + i; return -1; }

int main()
{
    const char* out = std::getenv("OB_MIDI_DEV");
    if (!out) { std::printf("set OB_MIDI_DEV\n"); return 2; }
    MPCOverwitch p;
    p.prepare(48000, 256);
    p.reset();
    float l[256], r[256];
    float* outs[2] = {l, r};
    auto run = [&](int blocks, const mpc::MidiEvent* ev = nullptr, int nev = 0) {
        for (int b = 0; b < blocks; ++b)
        {
            mpc::ProcessContext c;
            c.outputs = outs; c.numOutputs = 2; c.numFrames = 256; c.sampleRate = 48000;
            if (b == 0) { c.midi = ev; c.numMidiEvents = nev; }
            p.process(c);
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    };
    // unique CC numbers, ranges
    bool seen[128] = {};
    for (int i = 0; i < dn2::kNumControls; ++i) { CHECK(!seen[dn2::kControls[i].cc], "duplicate CC %d", dn2::kControls[i].cc); seen[dn2::kControls[i].cc] = true; }
    CHECK(p.numParams() == kNumParams && kBoost == kCcFirst + dn2::kNumControls, "param count");
    const int freq = find(16), sus = find(87);
    run(40);
    // MIDI Ch Off: turning sends nothing
    p.set(freq, 40);
    run(10);
    CHECK(readAll(out).empty(), "nothing sent while MIDI Ch is Off (%zu bytes)", readAll(out).size());
    // choose channel 5: still nothing until a control moves
    p.set(kMidiCh, 5);
    run(60);
    CHECK(readAll(out).empty(), "choosing a channel sends nothing by itself");
    p.set(freq, 41);
    p.set(sus, 99);
    run(10);
    auto o = readAll(out);
    CHECK(count(o, {0xB4, 16, 41}) == 1, "Flt Freq CC16=41 on ch5 once");
    CHECK(count(o, {0xB4, 87, 99}) == 1, "Amp Sustain CC87=99 on ch5 once");
    // track CC moves the control; forwarded once (by the track), not twice
    mpc::MidiEvent ev[2];
    ev[0].data[0] = 0xB0; ev[0].data[1] = 74; ev[0].data[2] = 33; ev[0].size = 3;      // Syn4 E
    ev[1].data[0] = 0x90; ev[1].data[1] = 60; ev[1].data[2] = 100; ev[1].size = 3;     // a note
    run(10, ev, 2);
    o = readAll(out);
    CHECK(p.getInt(find(74)) == 33 && count(o, {0xB4, 74, 33}) == 1, "track CC74 -> control, sent once (%d)", count(o, {0xB4, 74, 33}));
    CHECK(count(o, {0x94, 60, 100}) == 1, "note forwarded on ch5");
    // range clamp: LFO1 Wave max 6
    p.set(find(106), 9);
    run(5);
    CHECK(p.getInt(find(106)) == 6, "LFO wave clamped");
    // SEND ALL
    size_t before = readAll(out).size();
    p.set(kSendAll, 1);
    run(40);
    o = readAll(out);
    std::vector<uint8_t> tail(o.begin() + (long)before, o.end());
    int ccs = 0;
    for (size_t i = 0; i + 2 < tail.size(); ++i) if (tail[i] == 0xB4) ++ccs;
    CHECK(ccs == dn2::kNumControls, "send all: %d CCs", ccs);
    CHECK(!p.getBool(kSendAll), "send all released");
    // 0.8: MIDI in from the device (UB_MIDI_IN = FIFO standing in for the Digitone's USB MIDI out)
    if (const char* in = std::getenv("UB_MIDI_IN"))
    {
        int wfd = ::open(in, O_RDWR | O_NONBLOCK);
        run(60);   // receiver opens the FIFO
        // a knob on the device moves the control, not sent back
        uint8_t k1[] = {0xB4, 16, 77};
        (void)!::write(wfd, k1, sizeof k1);
        run(30);
        o = readAll(out);
        CHECK(p.getInt(freq) == 77 && count(o, {0xB4, 16, 77}) == 0, "device CC16 -> control, no echo");
        // a held note, then the device mutes the track: the note is released, new notes are held back
        mpc::MidiEvent on[1];
        on[0].data[0] = 0x90; on[0].data[1] = 64; on[0].data[2] = 90; on[0].size = 3;
        run(5, on, 1);
        uint8_t m1[] = {0xB4, 94, 1};
        (void)!::write(wfd, m1, sizeof m1);
        run(30);
        o = readAll(out);
        CHECK(p.getInt(kMuteParam) == 1, "device mute -> Mute control");
        CHECK(count(o, {0x94, 64, 90}) == 1 && (count(o, {0x84, 64, 0}) + count(o, {0x94, 64, 0})) == 1, "held note released on mute");
        CHECK(count(o, {0xB4, 94, 1}) == 0, "mute not sent back");
        on[0].data[1] = 67;
        run(5, on, 1);
        CHECK(count(readAll(out), {0x94, 67, 90}) == 0, "note held back while muted");
        uint8_t m0[] = {0xB4, 94, 0};
        (void)!::write(wfd, m0, sizeof m0);
        run(30);
        run(5, on, 1);
        CHECK(p.getInt(kMuteParam) == 0 && count(readAll(out), {0x94, 67, 90}) == 1, "unmuted: notes pass again");
        ::close(wfd);
    }
    std::string st;
    std::printf("%s dn2_cc_test\n", fails ? "FAIL" : "PASS");
    return fails ? 1 : 0;
}
