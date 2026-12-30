"""Track-control pages of MPC Overwitch 0.7 (Digitone II), called from make_overwitch_skin.build.

Styled after the editor of the official Overbridge plugin (its kit editor, Overbridge user manual 6.9):
near-black background, thin outlined sections with small grey caps titles, slim ring knobs with an orange
value arc, values in small boxes, envelope and LFO drawings inside the sections. The artwork is drawn
here; no manufacturer logos, names or graphics are used. Each MPC tab holds at most 16 knobs (one Q-Link
bank) in rows of four, in the device's order.
Tabs: TRK, SYN 1-2, SYN 3-4, FILTER, AMP, FX, MOD.
Parameter indices follow plugins/MPC Overwitch/src/dn2_map.h (controls start at index 32)."""
import math
import re
from pathlib import Path

import gen_ui as ui
import make_prismwave_skin as pw

ROOT = Path(__file__).resolve().parents[1]
MAP = ROOT / 'plugins' / 'MPC Overwitch' / 'src' / 'dn2_map.h'
W, H = 1280, 628
P_MIDI, P_MACHINE, P_ALL, CC_FIRST = 28, 30, 31, 32
MACHINES = ['FM TONE', 'FM DRUM', 'WAVETONE', 'SWARMER']

BG = '#151515'
SEC = '#1d1d1d'
EDGE = '#343434'
TITLE = '#8c8c8c'
LABEL = '#e6e6e6'
DIM = '#5c5c5c'
ORANGE = '#f0783c'
BOX = '#0d0d0d'
GRAPH = '#111111'

# SYN page knob names per machine (A-H), from the device's MIDI implementation. '' = not reachable by CC.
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
SYN_TITLES = {  # section subtitles per machine and SYN page
    'FM TONE': ['ALGORITHM / RATIOS', 'OPERATOR ENVELOPES', 'ENVELOPE TIMING', 'RATIO OFFSET / KEY TRACK'],
    'FM DRUM': ['BODY / OPERATORS', 'OPERATOR A / B', 'BODY ENVELOPE', 'NOISE / TRANSIENT'],
    'WAVETONE': ['OSCILLATORS', 'OSCILLATOR SETUP', 'NOISE', 'NOT USED'],
    'SWARMER': ['SWARM / MAIN OSCILLATOR', 'NOT USED', 'NOT USED', 'NOT USED'],
}

KW, KH = 118, 134          # knob cell
KN = 52                    # knob film strip size
FRAMES = 101


def cc_index():
    ccs = [int(c) for c in re.findall(r'\{(\d+),\s*"dn_', MAP.read_text())]
    return {cc: CC_FIRST + i for i, cc in enumerate(ccs)}


# ---- drawing -------------------------------------------------------------------------------
def ring_knob(v, size=KN):
    im, d = pw.canvas(size, size)
    c = size / 2
    r = size / 2 - 4
    box = pw.sc((c - r, c - r, c + r, c + r))
    d.arc(box, 135, 405, fill='#3a3a3a', width=round(2.2 * pw.S))
    if v > 0.004:
        d.arc(box, 135, 135 + 270 * v, fill=ORANGE, width=round(2.6 * pw.S))
    rb = r - 6
    d.ellipse(pw.sc((c - rb, c - rb, c + rb, c + rb)), fill='#222222', outline='#4a4a4a', width=pw.S)
    a = math.radians(135 + 270 * v)
    pw.line(d, [(c + math.cos(a) * rb * 0.15, c + math.sin(a) * rb * 0.15),
                (c + math.cos(a) * rb * 0.95, c + math.sin(a) * rb * 0.95)], '#f4f4f4', 2.0)
    return pw.finish(im, size, size)


def ob_panel_box(d, b, title, led=True, subtitle=None):
    """Drop-in for make_prismwave_skin.panel_box in the same style as the track pages."""
    x0, y0, x1, y1 = b
    section(d, x0, y0, x1 - x0, y1 - y0, title + ('   ·   ' + subtitle if subtitle else ''))


def ob_header(d, page):
    pw.rrect(d, (0, 0, W, 44), '#0f0f0f')
    pw.line(d, [(0, 44), (W, 44)], '#2a2a2a', 1)
    d.ellipse(pw.sc((14, 10, 38, 34)), outline=ORANGE, width=round(2 * pw.S))
    pw.text(d, (26, 22), 'OW', 9, 'black', ORANGE, 'mm')
    pw.text(d, (50, 22), 'MPC OVERWITCH', 16, 'bold', LABEL, 'lm', spacing=0.6)
    pw.text(d, (214, 22), '/   ' + page, 16, 'medium', TITLE, 'lm')


def use_style():
    """Switch the shared drawing helpers to this style (MPC Overwitch receive skin only)."""
    pw.BG = BG
    pw.ACCENT = ORANGE
    pw.TEXT = LABEL
    pw.MUTED = TITLE
    pw.DIM = DIM
    pw.VALUE_COL = 'ffe6e6e6'
    pw.panel_box = ob_panel_box


def section(d, x, y, w, h, title):
    pw.rrect(d, (x, y, x + w, y + h), SEC, EDGE, 1, 3)
    pw.text(d, (x + 12, y + 15), title, 11, 'bold', TITLE, 'lm', spacing=1.4)


def knob_cell(d, x, y, label):
    if label:
        pw.text(d, (x + KW / 2, y + 12), label, 13, 'semibold', LABEL, 'mm', spacing=0.4)
    pw.rrect(d, (x + 22, y + 98, x + KW - 22, y + 122), BOX, '#2a2a2a', 1, 2)


def graph_box(d, x, y, w, h):
    pw.rrect(d, (x, y, x + w, y + h), GRAPH, '#2a2a2a', 1, 2)
    for k in range(1, 4):
        pw.line(d, [(x + 6, y + h * k / 4), (x + w - 6, y + h * k / 4)], '#1a1a1a', 1)


def env_graph(d, x, y, w, h, hold=False):
    graph_box(d, x, y, w, h)
    b, t = y + h - 12, y + 14
    xs = [x + 10, x + w * 0.18, x + w * (0.3 if hold else 0.18), x + w * 0.5, x + w * 0.75, x + w - 10]
    xs = [x + 10] + [x + f * w for f in ((0.16, 0.28, 0.48, 0.74) if hold else (0.2, 0.2, 0.45, 0.72))] + [x + w - 10]
    s = y + h * 0.45
    pts = [(xs[0], b), (xs[1], t), (xs[2], t), (xs[3], s), (xs[4], s), (xs[5], b)]
    pw.line(d, pts, ORANGE, 2.2)
    for p in pts[1:-1]:
        d.ellipse(pw.sc((p[0] - 3, p[1] - 3, p[0] + 3, p[1] + 3)), fill='#f4f4f4')


def bw_graph(d, x, y, w, h):
    graph_box(d, x, y, w, h)
    b, t = y + h - 12, y + 18
    pw.line(d, [(x + 10, b), (x + w * 0.3, t), (x + w * 0.7, t), (x + w - 10, b)], ORANGE, 2.2)


def lfo_graph(d, x, y, w, h):
    graph_box(d, x, y, w, h)
    c, a = y + h / 2, h / 2 - 16
    shapes = ['tri', 'sine', 'sq', 'saw', 'exp', 'ramp', 'rnd']
    seg = (w - 20) / len(shapes)
    for i, sh in enumerate(shapes):
        x0 = x + 10 + i * seg
        pts = []
        for k in range(25):
            t = k / 24
            v = {'tri': 1 - abs(2 * t - 1) * 2, 'sine': math.sin(2 * math.pi * t), 'sq': 1 if t < 0.5 else -1,
                 'saw': 1 - 2 * t, 'exp': 1 - 2 * (1 - math.exp(-4 * t)), 'ramp': 2 * t - 1,
                 'rnd': [0.6, -0.4, 0.9, -0.8, 0.2, -0.1][min(5, int(t * 6))]}[sh]
            pts.append((x0 + t * (seg - 10), c - v * a))
        pw.line(d, pts, ORANGE if i == 0 else '#6a6a6a', 1.8)


def filter_graph(d, x, y, w, h):
    graph_box(d, x, y, w, h)
    pts = []
    for k in range(81):
        t = k / 80
        f, q = 0.55, 2.4
        z = t / f
        mag = 1 / math.sqrt((1 - z * z) ** 2 + (z / q) ** 2)
        mag = min(mag, 2.4)
        pts.append((x + 10 + t * (w - 20), y + h - 12 - mag / 2.6 * (h - 26)))
    pw.line(d, pts, ORANGE, 2.2)


def top_bar(d, tab):
    pw.rrect(d, (0, 0, W, 44), '#0f0f0f')
    pw.line(d, [(0, 44), (W, 44)], '#2a2a2a', 1)
    d.ellipse(pw.sc((14, 10, 38, 34)), outline=ORANGE, width=round(2 * pw.S))
    pw.text(d, (26, 22), 'OW', 9, 'black', ORANGE, 'mm')
    pw.text(d, (50, 22), 'MPC OVERWITCH', 16, 'bold', LABEL, 'lm', spacing=0.6)
    pw.text(d, (214, 22), '/   TRACK EDITOR   /   ' + tab, 16, 'medium', TITLE, 'lm')
    pw.text(d, (W - 280, 22), 'MIDI CH', 11, 'bold', TITLE, 'rm', spacing=1.2)


# ---- components ------------------------------------------------------------------------------
def machine_row(out):
    n, w = 4, 112
    kids = [pw.focus(2 * w + 4, 2 * 32 + 6)]
    for i, name in enumerate(MACHINES):
        for lit in (True, False):
            im, d = pw.canvas(w, 32, (0, 0, 0, 0))
            pw.rrect(d, (1, 1, w - 1, 31), '#2b2b2b' if lit else BOX, ORANGE if lit else '#2a2a2a', 1, 2)
            pw.text(d, (w / 2, 16), name, 11, 'bold', LABEL if lit else DIM, 'mm', spacing=0.8)
            pw.finish(im, w, 32).save(out / ('obm-%d-%s.png' % (i, 'on' if lit else 'off')))
        r, c = divmod(i, 2)
        kids.append(pw.entry('m%d' % i, 'Button', ui.button_data('obm-%d-on.png' % i, 'obm-%d-off.png' % i, i, n),
                             '%d %d %d 32' % (c * (w + 4), r * 38, w)))
    return ui.component_definition([ui.action('Mouse Down', 'Q-Link', 'Data', '')], kids, '0')


def send_all(out):
    w = 140
    for lit in (True, False):
        im, d = pw.canvas(w, 26, (0, 0, 0, 0))
        pw.rrect(d, (1, 1, w - 1, 25), ORANGE if lit else '#222222', '#454545', 1, 2)
        pw.text(d, (w / 2, 13), 'SEND ALL', 11, 'bold', '#ffffff' if lit else LABEL, 'mm', spacing=1.4)
        pw.finish(im, w, 26).save(out / ('obsend-%s.png' % ('on' if lit else 'off')))
    return ui.component_definition([ui.action('Mouse Down', 'Q-Link', 'Data', '')], [
        pw.focus(w, 26), pw.entry('b', 'Button', ui.button_data('obsend-on.png', 'obsend-off.png', 1, 2), '0 0 %d 26' % w)], '0')


# ---- pages -----------------------------------------------------------------------------------
# A page: sections (title, x, y, w, h, [(cc, label) ...], extra). Knobs fill a section from its top
# left, up to four per row; `extra` names a drawing or panel that goes into the section's free space.
def page_list():
    S = [('TRK', [
        ('TRIG', 12, 54, 496, 318, [(3, 'NOTE'), (4, 'VELOCITY'), (5, 'LENGTH'), (95, 'TRK LEVEL'),
                                     (9, 'PORTA'), (65, 'PORTA ON'), (13, 'FLT TRIG'), (14, 'LFO TRIG')], None),
        ('TRACK', 516, 54, 260, 318, [(94, 'MUTE')], None),
        ('TRACK CONTROL', 784, 54, 484, 318, [], 'help'),
    ])]
    for pair, pages in (('SYN 1-2', (0, 1)), ('SYN 3-4', (2, 3))):
        secs = []
        for k, pg in enumerate(pages):
            base = [40, 48, 56, 70][pg]
            secs.append(('SYN %d' % (pg + 1), 12 + k * 504, 54, 496, 318, [(base + i, None) for i in range(8)], 'syn%d' % pg))
        secs.append(('MACHINE', 1020, 54, 248, 318, [], 'machine'))
        S.append((pair, secs))
    S.append(('FILTER', [
        ('FILTER', 12, 54, 496, 318, [(16, 'FREQ'), (17, 'RESO / F'), (18, 'TYPE / G'), (24, 'ENV DEPTH'),
                                       (19, 'ENV DELAY'), (26, 'KEY TRACK'), (25, 'ENV RESET')], None),
        ('FILTER ENVELOPE', 516, 54, 496, 318, [(20, 'ATTACK'), (21, 'DECAY'), (22, 'SUSTAIN'), (23, 'RELEASE')], 'env'),
        ('BASE / WIDTH', 1020, 54, 248, 318, [(27, 'BASE'), (28, 'WIDTH')], 'bw'),
    ]))
    S.append(('AMP', [
        ('AMP ENVELOPE', 12, 54, 496, 318, [(84, 'ATTACK'), (85, 'HOLD'), (86, 'DECAY'), (87, 'SUSTAIN'),
                                             (88, 'RELEASE'), (92, 'ENV RESET'), (91, 'MODE')], None),
        ('AMP', 516, 54, 260, 318, [(89, 'PAN'), (90, 'VOLUME')], None),
    ]))
    S.append(('FX', [
        ('FX', 12, 54, 496, 318, [(78, 'BIT REDUX'), (79, 'SRR'), (80, 'SRR ROUTE'), (81, 'OVERDRIVE'),
                                   (82, 'OD ROUTE')], None),
        ('SENDS', 516, 54, 496, 318, [(30, 'DELAY'), (31, 'REVERB'), (29, 'CHORUS')], None),
    ]))
    S.append(('MOD', [
        ('LFO 1', 12, 54, 496, 318, [(102, 'SPEED'), (103, 'MULT'), (104, 'FADE'), (105, 'DEST'),
                                      (106, 'WAVE'), (107, 'PHASE'), (108, 'MODE'), (109, 'DEPTH')], None),
        ('LFO 2', 516, 54, 496, 318, [(111, 'SPEED'), (112, 'MULT'), (113, 'FADE'), (114, 'DEST'),
                                      (115, 'WAVE'), (116, 'PHASE'), (117, 'MODE'), (118, 'DEPTH')], None),
    ]))
    return S


def cell_xy(sec, k):
    _, x, y, w, h, items, _ = sec
    per_row = max(1, min(4, (w - 8) // KW))
    r, c = divmod(k, per_row)
    return x + 12 + c * KW, y + 34 + r * (KH + 8)


def label_strip(out, tab, sections, machine):
    """Knob names and section subtitles of a SYN tab for one machine (transparent; shown only for it)."""
    im, d = pw.canvas(1008, 318, (0, 0, 0, 0))
    mach = MACHINES[machine]
    for sec in sections:
        if not (sec[6] or '').startswith('syn'):
            continue
        pg = int(sec[6][3:])
        ox, oy = sec[1] - 12, sec[2] - 54
        pw.text(d, (ox + 70, oy + 15), '·  ' + SYN_TITLES[mach][pg], 11, 'bold', TITLE, 'lm', spacing=1.4)
        for k, name in enumerate(SYN[mach][pg]):
            x, y = cell_xy(sec, k)
            pw.text(d, (x - 12 + KW / 2, y - 54 + 12), name or 'NOT USED', 13 if name else 10, 'semibold',
                    LABEL if name else DIM, 'mm', spacing=0.4)
    fn = 'obsyn-%s-%d.png' % (tab.replace(' ', '').lower(), machine)
    pw.finish(im, 1008, 318).save(out / fn)
    return fn


def lower_strip(d, tab):
    y = 380
    if tab == 'AMP':
        section(d, 12, y, 764, 236, 'AMP ENVELOPE')
        env_graph(d, 24, y + 30, 740, 194, hold=True)
        section(d, 784, y, 484, 236, 'NOTE')
        pw.text(d, (800, y + 60), 'MODE: AHD or ADSR on the device.', 14, 'medium', TITLE, 'lm')
    elif tab == 'MOD':
        section(d, 12, y, 496, 236, 'LFO 1 WAVEFORMS')
        lfo_graph(d, 24, y + 30, 472, 194)
        section(d, 516, y, 496, 236, 'LFO 2 WAVEFORMS')
        lfo_graph(d, 528, y + 30, 472, 194)
        section(d, 1020, y, 248, 236, 'LFO 3')
        for i, t in enumerate(['NRPN only on the', 'device, not here.']):
            pw.text(d, (1036, y + 60 + i * 24), t, 13, 'medium', TITLE, 'lm')
    elif tab == 'FILTER':
        section(d, 12, y, 496, 236, 'FILTER RESPONSE')
        filter_graph(d, 24, y + 30, 472, 194)
        section(d, 516, y, 752, 236, 'FILTER TYPES')
        for i, t in enumerate(['RESO / F and TYPE / G change their meaning with the filter type:',
                               'Multimode: resonance / type    Lowpass 4: resonance',
                               'Comb- / Comb+: feedback / LPF    Equalizer: gain / Q']):
            pw.text(d, (532, y + 56 + i * 30), t, 14, 'medium', TITLE, 'lm')
    elif tab == 'FX':
        section(d, 12, y, 1256, 236, 'SIGNAL PATH')
        path = ['MACHINE', 'BIT REDUX', 'SRR', 'OVERDRIVE', 'FILTER', 'AMP', 'SENDS']
        for i, n in enumerate(path):
            bx = 40 + i * 172
            pw.rrect(d, (bx, y + 96, bx + 132, y + 140), GRAPH, ORANGE if n in ('BIT REDUX', 'SRR', 'OVERDRIVE', 'SENDS') else '#2a2a2a', 1, 2)
            pw.text(d, (bx + 66, y + 118), n, 12, 'bold', LABEL, 'mm', spacing=0.6)
            if i:
                pw.line(d, [(bx - 40, y + 118), (bx, y + 118)], '#5c5c5c', 1.4)
        pw.text(d, (40, y + 190), 'ROUTE switches place SRR / overdrive before or after the filter.', 14, 'medium', TITLE, 'lm')
    elif tab.startswith('SYN'):
        section(d, 12, y, 1256, 236, 'SYNTH')
        for i, t in enumerate(['The SYN pages send the same CCs whatever the machine; only their meaning changes.',
                               'Set MACHINE to the machine of the device track to see its names.',
                               'Values go out as they are: switches and lists use the device\'s own range.']):
            pw.text(d, (36, y + 60 + i * 30), t, 15, 'medium', TITLE, 'lm')
    else:
        section(d, 12, y, 1256, 236, 'TRACK')
        for i, t in enumerate(['Notes of the MPC track also go to the device on MIDI CH.',
                               'A CC on the MPC track with one of these numbers moves the matching knob.']):
            pw.text(d, (36, y + 60 + i * 30), t, 15, 'medium', TITLE, 'lm')


def build_tabs(out, first_tab):
    idx = cc_index()
    pw.strip(ring_knob, FRAMES, KN, KN, out / 'ob-knob.png')
    defs = [
        ('obKnob', ui.component_definition(ui.control_actions('knob overlay'), [
            pw.focus(KW, KH - 8),
            pw.entry('knob', 'Knob', ui.knob_filmstrip_data('ob-knob.png', FRAMES), '%d 30 %d %d' % ((KW - KN) // 2, KN, KN)),
            pw.entry('value', 'Label', ui.label_data('Value', 'ffe6e6e6', 15.0, 'horizontallyCentred verticallyCentred'),
                     '22 98 %d 24' % (KW - 44))], '0')),
        ('obMachine', machine_row(out)),
        ('obSendAll', send_all(out)),
    ]
    tabs, qmaps = [], []
    for t, (tab, secs) in enumerate(page_list()):
        im, d = pw.canvas(W, H, pw.hex_rgb(BG))
        top_bar(d, tab)
        kids = [pw.entry('midich', 'Label', ui.label_data('Value', 'fff0783c', 16.0, 'left verticallyCentred'),
                         '%d 8 110 28' % (W - 270), [('Data', 'Parameter %d' % P_MIDI)]),
                pw.entry('send all', 'obSendAll', ui.obj(('version', 1), ('handleName', 'Data')), '%d 9 140 26' % (W - 152),
                         [('Data', 'Parameter %d' % P_ALL)], 'Yes', None, 'Hide')]
        params, cells = [], []
        for sec in secs:
            title, x, y, w, h, items, extra = sec
            section(d, x, y, w, h, title)
            while len(params) % 4:   # each section starts a new Q-Link bank
                params.append(-1)
                cells.append(None)
            for k, (cc, label) in enumerate(items):
                cx, cy = cell_xy(sec, k)
                knob_cell(d, cx, cy, label)
                p = idx[cc]
                params.append(p)
                cells.append((cx, cy))
                kids.append(pw.entry('p%d' % p, 'obKnob', ui.obj(('version', 1), ('handleName', 'Data')),
                                     '%d %d %d %d' % (cx, cy, KW, KH - 8), [('Data', 'Parameter %d' % p)], 'Yes', None, 'Hide'))
            if extra == 'env':
                env_graph(d, x + 12, y + 34 + KH + 8, w - 24, h - KH - 50)
            elif extra == 'bw':
                bw_graph(d, x + 12, y + 34 + KH + 8, w - 24, h - KH - 50)
            elif extra == 'help':
                for i, line in enumerate(['One plugin controls one device track.',
                                          'MIDI CH (STREAM page) = the track\'s channel.',
                                          'A turned knob sends its CC: record it as',
                                          'MPC automation. MIDI Off: nothing is sent.',
                                          'SEND ALL (top right) pushes every value.',
                                          'MUTE on the device also holds back the',
                                          'MPC\'s notes: set the device\'s MIDI CONFIG >',
                                          'PORT CONFIG > MUTE DEST to INT + EXT.']):
                    pw.text(d, (x + 16, y + 52 + i * 26), line, 14, 'medium', TITLE, 'lm')
            elif extra == 'machine':
                pw.text(d, (x + 14, y + 50), 'Machine of the device track:', 13, 'medium', TITLE, 'lm')
                kids.append(pw.entry('machine', 'obMachine', ui.obj(('version', 1), ('handleName', 'Data')),
                                     '%d %d 228 70' % (x + 10, y + 70), [('Data', 'Parameter %d' % P_MACHINE)], 'Yes', None, 'Hide'))
                for i, line in enumerate(['It only renames the knobs:', 'the CCs are the same for', 'every machine.']):
                    pw.text(d, (x + 14, y + 172 + i * 22), line, 13, 'medium', DIM, 'lm')
        lower_strip(d, tab)
        if tab.startswith('SYN'):
            for m in range(4):
                fn = label_strip(out, tab, secs, m)
                comp = 'obSyn%s_%d' % (tab.replace(' ', '').replace('-', ''), m)
                defs.append((comp, ui.component_definition([], [
                    pw.entry('img', 'Image', ui.obj(('version', 2), ('imageType', 'Regular'), ('colour', '0'), ('image', fn)),
                             '0 0 1008 318')], '0', True)))
                kids.append(pw.entry('names %d' % m, comp, ui.obj(('version', 1), ('handleName', 'Data')), '12 54 1008 318',
                                     [('Data', 'Parameter %d' % P_MACHINE)], 'No',
                                     ['IndexedEnabling/%d/4/Parameter %d' % (m, P_MACHINE)], 'Hide'))
        fn = 'panel-ob-%s.png' % tab.replace(' ', '').lower()
        pw.finish(im, W, H).convert('RGB').save(out / fn, optimize=True)
        bg = pw.entry('panel', 'Image', ui.obj(('version', 2), ('imageType', 'Regular'), ('colour', '0'), ('image', fn)),
                      '0 0 1280 628')
        qb = []
        for b in range(0, len(cells), 4):
            blk = [c for c in cells[b:b + 4] if c]
            if not blk:
                qb.append('0 0 0 0')
                continue
            x0 = min(p[0] for p in blk); y0 = min(p[1] for p in blk)
            x1 = max(p[0] for p in blk) + KW; y1 = max(p[1] for p in blk) + KH - 8
            qb.append('%d %d %d %d' % (x0 - 4, y0 - 4, x1 - x0 + 8, y1 - y0 + 8))
        tabs.append(ui.obj(('version', 1), ('tabName', tab), ('fnKeyIndex', first_tab + t), ('fnKeySubIndex', 0),
                           ('componentDefinition', ui.component_definition([], [bg] + kids, 'ff151515')),
                           ('qlinkBoundsData', qb[:4])))
        assert len(params) <= 16, (tab, len(params))
        qmaps.append((params + [-1] * 16)[:16])
    return tabs, defs, qmaps
