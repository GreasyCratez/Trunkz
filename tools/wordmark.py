"""wordmark.py - "Trunkz" in our own heavy slab letters, built from blocks, rings and wedges. No font file.
MIT, (c) 2026 GreasyCratez."""
from PIL import Image, ImageDraw, ImageFilter

S = 8                      # pixels per design unit while drawing
STEM = 21.0


def _letters():
    """Each letter: (width, [ops]); ops = ("r", x0, y0, x1, y1) | ("p", [points]) | ("ring", cx, cy, ro, ri, start, end).
    Baseline 100, x-height 38, capitals 6."""
    w = STEM
    T = (78, [("r", 0, 8, 78, 29), ("r", 0, 8, 11, 45), ("r", 67, 8, 78, 45), ("r", 28, 8, 28 + w + 2, 100), ("r", 16, 89, 63, 100)])
    r = (52, [("r", 6, 38, 6 + w, 100), ("r", 0, 38, 10, 49), ("r", 0, 89, 38, 100), ("ring", 38, 64, 26, 9, 200, 325),
              ("r", 39, 42, 54, 60)])
    u = (74, [("r", 4, 38, 4 + w, 74), ("r", 0, 38, 10, 49), ("ring", 34.5, 72, 30.5, 9.5, 0, 180), ("r", 44, 38, 44 + w, 100),
              ("r", 40, 38, 48, 49), ("r", 60, 89, 74, 100)])
    n = (70, [("r", 6, 38, 6 + w, 100), ("r", 0, 38, 10, 49), ("r", 0, 89, 33, 100), ("ring", 40.5, 66, 27.5, 7, 205, 360),
              ("r", 47, 65, 47 + w, 100), ("r", 41, 89, 74, 100)])
    k = (70, [("r", 6, 4, 6 + w, 100), ("r", 0, 4, 10, 15), ("r", 0, 89, 33, 100),
              ("p", [(24, 66), (48, 40), (66, 40), (24, 84)]), ("r", 42, 38, 70, 49),
              ("p", [(31, 68), (45, 56), (70, 94), (46, 94)]), ("r", 40, 89, 74, 100)])
    z = (60, [("r", 3, 38, 59, 54), ("r", 3, 38, 13, 65), ("p", [(35, 50), (60, 50), (27, 88), (2, 88)]),
              ("r", 2, 84, 59, 100), ("r", 49, 73, 59, 100)])
    return [T, r, u, n, k, z]


def mask(width):
    """The word as an "L" mask `width` px wide."""
    letters = _letters()
    gap = 6.0
    total = sum(a for a, _ in letters) + gap * (len(letters) - 1)
    im = Image.new("L", (int((total + 12) * S), int(108 * S)), 0)
    d = ImageDraw.Draw(im)
    x = 6.0
    for adv, ops in letters:
        P = lambda px, py: ((x + px) * S, (py + 4) * S)  # noqa: E731
        for op in ops:
            if op[0] == "r":
                d.rectangle([*P(op[1], op[2]), *P(op[3], op[4])], fill=255)
            elif op[0] == "p":
                d.polygon([P(*q) for q in op[1]], fill=255)
            else:
                _, cx, cy, ro, ri, a0, a1 = op
                ring = Image.new("L", im.size, 0)
                q = ImageDraw.Draw(ring)
                q.pieslice([*P(cx - ro, cy - ro), *P(cx + ro, cy + ro)], a0, a1, fill=255)
                q.ellipse([*P(cx - ri, cy - ri * 1.25), *P(cx + ri, cy + ri * 1.25)], fill=0)
                im.paste(255, (0, 0), ring)
                d = ImageDraw.Draw(im)
        x += adv + gap
    h = int(round(im.height * width / im.width))
    return im.resize((int(width), h), Image.LANCZOS)


def art(width, fill=(212, 162, 38), edge=(20, 14, 8), line=3.2):
    """RGBA: ochre letters with a black outline, `width` px wide (outline included)."""
    pad = int(line * 2)
    m = mask(width - 2 * pad)
    big = Image.new("L", (m.width + 2 * pad, m.height + 2 * pad), 0)
    big.paste(m, (pad, pad))
    k = int(line) * 2 + 1
    out = big.filter(ImageFilter.MaxFilter(k)).filter(ImageFilter.GaussianBlur(.6))
    im = Image.new("RGBA", big.size, edge + (0,))
    im.putalpha(out)
    top = Image.new("RGBA", big.size, fill + (0,))
    top.putalpha(big)
    im.alpha_composite(top)
    return im
