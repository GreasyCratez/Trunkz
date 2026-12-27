"""bent_spec.py - Trunkz's BENT page: what goes on the tweed board (drawn by tools/bent_board.py, the family's shared
board; this file only says what is on this plugin's board).

The board is the movement's workings: two miniature bulbs, each with its photocell, the tone capacitors and the
transistors of the preamp. The bends:
  HOP          a second, faster oscillator on the bulbs      -> the light bounces three times a turn
  STUCK CELL   tape over the right photocell                 -> that side lags far behind
  LOOSE BULB   a bulb half unscrewed                         -> it drops out and catches at random
  AUDIO LAMP   the input wired to the oscillator             -> loud playing speeds the movement up
  MAINS        a clip lead to the transformer                -> 100 Hz hum shaking the light
  STARVE       a pot in series with the 25 V rail            -> dim lamps and a crooked preamp
  CAPS         STOCK / TINY / HUGE tone capacitors           -> thin and bright, or thick and dull
  BEND         the toggle that switches all of it in (down = the stock preamp)
Tweed (warm straw, dark brown print) solder mask, a kangaroo in the copper, REV GC-129.

Q-Links in COLUMNS (the house direction): the shared bent_board.py draws two rows of four panels, so this file
registers a two-column layout at run time (as other plugins of the family do); bent_board.py stays byte-identical.
"""
import math

from PIL import Image, ImageDraw

import bent_board as bb

# ---- tweed mask and kangaroo mascot, registered at run time ------------------------------------------------------
bb.MASKS["tweed"] = dict(sub=(112, 86, 46), pour=(176, 144, 86), hi=(190, 158, 98), hi2=(212, 182, 122), hatch=(206, 176, 116),
                         panel=(52, 34, 18), line=(250, 234, 196), dim=(238, 218, 172), edge=(70, 50, 26), bevel=(214, 186, 128))

_mascot = bb.mascot_mask


def _mascot_mask(kind, x, y, s=1.0):
    if kind != "kangaroo":
        return _mascot(kind, x, y, s)
    m = Image.new("L", (bb.W * bb.K, bb.H * bb.K), 0)
    d = ImageDraw.Draw(m)
    at = lambda px, py: (bb.P(x + px * s), bb.P(y + py * s))  # noqa: E731
    poly = lambda pts, fill=255: d.polygon([at(*p) for p in pts], fill=fill)  # noqa: E731
    ell = lambda cx, cy, rx, ry, fill=255: d.ellipse([at(cx - rx, cy - ry), at(cx + rx, cy + ry)], fill=fill)  # noqa: E731
    poly([(96, 30), (92, -4), (104, 6), (110, 26)])                                   # ears
    poly([(110, 26), (122, -2), (126, 14), (118, 32)])
    poly([(94, 26), (116, 24), (136, 40), (152, 50), (146, 60), (122, 58), (108, 62)])  # head and muzzle
    poly([(94, 30), (118, 56), (112, 96), (102, 124), (66, 108), (78, 70)])            # neck and chest
    ell(66, 130, 40, 46)                                                               # haunch
    poly([(72, 74), (108, 82), (104, 130), (70, 150), (40, 120)])                      # belly
    poly([(104, 92), (128, 108), (134, 126), (126, 128), (118, 114), (100, 110)])      # little arm
    poly([(66, 158), (88, 150), (84, 188), (134, 196), (136, 206), (68, 208), (60, 194)])   # leg and long foot
    poly([(36, 140), (16, 168), (-14, 192), (-44, 202), (-44, 208), (0, 210), (34, 194), (60, 172)])   # tail
    ell(116, 40, 3.4, 3.4, 0)                                                          # eye
    d.line([at(80, 108), at(98, 132), at(92, 152)], fill=0, width=bb.PW(3 * s))        # pouch and thigh
    d.line([at(50, 104), at(78, 118), at(86, 146), at(72, 164)], fill=0, width=bb.PW(3 * s))
    return m, [], []


bb.mascot_mask = _mascot_mask

# ---- the two-column layout --------------------------------------------------------------------------------------
COL_X = (40, 962)                 # left / right column of panels
ROW_Y = (44, 186, 328, 470)       # the four panels of a column, top to bottom


def _slot_box(row, col):
    """row 0 = the left column (spec "top"), row 1 = the right column (spec "bottom"); col = place, top to bottom."""
    return COL_X[row], ROW_Y[col], bb.SLOT_W, bb.SLOT_H


def _qlink_rects():
    return ["%d %d %d %d" % (x - 6, ROW_Y[0] - 6, bb.SLOT_W + 12, ROW_Y[3] + bb.SLOT_H - ROW_Y[0] + 12) for x in COL_X]


_layout = bb.control_layout


def _control_layout(ctl, row, col):
    out = _layout(ctl, row, col)
    for wd in out:
        if wd["kind"] == "bseg":                                  # the shared board's 40 px segments: finger size
            wd.update(y=wd["y"] - 4, h=48)
    return out


bb.control_layout = _control_layout
bb.slot_box = _slot_box
bb.qlink_rects = _qlink_rects
bb.SLOT_X = list(COL_X)


def qlink_columns(spec):
    return [[c["param"] for c in spec["top"]], [c["param"] for c in spec["bottom"]]]


LPAD = bb.SLOT_W + 14
RPAD = -14


def lpad(k):
    return (COL_X[0] + LPAD, ROW_Y[k] + bb.SLOT_H + 14)


def rpad(k):
    return (COL_X[1] + RPAD, ROW_Y[k] - 14)


# ---- the parts ----------------------------------------------------------------------------------------------------
BULBS = ((540, 196), (746, 196))
CELLS = ((540, 300), (746, 300))


def transistor(d, x, y, label):
    d.pieslice([bb.P(x - 17), bb.P(y - 17), bb.P(x + 17), bb.P(y + 17)], 150, 390, fill=(24, 24, 28), outline=(110, 112, 120), width=bb.PW(1.2))
    for dx in (-9, 0, 9):
        bb.leads(d, (x + dx, y + 9), (x + dx, y + 24), 2.2)
    bb.silk_text(d, (x - 14, y - 34), label, 13)


def bulb(d, x, y, r=26):
    d.ellipse([bb.P(x - r - 11), bb.P(y - r - 11), bb.P(x + r + 11), bb.P(y + r + 11)], outline=(250, 234, 196), width=bb.PW(1.4))
    d.ellipse([bb.P(x - r), bb.P(y - r), bb.P(x + r), bb.P(y + r)], fill=(252, 214, 130), outline=(150, 104, 50), width=bb.PW(2))
    d.ellipse([bb.P(x - r + 7), bb.P(y - r + 7), bb.P(x + r - 7), bb.P(y + r - 7)], fill=(255, 238, 186))
    wire = [(x - 11, y + 13), (x - 7, y - 3)] + [(x - 7 + 3 * k, y - 3 + (-6 if k % 2 else 2)) for k in range(1, 5)] + [(x + 7, y - 3), (x + 11, y + 13)]
    d.line(bb.pts(wire), fill=(140, 74, 16), width=bb.PW(2))


def parts(d, lyr):
    _ = lyr
    for (x, y), t in zip(BULBS, ("LA1  L", "LA2  R")):
        bulb(d, x, y)
        bb.silk_text(d, (x - 24, y - 56), t, 13)
    for (x, y), t in zip(CELLS, ("LDR1", "LDR2")):
        bb.ldr(d, x, y, 17)
        bb.silk_text(d, (x - 16, y + 24), t, 13)
    for k, t in enumerate(("47n", "22n", "4n7", "1n")):
        x = 428 + k * 74
        bb.film_box(d, x, 410, 50, 22, t)
        bb.silk_text(d, (x - 12, 430), "C%d" % (k + 1), 13)
    transistor(d, 420, 150, "Q1 Q2")
    transistor(d, 420, 290, "Q3 Q4")
    bb.electrolytic(d, 878, 196, 17, "C9 25u")
    bb.resistor(d, 800, 904, 270)
    bb.silk_text(d, (824, 284), "R6 4k7", 13)
    bb.pot(d, 420, 524, 24, "STARVE")
    bb.electrolytic(d, 466, 512, 13, "100u")


SPEC = dict(
    mask="tweed",
    title="TRUNKZ",
    rev="REV GC-129",
    mascot=("kangaroo", 610, 196, 0.72),
    seed=129,
    top=[
        dict(kind="knob", param="Hop", name="Hop", pad_dx=LPAD, to=(BULBS[0][0] - 26, BULBS[0][1] - 26),
             path=[lpad(0), (380, lpad(0)[1]), (396, 190), (480, 190), (BULBS[0][0] - 26, BULBS[0][1] - 26)]),
        dict(kind="knob", param="Stuck Cell", name="Stuck Cell", pad_dx=LPAD, to=(CELLS[1][0] - 18, CELLS[1][1]),
             path=[lpad(1), (380, lpad(1)[1]), (396, 316), (470, 316), (500, 346), (700, 346), (CELLS[1][0] - 18, CELLS[1][1])]),
        dict(kind="knob", param="Loose Bulb", name="Loose Bulb", pad_dx=LPAD, to=(BULBS[0][0], BULBS[0][1] + 30),
             path=bb.route_hv(lpad(2), (384, 390))),
        dict(kind="knob", param="Audio Lamp", name="Audio Lamp", pad_dx=LPAD, to=(420, 500),
             path=[lpad(3), (370, lpad(3)[1]), (386, lpad(3)[1] - 16), (386, 470)]),
    ],
    bottom=[
        dict(kind="knob", param="Mains", name="Mains", pad_dx=RPAD, to=(BULBS[1][0] + 30, BULBS[1][1] - 26),
             path=[rpad(0), (930, rpad(0)[1]), (914, 46), (790, 46), (774, 62), (774, 166)]),
        dict(kind="knob", param="Starve", name="Starve", pad_dx=RPAD, to=(904, 270),
             path=[rpad(1), (930, rpad(1)[1]), (918, 184), (918, 270), (904, 270)]),
        dict(kind="seg", param="Caps", name="Caps", options=["STOCK", "TINY", "HUGE"]),
        dict(kind="toggle", param="Bend", name="BEND"),
    ],
    traces=[
        [(BULBS[0][0], BULBS[0][1] + 38), (BULBS[0][0], CELLS[0][1] - 20)],
        [(BULBS[1][0], BULBS[1][1] + 38), (BULBS[1][0], CELLS[1][1] - 20)],
        [(420, 176), (420, 250)],
        [(420, 316), (420, 352), (436, 368), (CELLS[0][0] - 14, 368), (CELLS[0][0], 320)],
        [(442, 520), (480, 520), (496, 540)],
        [(764, 300), (780, 290), (794, 270), (800, 270)],
    ],
    parts=parts,
    tape=[(748, 298, 56, 20, -22, 5), (540, 172, 42, 13, 70, 6)],
    wires=[
        ((436, 140), (470, 96), (660, 90), (BULBS[1][0] - 8, BULBS[1][1] - 34), (236, 236, 236)),
        ((675, 410), (690, 490), (300, 480), (420, 312), (240, 200, 40)),
        ((861, 199), (806, 232), (800, 340), (BULBS[1][0] + 30, BULBS[1][1] + 26), (60, 160, 236)),
    ],
    leads=[((386, 470), (BULBS[0][0] - 24, BULBS[0][1] + 26), 250, 80, (220, 40, 40), 60)],
    glue=[(BULBS[0][0] - 34, BULBS[0][1] + 30, 17, 12)],
    kapton=[(746, 262, 30, 14, 16, 21)],
    sticker=(604, 488),
    notes=[
        (470, 84, "boing", 19, -3),
        (700, 96, "hum it", 19, 4),
        (446, 232, "wiggle it", 19, -4),
        (450, 468, "round again", 19, 2),
        (672, 444, "lazy side", 20, -5),
        (842, 316, "starve it", 19, 4),
        (850, 430, "g'day", 19, -6),
    ],
    arrows=[],
    skulls=[(350, 60, 10)],
    stars=[(930, 340), (352, 600), (920, 600)],
    tag=(828, 476),
    legend=(560, 548),
)

PRODUCT = "Trunkz"
TABS = ["PEDAL", "MORE", "BENT"]
ACTIVE = 2
DEMO = {"Hop": (0.3, "30 %"), "Stuck Cell": (0.55, "55 %"), "Loose Bulb": (0.4, "40 %"), "Audio Lamp": (0.25, "25 %"),
        "Mains": (0.0, "Off"), "Starve": (0.45, "45 %"), "Caps": (1, ""), "Bend": (1, "")}
