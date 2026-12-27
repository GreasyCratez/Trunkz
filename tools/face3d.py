"""Trunkz's pages as stomp3d scenes: the travelling trunk with its aluminium control plate and our deck (PEDAL), and our
second box (MORE), on the butcher-block desk, in the flat page's own positions. make_skin.py --scene exports a page,
tools/stomp3d/bake.py bakes it into tools/chassis/ (tools/chassis_more/).
MIT, (c) 2026 GreasyCratez.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "stomp3d"))
import stomp3d  # noqa: E402
import gc_mark  # noqa: E402
import skin  # noqa: E402
import wordmark  # noqa: E402

SEMI = os.path.join(HERE, "fonts", "BarlowSemiCondensed-SemiBold.ttf")
K = stomp3d.K

TRUNK = (12, 16, 756, 600)
PLATE = (58, 108, 664, 462)
DECK = (794, 16, 474, 600)
MID = PLATE[0] + PLATE[2] // 2       # 390

DUAL = ((180, ("Treble", "Bass")), (592, ("Speed", "Intensity")))
DUAL_Y, DUAL_D, IN_D = 234, 112, 64
DUAL_WIN_Y, DUAL_WIN_DX, DUAL_WIN_W = 334, 54, 100
VOL_Y, VOL_D, VOL_WIN_Y = 248, 84, 350
WORD_Y, WORD_W = 409, 300
LAMPS = ((326, 154), (452, 154))
FOOT = (MID, 530, 62)
LEVER_CIRC, LEVER_POW = (180, 484), (600, 484)

COLS = (874, 1031, 1188)             # the deck's three columns
ROWS = (86, 202, 316, 429)
DECK_KNOB, NAME_DY, WIN_DY, WIN_W, WIN_H = 48, 35, 59, 104, 25
CURVE = (821, 511, 420, 62)          # the two-sides picture: x, y, w, h

MORE = (40, 16, 1200, 600)
MCOLS = (176, 372)
MROWS = (104, 228, 352, 476)
MWIN_DY = 72
MCURVE = (560, 150, 620, 300)

INK = (17, 17, 19)
CREAM = (240, 232, 212)
OCHRE = (212, 162, 38)

TOLEX = dict(color=(23, 22, 24), finish="powder", finish_opts=dict(scale=20, bump=1.0, rough=.58, coat=.08), bevel=.12)


def styles():
    black = dict(skirt=(12, 12, 14))
    return {"outer": dict(black, shape="dome", height=.17, cap_color=(20, 20, 23), cap=.82, flutes=48),
            "cap": dict(black, shape="spun", height=.40, cap_color=(196, 196, 190), cap_metal=.92, flutes=56, cuts=9),
            "vol": dict(black, shape="spun", height=.32, cap_color=(196, 196, 190), cap_metal=.92, flutes=64, cuts=10),
            "deck": dict(black, shape="spun", height=.27, cap_color=(232, 228, 216), cap_metal=.9, flutes=48, cuts=6)}


def dots(d, cx, cy, r, ink):
    for k in range(11):
        a = math.radians(-150 + 30 * k)
        q = 3.4 if k in (0, 5, 10) else 2.6
        x, y = cx + r * math.sin(a), cy - r * math.cos(a)
        d.ellipse([x - q, y - q, x + q, y + q], fill=ink)


def ring_icon(d, x, y, ink):
    """The little "which ring is which" sign between two names of a dual knob."""
    d.ellipse([x - 9, y - 9, x + 9, y + 9], outline=ink, width=2.2)
    d.ellipse([x - 3, y - 3, x + 3, y + 3], fill=ink)
    d.polygon([(x - 18, y - 4.5), (x - 11, y), (x - 18, y + 4.5)], fill=ink)
    d.polygon([(x + 18, y - 4.5), (x + 11, y), (x + 18, y + 4.5)], fill=ink)


def trunk_hardware(sc):
    x0, y0, w, h = TRUNK
    brass = dict(color=(178, 176, 170), metal=.95, rough=.28)
    for i, (x, y) in enumerate(((x0 + 24, y0 + 24), (x0 + w - 24, y0 + 24), (x0 + 24, y0 + h - 24), (x0 + w - 24, y0 + h - 24))):
        sc.thing("block", x, y, id="cap%d" % i, w=44, h=44, height=.055, radius=14, bevel=.028, **brass)
        for k, (dx, dy) in enumerate(((-9, -9), (9, 9))):
            sc.thing("block", x + dx, y + dy, id="rivet%d_%d" % (i, k), w=10, h=10, height=.02, radius=5, bevel=.01, lift=.052, **brass)
    # the leather handle and its two mounts
    for i, x in enumerate((MID - 138, MID + 138)):
        sc.thing("block", x, 60, id="mount%d" % i, w=46, h=42, height=.07, radius=9, bevel=.022, **brass)
    sc.thing("block", MID, 60, id="handle", w=248, h=32, height=.16, color=(92, 52, 28), rough=.5, coat=.2, radius=16, bevel=.075,
             lift=.03)
    for i, x in enumerate((MID - 138, MID + 138)):
        sc.thing("block", x, 60, id="pin%d" % i, w=14, h=14, height=.05, radius=7, bevel=.022, lift=.18, **brass)
    # two latches
    dark = dict(color=(34, 32, 30), metal=.6, rough=.4)
    for i, x in enumerate((126, 654)):
        sc.thing("block", x, 46, id="slot%d" % i, w=18, h=7, height=.01, radius=3, bevel=.003, lift=.088, **dark)
        sc.thing("block", x, 86, id="keyhole%d" % i, w=8, h=11, height=.01, radius=4, bevel=.003, lift=.108, **dark)
        sc.thing("block", x, 62, id="latch%d" % i, w=50, h=64, height=.05, radius=9, bevel=.018, **brass)
        sc.thing("block", x, 50, id="hasp%d" % i, w=30, h=30, height=.04, radius=6, bevel=.016, lift=.05, **brass)
        sc.thing("block", x, 80, id="tongue%d" % i, w=20, h=26, height=.06, radius=10, bevel=.025, lift=.05, **brass)


def build(widgets):
    px, py, pw, ph = PLATE
    sc = stomp3d.Scene(
        slabs=[dict(id="plate", rect=list(PLATE), height=.54, radius=18, color=(188, 188, 184), finish="brushed", bevel=.035,
                    finish_opts=dict(metal=.78, rough=.42),
                    screws=[[px + 17, py + 16], [px + pw - 17, py + 16], [px + 17, py + ph - 17], [px + pw - 17, py + ph - 17]]),
               dict(id="trunk", rect=list(TRUNK), height=.50, radius=34, **TOLEX),
               dict(id="deck", rect=list(DECK), height=.40, radius=22, color=(66, 62, 56), finish="satin", bevel=.08)],
        styles=styles())
    pr = sc.print
    d = pr.d
    trunk_hardware(sc)

    # ---- the plate: thin black print --------------------------------------------------------------------------------
    d.rounded_rectangle([px + 9, py + 9, px + pw - 9, py + ph - 9], radius=12, outline=INK + (255,), width=1.6)
    for cx, (a, b) in DUAL:
        wa, wb = (stomp3d.text_width(SEMI, 22, t.upper(), .8) for t in (a, b))
        ly = 138
        ix = cx + (wa - wb) / 2
        pr.text((ix - 23, ly), a.upper(), SEMI, 22, INK, track=.8, anchor="rm", bold=.25)
        ring_icon(d, ix, ly, INK + (255,))
        pr.text((ix + 23, ly), b.upper(), SEMI, 22, INK, track=.8, anchor="lm", bold=.25)
        dots(d, cx, DUAL_Y, 72, INK)
        for s, t in ((-1, "0"), (1, "10")):
            a_ = math.radians(s * 150)
            pr.text((cx + 90 * math.sin(a_) + s * 4, DUAL_Y - 80 * math.cos(a_) - 4), t, SEMI, 19, INK, bold=.25)
        for s in (-1, 1):
            sc.window(cx + s * DUAL_WIN_DX, DUAL_WIN_Y, DUAL_WIN_W, 27, (16, 14, 12), rim=(150, 150, 146))
        sc.knob("plate " + a, cx, DUAL_Y, DUAL_D, "outer")
        sc.knob("plate " + b, cx, DUAL_Y, IN_D, "cap")
    dots(d, MID, VOL_Y, 56, INK)
    for s, t in ((-1, "0"), (1, "10")):
        a_ = math.radians(s * 150)
        pr.text((MID + s * 52, 297), t, SEMI, 19, INK, bold=.25)
    pr.text((MID, 321), "VOLUME", SEMI, 21, INK, track=1.6, bold=.25)
    pr.mark(gc_mark, MID, 144, 78, INK)
    for (lx, ly), t, s in zip(LAMPS, ("L", "R"), (-1, 1)):
        d.ellipse([lx - 16, ly - 16, lx + 16, ly + 16], outline=INK + (255,), width=2)
        pr.text((lx + s * 28, ly), t, SEMI, 23, INK, bold=.35)

    # ---- the name: our own slab letters, and the plain words under it ------------------------------------------------
    art = wordmark.art(WORD_W * K, line=3.4 * K)
    pr.paste(art, MID - art.width / K / 2, WORD_Y - art.height / K / 2)
    pr.note("Trunkz wordmark", (MID - art.width / K / 2 + 6, WORD_Y - art.height / K / 2 + 4, MID + art.width / K / 2 - 6,
                                WORD_Y + art.height / K / 2 - 4), None, INK, wide=True)
    pr.text((MID, 458), "ELECTRIC PIANO PREAMP", SEMI, 19, INK, track=2.6, bold=.3)

    # ---- the switches ------------------------------------------------------------------------------------------------
    pr.text((FOOT[0], 483), "VIBRATO", SEMI, 19, INK, track=2, bold=.25)
    cx, cy = LEVER_CIRC
    pr.text((cx, cy - 42), "CIRCUIT", SEMI, 20, INK, track=2, bold=.25)
    for dx, t in ((-66, "LAMP"), (0, "SLIDE"), (66, "MONO")):
        pr.text((cx + dx, cy + 42), t, SEMI, 18.5, INK, track=.8, bold=.25)
    cx, cy = LEVER_POW
    pr.text((cx, cy - 42), "POWER", SEMI, 20, INK, track=2, bold=.25)
    for dx, t in ((-48, "OFF"), (48, "ON")):
        pr.text((cx + dx, cy + 42), t, SEMI, 18.5, INK, track=.8, bold=.25)

    # ---- our deck ------------------------------------------------------------------------------------------------------
    dx0, dy0, dw, dh = DECK
    d.rounded_rectangle([dx0 + 10, dy0 + 10, dx0 + dw - 10, dy0 + dh - 10], radius=14, outline=(168, 158, 138, 255), width=1.2)
    pr.text((dx0 + dw / 2, 37), "OUR ADDITIONS", SEMI, 18, CREAM, track=5)
    for sx in (-1, 1):
        d.line([(dx0 + dw / 2 + sx * 104, 37), (dx0 + dw / 2 + sx * 196, 37)], fill=(160, 150, 130), width=1.2)
    for c_, names in enumerate((("SPEED", "INTENSITY", "VOLUME", "CIRCUIT"), ("BASS", "TREBLE", "BARK", "VIBRATO"),
                                ("MIDS", "SPARKLE", "WIDTH", "CABINET"))):
        for r, t in enumerate(names):
            pr.text((COLS[c_], ROWS[r] + NAME_DY), t, SEMI, 18.5, CREAM, track=1.1)
    cx_, cy_, cw_, ch_ = CURVE
    sc.screen(cx_ + cw_ / 2, cy_ + ch_ / 2, cw_, ch_, (16, 13, 10), bezel=5, height=.05, metal=.6, rough=.35, radius=8)
    pr.text((cx_ + cw_ / 2, cy_ + ch_ + 20), "LEFT AND RIGHT", SEMI, 17.5, CREAM, track=2.4)

    skin.scene(sc, widgets, SEMI, window=(16, 14, 12), rim=(120, 114, 100), key=(40, 37, 34))
    return sc


def build_more(widgets):
    sc = stomp3d.Scene(slabs=[dict(id="more", rect=list(MORE), height=.42, radius=30, color=(66, 62, 56), finish="satin", bevel=.09,
                                   screws=[[70, 46], [1210, 46], [70, 586], [1210, 586]])],
                       styles=styles())
    pr = sc.print
    d = pr.d
    x0, y0, w, h = MORE
    d.rounded_rectangle([x0 + 14, y0 + 14, x0 + w - 14, y0 + h - 14], radius=20, outline=(168, 158, 138, 255), width=1.4)
    pr.text((274, 45), "OUR ADDITIONS", SEMI, 19, CREAM, track=5)
    d.line([(478, 56), (478, 580)], fill=(150, 140, 122), width=1.4)
    for c_, names in enumerate((("SHAPE", "KEY", "SYNC", "DIVISION"), ("MIX", "NOISE", "LEVEL", "POWER"))):
        for r, t in enumerate(names):
            pr.text((MCOLS[c_], MROWS[r] + 45), t, SEMI, 19, CREAM, track=1.4)
    art = wordmark.art(250 * K, line=2.8 * K)
    pr.paste(art, 870 - art.width / K / 2, 84 - art.height / K / 2)
    pr.note("Trunkz wordmark", (755, 56, 985, 112), None, OCHRE, wide=True)
    cx_, cy_, cw_, ch_ = MCURVE
    sc.screen(cx_ + cw_ / 2, cy_ + ch_ / 2, cw_, ch_, (16, 13, 10), bezel=8, height=.06, metal=.6, rough=.35, radius=10)
    pr.text((870, 478), "THE TWO LAMPS OVER TWO TURNS, ROUND TO SQUARE", SEMI, 20, CREAM, track=1.8)
    pr.text((870, 520), "KEY: a hit starts the movement again, from the same side", SEMI, 19, CREAM, track=.6)
    pr.text((870, 550), "SYNC: one turn per division of the MPC tempo", SEMI, 19, CREAM, track=.6)
    pr.mark(gc_mark, 1160, 84, 76, CREAM)
    skin.scene(sc, widgets, SEMI, window=(16, 14, 12), rim=(120, 114, 100), key=(40, 37, 34))
    return sc
