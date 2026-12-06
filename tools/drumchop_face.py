#!/usr/bin/env python3
"""drumchop's page (drumchop.svg.make and dc_face.h): put together on the unit from the unit's own drum sampler picture.

  OPEN_FIELD=<checkout> python3 -I tools/drumchop_face.py make DISPLAY           writes drumchop/drumchop.svg.make and dc_face.h
  OPEN_FIELD=<checkout> python3 -I tools/drumchop_face.py made OUT.svg DISPLAY   the picture the unit makes (never into a repository)

`DISPLAY` is a copy of your unit's own content/display (or the folder UNIT_DISPLAY names), kept outside this repository. The page is a set of instructions of the second kind (open-field's docs/base.md, "The second kind"): the pack
carries numbers and a few bytes of ours, and the unit puts the picture together from its own drum2.svg (the drum
sampler's page) each time the page is made. Nothing of drum2.svg is written anywhere but the picture of `made`, which
belongs outside any repository. The unit's ids are left out: every part the code finds has an id of ours.

What the picture holds (each a group of ours around the unit's own part, unmoved: the drum sampler's own places):
  pl pr        the two panels (left/top and right/bottom channel)
  s0..s3       the grey shade outside the key: a rect of ours a span (left panel before and after, right panel the same)
  cl cr cm ca cb   the channel letters: L, R, the mono ring, A, B
  tn           the key's note name (the unit's own text place, its size and place)
  hk           the header's plain row: pi (the note icon), tp (the pitch's text place), ov (the overview's middle line)
  hs           the header's shift row: df/dr (forward/reverse), pn (the pan dial, its needle pm) and ab (the A/B dial,
               its needle an), fa (the word ATTACK), tf (its value's text place), tg (the gain's text place)
  pmg          the play mode's icons: p0..p3 (gate, one shot, group, loop) and q0..q3 the same played backwards
  pc           the panels' corners
  ri ru        the in and out rulers (moved by the code)
  hc           the chop header: c1 (blue), c2 (ochre), c3 (grey) text places of ours, k4 (orange, right-aligned)
  ms           a message's text place of ours (left)
  ic           drumchop's mark: a glyph of the unit's own font (op_font_34.svg; ICON, M: TE's level bars) in TE's grey,
               made smaller in a group of ours, left of the strip (the code shows it in the KEY view only)
The waveforms, the overview's wave, the seams between slices and the lazy chop's play head are painted by the code
from the sample (data, not a picture): the painting leaves the rulers' columns, the channel letters' boxes and the
panels' round corners alone, so the unit's own rulers, letters and corners show through.
"""
import os, re, sys, zlib
from pathlib import Path

PACKS = Path(__file__).resolve().parent.parent             # this repository
HERE = PACKS / 'drumchop'
OPEN_FIELD = os.environ.get('OPEN_FIELD')                  # a checkout of open-field: its tools/picture_make.py is read
if not OPEN_FIELD:
    sys.exit('drumchop_face: name a checkout of open-field in OPEN_FIELD (its tools/ are read)')
sys.path.insert(0, str(Path(OPEN_FIELD) / 'tools'))
sys.path.insert(0, str(Path(__file__).resolve().parent))  # tefont.py and svg_box.py, beside this file

OUT_MAKE = Path(os.environ.get('DC_FACE_OUT') or (HERE / 'drumchop.svg.make'))
OUT_H = Path(os.environ.get('DC_FACE_H_OUT') or (HERE / 'dc_face.h'))
DISPLAY_USED = [None]
STOCK = [('drum2.svg', 19581, 'cb30eefc'),                # OS 1.7.3's own drum sampler page: name, bytes, CRC-32
         ('op_font_34.svg', 31151, '060b80b6')]            # and its font, for the icon that marks drumchop's page
D, F = 0, 1

# drumchop's mark in the header, left of the strip: one of TE's own icons from its font, recoloured and made smaller.
# The place: right of the widest plain pitch ('-24' ends at x 122) and left of the shift header's dials (x 153); the
# fine pitch ('+12.00', to x 149) reaches it, so the code hides the icon while the fine pitch shows, and in the CHOP
# view, whose header is drumchop's own. Candidates: D, TE's drum icon (the
# drum key's legend); M, TE's level bars (the mixer's); T, TE's tape reels (the tape's). DC_ICON picks one for a mockup.
ICONS = {                                                   # glyph id: (left x, top y, scale) on the page
    'D': (131.0, 10.5, 0.75),
    'M': (132.0, 10.5, 0.75),
    'T': (130.0, 13.8, 0.42),
}
ICON = os.environ.get('DC_ICON') or 'M'       # the pick: crisp, not round like the dials
ICON_COLOUR = os.environ.get('DC_ICON_COLOUR') or '#A2A4A6'   # TE's grey, the note name's colour

BLUE, OCHRE, GREY, ORANGE = '#3C6087', '#8A653C', '#A2A4A6', '#E52817'   # the knobs' colours in drum2.svg's own parts
MARKERS = (296, 0, 471, 31)                                # markers' notice box over the top right (another pack)

TAG = re.compile(r'<(/?)([A-Za-z_][\w:.-]*)((?:\s+[^\s=>/]+\s*=\s*"[^"]*")*)\s*(/?)>', re.S)


class Node:
    def __init__(self, tag, attrs, start, open_end, parent):
        self.tag, self.attrs, self.start, self.open_end, self.parent = tag, attrs, start, open_end, parent
        self.end, self.children = None, []

    @property
    def id(self):
        return self.attrs.get('id')


class Pic:
    def __init__(self, text):
        self.text = text
        self.root, stack = None, []
        for m in TAG.finditer(text):
            close, tag, attrs, selfclose = m.group(1), m.group(2), m.group(3), m.group(4)
            if close:
                n = stack.pop()
                n.end = m.end()
                continue
            n = Node(tag, dict(re.findall(r'([\w:.-]+)\s*=\s*"([^"]*)"', attrs)), m.start(), m.end(), stack[-1] if stack else None)
            if stack:
                stack[-1].children.append(n)
            else:
                self.root = n
            if selfclose:
                n.end = m.end()
            else:
                stack.append(n)

    def walk(self, n=None):
        n = n or self.root
        yield n
        for c in n.children:
            yield from self.walk(c)

    def find(self, gid):
        """The element whose id is gid, or gid with the drawing tool's suffix (_1_, _000..._)."""
        pat = re.compile(r'%s(?:_\d+_|_0{4,}\d+_)?$' % re.escape(gid))
        for n in self.walk():
            if n.id and pat.match(n.id):
                return n
        raise KeyError('no element %s' % gid)


def find_display(arg=None):
    for c in ([arg] if arg else []) + ([os.environ['UNIT_DISPLAY']] if os.environ.get('UNIT_DISPLAY') else []):
        if c and Path(c, STOCK[0][0]).is_file():
            return Path(c)
    return None


def read_stock(display):
    out = []
    for name, size, crc in STOCK:
        data = Path(display, name).read_bytes()
        got = '%08x' % (zlib.crc32(data) & 0xffffffff)
        if len(data) != size or got != crc:
            sys.exit('%s is not OS 1.7.3\'s own (%d bytes, CRC-32 %s; the page is made for %d, %s)' % (name, len(data), got, size, crc))
        out.append(data.decode('latin-1'))
    return out


DROP = ('id', 'display')                                   # the unit's ids, and the display the code takes over
GEOMETRY = re.compile(r'(?<![\w-])(x|y|x1|y1|x2|y2|cx|cy|r|rx|ry|width|height|d|points|transform)="')


class Page:
    """A set of instructions in the making: ('a', text), ('c', s, offset, length); next stretches of one picture with
    only white space between joined."""

    def __init__(self, stock):
        self.stock = stock
        self.pieces = []
        self.texts = []                                      # (gid, x, y, h, colour, align, words)

    def a(self, text):
        if not text:
            return
        if self.pieces and self.pieces[-1][0] == 'a':
            self.pieces[-1] = ('a', self.pieces[-1][1] + text)
        else:
            self.pieces.append(('a', text))

    def stretch(self, s, first, end):
        if end <= first:
            return
        last = self.pieces[-1] if self.pieces else None
        if last and last[0] == 'c' and last[1] == s and last[2] + last[3] <= first and not self.stock[s][last[2] + last[3]:first].strip():
            self.pieces[-1] = ('c', s, last[2], end - last[2])
            return
        self.pieces.append(('c', s, first, end - first))

    def tag(self, s, a, b):
        """One tag of picture s (a shape, or a group's opening tag) with its id and display left out."""
        tag = self.stock[s][a:b]
        cuts = []
        for name in DROP:
            m = re.search(r'\s%s="[^"]*"' % name, tag)
            if m:
                cuts.append((a + m.start(), a + m.end()))
        here = a
        for first, end in sorted(cuts) + [(b, b)]:
            self.stretch(s, here, first)
            here = end

    def part(self, s, node):
        """An element of picture s with all inside it, the unit's ids and displays left out."""
        text = self.stock[s]
        if not re.search(r'\s(?:%s)="' % '|'.join(DROP), text[node.start:node.end]):
            self.stretch(s, node.start, node.end)
            return
        if not node.children:
            self.tag(s, node.start, node.end)
            return
        self.tag(s, node.start, node.open_end)
        for c in node.children:
            self.part(s, c)
        close = text.rindex('</', node.start, node.end)
        self.stretch(s, close, node.end)

    def inner(self, s, node):
        for c in node.children:
            self.part(s, c)

    def group(self, gid):
        self.a('<g id="%s">' % gid)

    def end(self):
        self.a('</g>')

    def own(self, gid, s, node):
        """The unit's part in a group of ours."""
        self.group(gid)
        self.part(s, node)
        self.end()

    def own_as(self, gid, s, node):
        """The unit's element under an id of ours in place of its own (a text place keeps the unit's own structure: the
        group that holds the stroked glyphs is the part the firmware's label maker takes)."""
        text = self.stock[s]
        tag = text[node.start:node.open_end]
        m = re.search(r'\sid="[^"]*"', tag)
        if not m:
            raise ValueError('no id on %s' % node.tag)
        self.tag(s, node.start, node.start + m.start())
        self.a(' id="%s"' % gid)
        self.tag(s, node.start + m.end(), node.open_end)
        for c in node.children:
            self.part(s, c)
        if node.children:
            self.stretch(s, text.rindex('</', node.start, node.end), node.end)

    def shape(self, s, a, b, values):
        """One shape's tag of picture s with its id left out and some attributes' values ours ({name: value})."""
        tag = self.stock[s][a:b]
        cuts = []
        m = re.search(r'\sid="[^"]*"', tag)
        if m:
            cuts.append((a + m.start(), a + m.end(), ''))
        for name, value in values.items():
            m = re.search(r'(?<![\w-])%s="([^"]*)"' % name, tag)
            if m:
                cuts.append((a + m.start(1), a + m.end(1), value))
        here = a
        for first, end, put in sorted(cuts) + [(b, b, '')]:
            self.stretch(s, here, first)
            self.a(put)
            here = end

    def glyph(self, gid, pic, node, x, y, scale, colour):
        """A glyph of TE's font in a group of ours: its shapes (the font's yellow guide frames left out), every colour
        ours, its strokes as wide on the screen as TE draws them, the glyph's box's top-left at (x, y), `scale` its size."""
        text = self.stock[F]
        leaves = [n for n in pic.walk(node) if not n.children and n.tag in ('path', 'line', 'circle', 'polyline', 'polygon', 'rect', 'ellipse')]
        leaves = [n for n in leaves if 'FFFF00' not in text[n.start:n.end]]
        from svg_box import bbox                             # TE's glyphs: lines, circles and quarter circles
        x0, y0, _, _ = bbox(text, [(n.start, n.end) for n in leaves])
        self.a('<g id="%s" transform="matrix(%s,0,0,%s,%s,%s)">' % (gid, fmt3(scale), fmt3(scale), fmt3(x - scale * x0), fmt3(y - scale * y0)))
        for n in leaves:
            values = {}
            A = dict(re.findall(r'([\w:.-]+)\s*=\s*"([^"]*)"', text[n.start:n.end]))
            for name in ('fill', 'stroke'):
                if A.get(name, 'none') != 'none':
                    values[name] = colour
            if 'stroke-width' in A:
                values['stroke-width'] = fmt3(float(A['stroke-width']) / scale)
            self.shape(F, n.start, n.end, values)
        self.a('</g>')

    def holder(self, gid, x, y, colour, h=15, align='left', words=()):
        """A text's place of ours: a group holding one upright stroke, its top-left at (x, y), `h` px tall (the
        letters' size: the firmware's label maker takes the placeholder's height), in the letters' colour."""
        self.a('<g id="%s"><path fill="none" stroke="%s" stroke-width="1.3" d="M%s,%sV%s"/></g>'
               % (gid, colour, fmt(x), fmt(y + h), fmt(y)))
        self.texts.append((gid, x, y, h, colour, align, tuple(words)))

    def instructions(self):
        made, lines = 0, []
        for p in self.pieces:
            if p[0] == 'a':
                b = p[1].encode()
                made += len(b)
                lines.append(b'a %d\n' % len(b) + b + b'\n')
            else:
                made += p[3]
                lines.append(b'c %d %d %d\n' % p[1:])
        head = b'op1f picture 2\nsize %d\n' % made + b''.join(b'from %s %d %s\n' % (n.encode(), size, crc.encode()) for n, size, crc in STOCK)
        return head + b''.join(lines)


def fmt(v):
    s = ('%.1f' % v).rstrip('0').rstrip('.')
    return '0' if s == '-0' else s


def fmt3(v):
    s = ('%.3f' % v).rstrip('0').rstrip('.')
    return '0' if s in ('-0', '') else s


# The chop header's places (ours): the words each can hold at their widest, for the layout check.
MODES = ('transient', 'even', 'beat', 'lazy', 'point 23', 'point 18')   # version 16: with shift, the point picked
AMOUNTS = ('sens 99', '24 parts', '1/32', '1/16', '1/8', '1/4', '1/2', '1 bar', '2 bars', 'taps 23', 'tap a key',
           '19.99 s', '20.00 s', '18.88 s')                                    # the trim's start
MAPS = ('order', 'sort', 'shuffle', '20.00 s', '18.88 s')                  # and its end
FOURTH = ('keep',)
MESSAGES = ('analysing', 'no sample', 'too short', 'nothing lifted', 'drop refused', 'dropping', 'undone', 'copied',
            'pasted', 'nothing copied', 'busy, again', 'disk mode', 'kept', 'snapped', 'first 20 s', 'first 12 s',
            'cut too long', 'not drum chop', 'drop failed', 'not now, again', 'pitch to all keys', 'snapped all keys',
            'direction to all keys', 'pan to all keys', 'attack to all keys', 'release to all keys', 'att+rel to all keys',
            'play mode to all keys', 'gain to all keys')
C1, C2, C3, K4, MS = (7, 10), (150, 10), (300, 10), (474, 10), (7, 10)


def build(stock):
    pic = Pic(stock[D])
    p = Page(stock)
    root = pic.root
    p.tag(D, 0, root.open_end)                              # the prologue and the root's tag, its id left out
    p.own('pl', D, pic.find('leftpanel'))
    p.own('pr', D, pic.find('rightpanel'))
    # the shade outside the key: four rects of ours in the palette's grey, one pixel wide, moved and widened by the code
    # (over the panels, under the channel letters, the rulers and the corners, as the drum sampler draws its own)
    for gid, top in (('s0', 40), ('s1', 40), ('s2', 130), ('s3', 130)):
        p.a('<g id="%s"><rect x="0" y="%d" fill="%s" width="1" height="85"/></g>' % (gid, top, GREY))
    ch = pic.find('channel_x5F_icons')
    for gid, tid in (('cl', 'ch_x5F_l'), ('cr', 'ch_x5F_r'), ('cm', 'ch_x5F_mono'), ('cb', 'ch_x5F_b'), ('ca', 'ch_x5F_a')):
        p.own(gid, D, [c for c in ch.children if c.id == tid][0])
    p.group('tnw')                                         # a text part becomes a label: shown and hidden by its group
    p.own_as('tn', D, pic.find('rootnote'))
    p.end()
    # the plain header: the note icon, the pitch's place, the overview's middle line
    p.group('hk')
    p.own('pi', D, pic.find('pitch_x5F_icon'))
    p.own_as('tp', D, pic.find('pitchval'))
    ov = pic.find('overview')
    p.group('ov')
    p.part(D, [c for c in ov.children if c.tag == 'line'][0])
    p.end()
    p.end()
    # the shift header: direction, pan or A/B, ATTACK and its value, the gain
    p.group('hs')
    rev = pic.find('reverse')
    p.own('dr', D, [c for c in rev.children if (c.id or '').startswith('play_x5F_rev')][0])
    p.own('df', D, [c for c in rev.children if (c.id or '').startswith('play_x5F_fwd')][0])
    pan = pic.find('pan')
    p.group('pn')
    for c in pan.children:
        if c.id == 'panmeter':
            p.own('pm', D, c)
        else:
            p.part(D, c)
    p.end()
    ab = pic.find('ab')
    p.group('ab')
    for c in ab.children:
        if c.id == 'abmeter':
            p.own('an', D, c)
        else:
            p.part(D, c)
    p.end()
    p.own('fa', D, pic.find('fade'))
    p.own_as('tf', D, pic.find('fade_x5F_val'))
    p.own_as('tg', D, pic.find('gain'))
    p.end()
    # the play modes, forward and backward
    pm = pic.find('pm')
    pr = pic.find('pm_x5F_rev')
    p.group('pmg')
    for i, tid in enumerate(('gate', 'oneshot', 'group', 'loop')):
        p.own('p%d' % i, D, [c for c in pm.children if c.id == tid][0])
    for i, tid in enumerate(('gate_x5F_rev', 'oneshot_x5F_rev', 'group_x5F_rev', 'loop_x5F_rev')):
        p.own('q%d' % i, D, [c for c in pr.children if c.id == tid][0])
    p.end()
    # the corners: the panels' between them apart (version 11: a mono sound's page is one panel, as TE's)
    pc = pic.find('panelcorners')
    p.group('pc')
    for c in pc.children:
        if c.id == 'middlepanelcorners':
            p.own('pcm', D, c)
        else:
            p.part(D, c)
    p.end()
    rulers = pic.find('rulers')
    p.own('ri', D, [c for c in rulers.children if c.id == 'loopin'][0])
    p.own('ru', D, [c for c in rulers.children if c.id == 'loopout'][0])
    # ours: the chop header and a message's place
    p.group('hc')
    p.holder('c1', C1[0], C1[1], BLUE, words=MODES)
    p.holder('c2', C2[0], C2[1], OCHRE, words=AMOUNTS)
    p.holder('c3', C3[0], C3[1], GREY, words=MAPS)
    p.holder('k4', K4[0], K4[1], ORANGE, align='right', words=FOURTH)
    p.end()
    p.group('msw')
    p.holder('ms', MS[0], MS[1], GREY, words=MESSAGES)
    p.end()
    # drumchop's mark: TE's icon, from its font
    font = Pic(stock[F])
    x, y, scale = ICONS[ICON]
    p.glyph('ic', font, font.find(ICON), x, y, scale, ICON_COLOUR)
    p.icon_box = (x, x + scale * GLYPH_W[ICON])
    p.stretch(D, stock[D].rindex('</svg'), len(stock[D]))
    return p


GLYPH_W = {'D': 20.0, 'M': 17.698, 'T': 45.685}           # the glyphs' widths in the font's units (their boxes)


def check(p):
    """Every word of ours at its widest: on the screen, wholly under markers' box or wholly clear of it, and clear of
    the other places shown with it."""
    os.environ.setdefault('TEFONT_DIR', str(DISPLAY_USED[0]))   # the font is read from the same copy of the pictures
    import tefont
    f = tefont.font()
    bad, boxes = [], {}
    for gid, x, y, h, colour, align, words in p.texts:
        w = max(f.width(t) for t in words) * h / 15.0
        x0 = x - w if align == 'right' else x
        x1 = x0 + w
        boxes[gid] = (x0, x1)
        if x0 < 2 or x1 > 478:
            bad.append('%s leaves the screen: %.1f..%.1f' % (gid, x0, x1))
        if y < MARKERS[3] and x0 < MARKERS[0] < x1:
            bad.append('%s straddles markers\' box at x %d: %.1f..%.1f' % (gid, MARKERS[0], x0, x1))
    row = ['c1', 'c2', 'c3', 'k4']
    for a, b in zip(row, row[1:]):
        if boxes[a][1] + 8 > boxes[b][0]:
            bad.append('%s (to %.1f) runs into %s (from %.1f)' % (a, boxes[a][1], b, boxes[b][0]))
    # the icon: clear of the widest plain pitch ('-24', from x 81.6), the shift header's direction (to 107.7) and dials
    # (from 153.2); the CHOP view's header hides it
    ix0, ix1 = p.icon_box
    pitch_end = 81.6 + f.width('-24')
    if ix0 < pitch_end + 4 or ix1 > 153.2 - 4:
        bad.append('the icon (%.1f..%.1f) is not clear of the pitch (to %.1f) and the dials (from 153.2)' % (ix0, ix1, pitch_end))

    if boxes['k4'][0] < 437 - 30:
        bad.append('k4 reaches the play mode icon\'s place')
    return bad


def made_picture(data, display):
    import picture_make
    import xml.etree.ElementTree as ET
    made = picture_make.make(data, picture_make.stock_reader(str(display)), most=8)
    ET.fromstring(made)                                      # it parses (a picture that does not hangs the unit)
    return made


def header(p):
    lines = ['// Made by scripts/drumchop_face.py from the page\'s layout: the text places of ours. Do not edit.',
             '#pragma once']
    for gid, x, y, h, colour, align, words in p.texts:
        lines.append('// %s at (%s, %s), %d px, %s' % (gid, fmt(x), fmt(y), h, align))
    lines.append('enum { DC_FACE_C1_X = %d, DC_FACE_C2_X = %d, DC_FACE_C3_X = %d, DC_FACE_K4_X = %d };' % (C1[0], C2[0], C3[0], K4[0]))
    return '\n'.join(lines) + '\n'


def make(display_arg=None):
    display = find_display(display_arg)
    if display is None:
        print('drumchop_face: no copy of the unit\'s pictures (DISPLAY, or UNIT_DISPLAY): drumchop.svg.make kept as it is')
        return
    DISPLAY_USED[0] = display
    p = build(read_stock(display))
    bad = check(p)
    if bad:
        for b in bad:
            print('drumchop_face: layout:', b)
        sys.exit('drumchop_face: the layout check fails: nothing written')
    data = p.instructions()
    made = made_picture(data, display)
    OUT_MAKE.write_bytes(data)
    OUT_H.write_text(header(p))
    ours = sum(len(x[1].encode()) for x in p.pieces if x[0] == 'a')
    print('drumchop.svg.make: %d bytes of instructions (%d stretches), %d of them ours; makes %d bytes' % (
        len(data), sum(1 for x in p.pieces if x[0] != 'a'), ours, len(made)))


if __name__ == '__main__':
    if sys.argv[1:2] == ['make']:
        make(sys.argv[2] if len(sys.argv) > 2 else None)
    elif sys.argv[1:2] == ['made'] and len(sys.argv) > 2:
        d = find_display(sys.argv[3] if len(sys.argv) > 3 else None)
        out = Path(sys.argv[2]).resolve()
        if PACKS in out.parents:
            sys.exit('the made picture holds the unit\'s own drawings: write it outside this folder')
        out.write_bytes(made_picture(build(read_stock(d)).instructions(), d))
        print(out)
    else:
        sys.exit(__doc__)
