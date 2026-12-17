// MPC USB Bridge - NOXED 0.2. Brings a class-compliant USB audio device that the MPC does not use as its
// interface (Roland AIRA Compact S-1, T-8, J-6, ...) into the MPC as a plugin track.
//
// Signal flow:
//   USB device --(ALSA capture through the MPC's own libasound, ub_alsa.h, capture thread)-->
//   lock-free ring --(ob_stream.h DriftReader: resampler device rate -> MPC rate that follows the clock
//   drift between the two devices)--> LEVEL --> plugin output (stereo; a mono device is copied to both).
//
// Parameters (order and ids are permanent from 0.2 on):
//   0 Level   output gain (param 0, nudged by the host on load: harmless)
//   1 Card    Auto = first USB audio card that is not the MPC (Roland preferred), or a fixed ALSA card
//   2 Report  scrolls the USB / ALSA report (also written to MPC-USB-Bridge-Report.txt)
//   3..7      read-only rows Status, Device, Stream, Levels, System
//   8 MIDI Ch Off or 1..16: notes / CC / pitch bend / aftertouch of this MPC track go to the device's own
//             MIDI port on this channel (ob_midi.h; the MPC host itself cannot). S-1 synth part: channel 3.
//   9 ui_open UI only: which drawn pick-list is open
// 0.3 (S-1 edition), appended:
//  10 PC Ch    channel for pattern changes (S-1: 16)
//  11 Pattern  0..63 = 1-01..4-16; a change sends a program change on PC Ch (also from the track's own
//              program changes, and the S-1's pattern changes move it)
//  12 Send All momentary: sends every control below and the pattern to the S-1
//  13..66      the S-1's CCs (s1_map.h), 0..127. Turning one sends the CC on MIDI Ch; a CC from the MPC
//              track or from the S-1 itself (ub_midiin.h) moves the control. A value the plugin just
//              received is not sent back.
// Licence: GPL-3.0-or-later.

#include "mpc_plugin.h"
#include "mpc_resources.h"

#include "ub_alsa.h"
#include "../../MPC Overwitch/src/ob_midi.h"
#include "ub_diag.h"
#include "ub_midiin.h"
#include "s1_map.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace {

static_assert(s1::kNumControls <= 63, "bit 63 of the move masks is the pattern");
enum ParamIndex { kLevel = 0, kCard, kLine, kStatus, kDevice, kStream, kLevels, kSystem, kMidiCh, kUiOpen,
                  kPcCh, kPattern, kSendAll, kCcFirst, kNumParams = kCcFirst + s1::kNumControls };
constexpr int kMaxLines = 96;
constexpr int kMaxCard = 16;
constexpr int kUiOpenMax = 16;   // picker k+1 for parameter k <= 15 (0.3: PC Ch = 10)

} // namespace

class MPCUSBBridge : public mpc::Plugin
{
public:
    MPCUSBBridge() : mpc::Plugin(makeInfo())
    {
        addParam(mpc::floatParam("level", "Level", 0.0f, 1.0f, 0.8f));
        addParam(mpc::intParam("card", "Card", 0, kMaxCard, 0));
        addParam(mpc::intParam("line", "Report", 1, kMaxLines, 1));
        const char* ids[] = {"status", "device", "stream", "levels", "system"};
        const char* names[] = {"Status", "Device", "Stream", "Levels", "System"};
        for (int i = 0; i < 5; ++i)
        {
            mpc::Param p = mpc::floatParam(ids[i], names[i], 0.0f, 1.0f, 0.0f);
            p.automatable = false;
            addParam(p);
        }
        std::vector<std::string> chans = {"Off"};
        for (int c = 1; c <= 16; ++c) chans.push_back(std::to_string(c));
        addParam(mpc::choiceParam("midich", "MIDI Ch", chans, 3));   // S-1 synth part receives on channel 3
        // UI only: open drawn pick-list (0 none, k+1 = parameter k); MPC's native list overlay is empty for VST2.
        mpc::Param pick = mpc::intParam("ui_open", "Choice Picker", 0, kUiOpenMax, 0);
        pick.automatable = false;
        addParam(pick);
        // S-1 edition (0.3): appended, see the list at the top.
        addParam(mpc::choiceParam("pcch", "PC Ch", chans, 16));
        // 0..100 so that the MPC's automation editor, which shows plugin values only as a percentage, reads
        // the pattern number directly: 1 % = 1-01, 2 % = 1-02, 17 % = 2-01 ... 64 % = 4-16 (0 and 65..100
        // clamp to 1-01 / 4-16). 0.3.2; 0.3.0/0.3.1 used 0..63.
        addParam(mpc::intParam("pattern", "Pattern", 0, 100, 1));
        mpc::Param all = mpc::boolParam("send_all", "Send All", false);
        all.automatable = false;
        addParam(all);
        for (int i = 0; i < 128; ++i) ccIndex_[i] = -1;
        for (int i = 0; i < s1::kNumControls; ++i)
        {
            const s1::Control& c = s1::kControls[i];
            addParam(mpc::intParam(c.id, c.name, 0, 127, c.def));
            ccIndex_[c.cc] = i;
            known_[i].store(c.def, std::memory_order_relaxed);
        }
        rep_ = ubdiag::scan(++scans_);
        rows();
        write();
        capture_.start();
        midi_.start();
        midiIn_.start();
        monitor_ = std::thread([this] { run(); });
    }

    ~MPCUSBBridge() override
    {
        stop_.store(true);
        if (monitor_.joinable()) monitor_.join();
        midiIn_.stop();
        midi_.stop();
        capture_.stop();
    }

    void prepare(double sampleRate, int) override
    {
        hostRate_ = sampleRate > 0 ? sampleRate : 44100.0;
        srcRate_ = 0.0;   // re-primed on the next block
        gain_ = 0.0f;
    }
    void reset() override
    {
        reader_.reset();
        midi_.releaseHeld();
        for (int b = 0; b < 64; ++b)   // close open edit gestures
            if (editing_ & (1ull << b)) endHostEdit(paramOfBit(b));
        editing_ = 0;
        // Lists start closed when the plugin starts; a project load keeps what was saved (normally closed).
        if (!justLoaded_.exchange(false)) set(kUiOpen, 0);
        // After a state load the controls hold the project's values: take them as known, send nothing
        // (SEND ALL pushes them to the S-1 when wanted).
        for (int i = 0; i < s1::kNumControls; ++i) known_[i].store(ccValue(i), std::memory_order_relaxed);
        knownPattern_.store(patternIndex(), std::memory_order_relaxed);
    }

    void parameterChanged(int index, float) override
    {
        if (isLoadingState()) { justLoaded_.store(true); return; }
        if (index != kUiOpen && (int)std::lround(get(kUiOpen)) == index + 1) set(kUiOpen, 0);
        if (index == kUiOpen) pickerDirty_.store(true);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        // MIDI from the track to the device (before the audio, independent of it).
        const int ch = (int)std::lround(get(kMidiCh)) - 1;
        if (wasPlaying_ && !ctx.transport.playing) midi_.releaseHeld();
        wasPlaying_ = ctx.transport.playing;
        const int pcCh = (int)std::lround(get(kPcCh)) - 1;
        for (int i = 0; i < ctx.numMidiEvents; ++i)
        {
            const uint8_t* d = ctx.midi[i].data;
            const uint8_t st = d[0] & 0xF0;
            if (st == 0xC0)   // the track's program change selects the S-1 pattern (sent below on PC Ch)
            {
                set(kPattern, (float)((d[1] & 63) + 1));
                trackMoved_ |= 1ull << 63;   // bit 63 = PATTERN (54 controls use bits 0..53)
                continue;
            }
            if (st == 0xB0 && ccIndex_[d[1] & 127] >= 0)   // a track CC moves the control; forwarded as usual
            {
                const int k = ccIndex_[d[1] & 127];
                known_[k].store(d[2] & 127, std::memory_order_relaxed);
                set(kCcFirst + k, (float)(d[2] & 127));
                trackMoved_ |= 1ull << k;
            }
            midi_.process(d, ctx.midi[i].size, ch);
        }
        midiCh_.store(ch, std::memory_order_relaxed);
        pcCh_.store(pcCh, std::memory_order_relaxed);
        syncToDevice(ch, pcCh);
        reportMoves(ctx.numFrames, ctx.sampleRate);

        float* l = ctx.outputs[0];
        float* r = ctx.outputs[1];
        const int n = ctx.numFrames;
        const int card = (int)std::lround(get(kCard)) - 1;
        if (capture_.wantCard.load(std::memory_order_relaxed) != card) capture_.wantCard.store(card, std::memory_order_relaxed);
        const double rate = capture_.rate();
        if (capture_.state() != ub::Capture::kStreaming || rate <= 0)
        {
            reader_.reset();
            for (int i = 0; i < n; ++i) l[i] = r[i] = 0.0f;
            peak_.store(0.0f, std::memory_order_relaxed);
            return;
        }
        if (rate != srcRate_)
        {
            srcRate_ = rate;
            const int per = capture_.period();
            reader_.prepare(rate, hostRate_, per > 0 ? per : 128);
        }
        reader_.read(capture_.ring, l, r, n);
        // Level: perceptual (squared) curve, smoothed per sample to avoid zipper noise.
        const float lv = get(kLevel);
        const float target = lv * lv * 1.25f;
        float g = gain_, pk = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            g += (target - g) * 0.002f;
            l[i] *= g;
            r[i] *= g;
            pk = std::max(pk, std::max(std::fabs(l[i]), std::fabs(r[i])));
        }
        gain_ = g;
        if (pk > peak_.load(std::memory_order_relaxed)) peak_.store(pk, std::memory_order_relaxed);
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        if (index == kLevel)
        {
            float g = plain * plain * 1.25f;
            out = g < 1e-5f ? "-inf dB" : diag::fmt("%.1f dB", 20.0f * std::log10(g));
            return true;
        }
        std::lock_guard<std::mutex> lock(mutex_);
        switch (index)
        {
            case kCard:
            {
                int c = (int)std::lround(plain) - 1;
                if (c < 0) { out = "Auto (first USB audio device)"; return true; }
                std::string id = ubdiag::trim(ubdiag::readAll(ubdiag::asound("card" + std::to_string(c) + "/id")));
                out = diag::fmt("Card %d: ", c) + (id.empty() ? std::string("(none)") : id);
                return true;
            }
            case kLine:
            {
                int i = (int)std::lround(plain) - 1;
                out = diag::clip(i >= 0 && i < (int)rep_.lines.size() ? diag::fmt("%d: ", i + 1) + rep_.lines[(size_t)i]
                                                                      : diag::fmt("%d: (end of report)", i + 1));
                return true;
            }
            case kStatus: out = status_; return true;
            case kDevice: out = device_; return true;
            case kStream: out = stream_; return true;
            case kLevels: out = levels_; return true;
            case kSystem: out = rep_.system; return true;
            case kMidiCh:
            case kPcCh:
            {
                int c = (int)std::lround(plain);
                out = c <= 0 ? "Off" : "Ch " + std::to_string(c);
                return true;
            }
            case kPattern:
            {
                char b[8];
                const int v = std::max(1, std::min(64, (int)std::lround(plain)));
                s1::patternName(v - 1, b, sizeof(b));
                out = std::string(b) + "  (" + std::to_string(v) + "%)";
                return true;
            }
            case kSendAll: out = plain >= 0.5f ? "Sending" : "Send all"; return true;
            default: return false;
        }
    }

private:
    // Pattern 0..63 (1-01 .. 4-16) from the parameter's 1..64.
    int patternIndex() const { return std::max(0, std::min(63, (int)std::lround(get(kPattern)) - 1)); }
    int ccValue(int i) const { return std::max(0, std::min(127, (int)std::lround(get(kCcFirst + i)))); }

    // Audio thread: every control whose value differs from what the S-1 is known to hold goes out as a CC;
    // a changed pattern as a program change. SEND ALL sends everything once per press.
    void syncToDevice(int ch, int pcCh)
    {
        const bool all = getBool(kSendAll);
        const bool fire = all && !sendAllLatch_;
        sendAllLatch_ = all;
        for (int i = 0; i < s1::kNumControls; ++i)
        {
            const int v = ccValue(i);
            if (fire || v != known_[i].load(std::memory_order_relaxed))
            {
                if (ch >= 0) midi_.sendRaw((uint8_t)(0xB0 | ch), (uint8_t)s1::kControls[i].cc, (uint8_t)v, 3);
                known_[i].store(v, std::memory_order_relaxed);
            }
        }
        const int p = patternIndex();
        if (fire || p != knownPattern_.load(std::memory_order_relaxed))
        {
            if (pcCh >= 0) midi_.sendRaw((uint8_t)(0xC0 | pcCh), (uint8_t)p, 0, 2);
            knownPattern_.store(p, std::memory_order_relaxed);
        }
        if (fire) sendAllDone_.store(true, std::memory_order_relaxed);
    }

    // Receiver thread: what the S-1 sends (its knobs, its pattern changes) moves the plugin's controls.
    void fromDevice(uint8_t status, uint8_t d1, uint8_t d2)
    {
        const int ch = status & 15, st = status & 0xF0;
        if (st == 0xB0 && ch == midiCh_.load(std::memory_order_relaxed) && ccIndex_[d1 & 127] >= 0)
        {
            const int k = ccIndex_[d1 & 127];
            set(kCcFirst + k, (float)(d2 & 127));                 // value first, then "known": at worst the
            known_[k].store(d2 & 127, std::memory_order_relaxed);  // same value is sent back once
            dirty_.fetch_or(1ull << k, std::memory_order_relaxed);
        }
        else if (st == 0xC0 && ch == pcCh_.load(std::memory_order_relaxed))
        {
            set(kPattern, (float)((d1 & 63) + 1));
            knownPattern_.store(d1 & 63, std::memory_order_relaxed);
            dirty_.fetch_or(1ull << 63, std::memory_order_relaxed);
        }
    }

    static int paramOfBit(int b) { return b == 63 ? kPattern : kCcFirst + b; }

    // Audio thread (the MPC takes audioMasterAutomate reliably only from processReplacing; it calls
    // setParameter back from inside it with the same value, which changes nothing here).
    // Knob moves on the S-1 are reported as edit gestures (BeginEdit, Automate..., EndEdit after 300 ms
    // without a move), like a touch or a Q-Link turn, so the MPC can record them as automation. Moves that
    // came from the MPC track itself are only reported (no gesture), so they are not recorded twice.
    void reportMoves(int frames, double sr)
    {
        const uint64_t dev = dirty_.exchange(0, std::memory_order_relaxed);
        const uint64_t trk = trackMoved_ & ~dev;
        trackMoved_ = 0;
        for (int b = 0; b < 64; ++b)
        {
            const uint64_t bit = 1ull << b;
            if (dev & bit)
            {
                if (!(editing_ & bit)) { beginHostEdit(paramOfBit(b)); editing_ |= bit; }
                notifyHostParameterChanged(paramOfBit(b));
                idle_[b] = 0;
            }
            else if (trk & bit) notifyHostParameterChanged(paramOfBit(b));
            else if ((editing_ & bit) && (idle_[b] += frames) > (int)(sr * 0.3))
            {
                endHostEdit(paramOfBit(b));
                editing_ &= ~bit;
            }
        }
        if (sendAllDone_.exchange(false, std::memory_order_relaxed)) { set(kSendAll, 0.0f); notifyHostParameterChanged(kSendAll); }
    }

    // Updates the status rows twice a second and the full report every 10 s; redraws the page when a
    // visible row changed.
    void run()
    {
        int tick = 0;
        while (!stop_.load())
        {
            for (int i = 0; i < 20 && !stop_.load(); ++i)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(25));
                if (pickerDirty_.exchange(false)) { notifyHostParameterChanged(kUiOpen); requestDisplayUpdate(); }
            }
            if (stop_.load()) break;
            if (++tick % 20 == 0)
            {
                ubdiag::Report r = ubdiag::scan(++scans_);
                std::lock_guard<std::mutex> lock(mutex_);
                rep_ = std::move(r);
            }
            std::string before, after;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                before = status_ + device_ + stream_ + levels_;
            }
            rows();
            {
                std::lock_guard<std::mutex> lock(mutex_);
                after = status_ + device_ + stream_ + levels_;
            }
            if (tick % 20 == 0) write();
            if (after != before) requestDisplayUpdate();
        }
    }

    void rows()
    {
        const int st = capture_.state();
        std::string status, device = capture_.device(), stream, levels;
        const std::string msg = capture_.message();
        switch (st)
        {
            case ub::Capture::kStreaming: status = reader_.primed() ? "STREAMING" : "Streaming (buffering)"; break;
            case ub::Capture::kOpening:   status = "Opening..."; break;
            case ub::Capture::kSearching: status = "Waiting: " + msg; break;
            case ub::Capture::kError:     status = "ERROR: " + msg; break;
            default:                      status = "Stopped"; break;
        }
        if (device.empty()) device = "-";
        device += "  |  " + midi_.status(midiCh_.load(std::memory_order_relaxed)) + "  |  " + midiIn_.status();
        if (st == ub::Capture::kStreaming)
        {
            stream = diag::fmt("%s %.1f kHz (measured %.2f) -> MPC %.1f kHz, period %d", capture_.format().c_str(),
                               capture_.rate() / 1000.0, capture_.measuredRate() / 1000.0, hostRate_ / 1000.0, capture_.period());
            driftAvg_ += (reader_.driftPpm() - driftAvg_) * 0.2;
            const float pk = peak_.exchange(0.0f, std::memory_order_relaxed);
            levels = diag::fmt("peak %s, latency %.1f ms, drift %+.0f ppm, %u dropouts, %u overruns",
                               pk < 1e-5f ? "-inf" : diag::fmt("%.1f dB", 20.0f * std::log10(pk)).c_str(),
                               reader_.latencyMs(), driftAvg_, reader_.dropouts(), capture_.xruns());
            if (!capture_.rt()) levels += ", no RT priority";
        }
        else
        {
            stream = "-";
            levels = "-";
        }
        std::lock_guard<std::mutex> lock(mutex_);
        status_ = status; device_ = device; stream_ = stream; levels_ = levels;
    }

    void write()
    {
        std::string body;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            body = rep_.full + "\nSTREAM\n  status: " + status_ + "\n  device: " + device_ + "\n  stream: " + stream_ + "\n";
        }
        size_t nl = body.find('\n');
        std::string k = nl == std::string::npos ? body : body.substr(nl);
        if (k == lastWritten_) return;
        lastWritten_ = k;
        if (FILE* f = std::fopen((mpc::pluginFolder() + "/MPC-USB-Bridge-Report.txt").c_str(), "w"))
        {
            std::fwrite(body.data(), 1, body.size(), f);
            std::fclose(f);
        }
    }

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo info;
        info.name         = "MPC USB Bridge";
        info.vendor       = "NOXED";   // must match plugin.json "manufacturer"
        info.uniqueId     = MPC_FOURCC(kUid[0], kUid[1], kUid[2], kUid[3]);   // must match plugin.json "uid"
        info.version      = 302;            // 0.3.2
        info.isInstrument = true;
        info.numInputs    = 0;
        info.numOutputs   = 2;
        info.tailSamples  = 0;
        return info;
    }

    static constexpr char kUid[5] = "NXbD";

    ub::Capture capture_;
    obmidi::Forwarder midi_{[this] { return capture_.card(); }};
    ubmidi::Receiver midiIn_{[this] { return capture_.card(); },
                             [this](uint8_t s, uint8_t a, uint8_t b) { fromDevice(s, a, b); }};
    std::atomic<int> midiCh_{2}, pcCh_{15};
    bool wasPlaying_ = false;
    int ccIndex_[128];                                  // CC number -> control index, -1 = not an S-1 control
    std::atomic<int> known_[s1::kNumControls];          // value the S-1 is known to hold
    std::atomic<int> knownPattern_{0};
    std::atomic<uint64_t> dirty_{0};                    // controls moved by the S-1 (bit 63 = pattern), host not told yet
    std::atomic<bool> sendAllDone_{false};
    uint64_t trackMoved_ = 0, editing_ = 0;             // audio thread only
    int idle_[64] = {};                                 // frames since the last move of a control in a gesture
    bool sendAllLatch_ = false;                         // audio thread
    ob::DriftReader reader_;
    double hostRate_ = 44100.0, srcRate_ = 0.0, driftAvg_ = 0.0;
    float gain_ = 0.0f;
    std::atomic<float> peak_{0.0f};

    std::mutex mutex_;
    ubdiag::Report rep_;
    std::string status_ = "Starting...", device_ = "-", stream_ = "-", levels_ = "-";
    std::atomic<bool> stop_{false}, pickerDirty_{false}, justLoaded_{false};
    std::thread monitor_;
    std::string lastWritten_;
    int scans_ = 0;
};

// This macro creates the exported VSTPluginMain entry point. Keep it last.
MPC_PLUGIN_ENTRY(MPCUSBBridge)
