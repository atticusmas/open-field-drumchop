"""svg_box.py: the box of SVG shapes, from their points (TE's glyphs are lines and quarter circles). Used by
drumchop_face.py."""
import re


def attrs(tag):
    return dict(re.findall(r'([\w:-]+)="([^"]*)"', tag))


def numbers(s):
    return [float(v) for v in re.findall(r'-?\d*\.?\d+', s)]


def bbox(text, spans):
    """The box of shapes, from their points (a path's end points: TE's glyphs are lines and quarter circles)."""
    xs, ys = [], []
    for a, b in spans:
        tag = text[a:b]
        el, A = re.match(r'<(\w+)', tag).group(1), attrs(tag)
        if el == 'line':
            xs += [float(A['x1']), float(A['x2'])]
            ys += [float(A['y1']), float(A['y2'])]
        elif el == 'circle':
            cx, cy, r = float(A['cx']), float(A['cy']), float(A['r'])
            xs += [cx - r, cx + r]
            ys += [cy - r, cy + r]
        elif el == 'rect':
            x, y = float(A.get('x', 0)), float(A.get('y', 0))
            xs += [x, x + float(A['width'])]
            ys += [y, y + float(A['height'])]
        elif el in ('polyline', 'polygon'):
            n = numbers(A['points'])
            xs += n[0::2]
            ys += n[1::2]
        else:
            x = y = sx = sy = 0.0
            cmd, i = 'M', 0
            toks = re.findall(r'[MLHVCSZmlhvcsz]|-?\d*\.?\d+', A['d'])
            take = {'M': 2, 'L': 2, 'H': 1, 'V': 1, 'C': 6, 'S': 4}
            while i < len(toks):
                if toks[i].isalpha():
                    cmd = toks[i]
                    i += 1
                    if cmd in 'Zz':
                        x, y = sx, sy
                    continue
                k = take[cmd.upper()]
                v = [float(t) for t in toks[i:i + k]]
                i += k
                rel = cmd.islower()
                if cmd.upper() == 'H':
                    x = x + v[0] if rel else v[0]
                elif cmd.upper() == 'V':
                    y = y + v[0] if rel else v[0]
                else:
                    x, y = (x + v[-2], y + v[-1]) if rel else (v[-2], v[-1])
                if cmd in 'Mm':
                    sx, sy = x, y
                    cmd = 'l' if rel else 'L'
                xs.append(x)
                ys.append(y)
    return min(xs), min(ys), max(xs), max(ys)
