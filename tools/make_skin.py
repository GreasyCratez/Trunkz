#!/usr/bin/env python3
"""Trunkz skin: writes Plugin Skins (TUI.json, Q-Links.json, every PNG) from code, plus screen previews.

  PEDAL   the travelling trunk (two dual knobs, VOLUME, CIRCUIT and POWER levers, VIBRATO footswitch, two lamps) and
          our deck: three Q-Link columns.
  MORE    our second box: two Q-Link columns.
  BENT    the circuit-bent board (tools/bent_board.py + tools/bent_spec.py), two Q-Link columns.

Usage:  make_skin.py <build/params.json> <out skins dir> [--preview <dir>] [--scene <dir>] [--page more]
MIT, (c) 2026 GreasyCratez.
"""
import argparse
import json
import math
import os
import shutil
import sys

from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(os.environ.get("MPC_SDK") or os.path.join(HERE, "..", "..", ".."), "tools"))
from gen_ui import (Obj, obj, dump_json, entry, component_definition, action, knob_filmstrip_data,  # noqa: E402
                    button_data, knob_overlay_data, menu_overlay_data, overlay_component)
import bent_board  # noqa: E402
import bent_spec   # noqa: E402
import face3d as F  # noqa: E402
import stomp3d     # noqa: E402
import skin        # noqa: E402

CHASSIS = os.path.join(HERE, "chassis")
CHASSIS_MORE = os.path.join(HERE, "chassis_more")
FONT_SEMI = os.path.join(HERE, "fonts", "BarlowSemiCondensed-SemiBold.ttf")
VALUE_COL = (255, 214, 150)
W, HT, SS = 1280, 628, 4

PARAMS = ["Level", "Treble", "Bass", "Speed", "Intensity", "Volume", "Vibrato", "Engage", "Circuit", "Bark", "Mids",
          "Sparkle", "Width", "Shape", "Cabinet", "Sync", "Division", "Key", "Noise", "Mix",
          "Hop", "Stuck Cell", "Loose Bulb", "Audio Lamp", "Mains", "Starve", "Caps", "Bend"]
P = {n: i for i, n in enumerate(PARAMS)}
CHOICES = {"Circuit": ["Lamp", "Slide", "Mono"], "Division": ["2/1", "1/1", "1/2", "1/4D", "1/4", "1/4T", "1/8D", "1/8", "1/8T", "1/16"],
           "Caps": ["STOCK", "TINY", "HUGE"]}
BOOLS = ["Vibrato", "Engage", "Sync", "Key", "Bend"]

# Q-Link columns, top to bottom (column A = the most played)
COLUMNS = [["Speed", "Intensity", "Volume", "Circuit"], ["Bass", "Treble", "Bark", "Vibrato"], ["Mids", "Sparkle", "Width", "Cabinet"]]
MCOLUMNS = [["Shape", "Key", "Sync", "Division"], ["Mix", "Noise", "Level", "Engage"]]

DEMO = {"Level": 0.667, "Treble": 0.5, "Bass": 0.5, "Speed": 0.58, "Intensity": 0.6, "Volume": 0.7, "Vibrato": 1, "Engage": 1,
        "Circuit": 0, "Bark": 0.25, "Mids": 0.5, "Sparkle": 0.0, "Width": 1.0, "Shape": 0.0, "Cabinet": 0.0, "Sync": 0,
        "Division": 4 / 9, "Key": 0, "Noise": 0.0, "Mix": 1.0}
DEMO_TEXT = {"Level": "+0.0 dB", "Treble": "5.0", "Bass": "5.0", "Speed": "4.23 Hz", "Intensity": "6.0", "Volume": "7.0",
             "Circuit": "Lamp", "Bark": "25 %", "Mids": "+0.0 dB", "Sparkle": "0 %", "Width": "100 %", "Shape": "Round",
             "Cabinet": "0 %", "Division": "1/4", "Noise": "Off", "Mix": "100 %"}
SHAPE_FRAMES = 17


def H(name):
    return "Parameter %d" % P[name]


def font(size):
    return ImageFont.truetype(FONT_SEMI, size)


# ------------------------------------------------------------------------------------------------------------------
# Live pictures: the two sides' gain over one turn, from the plugin's own lamp model (src/trunkz_engine.h)
# ------------------------------------------------------------------------------------------------------------------
def sides(circuit, shape, n=240, hz=4.4, intensity=.75):
    dt = 1.0 / hz / n
    depth = .96 * intensity * (2 - intensity)
    temp, cell, out, mono = [0, 0], [0, 0], [], .5
    times = [(.006, .016, .002, .060), (.003, .005, .002, .009)]
    for i in range(n * 8):
        w = math.cos(math.tau * i / n)
        if circuit == 2:
            w = math.tanh(3.5 * w) / math.tanh(3.5)
        if shape > 0:
            k = 1 + 7 * shape
            w = math.tanh(k * w) / math.tanh(k) * shape + w * (1 - shape)
        if circuit == 2:
            mono += (.5 + .5 * w - mono) * (1 - math.exp(-dt / .003))
            sh = [mono, mono]
        else:
            sh = []
            for s in (0, 1):
                sw = -w if s else w
                p = .5 + .5 * sw if circuit == 0 else max(0.0, sw)
                t = times[circuit]
                temp[s] += (p - temp[s]) * (1 - math.exp(-dt / (t[0] if p > temp[s] else t[1])))
                cell[s] += (temp[s] - cell[s]) * (1 - math.exp(-dt / (t[2] if temp[s] > cell[s] else t[3])))
                g = max(0.0, min(1.5, cell[s])) ** 1.4
                sh.append(g * 2.0 / (g + 1.0))
            if circuit == 0:
                c = .35 * .5 * (sh[0] + sh[1] - 1)
                sh = [max(0.0, min(1.0, v - c)) for v in sh]
        if i >= n * 7:
            out.append([1 - depth * v for v in sh])
    return out


def curve_frame(w, h, circuit, shape):
    """Left (amber) and right (pale green) loudness over two turns."""
    c = sides(circuit, shape)
    c = c + c
    im = Image.new("RGBA", (w * SS, h * SS), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for k in range(1, 8):
        d.line([(k * w * SS // 8, 5 * SS), (k * w * SS // 8, (h - 5) * SS)], fill=(150, 140, 110, 44), width=SS)
    for side, col, lw in ((1, (150, 214, 190), 2.4), (0, (255, 184, 78), 3.2)):
        if circuit == 2 and side == 1:
            continue
        pts = [((7 + (w - 14) * i / (len(c) - 1)) * SS, (h - 7 - (h - 14) * c[i][side]) * SS) for i in range(len(c))]
        g = Image.new("RGBA", im.size, col + (0,))
        ImageDraw.Draw(g).line(pts, fill=col + (150,), width=7 * SS, joint="curve")
        im.alpha_composite(g.filter(ImageFilter.GaussianBlur(3 * SS)))
        ImageDraw.Draw(im).line(pts, fill=col + (255,), width=int(lw * SS), joint="curve")
    d = ImageDraw.Draw(im)
    f = ImageFont.truetype(FONT_SEMI, 17 * SS)
    d.text((12 * SS, (h - 4) * SS), "L+R" if circuit == 2 else "L", font=f, fill=(255, 184, 78, 255), anchor="ls")
    if circuit != 2:
        d.text(((w - 12) * SS, (h - 4) * SS), "R", font=f, fill=(150, 214, 190, 255), anchor="rs")
    return im.resize((w, h), Image.LANCZOS)


def strip_of(frames):
    w, h = frames[0].size
    s = Image.new("RGBA", (w, h * len(frames)), (0, 0, 0, 0))
    for i, f in enumerate(frames):
        s.paste(f, (0, i * h))
    return s


# ------------------------------------------------------------------------------------------------------------------
# Layout table (FLAT page positions; tools/face3d.py builds the 3D scene from it)
# ------------------------------------------------------------------------------------------------------------------
def _knob(p, x, y, ident=None, size=F.DECK_KNOB):
    w = dict(kind="knob", param=p, cx=x, cy=y, wy=y + F.WIN_DY, size=size, style="deck", ww=F.WIN_W, wh=F.WIN_H)
    if ident:
        w["id"] = ident
    return w


def _key(p, x, y, off, on, ident=None, lit=(255, 184, 90)):
    w = dict(kind="button", param=p, cx=x, cy=y, w=100, h=46, sizes=[18.5], text=off, text_on=on, lit=lit, ink=(240, 232, 212),
             ink_on=(28, 16, 4), off="key_%s_off.png" % p.lower(), on="key_%s_on.png" % p.lower(), pad=10, pad_y=12)
    if ident:
        w["id"] = ident
    return w


def face_widgets():
    wg = []
    wg.append(dict(kind="knob", param="Volume", id="plate Volume", cx=F.MID, cy=F.VOL_Y, wy=F.VOL_WIN_Y, size=F.VOL_D, style="vol", ww=100, wh=25))
    for (lx, ly), side in zip(F.LAMPS, ("l", "r")):
        wg.append(dict(kind="led", param="Vibrato", id="lamp " + side, cx=lx, cy=ly, r=11.5, colors=[(255, 162, 40)], off=(92, 58, 22),
                       strip="led_lamp_%s.png" % side, frames=2))
    wg.append(dict(kind="stomp", param="Vibrato", id="plate Vibrato", cx=F.FOOT[0], cy=F.FOOT[1], size=F.FOOT[2]))
    wg.append(dict(kind="lever", param="Circuit", id="circuit", cx=F.LEVER_CIRC[0], cy=F.LEVER_CIRC[1], pos=(-1, 0, 1)))
    wg.append(dict(kind="lever", param="Engage", id="power", cx=F.LEVER_POW[0], cy=F.LEVER_POW[1], pos=(-1, 1)))
    for c, names in enumerate(COLUMNS):
        for r, p in enumerate(names):
            x, y = F.COLS[c], F.ROWS[r]
            if p == "Vibrato":
                wg.append(_key(p, x, y, "OFF", "ON", "deck Vibrato"))
            else:
                wg.append(_knob(p, x, y, "deck " + p))
    return wg


def more_widgets():
    wg = []
    for c, names in enumerate(MCOLUMNS):
        for r, p in enumerate(names):
            x, y = F.MCOLS[c], F.MROWS[r]
            if p == "Key":
                wg.append(_key(p, x, y, "FREE", "ON A HIT"))
            elif p == "Sync":
                wg.append(_key(p, x, y, "FREE", "SYNC"))
            elif p == "Engage":
                wg.append(_key(p, x, y, "OFF", "ON", lit=(255, 110, 84)))
            else:
                wg.append(dict(_knob(p, x, y, size=62), wy=y + F.MWIN_DY))
    return wg


def dual_parts(ch):
    """The dual knobs: a pointer picture for each ring, and one touch cell per half (left = outer, right = inner)."""
    out = []
    for cx, (a, b) in F.DUAL:
        for half, p, d, style in ((-1, a, F.DUAL_D, "outer"), (1, b, F.IN_D, "cap")):
            size = ch.knob_size(d)
            u, v = ch.knob_at("plate " + p)
            box = [int(round(u)) - size // 2, int(round(v)) - size // 2, size, size]
            vx, vy = ch.centred(cx + half * F.DUAL_WIN_DX, F.DUAL_WIN_Y, F.DUAL_WIN_W - 6, 26)
            mx, my = ch.at(cx, F.DUAL_Y)
            top = int(round(ch.at(cx, F.DUAL_Y - 64)[1]))
            x0 = int(round(mx)) - 108 if half < 0 else int(round(mx))
            cell = [x0, top, 108, vy + 27 - top]
            out.append(dict(param=p, style=style, size=d, strip="ptr_%s_%d.png" % (style, d), box=box, cell=cell,
                            value=[vx - cell[0], vy - cell[1], F.DUAL_WIN_W - 6, 26]))
    return out


# ------------------------------------------------------------------------------------------------------------------
# TUI
# ------------------------------------------------------------------------------------------------------------------
R = "%d %d %d %d"
BGC = "ff121214"


def film_image(image, frames):
    return obj(("version", 2), ("imageType", "FilmStrip"), ("colour", "0"), ("image", image), ("numFrames", frames), ("handleName", "Data"))


def column_rect(widgets, params, pad=3):
    """A Q-Link frame round one column."""
    b = [w.get("cell") or w["box"] for w in widgets if w["param"] in params]
    x0, y0 = min(v[0] for v in b) - pad, min(v[1] for v in b) - 3
    x1, y1 = max(v[0] + v[2] for v in b) + pad, max(v[1] + v[3] for v in b) + 3
    return "%d %d %d %d" % (x0, y0, x1 - x0, y1 - y0)


def order(wg):
    return sorted(wg, key=lambda w: {"led": 0, "knob": 1, "lever": 2, "stomp": 3, "button": 4}[w["kind"]])


def build_tui(face, dual, more, curve, mcurve, defs):
    defs = list(defs.items())
    defs.append(("knob overlay", overlay_component("KnobOverlay", knob_overlay_data(False), BGC)))
    defs.append(("menu overlay", overlay_component("MenuOverlay", menu_overlay_data(), BGC)))

    children = [entry("two sides", "Image", film_image("curve_circuit.png", 3), R % tuple(curve), "No", "Hide", "Always",
                      remap=[("Data", H("Circuit"))])]
    for q in dual:
        children.append(entry(q["param"] + " pointer", "Image", film_image(q["strip"], 127), R % tuple(q["box"]), "No", "Hide", "Always",
                              remap=[("Data", H(q["param"]))]))
    for q in dual:
        cw, chh = q["cell"][2:]
        kids = [skin._focus(cw, chh),
                entry("knob", "Knob", knob_filmstrip_data("blank.png", 2), R % (0, 0, cw, chh - 30), "No", "Show", "Always"),
                entry("value", "Label", skin._label(VALUE_COL, 26.0), R % tuple(q["value"]), "No", "Show", "Always")]
        key = "half " + q["param"]
        defs.append((key, component_definition(skin._acts("knob overlay"), kids, "00000000")))
        children.append(entry("plate " + q["param"], key, obj(("version", 1), ("handleName", "Data")), R % tuple(q["cell"]), "Yes", "Hide",
                              "Always", remap=[("Data", H(q["param"]))]))
    for w in order(face):
        children.append(skin.entry_for(w, H, [("Data", H(w["param"]))]))

    mchildren = [entry("lamp shape", "Image", film_image("curve_shape.png", SHAPE_FRAMES), R % tuple(mcurve), "No", "Hide", "Always",
                       remap=[("Data", H("Shape"))])]
    for w in order(more):
        mchildren.append(skin.entry_for(w, H, [("Data", H(w["param"]))]))

    deck = [w for w in face if w["cx"] > F.DECK[0]]
    rects = [column_rect(deck, c) for c in COLUMNS]
    mrects = [column_rect(more, c, 12) for c in MCOLUMNS]
    tabs = [obj(("version", 1), ("tabName", "PEDAL"), ("fnKeyIndex", 0), ("fnKeySubIndex", 0),
                ("componentDefinition", component_definition([], children, BGC, bg_image="bg_pedal.png")),
                ("qlinkBoundsData", rects)),
            obj(("version", 1), ("tabName", "MORE"), ("fnKeyIndex", 1), ("fnKeySubIndex", 0),
                ("componentDefinition", component_definition([], mchildren, BGC, bg_image="bg_more.png")),
                ("qlinkBoundsData", mrects))]
    bdefs, bchildren, brects = bent_board.tui_page(bent_spec.SPEC, H)
    defs.extend(bdefs.items())
    tabs.append(obj(("version", 1), ("tabName", "BENT"), ("fnKeyIndex", 2), ("fnKeySubIndex", 0),
                    ("componentDefinition", component_definition([], bchildren, BGC, bg_image="bg_bent.png")),
                    ("qlinkBoundsData", brects)))
    replacements = [obj(("key", H(n)), ("value", list(c))) for n, c in CHOICES.items()]
    replacements += [obj(("key", H(n)), ("value", ["Off", "On"])) for n in BOOLS]
    seen, uniq = set(), []
    for k, v in defs:
        if k not in seen:
            seen.add(k)
            uniq.append((k, v))
    page = obj(("version", 1),
               ("componentDefinitions", obj(("version", 2), ("importFiles", []),
                                            ("localComponentDefinitions", [obj(("key", k), ("value", v)) for k, v in uniq]))),
               ("replacementStrings", replacements),
               ("info", obj(("version", 1), ("type", "CompleteDescription"))),
               ("tabs", tabs))
    return obj(("pageData", page)), rects, mrects


def build_qlinks():
    def qmap(cols):
        m = {}
        for c, params in enumerate(cols):
            for r, p in enumerate(params):
                m[13 + c - 4 * r] = P[p]
        return Obj(("Q-Link %d" % q, m.get(q, -1)) for q in range(1, 17))

    pages = [COLUMNS, MCOLUMNS, bent_spec.qlink_columns(bent_spec.SPEC)]
    entries = [obj(("Tab", i + 1), ("SubTab", 1), ("Bank Direction", "Column"), ("Q-Links", qmap(c))) for i, c in enumerate(pages)]
    return obj(("version", 4), ("info", obj(("version", 1), ("type", "CompleteDescription"))),
               ("Screen Mode Q-Links", obj(("version", 4), ("map", entries))),
               ("Program Mode Q-Links", qmap(COLUMNS)))


# ------------------------------------------------------------------------------------------------------------------
def render_preview(bg, wg, assets, extra=(), qrect=None, demo=None, dual=()):
    norm = lambda p: float((demo or {}).get(p, DEMO.get(p, 0)))  # noqa: E731
    im = bg.convert("RGBA")
    for strip, frames, param, box in extra:
        im.alpha_composite(stomp3d.frame(assets[strip], int(round(norm(param) * (frames - 1))), frames), tuple(box[:2]))
    for q in dual:
        im.alpha_composite(stomp3d.frame(assets[q["strip"]], int(round(norm(q["param"]) * 126)), 127), tuple(q["box"][:2]))
        x, y = q["cell"][:2]
        a, b, c, d = q["value"]
        ImageDraw.Draw(im).text((x + a + c / 2, y + b + d / 2), DEMO_TEXT[q["param"]], font=font(21), fill=VALUE_COL, anchor="mm")
    for w in order(wg):
        skin.preview(im, w, assets, norm, DEMO_TEXT.get(w["param"], ""), font(21), VALUE_COL)
    if qrect:
        d = ImageDraw.Draw(im)
        x, y, w_, h = map(int, qrect.split())
        d.rounded_rectangle([x, y, x + w_, y + h], radius=10, outline=(255, 162, 26, 255), width=3)
    return im


def check_params(params_json):
    with open(params_json, encoding="utf-8") as f:
        params = json.load(f)["params"]
    names = [p["name"] for p in params]
    if names != PARAMS:
        sys.exit("make_skin: the plugin's parameters are %s, the skin expects %s" % (names, PARAMS))
    for p in params:
        if p["name"] in CHOICES and p.get("choices") and p["choices"] != CHOICES[p["name"]]:
            sys.exit("make_skin: choices of %s differ: %s" % (p["name"], p["choices"]))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("params")
    ap.add_argument("out")
    ap.add_argument("--preview")
    ap.add_argument("--scene", help="only write the 3D scene for tools/stomp3d/bake.py into this folder")
    ap.add_argument("--page", default="", help="which scene: '' (PEDAL) or more")
    a = ap.parse_args()
    check_params(a.params)
    if a.scene:
        (F.build_more(more_widgets()) if a.page == "more" else F.build(face_widgets())).export(a.scene)
        return
    ch, mch = stomp3d.Chassis(CHASSIS), stomp3d.Chassis(CHASSIS_MORE)
    face = skin.place(ch, face_widgets())
    more = skin.place(mch, more_widgets())
    dual = dual_parts(ch)
    if os.path.isdir(a.out):
        shutil.rmtree(a.out)
    os.makedirs(a.out)
    assets = {}

    def save(name, im):
        assets[name] = im
        im.save(os.path.join(a.out, name), optimize=True)

    ivory = dict(color=(244, 240, 228), width=4.4, edge=(0, 0, 0, 200))
    dark = dict(color=(22, 20, 18), width=4.4, edge=(255, 255, 255, 150))
    # the PEDAL and MORE pages share styles and sizes by name, so each pointer strip is made once per page's own lean
    skin.save_parts(ch, face, save, {"deck": dark, "vol": dark}, FONT_SEMI)
    for w in more:
        if w["kind"] == "knob":
            w["strip"] = "ptr_more_%d.png" % w["size"]
    skin.save_parts(mch, more, save, {"deck": dark}, FONT_SEMI)
    save("blank.png", Image.new("RGBA", (8, 16), (0, 0, 0, 0)))
    for q in dual:
        if q["style"] == "outer":
            save(q["strip"], ch.pointer_strip("outer", q["size"], r0=.58, r1=1.0, **dict(ivory, width=6.0)))
        else:
            save(q["strip"], ch.pointer_strip("cap", q["size"], **dark))
    cx, cy, cw, chh = F.CURVE
    curve = ch.rect(cx + 2, cy + 2, cw - 4, chh - 4)
    save("curve_circuit.png", strip_of([curve_frame(curve[2], curve[3], c, 0.0) for c in range(3)]))
    cx, cy, cw, chh = F.MCURVE
    mcurve = mch.rect(cx + 3, cy + 3, cw - 6, chh - 6)
    save("curve_shape.png", strip_of([curve_frame(mcurve[2], mcurve[3], 0, f / (SHAPE_FRAMES - 1)) for f in range(SHAPE_FRAMES)]))
    bg, mbg = ch.background(), mch.background()
    bg.convert("RGB").save(os.path.join(a.out, "bg_pedal.png"), optimize=True)
    mbg.convert("RGB").save(os.path.join(a.out, "bg_more.png"), optimize=True)
    bg_bent = bent_board.render_page(bent_spec.SPEC)
    bg_bent.save(os.path.join(a.out, "bg_bent.png"), optimize=True)
    for n, im in bent_board.make_assets(bent_spec.SPEC).items():
        save(n, im)

    defs = dict(skin.defs(face, VALUE_COL, height=26.0))
    defs.update(skin.defs(more, VALUE_COL, height=26.0))
    tui, rects, mrects = build_tui(face, dual, more, curve, mcurve, defs)
    with open(os.path.join(a.out, "TUI.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(tui) + "\n")
    with open(os.path.join(a.out, "Q-Links.json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(dump_json(build_qlinks()) + "\n")

    if a.preview:
        os.makedirs(a.preview, exist_ok=True)
        ex = [("curve_circuit.png", 3, "Circuit", curve)]
        mex = [("curve_shape.png", SHAPE_FRAMES, "Shape", mcurve)]
        other = {"Vibrato": 0, "Engage": 0, "Circuit": 0.5, "Speed": 0.9, "Treble": 1.0, "Bass": 0.0, "Intensity": 1.0, "Volume": 1.0}
        for name, q, demo in (("PEDAL (clean)", None, None), ("PEDAL", rects[0], None), ("PEDAL (slide, off)", rects[2], other)):
            render_preview(bg, face, assets, ex, q, demo, dual).convert("RGB").save(os.path.join(a.preview, "Trunkz - %s.png" % name))
        render_preview(mbg, more, assets, mex, mrects[0], {"Shape": 0.6, "Key": 1}).convert("RGB").save(os.path.join(a.preview, "Trunkz - MORE.png"))
        bent_board.page_with_widgets(bg_bent, bent_spec.SPEC, assets, bent_spec.DEMO).convert("RGB").save(
            os.path.join(a.preview, "Trunkz - BENT.png"))
    total = sum(os.path.getsize(os.path.join(a.out, n)) for n in os.listdir(a.out))
    print("make_skin: %d files, %.1f KB" % (len(os.listdir(a.out)), total / 1024))


if __name__ == "__main__":
    main()
