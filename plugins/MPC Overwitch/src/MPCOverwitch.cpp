// MPC Overwitch - NOXED: Elektron Overbridge devices (Digitone II, Digitakt II, ...) as an MPC plugin.
//
// Signal flow
//   Elektron device --USB Overbridge (48 kHz, 24 blocks x 7 frames per transfer)--> engine thread
//   (ob_usb.h: usbfs, decodes the selected stereo source) --lock-free ring--> audio thread
//   (ob_stream.h: adaptive resampler 48 kHz -> host rate that follows the clock drift) --> LEVEL --> out
//
// Threads: one engine thread per MPC process owns the USB device (ob_shared.h); every instance of this
// plugin (up to 16, each with its own Source) and every MPC Overwitch Send effect takes a slot in it.
// A monitor thread builds the status text and asks the MPC to redraw when something visible changes;
// process() only reads its slot's ring.
//
// Parameters (0.x: may still change before 1.0)
//   0 Level    output gain (param 0, nudged by the host on load: harmless)
//   1 Source   which device output to play: Main, Track 1..16, Delay, Reverb, Chorus, Input (Digitone II
//              names; other devices map the same indices onto their own outputs)
//   2 Report   scrolls the diagnostic report one line at a time
//   3..7       read-only status rows: Status, Device, Stream, Dropouts, System
//   8..27      GROUP page: which outputs are summed when Source = Group (Track 1-16, Delay, Reverb,
//              Chorus, Input on Digitone II; other devices map the same positions onto their outputs)
//   28 MIDI Ch Off or 1..16: notes / CC / pitch bend / aftertouch / program changes of this MPC track go
//              to the Elektron device's own USB MIDI port on this channel (ob_midi.h)
//   29 ui_open UI only: which drawn pick-list is open
// 0.7, appended (Digitone II track control, dn2_map.h):
//   30 Machine  UI only: FM Tone / FM Drum / Wavetone / Swarmer - which names the SYN pages show
//   31 Send All momentary: sends every control below on MIDI Ch
//   32..       the Digitone II's per-track CCs. Turning one sends its CC on MIDI Ch (nothing while MIDI Ch is
//              Off), so MPC automation of these parameters plays the device track. A track CC with the same
//              number moves the control. Values the device already got are not sent again.
// 0.8: MIDI in from the device (ub_midiin.h). A CC on MIDI Ch from the device moves the matching control
//      (reported to the MPC as an edit gesture, so it can be recorded); Mute (CC 94) from the device - the
//      Digitone's MIDI CONFIG > PORT CONFIG > MUTE DEST set to INT + EXT - mutes the MPC track's notes too:
//      while the Mute control is on, note-ons are not forwarded and held notes are released.
//  118 Boost   0 / +6 / +12 / +18 dB on top of Level (Overbridge streams with a lot of headroom)
//
// Protocol from Overwitch (https://github.com/dagargo/overwitch): engine.c MIT (Stefan Rehm, David
// Garcia Goni), device table GPL-3. This plugin: GPL-3.0-or-later.

#include "mpc_plugin.h"
#include "mpc_resources.h"

#include "ob_shared.h"
#include "ob_diag.h"
#include "ob_midi.h"
#include "dn2_map.h"
#include "../../MPC USB Bridge/src/ub_midiin.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <sys/utsname.h>

namespace {

static_assert(dn2::kNumControls <= 128, "moved_ holds 128 bits");
enum ParamIndex { kLevel = 0, kSource, kLine, kStatus, kDevice, kStream, kDropouts, kSystem, kGroupFirst, kMidiCh = kGroupFirst + 20, kUiOpen,
                  kMachine, kSendAll, kCcFirst, kBoost = kCcFirst + dn2::kNumControls, kNumParams };
constexpr int kMaxLines = 64;
constexpr int kMuteParam = kCcFirst + 8;   // dn_mute (CC 94)
static_assert(dn2::kControls[8].cc == 94, "Mute is control 8");
const char* const kVersion = "0.8.0";

std::vector<std::string> sourceNames()
{
    std::vector<std::string> v = {"Main"};
    for (int i = 1; i <= 16; ++i) v.push_back("Track " + std::to_string(i));
    for (const char* s : {"Delay", "Reverb", "Chorus", "Input"}) v.push_back(s);
    v.push_back("Group");
    return v;
}
constexpr int kGroupChoice = 21;   // "Group" in the Source list

} // namespace

class MPCOverwitch : public mpc::Plugin
{
public:
    MPCOverwitch() : mpc::Plugin(makeInfo())
    {
        addParam(mpc::floatParam("level", "Level", 0.0f, 1.0f, 0.8f));
        addParam(mpc::choiceParam("source", "Source", sourceNames(), 0));
        addParam(mpc::intParam("line", "Report", 1, kMaxLines, 1));
        const char* ro[] = {"status", "device", "stream", "dropouts", "system"};
        const char* names[] = {"Status", "Device", "Stream", "Dropouts", "System"};
        for (int i = 0; i < 5; ++i)
        {
            mpc::Param p = mpc::floatParam(ro[i], names[i], 0.0f, 1.0f, 0.0f);
            p.automatable = false;
            addParam(p);
        }
        std::vector<std::string> src = sourceNames();
        for (int i = 0; i < 20; ++i)
            addParam(mpc::boolParam(("group_" + std::to_string(i + 1)).c_str(), ("G " + src[(size_t)i + 1]).c_str(), false));
        std::vector<std::string> chans = {"Off"};
        for (int c = 1; c <= 16; ++c) chans.push_back(std::to_string(c));
        addParam(mpc::choiceParam("midich", "MIDI Ch", chans, 0));
        // UI only: which drawn pick-list is open (0 = none, k+1 = list of parameter k). MPC's native list
        // overlay opens empty for VST2 plugins, so SOURCE and MIDI CH draw their own lists in the skin.
        mpc::Param pick = mpc::intParam("ui_open", "Choice Picker", 0, kUiOpen, 0);
        pick.automatable = false;
        addParam(pick);
        // 0.7: Digitone II track control (appended).
        mpc::Param mach = mpc::choiceParam("dn_machine", "Machine", {"FM Tone", "FM Drum", "Wavetone", "Swarmer"}, 0);
        mach.automatable = false;
        addParam(mach);
        mpc::Param all = mpc::boolParam("dn_sendall", "Send All", false);
        all.automatable = false;
        addParam(all);
        for (int i = 0; i < 128; ++i) ccIndex_[i] = -1;
        for (int i = 0; i < dn2::kNumControls; ++i)
        {
            const dn2::Control& c = dn2::kControls[i];
            addParam(mpc::intParam(c.id, c.name, 0, c.max, c.def));
            ccIndex_[c.cc] = i;
            known_[i].store(c.def, std::memory_order_relaxed);
        }
        addParam(mpc::choiceParam("boost", "Boost", {"0 dB", "+6 dB", "+12 dB", "+18 dB"}, 0));
        midi_.start();
        midiIn_.start();

        utsname u{};
        uname(&u);
        system_ = diag::clip(diag::fmt("%s uid%u %s", u.machine, (unsigned)geteuid(), u.release));

        shared_ = ob::acquireShared(sharedErr_);
        if (shared_)
        {
            slot_ = ob::claimSlot(shared_, ob::Slot::kReceive, 0);
            engine_ = &shared_->engine;
        }
        rebuild(true);
        monitor_ = std::thread([this] { monitor(); });
    }

    ~MPCOverwitch() override
    {
        stop_.store(true);
        if (monitor_.joinable()) monitor_.join();
        midiIn_.stop();
        midi_.stop();
        ob::freeSlot(shared_, slot_);
        ob::releaseShared(shared_);
    }

    void prepare(double sampleRate, int) override
    {
        reader_.prepare(48000.0, sampleRate, ob::DriftReader::kUsbBurst);
        gain_ = 0.0f;
    }
    void reset() override
    {
        reader_.reset();
        midi_.releaseHeld();
        if (!justLoaded_.exchange(false)) set(kUiOpen, 0);
        // A loaded project's values count as known: nothing is sent until a control moves (or SEND ALL).
        for (int i = 0; i < dn2::kNumControls; ++i) known_[i].store(ccValue(i), std::memory_order_relaxed);
    }

    // A value picked in an open list closes it; the host hears about it from the monitor thread.
    void parameterChanged(int index, float) override
    {
        if (isLoadingState()) { justLoaded_.store(true); return; }
        if (index != kUiOpen && (int)std::lround(get(kUiOpen)) == index + 1) set(kUiOpen, 0);
        if (index == kUiOpen) pickerDirty_.store(true);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        // MIDI from the track to the device's USB MIDI port (independent of the audio stream).
        const int ch = (int)std::lround(get(kMidiCh)) - 1;
        if (wasPlaying_ && !ctx.transport.playing) midi_.releaseHeld();
        wasPlaying_ = ctx.transport.playing;
        // Track muted (on the device via CC 94, or with the plugin's Mute control): no new notes, and the
        // notes still held are released once when the mute starts.
        const bool muted = getInt(kMuteParam) != 0;
        if (muted && !wasMuted_) midi_.releaseHeld();
        wasMuted_ = muted;
        for (int i = 0; i < ctx.numMidiEvents; ++i)
        {
            const uint8_t* d = ctx.midi[i].data;
            if ((d[0] & 0xF0) == 0x90 && d[2])   // diagnostics: notes from the MPC, stopped (pads) vs playing
                (ctx.transport.playing ? notesPlaying_ : notesStopped_).fetch_add(1, std::memory_order_relaxed);
            if ((d[0] & 0xF0) == 0xB0 && ccIndex_[d[1] & 127] >= 0)   // a track CC of a control moves it
            {
                const int k = ccIndex_[d[1] & 127];
                const int v = std::min((int)(d[2] & 127), dn2::kControls[k].max);
                known_[k].store(v, std::memory_order_relaxed);
                set(kCcFirst + k, (float)v);
                markMoved(k);
            }
            if (muted && (d[0] & 0xF0) == 0x90 && d[2]) { notesMuted_.fetch_add(1, std::memory_order_relaxed); continue; }
            midi_.process(d, ctx.midi[i].size, ch);
        }
        syncControls(ch);
        notifyMoved(ctx.numFrames, ctx.sampleRate);   // audio thread: the MPC takes audioMasterAutomate reliably only here
        midiCh_.store(ch, std::memory_order_relaxed);

        float* l = ctx.outputs[0];
        float* r = ctx.outputs[1];
        const int n = ctx.numFrames;
        if (slot_ < 0 || engine_->state() != ob::Engine::kStreaming)
        {
            reader_.reset();
            for (int i = 0; i < n; ++i) l[i] = r[i] = 0.0f;
            return;
        }
        ob::Slot& sl = shared_->slots[slot_];
        const int choice = (int)std::lround(get(kSource));
        const int route = choice == kGroupChoice ? ob::kRouteGroup : choice;
        if (route == ob::kRouteGroup)
        {
            uint32_t mask = 0;
            for (int i = 0; i < 20; ++i) if (getBool(kGroupFirst + i)) mask |= 1u << i;
            if (sl.groupMask.load(std::memory_order_relaxed) != mask) sl.groupMask.store(mask, std::memory_order_relaxed);
        }
        if (sl.route.load(std::memory_order_relaxed) != route) sl.route.store(route, std::memory_order_relaxed);
        reader_.read(sl.ring, l, r, n);
        // Level: perceptual (squared) curve, smoothed per sample to avoid zipper noise.
        const float lv = get(kLevel);
        static const float kBoostGain[4] = {1.0f, 1.9953f, 3.9811f, 7.9433f};   // 0 / 6 / 12 / 18 dB
        const float target = lv * lv * 1.25f * kBoostGain[std::max(0, std::min(3, getInt(kBoost)))];
        float g = gain_;
        const float k = 0.002f;
        for (int i = 0; i < n; ++i)
        {
            g += (target - g) * k;
            l[i] *= g;
            r[i] *= g;
        }
        gain_ = g;
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        if (index == kLevel)
        {
            float g = plain * plain * 1.25f;
            out = g < 1e-5f ? "-inf dB" : diag::fmt("%.1f dB", 20.0f * std::log10(g));
            return true;
        }
        if (index == kMidiCh)
        {
            int c = (int)std::lround(plain);
            out = c <= 0 ? "Off" : "Ch " + std::to_string(c);
            return true;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        switch (index)
        {
            case kSource:
            {
                int i = (int)std::lround(plain);
                if (i == kGroupChoice) { out = groupLabel_; return true; }
                if (!devSources_.empty())
                    out = i < (int)devSources_.size() ? devSources_[(size_t)i].name : "(not on this device)";
                else
                {
                    std::vector<std::string> n = sourceNames();
                    out = i >= 0 && i < (int)n.size() ? n[(size_t)i] : "?";
                }
                return true;
            }
            case kLine:
            {
                int i = (int)std::lround(plain) - 1;
                out = diag::clip(i >= 0 && i < (int)lines_.size() ? diag::fmt("%d: ", i + 1) + lines_[(size_t)i]
                                                                  : diag::fmt("%d: (end of report)", i + 1));
                return true;
            }
            case kStatus:   out = status_;   return true;
            case kDevice:   out = device_;   return true;
            case kStream:   out = notesText_; return true;   // 0.7.2: notes from the MPC (rate is in the report)
            case kDropouts: out = dropouts_; return true;
            case kSystem:   out = midiText_; return true;   // 0.7.2: the MIDI row (system info is in the report)
            default:
                if (index >= kGroupFirst && index < kGroupFirst + 20)
                {
                    out = plain >= 0.5f ? "On" : "Off";
                    return true;
                }
                return false;
        }
    }

private:
    // Receiver thread: a CC from the device on the track's channel moves the matching control. The value
    // counts as known, so it is not sent back.
    void fromDevice(uint8_t status, uint8_t d1, uint8_t d2)
    {
        if ((status & 0xF0) != 0xB0 || (status & 15) != midiCh_.load(std::memory_order_relaxed)) return;
        const int k = ccIndex_[d1 & 127];
        if (k < 0) return;
        const int v = std::min((int)d2, dn2::kControls[k].max);
        set(kCcFirst + k, (float)v);
        known_[k].store(v, std::memory_order_relaxed);
        devMoved_[k >> 6].fetch_or(1ull << (k & 63), std::memory_order_relaxed);
        devCount_.fetch_add(1, std::memory_order_relaxed);
    }

    int ccValue(int i) const { return std::max(0, std::min(dn2::kControls[i].max, (int)std::lround(get(kCcFirst + i)))); }
    void markMoved(int k) { moved_[k >> 6].fetch_or(1ull << (k & 63), std::memory_order_relaxed); }

    // Audio thread: controls whose value differs from what the device was sent go out as CCs on the
    // track's channel. With MIDI Ch Off nothing is sent; values changed meanwhile count as known, so
    // choosing a channel later sends nothing by itself (SEND ALL does).
    void syncControls(int ch)
    {
        const bool all = getBool(kSendAll);
        const bool fire = all && !sendAllLatch_;
        sendAllLatch_ = all;
        for (int i = 0; i < dn2::kNumControls; ++i)
        {
            const int v = ccValue(i);
            if (fire || v != known_[i].load(std::memory_order_relaxed))
            {
                if (ch >= 0) midi_.sendRaw((uint8_t)(0xB0 | ch), (uint8_t)dn2::kControls[i].cc, (uint8_t)v, 3);
                known_[i].store(v, std::memory_order_relaxed);
            }
        }
        if (fire) sendAllDone_.store(true, std::memory_order_relaxed);
    }

    // Audio thread: tell the MPC about controls moved by track CCs (no edit gesture: they come from the
    // MPC itself), release SEND ALL.
    // Moves from the device itself (its knobs, its mute) come as edit gestures - BeginEdit, Automate,
    // EndEdit 300 ms after the last move - like a touch or a Q-Link, so the MPC can record them.
    void notifyMoved(int frames = 0, double sr = 48000.0)
    {
        for (int w = 0; w < 2; ++w)
        {
            const uint64_t dev = devMoved_[w].exchange(0, std::memory_order_relaxed);
            const uint64_t m = moved_[w].exchange(0, std::memory_order_relaxed) & ~dev;
            for (int b = 0; b < 64; ++b)
            {
                const uint64_t bit = 1ull << b;
                const int k = w * 64 + b;
                if (k >= dn2::kNumControls) break;
                if (dev & bit)
                {
                    if (!(editing_[w] & bit)) { beginHostEdit(kCcFirst + k); editing_[w] |= bit; }
                    notifyHostParameterChanged(kCcFirst + k);
                    idle_[k] = 0;
                }
                else if (m & bit) notifyHostParameterChanged(kCcFirst + k);
                else if ((editing_[w] & bit) && (idle_[k] += frames) > (int)(sr * 0.3))
                {
                    endHostEdit(kCcFirst + k);
                    editing_[w] &= ~bit;
                }
            }
        }
        if (sendAllDone_.exchange(false, std::memory_order_relaxed)) { set(kSendAll, 0.0f); notifyHostParameterChanged(kSendAll); }
    }

    // Monitor thread: refresh the texts every 0.5 s, redraw the page when something visible changed
    // (at most once per second), write the report file when its content changed.
    void monitor()
    {
        auto lastRefresh = std::chrono::steady_clock::now();
        int tick = 0;
        while (!stop_.load())
        {
            for (int q = 0; q < 4; ++q)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
                if (pickerDirty_.exchange(false)) { notifyHostParameterChanged(kUiOpen); requestDisplayUpdate(); }
            }
            if (++tick % 5 && !dirty_.load()) continue;
            bool full = tick % 20 == 0;     // diagnostics scan every 2 s while not streaming
            bool changed = rebuild(full) || dirty_.exchange(false);
            auto now = std::chrono::steady_clock::now();
            if (changed && now - lastRefresh > std::chrono::seconds(1))
            {
                requestDisplayUpdate();
                lastRefresh = now;
            }
            else if (changed)
                dirty_.store(true);   // try again next tick
        }
    }

    // Rebuilds all texts. Returns true when a row that is visible without interaction changed.
    bool rebuild(bool runDiag)
    {
        std::string status, device, stream, dropouts;
        std::vector<std::string> lines;
        std::vector<ob::Source> sources;
        lines.push_back(diag::fmt("MPC Overwitch %s", kVersion));

        if (!shared_ || slot_ < 0)
        {
            status = !shared_ ? diag::clip("Error: " + sharedErr_) : "Busy: all 16 slots in use";
            device = "-";
            stream = "-";
            dropouts = "-";
            lines.push_back(status);
        }
        else
        {
            const int st = engine_->state();
            const std::string msg = engine_->message();
            device = diag::clip(engine_->deviceName().empty() ? "none" : engine_->deviceName());
            sources = engine_->sources();
            switch (st)
            {
                case ob::Engine::kSearching:      status = "Searching for device..."; break;
                case ob::Engine::kNotOverbridge:  status = "Set device USB: Overbridge"; break;
                case ob::Engine::kUnknownDevice:  status = "Unsupported Elektron device"; break;
                case ob::Engine::kOpening:        status = "Connecting..."; break;
                case ob::Engine::kStreaming:      status = reader_.primed() ? "STREAMING" : "Streaming (buffering)"; break;
                case ob::Engine::kError:          status = diag::clip("Error: " + msg); break;
                default:                          status = "Stopped"; break;
            }
            if (st == ob::Engine::kStreaming)
                stream = diag::clip(diag::fmt("%.2f kHz, %.1f ms, %+.0f ppm", engine_->measuredRate() / 1000.0,
                                              reader_.latencyMs(), driftAvg()));
            else
                stream = "-";
            dropouts = diag::fmt("%u dropouts, %u USB errors", reader_.dropouts(), engine_->usbErrors());
            lines.push_back(status);
            lines.push_back(device);
            if (!msg.empty()) lines.push_back(diag::clip("engine: " + msg));
            lines.push_back(diag::clip("rate " + stream));
            lines.push_back(diag::clip(dropouts));
            lines.push_back(engine_->rtPriority() ? "usb thread: realtime" : "usb thread: normal prio");
            lines.push_back(diag::fmt("slot %d; %d receive, %d send", slot_ + 1,
                                      ob::slotsInUse(shared_, ob::Slot::kReceive), ob::slotsInUse(shared_, ob::Slot::kSend)));
            int si = (int)std::lround(get(kSource));
            if (si == kGroupChoice)
                lines.push_back(diag::clip("group: " + groupSummary(sources)));
            else if (si >= 0 && si < (int)sources.size())
                lines.push_back(diag::clip(diag::fmt("source %s = out %d/%d", sources[(size_t)si].name.c_str(),
                                                     sources[(size_t)si].left + 1, sources[(size_t)si].right + 1)));
            if (st != ob::Engine::kStreaming && runDiag)
                diagLines_ = diag::scan(false, ++scans_).lines;
            if (st != ob::Engine::kStreaming)
                for (size_t i = 1; i < diagLines_.size(); ++i) lines.push_back(diagLines_[i]);
        }
        lines.push_back(system_);

        // The MPC shows at most ~31 characters per row: MIDI out and notes in get a row each.
        const std::string midiText = diag::clip(midi_.shortStatus(midiCh_.load(std::memory_order_relaxed)));
        const std::string notesText = diag::clip(diag::fmt("in: %u stopped, %u playing", notesStopped_.load(), notesPlaying_.load()));
        lines.push_back("midi " + midi_.status(midiCh_.load(std::memory_order_relaxed)));
        lines.push_back("notes " + notesText);
        lines.push_back("midi in " + midiIn_.status() + diag::fmt(", %u from device, %u notes held back by mute", devCount_.load(), notesMuted_.load()));
        // Also redraw once when the first rate measurement arrives (the STREAM row showed 0.00 kHz until reopened).
        const bool rateKnown = engine_ && slot_ >= 0 && engine_->measuredRate() > 1000.0;
        const std::string group = "Group: " + groupSummary(sources);
        std::string key = status + "|" + device + "|" + midiText + "|" + notesText + "|" + dropouts + (rateKnown ? "|rate" : "") + "|" + group;
        bool changed;
        std::string report;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            changed = key != visibleKey_;
            visibleKey_ = key;
            status_ = status; device_ = device; stream_ = stream; dropouts_ = dropouts; midiText_ = midiText; notesText_ = notesText;
            groupLabel_ = diag::clip(group);
            lines_ = lines;
            devSources_ = sources;
            for (const std::string& s : lines) report += s + "\n";
        }
        if (changed) writeReport(report);
        return changed;
    }

    // "T1+T2+T5" style summary of the group members, or "empty".
    std::string groupSummary(const std::vector<ob::Source>& sources)
    {
        std::string out;
        int n = 0;
        for (int i = 0; i < 20; ++i)
        {
            if (!getBool(kGroupFirst + i)) continue;
            std::string name = (size_t)i + 1 < sources.size() ? sources[(size_t)i + 1].name : sourceNames()[(size_t)i + 1];
            if (name.compare(0, 6, "Track ") == 0) name = "T" + name.substr(6);
            out += (n++ ? "+" : "") + name;
        }
        return n ? out : "empty";
    }

    // Averages the resampler's drift estimate (it jitters with block timing) for display.
    double driftAvg()
    {
        driftAvg_ += (reader_.driftPpm() - driftAvg_) * 0.2;
        return driftAvg_;
    }

    void writeReport(const std::string& body)
    {
        std::string path = mpc::pluginFolder() + "/MPC-Overwitch-Report.txt";
        if (FILE* f = std::fopen(path.c_str(), "w"))
        {
            std::fwrite(body.data(), 1, body.size(), f);
            std::fclose(f);
        }
    }

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name         = "MPC Overwitch";
        info.vendor       = "NOXED";   // must match plugin.json "manufacturer"
        info.uniqueId     = MPC_FOURCC(kUid[0], kUid[1], kUid[2], kUid[3]);   // must match plugin.json "uid"
        info.version      = 800;            // 0.8.0
        info.isInstrument = true;
        info.numInputs    = 0;
        info.numOutputs   = 2;
        info.tailSamples  = 0;
        return info;
    }

    static constexpr char kUid[5] = "NMmv";

    ob::Shared* shared_ = nullptr;
    ob::Engine* engine_ = nullptr;
    int slot_ = -1;
    std::string sharedErr_;
    ob::DriftReader reader_;
    float gain_ = 0.0f;

    std::thread monitor_;
    obmidi::Forwarder midi_{[] { return obmidi::findUsbMidiCard("1935"); }};   // 1935 = Elektron
    ubmidi::Receiver midiIn_{[] { return obmidi::findUsbMidiCard("1935"); },
                             [this](uint8_t s, uint8_t a, uint8_t b) { fromDevice(s, a, b); }};
    std::atomic<int> midiCh_{-1};
    int ccIndex_[128];                                  // CC number -> control index, -1 = none
    std::atomic<int> known_[dn2::kNumControls];         // value last sent to (or received for) the device
    std::atomic<uint64_t> moved_[2] = {{0}, {0}};       // controls moved by track CCs, host not told yet
    std::atomic<uint64_t> devMoved_[2] = {{0}, {0}};    // controls moved by the device itself
    uint64_t editing_[2] = {0, 0};                      // audio thread: open edit gestures
    int idle_[128] = {};
    bool wasMuted_ = false;
    std::atomic<uint32_t> notesMuted_{0};
    std::atomic<uint32_t> devCount_{0};
    std::atomic<bool> sendAllDone_{false}, justLoaded_{false};
    bool sendAllLatch_ = false;                         // audio thread
    bool wasPlaying_ = false;
    std::atomic<bool> stop_{false}, dirty_{false}, pickerDirty_{false};
    std::mutex mutex_;
    std::atomic<uint32_t> notesStopped_{0}, notesPlaying_{0};
    std::string midiText_ = "MIDI off", notesText_ = "in: 0 stopped, 0 playing";
    std::string status_, device_, stream_, dropouts_, system_, visibleKey_, groupLabel_ = "Group: empty";
    std::vector<std::string> lines_, diagLines_;
    std::vector<ob::Source> devSources_;
    double driftAvg_ = 0.0;
    int scans_ = 0;
};

// This macro creates the exported VSTPluginMain entry point. Keep it last.
MPC_PLUGIN_ENTRY(MPCOverwitch)
