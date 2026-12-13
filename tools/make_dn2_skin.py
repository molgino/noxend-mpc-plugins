"""Track-control pages of MPC Overwitch 0.7 (Digitone II), called from make_overwitch_skin.build.

Laid out like the device's own parameter pages (and the editor pages of the official Overbridge plugin):
each page holds the eight data-entry knobs A-H as two rows of four, in the device's order, so a Q-Link
row matches an encoder row. Original artwork in the NOXED dark style; no manufacturer logos.
Pages: TRIG, SYN 1-4 (names follow the MACHINE switch), FILTER, AMP, FX, LFO.
Parameter indices follow plugins/MPC Overwitch/src/dn2_map.h (controls start at index 32)."""
import re
from pathlib import Path

import gen_ui as ui
import make_prismwave_skin as pw

ROOT = Path(__file__).resolve().parents[1]
MAP = ROOT / 'plugins' / 'MPC Overwitch' / 'src' / 'dn2_map.h'
W, H = 1280, 628
P_MIDI, P_MACHINE, P_ALL, CC_FIRST = 28, 30, 31, 32
MACHINES = ['FM TONE', 'FM DRUM', 'WAVETONE', 'SWARMER']

# SYN page knob names per machine (A-H), from the device's MIDI implementation. '' = not used by MIDI.
SYN = {
    'FM TONE': [['ALGO', 'RATIO C', 'RATIO A', 'RATIO B', 'HARM', 'DETUNE', 'FDBK', 'MIX'],
                ['A ATK', 'A DEC', 'A END', 'A LEV', 'B ATK', 'B DEC', 'B END', 'B LEV'],
                ['A DLY', 'A TRIG', 'A RESET', 'PH RESET', 'B DLY', 'B TRIG', 'B RESET', ''],
                ['C OFS', 'A OFS', 'B1 OFS', 'B2 OFS', '', 'A KTRK', 'B1 KTRK', 'B2 KTRK']],
    'FM DRUM': [['TUNE', 'SWP TIME', 'SWP DEP', 'ALGO', 'OP C WAV', 'OP AB WAV', 'FDBK', 'FOLD'],
                ['RATIO A', 'DEC A', 'END A', 'MOD A', 'RATIO B', 'DEC B', 'END B', 'MOD B'],
                ['B HOLD', 'B DECAY', 'C PHASE', 'B LEVEL', '', '', 'N RESET', 'N RING'],
                ['N HOLD', 'N DECAY', 'TRANS', 'T LEVEL', 'N BASE', 'N WIDTH', 'N GRAIN', 'N LEVEL']],
    'WAVETONE': [['TUNE 1', 'WAVE 1', 'PD 1', 'LEVEL 1', 'TUNE 2', 'WAVE 2', 'PD 2', 'LEVEL 2'],
                 ['OFS 1', 'TABLE 1', 'MOD', 'RESET', 'OFS 2', 'TABLE 2', '', 'DRIFT'],
                 ['N ATK', 'N HOLD', 'N DEC', 'N LEVEL', 'N BASE', 'N WIDTH', 'N TYPE', 'N CHAR'],
                 [''] * 8],
    'SWARMER': [['TUNE', 'SWRM WAV', 'DETUNE', 'MIX', 'MAIN OCT', 'MAIN WAV', 'ANIMATE', 'N MOD'],
                [''] * 8, [''] * 8, [''] * 8],
}

PAGES = [  # (tab, title, [(cc, label) ...]) - eight per row block of four
    ('TRIG', 'TRIG / TRACK', [(3, 'NOTE'), (4, 'VELOCITY'), (5, 'LENGTH'), (95, 'TRK LEVEL'),
                              (9, 'PORTA'), (65, 'PORTA ON'), (13, 'FLT TRIG'), (14, 'LFO TRIG'),
                              (94, 'MUTE')]),
    ('SYN1', None, [(40 + i, None) for i in range(8)]),
    ('SYN2', None, [(48 + i, None) for i in range(8)]),
    ('SYN3', None, [(56 + i, None) for i in range(8)]),
    ('SYN4', None, [(70 + i, None) for i in range(8)]),
    ('FLTR', 'FILTER', [(20, 'ATTACK'), (21, 'DECAY'), (22, 'SUSTAIN'), (23, 'RELEASE'),
                        (16, 'FREQ'), (17, 'RESO / F'), (18, 'TYPE / G'), (24, 'ENV DEPTH'),
                        (19, 'ENV DELAY'), (26, 'KEY TRACK'), (27, 'BASE'), (28, 'WIDTH'),
                        (25, 'ENV RESET')]),
    ('AMP', 'AMP', [(84, 'ATTACK'), (85, 'HOLD'), (86, 'DECAY'), (87, 'SUSTAIN'),
                    (88, 'RELEASE'), (92, 'ENV RESET'), (91, 'MODE'), (89, 'PAN'), (90, 'VOLUME')]),
    ('FX', 'FX', [(78, 'BIT REDUCE'), (79, 'SR REDUCE'), (80, 'SRR ROUTE'), (81, 'OVERDRIVE'),
                  (82, 'OD ROUTE'), (30, 'DELAY'), (31, 'REVERB'), (29, 'CHORUS')]),
    ('LFO', 'LFO 1 / LFO 2', [(102, 'SPEED'), (103, 'MULT'), (104, 'FADE'), (105, 'DEST'),
                              (106, 'WAVE'), (107, 'PHASE'), (108, 'MODE'), (109, 'DEPTH'),
                              (111, 'SPEED'), (112, 'MULT'), (113, 'FADE'), (114, 'DEST'),
                              (115, 'WAVE'), (116, 'PHASE'), (117, 'MODE'), (118, 'DEPTH')]),
]

CW, CH_ = 140, 126   # knob control
COL0, COLW = 34, 148


def cc_index():
    ccs = [int(c) for c in re.findall(r'\{(\d+),\s*"dn_', MAP.read_text())]
    return {cc: CC_FIRST + i for i, cc in enumerate(ccs)}


def header(d, tab):
    pw.rrect(d, (0, 0, W, 42), '#0d0f14')
    pw.line(d, [(0, 42), (W, 42)], '#232835', 1)
    pw.prism_logo(d, 22, 8)
    pw.text(d, (76, 21), 'MPC OVERWITCH', 19, 'black', pw.TEXT, 'lm', spacing=2.2)
    pw.text(d, (300, 22), 'TRACK CONTROL · ' + tab, 12, 'semibold', pw.MUTED, 'lm', spacing=1.6)
    pw.text(d, (W - 210, 22), 'MIDI CH', 12, 'bold', pw.MUTED, 'rm', spacing=1.4)


def knob_slot(x, y):
    return '%d %d %d %d' % (x, y, CW, CH_)


def pos(k):
    """Knob k: rows of four; two blocks of eight side by side when a page has more than eight."""
    block, r = divmod(k, 8)
    row, col = divmod(r, 4)
    if block == 0:
        return COL0 + col * COLW, 104 + row * 196
    return 662 + col * COLW, 104 + row * 196


def machine_row(out):
    n, w = 4, 140
    kids = [pw.focus(4 * w + 12, 40)]
    for i, name in enumerate(MACHINES):
        for lit in (True, False):
            im, d = pw.canvas(w, 40, (0, 0, 0, 0))
            pw.rrect(d, (1, 1, w - 1, 39), '#46251f' if lit else '#242424', pw.ACCENT if lit else '#515151', 1.2, 6)
            pw.text(d, (w / 2, 20), name, 13, 'bold', '#ffffff' if lit else pw.MUTED, 'mm', spacing=1)
            pw.finish(im, w, 40).save(out / ('mach-%d-%s.png' % (i, 'on' if lit else 'off')))
        kids.append(pw.entry('m%d' % i, 'Button', ui.button_data('mach-%d-on.png' % i, 'mach-%d-off.png' % i, i, n),
                             '%d 0 %d 40' % (i * (w + 4), w)))
    return ui.component_definition([ui.action('Mouse Down', 'Q-Link', 'Data', '')], kids, '0')


def label_strip(out, page, machine, names):
    """One image with the eight knob names of a SYN page for one machine, shown only for that machine."""
    im, d = pw.canvas(640, 420, (0, 0, 0, 0))
    for k, name in enumerate(names):
        x, y = pos(k)
        if name:
            pw.text(d, (x + CW / 2, y - 104 + 8), name, 15, 'bold', pw.TEXT, 'mm', spacing=0.8)
        else:
            pw.text(d, (x + CW / 2, y - 104 + 8), 'NOT USED', 11, 'bold', pw.DIM, 'mm', spacing=0.8)
    fn = 'syn%d-%d.png' % (page, machine)
    pw.finish(im, 640, 420).save(out / fn)
    return fn


def send_all(out):
    w = 200
    for lit in (True, False):
        im, d = pw.canvas(w, 52, (0, 0, 0, 0))
        pw.rrect(d, (1, 1, w - 1, 51), pw.ACCENT if lit else '#242424', '#515151', 1.2, 8)
        pw.text(d, (w / 2, 26), 'SEND ALL', 16, 'black', '#ffffff' if lit else pw.TEXT, 'mm', spacing=2)
        pw.finish(im, w, 52).save(out / ('dn-sendall-%s.png' % ('on' if lit else 'off')))
    return ui.component_definition([ui.action('Mouse Down', 'Q-Link', 'Data', '')], [
        pw.focus(w, 52), pw.entry('b', 'Button', ui.button_data('dn-sendall-on.png', 'dn-sendall-off.png', 1, 2), '0 0 %d 52' % w)], '0')


def build_tabs(out, first_tab):
    idx = cc_index()
    defs = [
        ('dnKnob', ui.component_definition(ui.control_actions('knob overlay'), [
            pw.focus(CW, CH_),
            pw.entry('knob', 'Knob', ui.knob_filmstrip_data('knob.png', pw.FRAMES), '%d 22 %d %d' % ((CW - pw.KN) // 2, pw.KN, pw.KN)),
            pw.entry('value', 'Label', ui.label_data('Value', pw.VALUE_COL, 19.0, 'horizontallyCentred verticallyCentred'),
                     '0 92 %d 30' % CW)], '0')),
        ('dnMachine', machine_row(out)),
        ('dnSendAll', send_all(out)),
    ]
    tabs, qmaps = [], []
    for t, (tab, title, items) in enumerate(PAGES):
        im, d = pw.canvas(W, H, pw.hex_rgb(pw.BG))
        header(d, tab)
        kids = [pw.entry('midich', 'Label', ui.label_data('Value', 'ffe65a46', 20.0, 'left verticallyCentred'),
                         '%d 6 180 30' % (W - 200), [('Data', 'Parameter %d' % P_MIDI)])]
        syn = tab.startswith('SYN')
        n = len(items)
        blocks = 1 if n <= 8 else 2
        if syn:
            pw.panel_box(d, (12, 48, 640, 470), 'SYN %s' % tab[-1], subtitle='NAMES FOLLOW THE MACHINE BELOW')
        elif blocks == 1:
            pw.panel_box(d, (12, 48, 640, 470), title)
        else:
            pw.panel_box(d, (12, 48, 640, 470), title.split(' / ')[0] if ' / ' in title else title)
            pw.panel_box(d, (640, 48, 1268, 470), title.split(' / ')[1] if ' / ' in title else 'MORE')
        params = []
        for k, (cc, label) in enumerate(items):
            x, y = pos(k)
            p = idx[cc]
            params.append(p)
            if label:
                pw.text(d, (x + CW / 2, y + 8), label, 15, 'bold', pw.TEXT, 'mm', spacing=0.8)
            kids.append(pw.entry('p%d' % p, 'dnKnob', ui.obj(('version', 1), ('handleName', 'Data')), knob_slot(x, y + 18),
                                 [('Data', 'Parameter %d' % p)], 'Yes', None, 'Hide'))
        # Right / lower panel: notes and controls of the page.
        if syn:
            page = int(tab[-1]) - 1
            for m, mach in enumerate(MACHINES):
                fn = label_strip(out, page, m, SYN[mach][page])
                comp = 'dnSyn%d_%d' % (page, m)
                defs.append((comp, ui.component_definition([], [
                    pw.entry('img', 'Image', ui.obj(('version', 2), ('imageType', 'Regular'), ('colour', '0'), ('image', fn)),
                             '0 0 640 420')], '0', True)))
                kids.append(pw.entry('names %d' % m, comp, ui.obj(('version', 1), ('handleName', 'Data')), '0 104 640 420',
                                     [('Data', 'Parameter %d' % P_MACHINE)], 'No',
                                     ['IndexedEnabling/%d/4/Parameter %d' % (m, P_MACHINE)], 'Hide'))
            pw.panel_box(d, (652, 48, 1268, 470), 'MACHINE', subtitle='SET IT TO THE TRACK\'S MACHINE')
            kids.append(pw.entry('machine', 'dnMachine', ui.obj(('version', 1), ('handleName', 'Data')), '676 110 572 40',
                                 [('Data', 'Parameter %d' % P_MACHINE)], 'Yes', None, 'Hide'))
            for i, line in enumerate(['The SYN pages send the same CCs for every', 'machine; only their meaning changes.',
                                      'Pick the machine of the device track here', 'to see the right names.']):
                pw.text(d, (676, 190 + i * 24), line, 14, 'medium', pw.MUTED, 'lm')
        elif blocks == 1:
            pw.panel_box(d, (652, 48, 1268, 470), 'TRACK', subtitle='ONE PLUGIN = ONE DEVICE TRACK')
            for i, line in enumerate(['Set MIDI CHANNEL (STREAM page) to the', 'channel of the device track.',
                                      'Turning a knob sends its CC; record it', 'as MPC automation. With MIDI Off',
                                      'nothing is sent.']):
                pw.text(d, (676, 110 + i * 24), line, 14, 'medium', pw.MUTED, 'lm')
        pw.panel_box(d, (12, 482, 1268, 616), 'TRACK CC', subtitle='PER-TRACK PARAMETERS · SEND FX AND MIXER ARE NOT INCLUDED')
        for i, line in enumerate(['One plugin = one device track: set MIDI CHANNEL (STREAM page) to that track\'s channel.',
                                  'A turned knob sends its CC (nothing while MIDI is Off), so MPC automation plays the track.']):
            pw.text(d, (36, 536 + i * 26), line, 14, 'medium', pw.MUTED, 'lm')
        kids.append(pw.entry('send all', 'dnSendAll', ui.obj(('version', 1), ('handleName', 'Data')), '1048 530 200 52',
                             [('Data', 'Parameter %d' % P_ALL)], 'Yes', None, 'Hide'))
        fn = 'panel-dn-%s.png' % tab.lower()
        pw.finish(im, W, H).convert('RGB').save(out / fn, optimize=True)
        bg = pw.entry('panel', 'Image', ui.obj(('version', 2), ('imageType', 'Regular'), ('colour', '0'), ('image', fn)),
                      '0 0 1280 628')
        qb = []
        for b in range(min(4, (n + 3) // 4)):
            x, y = pos(b * 4)
            qb.append('%d %d %d %d' % (x - 6, y + 12, 4 * COLW, CH_ + 12))
        tabs.append(ui.obj(('version', 1), ('tabName', tab), ('fnKeyIndex', first_tab + t), ('fnKeySubIndex', 0),
                           ('componentDefinition', ui.component_definition([], [bg] + kids, 'ff191919')),
                           ('qlinkBoundsData', qb)))
        qmaps.append((params + [-1] * 16)[:16])
    return tabs, defs, qmaps
