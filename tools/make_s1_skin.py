"""Synth-control tabs of MPC USB Bridge 0.3 (S-1 edition), called from make_overwitch_skin.build_bridge.

Original artwork in the spirit of a small analogue-style synth panel: light grey body, dark section
bars, black knobs with an orange pointer. No manufacturer names or logos. Tabs:
  SYNTH    16 knobs in the panel's sections LFO / OSCILLATOR / FILTER / ENVELOPE (Q-Links 1-16),
           plus the pattern and SEND ALL
  FX       effects and performance controllers
  SHIFT    the shifted oscillator / LFO / filter functions
  VOICE    voice mode, chord, portamento, transpose
  PATTERN  the 64 patterns as a 4 x 16 grid, MIDI channels, SEND ALL
Parameter indices follow plugins/MPC USB Bridge/src/s1_map.h (controls start at index 13)."""
import re
from pathlib import Path

import gen_ui as ui
import make_prismwave_skin as pw
from drawn_choices import build_picker

ROOT = Path(__file__).resolve().parents[1]
MAP = ROOT / 'plugins' / 'MPC USB Bridge' / 'src' / 's1_map.h'
W, H = 1280, 628
CC_FIRST, P_MIDI, P_UI, P_PCCH, P_PAT, P_ALL = 13, 8, 9, 10, 11, 12
MIDI_CHOICES = ['Off'] + ['Ch %d' % c for c in range(1, 17)]

BODY = '#c7cad0'      # panel grey
BODY_HI = '#d6d9de'
INK = '#1d2026'       # printed text
SUB = '#5d636e'
BAR = '#24272e'       # section bars
HOT = '#f06a2a'       # orange accent
VAL = 'ff1d2026'

FFR = 101                    # knob film-strip frames
PAT_W = 150                  # right column (pattern, SEND ALL)


def controls():
    """[(index, cc, id, name, label, default)] from s1_map.h (single source of truth)."""
    src = MAP.read_text()
    rows = re.findall(r'\{(\d+),\s*"(cc\d+)",\s*"([^"]+)",\s*"([^"]+)",\s*(\d+)\}', src)
    return [(CC_FIRST + i, int(cc), cid, name, label, int(d)) for i, (cc, cid, name, label, d) in enumerate(rows)]


def by_label():
    return {c[4]: c for c in controls()}


def knob_frame(v, size=72):
    im, d = pw.canvas(size, size)
    import math
    c = size / 2
    r = size / 2 - 6
    for k in range(12):
        a = math.radians(135 + 270 * k / 11)
        pw.line(d, [(c + math.cos(a) * (r + 2), c + math.sin(a) * (r + 2)),
                    (c + math.cos(a) * (r + 5), c + math.sin(a) * (r + 5))], SUB, 1.2)
    rb = r - 4
    d.ellipse(pw.sc((c - rb, c - rb + 2, c + rb, c + rb + 3)), fill=(0, 0, 0, 70))
    d.ellipse(pw.sc((c - rb, c - rb, c + rb, c + rb)), fill='#1b1d22', outline='#3d4148', width=pw.S)
    d.ellipse(pw.sc((c - rb + 6, c - rb + 6, c + rb - 6, c + rb - 6)), fill='#26292f')
    a = math.radians(135 + 270 * v)
    pw.line(d, [(c + math.cos(a) * rb * 0.2, c + math.sin(a) * rb * 0.2),
                (c + math.cos(a) * rb * 0.92, c + math.sin(a) * rb * 0.92)], HOT, 3)
    return pw.finish(im, size, size)


def header(d, page):
    pw.rrect(d, (0, 0, W, 42), '#16181d')
    pw.line(d, [(0, 42), (W, 42)], HOT, 2)
    pw.text(d, (24, 21), 'MPC USB BRIDGE', 19, 'black', '#eef0f3', 'lm', spacing=2.2)
    pw.text(d, (238, 22), 'SYNTH CONTROL · ' + page, 12, 'bold', '#9aa0aa', 'lm', spacing=1.8)
    pw.text(d, (W - 24, 22), 'NOXED 0.3.2', 12, 'bold', '#9aa0aa', 'rm', spacing=1.6)


def body(d):
    pw.rrect(d, (6, 48, W - 6, H - 6), BODY, '#9ea3ab', 1.2, 10)
    pw.rrect(d, (8, 50, W - 8, 60), BODY_HI, None, 0, 8)
    for x, y in ((20, 62), (W - 20, 62), (20, H - 20), (W - 20, H - 20)):   # screws
        d.ellipse(pw.sc((x - 5, y - 5, x + 5, y + 5)), fill='#a4a9b1', outline='#7d828a', width=pw.S)
        pw.line(d, [(x - 3, y - 3), (x + 3, y + 3)], '#6c7179', 1.2)


def section(d, x0, x1, y, title):
    pw.rrect(d, (x0, y, x1, y + 26), BAR, None, 0, 4)
    pw.text(d, ((x0 + x1) / 2, y + 13), title, 13, 'bold', '#f2f3f5', 'mm', spacing=2.4)
    pw.line(d, [(x0 + 8, y + 26), (x1 - 8, y + 26)], HOT, 2)


class Page:
    def __init__(self, name):
        self.name = name
        self.im, self.d = pw.canvas(W, H, pw.hex_rgb(BODY))
        header(self.d, name)
        body(self.d)
        self.kids = []
        self.popups = []
        self.qbounds = []
        self.params = []   # Q-Link order
        self.defs = []     # component definitions this page adds


def knob(pg, c, x, y):
    idx, _, _, _, label, _ = c
    pg.params.append(idx)
    pw.text(pg.d, (x + 60, y + 12), label, 13, 'bold', INK, 'mm', spacing=0.6)
    pg.kids.append(pw.entry('p%d' % idx, 's1Knob', ui.obj(('version', 1), ('handleName', 'Data')),
                            '%d %d 120 112' % (x, y + 26), [('Data', 'Parameter %d' % idx)], 'Yes', None, 'Hide'))


def synth_page(out, L):
    """Two rows of knobs in the panel's sections: LFO + OSCILLATOR on top, FILTER + ENVELOPE below
    (Q-Link blocks: RATE..RANGE, SQUARE..NOISE, FILTER, ENVELOPE)."""
    pg = Page('SYNTH')
    cs = controls()
    rows = [[('LFO', cs[0:2]), ('OSCILLATOR', cs[2:8])], [('FILTER', cs[8:12]), ('ENVELOPE', cs[12:16])]]
    x = 30
    for r, row in enumerate(rows):
        x, y = 30, 72 + r * 256
        for title, items in row:
            x0 = x
            for c in items:
                knob(pg, c, x, y + 40)
                x += 120
            section(pg.d, x0 + 4, x - 4, y, title)
            x += 16
        right = x
    for b, (bx, bw) in enumerate(((30, 496), (526, 480), (30, 480), (526, 480))):
        pg.qbounds.append('%d %d %d 168' % (bx - 2, 72 + (b // 2) * 256 + 34, bw + 2))
    x, gap = right, 16
    # Right column: effects summary is on FX; here the pattern and SEND ALL.
    rx = W - 30 - PAT_W
    assert rx >= x, (rx, x)
    section(pg.d, rx, W - 30, 72, 'PATTERN')
    pg.kids.append(pw.entry('pattern', 's1Pattern', ui.obj(('version', 1), ('handleName', 'Data')),
                            '%d 120 %d 96' % (rx, W - 30 - rx), [('Data', 'Parameter %d' % P_PAT)], 'Yes', None, 'Hide'))
    for i, t in enumerate(['AUTOMATION: 1% =', '1-01, 17% = 2-01,', '64% = 4-16. GRID', 'ON PATTERN TAB']):
        pw.text(pg.d, (rx + 4, 236 + i * 17), t, 10, 'bold', SUB, 'lm', spacing=0.4)
    send_all(pg, out, rx, 316, PAT_W)
    for i, t in enumerate(['THE SYNTH\'S KNOBS', 'MOVE THESE', 'KNOBS. SEND ALL', 'PUSHES THESE', 'VALUES TO IT.']):
        pw.text(pg.d, (rx + 4, 404 + i * 17), t, 10, 'bold', SUB, 'lm', spacing=0.4)
    return pg


def send_all(pg, out, x, y, w):
    """SEND ALL: a toggle Button (buttonId 1) inside a component with a Focus child, so it responds."""
    for lit in (True, False):
        im, d = pw.canvas(w, 64, (0, 0, 0, 0))
        pw.rrect(d, (1, 1, w - 1, 63), HOT if lit else '#24272e', '#101114', 1.2, 8)
        pw.text(d, (w / 2, 32), 'SEND ALL', 17, 'black', '#ffffff' if lit else '#e9ebee', 'mm', spacing=2)
        pw.finish(im, w, 64).save(out / ('sendall-%d-%s.png' % (w, 'on' if lit else 'off')))
    name = 's1SendAll%d' % w
    pg.defs.append((name, ui.component_definition([ui.action('Mouse Down', 'Q-Link', 'Data', '')], [
        pw.focus(w, 64),
        pw.entry('button', 'Button', ui.button_data('sendall-%d-on.png' % w, 'sendall-%d-off.png' % w, 1, 2), '0 0 %d 64' % w)], '0')))
    pg.kids.append(pw.entry('send all', name, ui.obj(('version', 1), ('handleName', 'Data')), '%d %d %d 64' % (x, y, w),
                            [('Data', 'Parameter %d' % P_ALL)], 'Yes', None, 'Hide'))


def knob_page(name, blocks):
    """blocks: [(title, [label, ...4])] laid out two blocks per row, four knobs each."""
    pg = Page(name)
    L = by_label()
    for b, (title, labels) in enumerate(blocks):
        row, col = b // 2, b % 2
        x0 = 36 + col * 616
        y0 = 72 + row * 270
        section(pg.d, x0, x0 + 584, y0, title)
        for k, lab in enumerate(labels):
            if lab:
                knob(pg, L[lab], x0 + 8 + k * 144, y0 + 48)
            else:
                pg.params.append(-1)
        pg.qbounds.append('%d %d 584 180' % (x0, y0 + 40))
    return pg


def pattern_page(out, open_count):
    pg = Page('PATTERN')
    section(pg.d, 30, W - 30, 72, 'PATTERN  ·  BANK 1-4  ×  NUMBER 01-16')
    bw, bh, gx, gy, x0, y0 = 66, 64, 6, 10, 112, 116
    for lit in (True, False):
        for n in range(16):
            im, d = pw.canvas(bw, bh, (0, 0, 0, 0))
            pw.rrect(d, (1, 1, bw - 1, bh - 1), HOT if lit else '#2a2d33', '#111216', 1.2, 6)
            pw.text(d, (bw / 2, bh / 2), '%02d' % (n + 1), 20, 'black', '#ffffff' if lit else '#cfd2d7', 'mm')
            pw.finish(im, bw, bh).save(out / ('pat-%d-%s.png' % (n, 'on' if lit else 'off')))
    kids = [pw.focus(16 * (bw + gx), 4 * (bh + gy))]
    for p in range(64):
        bank, n = p // 16, p % 16
        kids.append(pw.entry('pat %d' % p, 'Button', ui.button_data('pat-%d-on.png' % n, 'pat-%d-off.png' % n, p + 1, 101),   # param 0..100, pattern = value - 1
                             '%d %d %d %d' % (n * (bw + gx), bank * (bh + gy), bw, bh)))
    grid_def = ui.component_definition([ui.action('Mouse Down', 'Q-Link', 'Data', '')], kids, '0')
    for bank in range(4):
        pw.text(pg.d, (70, y0 + bank * (bh + gy) + bh / 2), 'BANK %d' % (bank + 1), 13, 'black', INK, 'mm', spacing=1)
    pg.kids.append(pw.entry('grid', 's1Grid', ui.obj(('version', 1), ('handleName', 'Data')),
                            '%d %d %d %d' % (x0, y0, 16 * (bw + gx), 4 * (bh + gy)), [('Data', 'Parameter %d' % P_PAT)],
                            'Yes', None, 'Hide'))
    pg.qbounds.append('%d %d %d %d' % (x0 - 6, y0 - 6, 16 * (bw + gx) + 6, 4 * (bh + gy) + 6))
    ys = y0 + 4 * (bh + gy) + 18
    section(pg.d, 30, W - 30, ys, 'MIDI')
    defs = [('s1Grid', grid_def)]
    for x, target, title, text in ((40, P_MIDI, 'SYNTH CHANNEL', 'CCs, notes (synth: 3)'),
                                   (380, P_PCCH, 'PATTERN CHANNEL', 'program change (16)')):
        pw.text(pg.d, (x, ys + 46), title, 12, 'bold', INK, 'lm', spacing=1.2)
        pw.text(pg.d, (x + 196, ys + 84), text, 12, 'semibold', SUB, 'lm')
        f, fd, pn, pd, pe = build_picker(pw, out, target, title.lower(), MIDI_CHOICES, P_UI, 176, 48, 'field-small.png',
                                         (16, 48), open_count=open_count)
        pg.kids.append(pw.entry('p%d' % target, f, ui.obj(('version', 1), ('handleName', 'Data')),
                                '%d %d 176 48' % (x, ys + 60),
                                [('Data', 'Parameter %d' % target), ('Open', 'Parameter %d' % P_UI)], 'Yes', None, 'Hide'))
        defs += [(f, fd), (pn, pd)]
        pg.popups.append(pe)
    send_all(pg, out, 960, ys + 52, 280)
    return pg, defs


def definitions(out):
    pw.strip(knob_frame, FFR, 72, 72, out / 's1-knob.png')
    pw.field_img(176, 48).save(out / 'field-small.png')
    return [
        ('s1Knob', ui.component_definition(ui.control_actions('knob overlay'), [
            pw.focus(120, 112),
            pw.entry('knob', 'Knob', ui.knob_filmstrip_data('s1-knob.png', FFR), '24 0 72 72'),
            pw.entry('value', 'Label', ui.label_data('Value', VAL, 18.0, 'horizontallyCentred verticallyCentred'), '0 78 120 30')], '0')),
        ('s1Pattern', ui.component_definition(ui.control_actions('knob overlay'), [
            pw.entry('box', 'Image', ui.obj(('version', 2), ('imageType', 'Regular'), ('colour', '0'), ('image', 's1-display.png')),
                     '0 0 %d 96' % PAT_W),
            pw.focus(PAT_W, 96),
            pw.entry('value', 'Label', ui.label_data('Value', 'ffff8a4c', 44.0, 'horizontallyCentred verticallyCentred'), '0 0 %d 96' % PAT_W)], '0')),
    ]


def display_img(out, w):
    im, d = pw.canvas(w, 96, (0, 0, 0, 0))
    pw.rrect(d, (1, 1, w - 1, 95), '#121317', '#4a4f57', 1.5, 8)
    for i in range(1, 6):
        pw.line(d, [(10, i * 16), (w - 10, i * 16)], '#1b1d22', 1)
    pw.finish(im, w, 96).save(out / 's1-display.png')


def build_tabs(out, open_count):
    """Returns (tabs, local definitions, Q-Link maps without the Tab number)."""
    L = by_label()
    synth = synth_page(out, L)
    fx = knob_page('FX', [('EFFECTS', ['REVERB', 'REV TIME', 'DELAY', 'DLY TIME']),
                          ('CHORUS / PERFORMANCE', ['CHORUS', 'MOD', 'PAN', 'EXPR'])])
    shift = knob_page('SHIFT', [('OSCILLATOR', ['PW', 'PWM SRC', 'SUB OCT', 'NOISE MD']),
                                ('OSC TUNE / DRAW', ['FINE', 'OSC BEND', 'DRAW MUL', 'DRAW SW']),
                                ('CHOP / LFO', ['CHOP OVT', 'CHOP CMB', 'LFO DPTH', 'LFO MODE']),
                                ('LFO / FILTER', ['KEY TRG', 'LFO SYNC', 'KYBD', 'FLT BEND'])])
    voice = knob_page('VOICE', [('VOICE', ['AMP MODE', 'ENV TRG', 'POLY', 'TRANSP']),
                                ('PORTAMENTO', ['PORTA T', 'PORTA MD', 'PORTA ON', 'DAMPER']),
                                ('CHORD VOICES', ['CHORD 2', 'CHORD 3', 'CHORD 4', None]),
                                ('VOICE KEY SHIFT', ['V2 SHIFT', 'V3 SHIFT', 'V4 SHIFT', None])])
    pat, pat_defs = pattern_page(out, open_count)
    display_img(out, PAT_W)
    defs = definitions(out) + pat_defs
    tabs, qmaps = [], []
    for pg in (synth, fx, shift, voice, pat):
        defs += [d for d in pg.defs if d[0] not in dict(defs)]
        bg = pw.entry('panel', 'Image', ui.obj(('version', 2), ('imageType', 'Regular'), ('colour', '0'),
                                                ('image', 'panel-%s.png' % pg.name.lower())), '0 0 1280 628')
        pw.finish(pg.im, W, H).convert('RGB').save(out / ('panel-%s.png' % pg.name.lower()), optimize=True)
        tabs.append(ui.obj(('version', 1), ('tabName', pg.name), ('fnKeyIndex', len(tabs)), ('fnKeySubIndex', 0),
                           ('componentDefinition', ui.component_definition([], [bg] + pg.kids + pg.popups, 'ff' + BODY[1:])),
                           ('qlinkBoundsData', pg.qbounds)))
        qmaps.append(_params_of(pg))
    return tabs, defs, qmaps


def _params_of(pg):
    """Parameters of a page in Q-Link order (-1 = none)."""
    out = [P_PAT, P_MIDI, P_PCCH] if pg.name == 'PATTERN' else list(pg.params)
    return (out + [-1] * 16)[:16]
