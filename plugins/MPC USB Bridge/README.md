# NOXED MPC USB Bridge 0.3.2 – S-1 edition: audio, MIDI and a panel for the Roland S-1 (preview)

Brings the **Roland AIRA Compact S-1** into the MPC as one instrument track: its audio comes in as the plugin's output, the MPC track plays it over USB MIDI, and the plugin has an S-1-style panel whose knobs stay in step with the hardware in both directions. Other class-compliant USB audio devices (T-8, J-6, …) still work for audio and notes; the panel and CC map are made for the S-1.

**Setup:** switch **AIRA LINK off** on the S-1, connect it to the MPC by USB, load "MPC USB Bridge" on a track. The S-1's factory MIDI channels are already the plugin's defaults: synth on **channel 3**, patterns on **channel 16**.

## Pages

![SYNTH page](../../docs/screenshots/mpc-usb-bridge.png)

| Page | What is on it | Q-Links 1–16 |
|---|---|---|
| SYNTH | LFO, OSCILLATOR, FILTER and ENVELOPE knobs in the S-1's section order; current pattern; SEND ALL | the 16 knobs, in blocks of four |
| FX | reverb, delay, chorus; mod wheel, pan, expression | the 8 knobs |
| SHIFT | the shifted functions: pulse width, PWM source, sub octave, noise mode, fine tune, bend ranges, draw/chop, LFO depth/mode/key trigger/sync, filter keyboard follow | the 16 knobs |
| VOICE | amp envelope mode, env trigger, poly mode, transpose, portamento, damper, chord voices and their key shifts | the knobs |
| PATTERN | the 64 patterns as BANK 1–4 × 01–16, MIDI channels, SEND ALL | pattern, synth channel, pattern channel |
| USB | audio input level, card, MIDI channel, status rows, report (as in 0.2) | 13–16: LEVEL, CARD, REPORT, MIDI CH |

Every control is a plugin parameter, so it can be turned with a Q-Link, by touch, or recorded as MPC automation.

## How the sync works

- **Plugin → S-1:** turning a control sends its CC on the synth channel. Changing PATTERN sends a program change on the pattern channel (the S-1 switches pattern).
- **PATTERN in MPC automation:** the MPC's automation editor shows plugin values only as a percentage, so since 0.3.2 the percentage is the pattern number: **1 % = 1-01, 2 % = 1-02, 16 % = 1-16, 17 % = 2-01 … 64 % = 4-16** (bank = (n − 1) / 16 + 1, number = (n − 1) mod 16 + 1). The plugin itself shows both ("2-01  (17%)"). Program-change events on the MPC track also select patterns: program 1 = 1-01, 17 = 2-01.
- **S-1 → plugin:** when you turn a knob on the S-1, it sends the CC and the plugin's control moves with it. Since 0.3.1 the move is reported to the MPC like a touch on the screen (an edit gesture), so with automation recording on, **turning the S-1's knobs records automation** (not yet confirmed on hardware; in 0.3.0 only touch and Q-Links recorded). A pattern change on the S-1 moves PATTERN. A value the plugin just received is not sent back. The plugin reads the S-1's MIDI port directly, or through the ALSA sequencer when the MPC holds the port; the DEVICE row shows which ("in hw:2,0" or "in seq …").
- **MPC track → S-1:** notes, pitch bend and CCs from the track go to the S-1 on the synth channel. A track CC that belongs to the S-1 also moves the matching control. A **program change on the track selects the pattern** (sent on the pattern channel), so pattern changes can be sequenced as program-change events too.
- **SEND ALL** sends every control and the pattern to the S-1 at once, e.g. after loading a project. Loading a project does not send anything by itself, so the S-1 is never overwritten without you asking.

CC map (all 0–127, from Roland's S-1 MIDI implementation, owner's manual v1.02): LFO rate 3, wave 12, OSC LFO 13, range 14, pulse width 15, PWM source 16, LFO depth 17, OSC bend 18, square 19, saw 20, sub 21, sub octave 22, noise 23, filter env 24, filter LFO 25, keyboard follow 26, filter bend 27, amp env mode 28, env trigger 29, sustain 30, portamento mode 31, portamento time 5, resonance 71, release 72, attack 73, cutoff 74, decay 75, fine tune 76, transpose switch 77, noise mode 78, LFO mode 79, poly mode 80, chord voices 81–83, key shifts 85–87, reverb time 89, delay time 90, reverb 91, delay 92, chorus 93, draw multiply 102, chop overtone 103, chop comb 104, LFO key trigger 105, LFO sync 106, draw switch 107; mod wheel 1, pan 10, expression 11, damper 64 and portamento switch 65 are received by the S-1 but not sent by it. The manual lists the CC numbers but not how values map to settings (e.g. which range is which wave), so switch-type controls show 0–127. **Unconfirmed:** that CC 19/20 are the square/saw levels (they sit between the oscillator controls in the list); check on the device.

**Not tested on the MPC yet.** Built and tested on the computer: CC both ways, no echo, pattern changes both ways, track program change, SEND ALL, state round trip (with AddressSanitizer and ThreadSanitizer), host simulator, skin validation.

## Compatibility

Same plugin name, ID and folder as 0.2, so existing projects load. Parameters 0–9 are unchanged; 0.3 appends PC Ch, Pattern, Send All and the 54 S-1 controls. The default of MIDI CHANNEL is now 3 (the S-1's own channel; projects keep the channel they saved). The USB page is now the last page.

## Audio (unchanged from 0.2)

| Row | Meaning |
|---|---|
| STATUS | STREAMING / Streaming (buffering) / Waiting / ERROR with the reason |
| DEVICE | ALSA name and USB ID of the device, then the MIDI out and MIDI in status |
| STREAM | Format, device rate (set and measured) → MPC rate, period size |
| LEVELS | Peak level, latency, drift in ppm, dropouts, overruns |
| SYSTEM | Processor, user ID, kernel |

- Audio from the device into the MPC (stereo; a mono device is copied to both sides), latency about 5–15 ms, low CPU.
- One plugin instance per device; a second one shows "ERROR: open: Device or resource busy".
- Unplugging and replugging works: the plugin keeps searching.
- **Tip:** if the S-1 is also set as a track's MIDI output in the MPC's own MIDI settings, notes arrive twice; switch one of them off.

## Report from 0.1 (still included)

REPORT scrolls through all USB devices with their interfaces and drivers, all ALSA cards with formats, channels and rates, which audio devices are in use, and whether the ALSA library is available in the MPC process. The full report is written to `MPC-USB-Bridge-Report.txt` in the plugin folder (updated every 10 s).

## How to test (S-1)

1. Set **AIRA LINK to OFF** on the S-1: [SHIFT] + pad [15] (MENU), choose "A.Lnk", OFF. That is what the Roland manual says for connecting to computers and other devices.
2. Connect the S-1 to a USB host port of the MPC with a USB-C cable.
3. Load MPC USB Bridge as a plugin program and look at the **USB** page.
4. Bonus: set AIRA LINK to ON, replug and look again. The report then shows how the S-1 presents itself in that mode.

## Report verdicts

| Verdict | Meaning |
|---|---|
| No USB audio device found | No USB audio device recognised as a sound card (cable, AIRA LINK, power) |
| Roland without audio: AIRA LINK on? | Roland device present, but without an audio interface |
| Seen, but cannot open audio | Card present, but the plugin is not allowed to open it (permissions) |
| Busy: card in use | The card is already in use (e.g. by the MPC itself) |
| PROMISING: audio can be opened | Best case: the bridge can very likely work |

## AIRA LINK

AIRA LINK is an undocumented Roland protocol for audio and tempo over USB between Roland devices (hosts include the MX-1 mixer and the DJ-808). It is not used: audio and MIDI run in normal USB mode (AIRA LINK OFF), and tempo comes from the MPC as MIDI clock.

## Result on the MPC Live III (15 Nov 2026)

Roland S-1 with AIRA LINK off: its own sound card "S1", capture and playback with 2 channels S32_LE each at **44.1 kHz** (not 48 kHz), both can be opened by the plugin; libasound is already loaded in the MPC process. Verdict: "PROMISING: audio can be opened". So the bridge with audio is feasible. Because the S-1 offers 44.1 kHz, the MPC may also be able to use it directly as its audio interface; the plugin stays useful because the MPC only uses one interface at a time.

## Tests on the computer

`sh tests/run_tests.sh` (Linux with libasound): `s1_sync_test` drives the plugin with a file standing in for the MIDI out and a FIFO for the S-1's MIDI in (CC and pattern both ways, no echo, track program change, SEND ALL, state). Then the capture engine records an ALSA "file" device that plays a 1 kHz test tone at 44.1 kHz / S32 and reads it out in real time at 48 kHz. It checks left/right level, frequency and dropouts (result: 1000.2 Hz, 0 dropouts, ~10 ms latency). Also runs in GitHub Actions.

The report was checked with a recreated `/proc/asound` (variable `USB_BRIDGE_ASOUND`) and a sample S-1 description; SDK host test passed (the warning about silence is expected without a device).

Licence: GPL-3.0-or-later.

Requirements as for all NOXED plugins: MPC OS 3.10.1 or newer, with "Enable Enhancements" and "External Plugin Support" switched on under Preferences → Enhancements (Beta).
