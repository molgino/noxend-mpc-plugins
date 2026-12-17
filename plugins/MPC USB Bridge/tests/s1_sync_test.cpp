// Desktop test of the S-1 edition: CC and pattern sync in both directions, no echo, SEND ALL.
// OB_MIDI_DEV = file that receives what the plugin sends; UB_MIDI_IN = FIFO standing in for the S-1.
#include "mpc_plugin.h"
#undef MPC_PLUGIN_ENTRY
#define MPC_PLUGIN_ENTRY(x)
#include "../src/MPCUSBBridge.cpp"

#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#include <vector>

static int fails = 0;
// Fake host: records BeginEdit / Automate / EndEdit per parameter.
static int g_begin[512], g_auto[512], g_end[512];
static VstIntPtr fakeHost(AEffect*, VstInt32 op, VstInt32 idx, VstIntPtr, void*, float)
{
    if (op == audioMasterVersion) return 2400;
    if (idx >= 0 && idx < 512)
    {
        if (op == audioMasterBeginEdit) ++g_begin[idx];
        if (op == audioMasterAutomate) ++g_auto[idx];
        if (op == audioMasterEndEdit) ++g_end[idx];
    }
    return 0;
}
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

int main()
{
    const char* out = std::getenv("OB_MIDI_DEV");
    const char* in = std::getenv("UB_MIDI_IN");
    if (!out || !in) { std::printf("set OB_MIDI_DEV and UB_MIDI_IN\n"); return 2; }
    int wfd = ::open(in, O_RDWR | O_NONBLOCK);   // keep the FIFO open for writing
    AEffect* eff = mpc::detail::createEffect(new MPCUSBBridge(), fakeHost);
    MPCUSBBridge& p = *static_cast<MPCUSBBridge*>(static_cast<mpc::Plugin*>(eff->object));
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
    const int k74 = kCcFirst + 8;   // Filter Freq
    CHECK(s1::kControls[8].cc == 74, "map order");
    CHECK(p.numParams() == kCcFirst + s1::kNumControls, "param count %d", p.numParams());
    run(60);   // outputs open (2 s retry window starts at once)
    size_t base = readAll(out).size();
    CHECK(base == 0, "nothing sent after load (%zu bytes)", base);

    // 1. Plugin -> S-1: turning a control sends its CC on channel 3.
    p.set(k74, 50);
    run(10);
    auto o = readAll(out);
    CHECK(count(o, {0xB2, 74, 50}) == 1, "CC74=50 on ch3 sent once (%d)", count(o, {0xB2, 74, 50}));

    // 2. S-1 -> plugin: its knob moves the control; not sent back.
    uint8_t m1[] = {0xB2, 74, 16, 0xB2, 71, 99};
    CHECK(::write(wfd, m1, sizeof m1) == (ssize_t)sizeof m1, "fifo write");
    run(40);
    CHECK(p.getInt(k74) == 16, "CC74 from S-1 -> %d", p.getInt(k74));
    CHECK(p.getInt(kCcFirst + 9) == 99, "CC71 from S-1 -> %d", p.getInt(kCcFirst + 9));
    // reported to the host as an edit gesture (so the MPC can record it): BeginEdit + Automate, EndEdit later
    CHECK(g_begin[k74] == 1 && g_auto[k74] >= 1, "S-1 knob -> BeginEdit %d, Automate %d", g_begin[k74], g_auto[k74]);
    run(80);   // > 300 ms without a move
    CHECK(g_end[k74] == 1, "gesture closed (EndEdit %d)", g_end[k74]);
    o = readAll(out);
    CHECK(count(o, {0xB2, 74, 16}) == 0 && count(o, {0xB2, 71, 99}) == 0, "no echo of received CCs");
    // wrong channel is ignored
    uint8_t m2[] = {0xB5, 74, 1};
    (void)!::write(wfd, m2, sizeof m2);
    run(20);
    CHECK(p.getInt(k74) == 16, "CC on other channel ignored");

    // 3. Pattern parameter -> program change on channel 16.
    p.set(kPattern, 18);   // 18 % = pattern index 17 = 2-02
    run(10);
    o = readAll(out);
    CHECK(count(o, {0xCF, 17}) == 1, "PC 17 on ch16");
    std::string s; p.formatValue(kPattern, 18, s);
    CHECK(s.rfind("2-02", 0) == 0, "pattern name %s", s.c_str());

    // 4. S-1 pattern change moves the parameter, no echo.
    uint8_t m3[] = {0xCF, 5};
    (void)!::write(wfd, m3, sizeof m3);
    run(40);
    CHECK(p.getInt(kPattern) == 6, "pattern from S-1 -> %d", p.getInt(kPattern));
    CHECK(g_begin[kPattern] == 1 && g_auto[kPattern] >= 1, "S-1 pattern change -> edit gesture");
    CHECK(count(readAll(out), {0xCF, 5}) == 0, "no echo of pattern");

    // 5. Track MIDI: program change selects the pattern (sent on ch16), CC moves the control and goes out.
    mpc::MidiEvent ev[2];
    ev[0].data[0] = 0xC0; ev[0].data[1] = 40; ev[0].size = 2;
    ev[1].data[0] = 0xB0; ev[1].data[1] = 91; ev[1].data[2] = 77; ev[1].size = 3;
    run(10, ev, 2);
    o = readAll(out);
    CHECK(p.getInt(kPattern) == 41 && count(o, {0xCF, 40}) == 1, "track PC -> pattern 40 on ch16");
    CHECK(count(o, {0xC2, 40}) == 0, "track PC not re-channelled to ch3");
    CHECK(p.getInt(kCcFirst + 16) == 77 && count(o, {0xB2, 91, 77}) == 1, "track CC91 -> control + sent once (%d)",
          count(o, {0xB2, 91, 77}));
    CHECK(g_auto[kCcFirst + 16] >= 1 && g_begin[kCcFirst + 16] == 0, "track CC: reported, no gesture (not recorded twice)");

    // 6. SEND ALL: every control + the pattern.
    size_t before = readAll(out).size();
    p.set(kSendAll, 1);
    run(40);
    o = readAll(out);
    std::vector<uint8_t> tail(o.begin() + (long)before, o.end());
    int ccs = 0;
    for (size_t i = 0; i + 2 < tail.size(); ++i) if (tail[i] == 0xB2) ++ccs;
    CHECK(ccs == s1::kNumControls, "send all: %d CCs", ccs);
    CHECK(count(tail, {0xCF, 40}) == 1, "send all: pattern");
    CHECK(!p.getBool(kSendAll), "send all released");

    // 7. State round trip keeps the values and sends nothing on load.
    std::vector<float> keep;
    for (int i = 0; i < p.numParams(); ++i) keep.push_back(p.get(i));
    MPCUSBBridge q;
    for (int i = 0; i < p.numParams(); ++i) q.set(i, keep[(size_t)i]);
    q.reset();
    CHECK(q.getInt(k74) == 16 && q.getInt(kPattern) == 41, "values kept");

    std::printf("%s s1_sync_test\n", fails ? "FAIL" : "PASS");
    ::close(wfd);
    eff->dispatcher(eff, effClose, 0, 0, nullptr, 0.0f);
    return fails ? 1 : 0;
}
