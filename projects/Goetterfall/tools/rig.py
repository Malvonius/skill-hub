"""Vector figure rig in the style of the art bible (stocky 3/4 front view, inked parts, mail and metal):
shapes are painted on a supersampled index image, baked to a palette char grid (majority per cell),
detailed at low res and ringed with a 'k' outline. Every figure is a function of a walk phase, so walk
strips are real poses, not shifted pixels."""
import math

import numpy as np
from PIL import Image, ImageDraw

TAU = math.tau
PHASES = [k * TAU / 4 for k in range(4)]  # 4 walk frames: stride, pass, stride, pass
INK = 0.75  # inner contour width between overlapping parts, in pixels
PATTERNS = {"1": ("s", "o"), "3": ("b", "k")}  # baked pattern cells: chain mail checker, rib stripes


class Rig:
    """Draws in grid units; k > 1 paints a figure designed on a small grid at k times the resolution."""

    def __init__(self, w: int = 32, h: int = 32, s: int = 8, k: int = 1) -> None:
        self.k = k
        self.w, self.h, self.s = w * k, h * k, s
        self.img = Image.new("L", (self.w * s, self.h * s), 0)
        self.d = ImageDraw.Draw(self.img)
        self.chars = ["."]
        self.g: list[list[str]] = []

    def _i(self, ch: str) -> int:
        if ch not in self.chars:
            self.chars.append(ch)
        return self.chars.index(ch)

    def _box(self, cx: float, cy: float, rx: float, ry: float) -> list[float]:
        s = self.s * self.k
        return [(cx - rx) * s, (cy - ry) * s, (cx + rx) * s - 1, (cy + ry) * s - 1]

    def ell(self, cx: float, cy: float, rx: float, ry: float, ch: str) -> None:
        self.d.ellipse(self._box(cx, cy, rx, ry), fill=self._i(ch))

    def cap(self, cx: float, cy: float, rx: float, ry: float, ch: str) -> None:
        """Upper half of an ellipse (helmets, domes)."""
        self.d.pieslice(self._box(cx, cy, rx, ry), 180, 360, fill=self._i(ch))

    def poly(self, pts: list, ch: str) -> None:
        s = self.s * self.k
        self.d.polygon([(x * s, y * s) for x, y in pts], fill=self._i(ch))

    def limb(self, a: tuple, b: tuple, wd: float, ch: str) -> None:
        s = self.s * self.k
        self.d.line([(a[0] * s, a[1] * s), (b[0] * s, b[1] * s)], fill=self._i(ch), width=max(1, round(wd * s)))
        for x, y in (a, b):
            self.ell(x, y, wd / 2, wd / 2, ch)

    # inked variants: a dark rim first, so every part reads against the one behind it
    def oell(self, cx: float, cy: float, rx: float, ry: float, ch: str) -> None:
        self.ell(cx, cy, rx + INK, ry + INK, "k")
        self.ell(cx, cy, rx, ry, ch)

    def ocap(self, cx: float, cy: float, rx: float, ry: float, ch: str) -> None:
        self.cap(cx, cy + INK * 0.5, rx + INK, ry + INK, "k")
        self.cap(cx, cy, rx, ry, ch)

    def olimb(self, a: tuple, b: tuple, wd: float, ch: str) -> None:
        self.limb(a, b, wd + 2 * INK, "k")
        self.limb(a, b, wd, ch)

    def opoly(self, pts: list, ch: str) -> None:
        mx = sum(x for x, _ in pts) / len(pts)
        my = sum(y for _, y in pts) / len(pts)
        grown = []
        for x, y in pts:
            dx, dy = x - mx, y - my
            n = math.hypot(dx, dy) or 1.0
            grown.append((x + dx / n * INK * 1.3, y + dy / n * INK * 1.3))
        self.poly(grown, "k")
        self.poly(pts, ch)

    def bake(self, cover: float = 0.42) -> None:
        """Hi-res index image -> char grid; a cell takes its most common shape when shapes cover enough of it."""
        a = np.asarray(self.img).reshape(self.h, self.s, self.w, self.s).transpose(0, 2, 1, 3).reshape(self.h, self.w, -1)
        counts = (a[..., None] == np.arange(len(self.chars))).sum(2)
        filled = counts[..., 1:].sum(-1) / (self.s * self.s)
        best = counts[..., 1:].argmax(-1) + 1
        self.g = [[self.chars[best[y, x]] if filled[y, x] >= cover else "." for x in range(self.w)] for y in range(self.h)]
        for y, row in enumerate(self.g):
            for x, ch in enumerate(row):
                if ch in PATTERNS:
                    a2, b2 = PATTERNS[ch]
                    row[x] = a2 if ((x + y) if ch == "1" else y) % 2 == 0 else b2

    def put(self, x: float, y: float, ch: str) -> None:
        k = self.k
        xi, yi = int(math.floor(x * k)), int(math.floor(y * k))
        for yy in range(yi, yi + k):
            for xx in range(xi, xi + k):
                if 0 <= xx < self.w and 0 <= yy < self.h:
                    self.g[yy][xx] = ch

    def line(self, a: tuple, b: tuple, ch: str) -> None:
        steps = max(1, int(max(abs(b[0] - a[0]), abs(b[1] - a[1])) * self.k + 0.5))
        for i in range(steps + 1):
            self.put(a[0] + (b[0] - a[0]) * i / steps, a[1] + (b[1] - a[1]) * i / steps, ch)

    def done(self) -> list[str]:
        g, w, h = self.g, self.w, self.h
        ring = [(x, y) for y in range(h) for x in range(w) if g[y][x] == "."
                and any(0 <= x + dx < w and 0 <= y + dy < h and g[y + dy][x + dx] not in ".k"
                        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))]
        for x, y in ring:
            g[y][x] = "k"
        return ["".join(r) for r in g]


def frames(fn, spec: dict) -> list[list[str]]:
    """The four walk poses of a figure; frame 0 doubles as the still sprite."""
    return [fn(spec, p) for p in PHASES]


def _lerp(a: tuple, b: tuple, t: float) -> tuple:
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)


# ---------------------------------------------------------------- humanoids (3/4 front view, 64 px)
HERO = {
    "sc": 1.0, "bulk": 1.0, "hunch": 0.0, "skin": "f", "eye": "k", "head": "human", "cyclops": False,
    "hair": "", "hair_style": "short", "beard": "", "helm": "none", "helm_c": "s",
    "top": "r", "chain": False, "trim": "", "sleeve": "", "pauldron": "", "bracer": "h",
    "belt": "h", "buckle": "l", "skirt": "r", "legs": "r", "knee": "s", "boots": "h",
    "cape": "", "robe": "", "tail": "",
    "weapon": "none", "offhand": "none", "shield": "", "orb": "m",
}


def hero(spec: dict, p: float) -> list[str]:
    """Stocky warrior seen from the front, turned a little to the right; legs stride, arms swing."""
    o = {**HERO, **spec}
    sc, bulk = o["sc"], o["bulk"]
    size = int(round(64 * sc / 2) * 2)
    r = Rig(size, size)
    cx, gy = size / 2, size - 2

    def T(x: float, y: float) -> tuple:  # design units (64 px figure, ground at 62) -> canvas
        return (cx + (x - 32) * sc, gy - (62 - y) * sc)

    sn = math.sin(p)
    bob, sway = -abs(sn) * 1.1, 0.5 * sn

    def B(x: float, y: float) -> tuple:  # upper body rides the bob and sways over the stepping foot
        return T(x + sway, y + bob)

    X = lambda x: 32 + (x - 32) * bulk  # widen about the centre line
    U = lambda v: v * sc
    hu = o["hunch"]
    hc = (33.0, 12.0 + hu)

    if o.get("wings"):  # valkyrie wings flap slowly with the stride
        for s_ in (-1, 1):
            fl = 1.5 * math.cos(p)
            root = B(32 + s_ * 4, 24)
            pts = [root, B(32 + s_ * 13, 10 - fl), B(32 + s_ * 26, 2 - fl * 2), B(32 + s_ * 23, 10 - fl),
                   B(32 + s_ * 25, 13 - fl), B(32 + s_ * 20, 18), B(32 + s_ * 22, 22), B(32 + s_ * 14, 26), B(32 + s_ * 7, 30)]
            r.opoly(pts, o["wings"])
            r.limb(B(32 + s_ * 6, 23), B(32 + s_ * 20, 7 - fl * 1.5), U(1.6), "g")
            for k in range(3):
                r.limb(B(32 + s_ * (10 + k * 4), 19 + k * 2), B(32 + s_ * (17 + k * 3), 13 + k * 3), U(0.9), "l")
    if o["cape"]:
        r.opoly([B(X(23), 21), B(X(41), 21), T(X(46) - sway * 2, 58), T(X(18) - sway * 2, 58)], o["cape"])
    if o["hair"] and o["hair_style"] in ("long", "braid") and o["helm"] not in ("hood",):
        r.oell(*B(hc[0] - 0.5, hc[1] + 6), U(6.5), U(8), o["hair"])
    if o["tail"]:
        r.olimb(B(32, 40), T(14 - sway * 4, 56), U(4), o["tail"])

    # legs, boots, knee plates (a serpent coils instead, a robe hides them)
    if o["head"] == "serpent":
        r.oell(*T(32 + sway, 57), U(14), U(5), o["legs"])
        r.olimb(B(32, 40), T(31, 54), U(10), o["legs"])
        r.olimb(T(44, 58), T(54 - sway * 3, 55), U(3.5), o["legs"])
        r.oell(*T(32 + sway, 54), U(9), U(2.2), o.get("belly", "b"))
    elif not o["robe"]:
        for side, hx, fx in ((-1, 27.5, 25.0), (1, 36.5, 39.0)):
            lift = 2.8 * max(0.0, sn * -side)
            hip = T(X(hx), 41 + bob * 0.5)
            knee = T(X(hx + side * 0.6), 50 - lift * 0.8)
            foot = T(X(fx), 59.5 - lift)
            r.olimb(hip, knee, U(6.2 * bulk), o["legs"])
            r.olimb(knee, foot, U(5.4 * bulk), o["legs"])
            if o["boots"]:
                r.olimb(T(X(fx), 54 - lift), foot, U(5.8 * bulk), o["boots"])
                r.oell(*T(X(fx + side * 1.4), 60.4 - lift), U(3.8 * bulk), U(1.9), o["boots"])
            if o["knee"]:
                r.oell(*knee, U(2.6 * bulk), U(2.4), o["knee"])

    # torso, mail, skirt or robe, belt
    if o["robe"]:
        for side, fx in ((-1, 26.0), (1, 38.0)):  # boots peek out under the hem
            lift = 2.0 * max(0.0, sn * -side)
            r.oell(*T(X(fx + side * 1.2), 60.2 - lift), U(3.6), U(2.0), o["boots"] or "h")
        hem = [B(X(23), 22), B(X(41), 22), T(X(45), 56)]
        for i, x in enumerate((42.0, 38.5, 35.0, 31.5, 28.0, 24.5, 21.5)):
            hem.append(T(X(x), 56.5 + (1.6 if i % 2 else 0) + 0.8 * sn * (1 if x > 32 else -1)))
        hem.append(T(X(19), 56))
        r.opoly(hem, o["robe"])
        if o["trim"]:
            r.poly([B(X(30.5), 40), B(X(34.5), 40), T(X(35), 55.5), T(X(30), 55.5)], o["trim"])
    r.opoly([B(X(22), 20), B(X(42), 20), B(X(40.5), 39), B(X(23.5), 39)], o["top"])
    if o["chain"]:
        r.poly([B(X(26), 23), B(X(38.5), 23), B(X(37.5), 36.5), B(X(27), 36.5)], "1")
    if o["trim"]:
        r.poly([B(X(29), 20), B(X(35.5), 20), B(X(33.3), 24), B(X(31.2), 24)], o["trim"])
    if o.get("apron"):
        r.opoly([B(X(27), 22), B(X(37.5), 22), B(X(38.5), 37), T(X(39), 52), T(X(34), 50), T(X(31), 53), T(X(26), 51), B(X(26), 37)], o["apron"])
    if o.get("strap"):  # bandolier across the chest
        r.olimb(B(X(24.5), 21.5), B(X(39.5), 36), U(1.6), o["strap"])
    if o["skirt"] and not o["robe"]:
        top_y, bot = 39, 47
        pts = [B(X(23), top_y), B(X(41), top_y)]
        for i, x in enumerate((43.0, 40.0, 37.5, 35.0, 32.0, 29.0, 26.5, 24.0, 21.0)):
            pts.append(T(X(x), bot + (2.5 if i % 2 == 0 else 0)))
        r.opoly(pts, o["skirt"])
    if o["belt"]:
        r.opoly([B(X(23), 36.8), B(X(41), 36.8), B(X(41), 40.4), B(X(23), 40.4)], o["belt"])
        if o["buckle"]:
            r.oell(*B(32.4, 38.6), U(2.6), U(2.3), o["buckle"])

    # arms (swing against the legs), weapons in the fists, then the fists over the hafts
    arm_c = o["sleeve"] or o["skin"]
    hands = {}
    for side in (-1, 1):
        swing = 1.6 * sn * side
        sh = B(32 + side * 10.5 * bulk, 23)
        el = B(32 + side * 14 * bulk, 31)
        hand = B(32 + side * 13.4 * bulk, 39 + swing)
        r.olimb(sh, el, U(5.2 * bulk), arm_c)
        r.olimb(el, hand, U(4.6 * bulk), arm_c)
        if o["bracer"]:
            r.olimb(_lerp(el, hand, 0.3), _lerp(el, hand, 0.8), U(5.0 * bulk), o["bracer"])
        if o["pauldron"]:
            r.oell(sh[0], sh[1] - U(0.6), U(4.6 * bulk), U(3.8), o["pauldron"])
        hands[side] = hand
    _weapon3(r, o["weapon"], hands[1], 1, sc, o, p)
    if o["shield"]:
        if o.get("spikes"):
            for k in range(8):
                a = k * TAU / 8
                r.olimb(hands[-1], (hands[-1][0] + math.cos(a) * U(8.6), hands[-1][1] + math.sin(a) * U(8.6)), U(1.4), "s")
        r.oell(*hands[-1], U(6.4), U(7.6), "g")
        r.ell(*hands[-1], U(5.2), U(6.4), o["shield"])
        r.oell(*hands[-1], U(1.6), U(1.6), "l")
    else:
        _weapon3(r, o["offhand"], hands[-1], -1, sc, o, p)
    for side in (-1, 1):
        if not (side < 0 and o["shield"]):
            r.oell(*hands[side], U(2.3 * bulk), U(2.3 * bulk), o["skin"] if o["sleeve"] != o["skin"] else arm_c)

    # head, hair, beard, helm
    r.olimb(B(33, 16 + hu), B(33, 21), U(5.5 * bulk), o["skin"])
    if o.get("scarf"):
        r.oell(*B(33, 20.5), U(5.6 * bulk), U(2.6), o["scarf"])
    kind = o["head"]
    hair, style = o["hair"], o["hair_style"]
    if hair and style in ("long", "braid") and o["helm"] != "hood":
        for s_ in (-1, 1):
            r.olimb(B(hc[0] + s_ * 5.0, hc[1] - 1), B(hc[0] + s_ * 6.2, hc[1] + 9), U(3.0), hair)
    if kind in ("human", "serpent"):
        r.oell(*B(*hc), U(5.6), U(6.4), o["skin"])
    elif kind == "skull":
        r.oell(*B(hc[0], hc[1] - 0.5), U(5.0), U(5.0), o["skin"])
        r.opoly([B(hc[0] - 3, hc[1] + 2.5), B(hc[0] + 3.4, hc[1] + 2.5), B(hc[0] + 2.4, hc[1] + 6.2), B(hc[0] - 2, hc[1] + 6.2)], o["skin"])
    elif kind == "beast":  # trolls: low, broad skull, heavy brow, underbite with tusks
        r.oell(*B(hc[0], hc[1] + 1.5), U(7.0), U(6.0), o["skin"])
        r.oell(*B(hc[0] + 0.4, hc[1] + 5.4), U(5.6), U(3.0), o["skin"])
        for dx in (-2.6, 3.2):
            r.opoly([B(hc[0] + dx - 0.8, hc[1] + 4.4), B(hc[0] + dx + 0.8, hc[1] + 4.4), B(hc[0] + dx, hc[1] + 1.6)], "b")
    elif kind == "bull":
        r.oell(*B(hc[0], hc[1]), U(6.0), U(5.6), o["skin"])
        r.oell(*B(hc[0] + 1, hc[1] + 4.2), U(3.8), U(2.8), "b")
        for s_ in (-1, 1):
            bx = hc[0] + s_ * 4.6
            r.opoly([B(bx - s_ * 1.2, hc[1] - 3), B(bx + s_ * 4.8, hc[1] - 9), B(bx + s_ * 2.6, hc[1] - 2.2)], "b")
    if hair and o["helm"] in ("none", "crown", "snakes"):
        r.cap(*B(hc[0] - 0.2, hc[1] - 2.0), U(6.0), U(5.0), hair)
    if style == "braid" and hair:
        r.olimb(B(hc[0] + 5, hc[1] + 2), B(hc[0] + 7, hc[1] + 15), U(2.2), hair)
    if o.get("goggles"):
        r.opoly([B(hc[0] - 5.6, hc[1] - 3.6), B(hc[0] + 5.6, hc[1] - 3.6), B(hc[0] + 5.6, hc[1] - 2.2), B(hc[0] - 5.6, hc[1] - 2.2)], "r")
        for dx in (-2.2, 2.0):
            r.oell(*B(hc[0] + dx, hc[1] - 3.2), U(1.6), U(1.4), "a")
    _helm(r, o, B, hc, U, p)
    if o["beard"]:
        r.opoly([B(hc[0] - 5.0, hc[1] + 2.6), B(hc[0] + 5.2, hc[1] + 2.6), B(hc[0] + 4.4, hc[1] + 9.5),
                 B(hc[0] + 0.4, hc[1] + 13.5), B(hc[0] - 4.0, hc[1] + 9.5)], o["beard"])
        r.poly([B(hc[0] - 1.4, hc[1] + 4.4), B(hc[0] + 2.0, hc[1] + 4.4), B(hc[0] + 1.4, hc[1] + 5.4), B(hc[0] - 0.8, hc[1] + 5.4)], "k")
    if o.get("mask"):
        r.opoly([B(hc[0] - 5.0, hc[1] + 1.6), B(hc[0] + 5.2, hc[1] + 1.6), B(hc[0] + 4.0, hc[1] + 6.4), B(hc[0] - 3.8, hc[1] + 6.4)], o["mask"])

    r.bake()
    ey = hc[1] + 0.6
    if kind == "skull":
        for ex in (hc[0] - 2.4, hc[0] + 1.6):
            r.put(*B(ex, ey - 1), "k")
            r.put(*B(ex + 1, ey - 1), "k")
            r.put(*B(ex + 0.5, ey), o["eye"])
    elif o["cyclops"]:
        r.put(*B(hc[0] - 0.4, ey), o["eye"])
        r.put(*B(hc[0] + 0.6, ey), o["eye"])
        r.put(*B(hc[0], ey - 1.2), "k")
    else:
        lift = 1.0 if kind == "beast" else 0.0
        for ex in (hc[0] - 2.2, hc[0] + 2.0):
            r.put(*B(ex, ey + lift), o["eye"])
            r.put(*B(ex - 0.6, ey - 1.1 + lift), "k")  # brow
            r.put(*B(ex + 0.6, ey - 1.1 + lift), "k")
        if kind in ("human", "serpent") and not o["beard"]:
            r.put(*B(hc[0] + 0.3, hc[1] + 3.6), "k")
    return r.done()


def _helm(r: Rig, o: dict, B, hc: tuple, U, p: float) -> None:
    helm, c = o["helm"], o["helm_c"]
    if helm in ("wing", "horn", "crest", "cap"):
        r.ocap(*B(hc[0], hc[1] - 0.4), U(6.0), U(6.4), c)
        r.opoly([B(hc[0] - 6.2, hc[1] - 1.4), B(hc[0] + 6.2, hc[1] - 1.4), B(hc[0] + 6.2, hc[1] + 0.2), B(hc[0] - 6.2, hc[1] + 0.2)], c)
        r.poly([B(hc[0] + 0.1, hc[1] - 1), B(hc[0] + 1.3, hc[1] - 1), B(hc[0] + 1.1, hc[1] + 3), B(hc[0] + 0.3, hc[1] + 3)], c)
    if helm == "wing":
        for s_ in (-1, 1):
            bx = hc[0] + s_ * 5.4
            r.opoly([B(bx, hc[1] - 2), B(bx + s_ * 7, hc[1] - 10), B(bx + s_ * 5, hc[1] - 5.5),
                     B(bx + s_ * 7.5, hc[1] - 5), B(bx + s_ * 1, hc[1] + 0.5)], "w")
    elif helm == "horn":
        for s_ in (-1, 1):
            bx = hc[0] + s_ * 5.2
            r.opoly([B(bx - s_ * 0.5, hc[1] - 3.6), B(bx + s_ * 4.8, hc[1] - 6), B(bx + s_ * 5.6, hc[1] - 11),
                     B(bx + s_ * 2.4, hc[1] - 6.8), B(bx - s_ * 0.6, hc[1] - 1.2)], "b")
    elif helm == "crest":
        r.oell(*B(hc[0] - 0.5, hc[1] - 7.4), U(5.6), U(2.4), "c")
    elif helm == "hood":
        r.oell(*B(hc[0], hc[1] - 0.6), U(6.8), U(7.4), c)
        r.opoly([B(hc[0] - 6.6, hc[1] + 2), B(hc[0] + 6.6, hc[1] + 2), B(hc[0] + 9, hc[1] + 10), B(hc[0] - 9, hc[1] + 10)], c)
        r.ell(*B(hc[0] + 0.4, hc[1] + 1.2), U(4.4), U(5.0), "O")
        r.ell(*B(hc[0] + 0.6, hc[1] + 2.0), U(3.8), U(3.8), o["skin"])
        if o["hair"]:  # strands framing the face inside the hood
            for s_ in (-1, 1):
                r.limb(B(hc[0] + 0.6 + s_ * 3.4, hc[1] - 0.5), B(hc[0] + 0.6 + s_ * 3.8, hc[1] + 7), U(1.5), o["hair"])
    elif helm == "hat":
        r.oell(*B(hc[0], hc[1] - 4.2), U(10.5), U(2.2), c)
        r.ocap(*B(hc[0], hc[1] - 4.6), U(5.4), U(4.6), c)
    elif helm == "crown":
        r.opoly([B(hc[0] - 5, hc[1] - 4), B(hc[0] + 5, hc[1] - 4), B(hc[0] + 5.4, hc[1] - 9), B(hc[0] + 2.6, hc[1] - 6.4),
                 B(hc[0], hc[1] - 10), B(hc[0] - 2.6, hc[1] - 6.4), B(hc[0] - 5.4, hc[1] - 9)], c)
    elif helm == "snakes":
        for k in range(7):
            a = -math.pi + 0.2 + k * (math.pi - 0.4) / 6
            tip = B(hc[0] + math.cos(a) * 10, hc[1] + math.sin(a) * 9.5 + math.sin(p + k) * 1.2)
            r.olimb(B(hc[0] + math.cos(a) * 4.5, hc[1] + math.sin(a) * 4.5), tip, U(1.9), c)
            r.oell(*tip, U(1.5), U(1.3), c)
    elif helm == "circlet":  # Loki: gold band with long curled horns
        r.opoly([B(hc[0] - 5.6, hc[1] - 3.4), B(hc[0] + 5.6, hc[1] - 3.4), B(hc[0] + 5.4, hc[1] - 1.8), B(hc[0] - 5.4, hc[1] - 1.8)], c)
        for s_ in (-1, 1):
            bx = hc[0] + s_ * 2.2
            r.opoly([B(bx - s_ * 0.8, hc[1] - 3.4), B(bx + s_ * 1.4, hc[1] - 3.4), B(bx + s_ * 3.6, hc[1] - 9),
                     B(bx + s_ * 1.6, hc[1] - 12.5), B(bx + s_ * 2.2, hc[1] - 8.6)], c)
    elif helm == "jester":
        for s_ in (-1, 1):
            tip = B(hc[0] + s_ * 10, hc[1] - 6 + math.sin(p) * s_)
            r.opoly([B(hc[0] - 5.4, hc[1] - 2), B(hc[0] + 5.4, hc[1] - 2), tip], c if s_ < 0 else "Z")
            r.oell(*tip, U(1.5), U(1.5), "g")


def _weapon3(r: Rig, kind: str, hand: tuple, side: int, sc: float, o: dict, p: float) -> None:
    """Weapon held in a fist at canvas point hand; side +1 is the figure's right on screen (blades point outward)."""
    hx, hy = hand
    U = lambda v: v * sc
    up = lambda dx, dy: (hx + U(dx) * side, hy + U(dy))
    if kind == "axe":
        r.olimb(up(0.4, 6), up(-0.6, -14), U(1.9), "h")
        t = up(-0.6, -11)
        r.opoly([(t[0], t[1] - U(3.5)), up(6.8, -17), up(8.2, -10), up(6.2, -6.5), (t[0], t[1] + U(1.5))], "l")
        r.poly([up(5.6, -15.5), up(7.6, -16), up(8.6, -10.2), up(7.4, -8)], "s")
        r.opoly([(t[0], t[1] - U(2)), up(-3.6, -13), up(-3.4, -9.6), (t[0], t[1] + U(0.6))], "s")
    elif kind == "spear":
        r.olimb(up(-0.6, 12), up(0.8, -26), U(1.7), "h")
        r.opoly([up(0.8, -24.5), up(2.6, -27), up(1.2, -33), up(-0.8, -27)], "l")
    elif kind == "hammer":
        r.olimb(up(0, 6), up(0, -12), U(2.0), "h")
        r.opoly([up(-4.6, -16), up(5.4, -16), up(5.4, -10.4), up(-4.6, -10.4)], "T")
        r.poly([up(-4.0, -15.4), up(4.6, -15.4), up(4.6, -14.4), up(-4.0, -14.4)], "t")
    elif kind == "club":
        r.olimb(up(0, 5), up(1.4, -9), U(2.6), "h")
        r.olimb(up(1.4, -9), up(2.8, -17), U(5.2), "h")
        for dx, dy in ((0.0, -12), (4.4, -14), (1.6, -17.8)):
            r.oell(*up(dx, dy), U(0.9), U(0.9), "b")
    elif kind == "staff":
        r.olimb(up(0, 20), up(0, -21), U(1.8), "h")
        r.oell(*up(0, -23.5), U(2.9), U(2.9), o["orb"])
    elif kind in ("sword", "dagger"):
        n = 17 if kind == "sword" else 8
        r.olimb(up(0.4, -1.5), up(2.4, -1.5 - n), U(2.6 if kind == "sword" else 2.2), "l")
        r.olimb(up(-2.4, -1.4), up(3.2, -1.6), U(1.5), "g")
        r.oell(*up(-0.2, 2.6), U(1.2), U(1.2), "g")
    elif kind == "scythe":
        r.olimb(up(-0.6, 14), up(0.6, -22), U(1.8), "h")
        r.opoly([up(0.6, -22.5), up(-6, -24), up(-14, -20), up(-8, -21.4), up(0.6, -20)], "l")
    elif kind == "trident":
        r.olimb(up(-0.6, 14), up(0.6, -22), U(1.7), "h")
        r.olimb(up(-2.8, -22), up(3.8, -22), U(1.5), "l")
        for dx in (-2.8, 0.6, 3.8):
            r.olimb(up(dx, -22), up(dx, -27.5), U(1.3), "l")
    elif kind == "chain":
        for k in range(7):
            a = 0.35 + k * 0.32 + math.sin(p) * 0.15
            r.oell(*up(math.sin(a) * k * 1.9, math.cos(a) * k * 1.9), U(1.0), U(1.0), "l" if k % 2 else "s")
    elif kind == "shovel":
        r.olimb(up(-0.4, 14), up(0.6, -20), U(1.8), "h")
        r.olimb(up(-1.6, -21), up(2.8, -21), U(1.4), "s")
        r.opoly([up(-1.8, 14), up(2.2, 14), up(3.4, 21), up(0.2, 25), up(-3.0, 21)], "l")
    elif kind == "oar":
        r.olimb(up(0, -20), up(0, 12), U(1.8), "h")
        r.opoly([up(-1.8, 11), up(1.8, 11), up(2.6, 22), up(0, 25), up(-2.6, 22)], "h")
    elif kind == "harpoon":
        r.olimb(up(-0.8, 14), up(0.8, -24), U(1.7), "h")
        r.opoly([up(0.8, -23), up(3.4, -25), up(1.2, -31), up(-1.6, -25)], "l")
        for s_ in (-1, 1):
            r.olimb(up(0.8, -24), up(0.8 + s_ * 3.4, -21), U(1.2), "l")
    elif kind == "kris":  # curved dagger with a green rune glow
        r.opoly([up(0, -1.5), up(2.4, -2.5), up(4.6, -9), up(3.6, -14), up(1.6, -8)], "l")
        r.poly([up(1.6, -3.5), up(2.6, -4), up(3.6, -9), up(2.8, -10)], "e")
        r.olimb(up(-2, -1.2), up(2.8, -1.8), U(1.4), "g")
    elif kind == "lantern":
        r.olimb(up(0, 0), up(0, 3), U(0.8), "s")
        r.opoly([up(-2.4, 3), up(2.4, 3), up(2.8, 6), up(2.4, 10), up(-2.4, 10), up(-2.8, 6)], "g")
        r.ell(*up(0, 6.6), U(1.7), U(2.6), "m")
    elif kind == "net":
        for k in range(5):
            r.olimb(up(-1.5 + k * 1.2, 1), up(-4 + k * 2.6 + math.sin(p + k) * 0.6, 13), U(0.8), "h")
        for dy in (5, 9):
            r.olimb(up(-2.8, dy), up(4.2, dy), U(0.7), "h")
        for dx in (-3.5, 0.5, 4.5):
            r.oell(*up(dx, 13.5), U(0.9), U(0.9), "s")
    elif kind == "claws":
        for dx in (-1.6, 0, 1.6):
            r.olimb(up(dx, 1), up(dx * 1.3 + 0.6, 6), U(0.9), "b")
    elif kind == "flame":
        r.oell(*up(0, -4.5), U(3.0), U(3.6), "a")
        r.ell(*up(0, -4), U(1.8), U(2.4), "y")
        r.ell(*up(0.3, -6.6), U(1.0), U(1.4), "g")


# ---------------------------------------------------------------- beasts
BEAST = {"w": 32, "h": 32, "k": 2, "body": "o", "dark": "O", "belly": "", "eye": "y", "mane": "", "teeth": "w", "tail": True}


def quad(spec: dict, p: float) -> list[str]:
    """Wolf-like runner facing right: diagonal legs move together (trot)."""
    o = {**BEAST, **spec}
    r = Rig(o["w"], o["h"], k=o["k"])
    by = 17.5 + abs(math.sin(p)) * 0.6
    if o["tail"]:
        r.limb((7.5, by - 1), (2.5, by - 4 + math.sin(p) * 1.5), 2.0, o["dark"])
    for x, ph, back in ((10, math.pi, True), (21, 0.0, True), (12, 0.0, False), (23, math.pi, False)):
        a = p + ph
        lift = 1.6 * max(0.0, math.cos(a))
        knee = (x + 0.6 + 1.2 * math.sin(a), by + 5 - lift * 0.5)
        ch = o["dark"] if back else o["body"]
        r.limb((x, by + 1), knee, 2.4, ch)
        r.limb(knee, (x + 2.6 * math.sin(a), 27.6 - lift), 1.8, ch)
    r.ell(16.5, by, 9.5, 4.6, o["body"])
    if o["belly"]:
        r.ell(16.5, by + 2.2, 7, 2.0, o["belly"])
    if o["mane"]:
        r.ell(22.5, by - 2, 4.5, 4.5, o["mane"])
    r.ell(26.2, by - 3.2, 3.6, 3.2, o["body"])  # head
    r.poly([(27, by - 4.6), (31.6, by - 2.6), (31.4, by - 0.6), (27.4, by - 0.8)], o["body"])  # snout
    r.poly([(24.6, by - 5.6), (25.4, by - 9.6), (27.4, by - 6.0)], o["dark"])  # ear
    r.bake()
    r.put(27, by - 4.2, o["eye"])
    r.put(31, by - 0.8, o["teeth"])
    r.put(29.5, by - 0.8, o["teeth"])
    return r.done()


def flyer(spec: dict, p: float) -> list[str]:
    """Bird or bat facing right: wings sweep up and down over the frames."""
    o = {**BEAST, "w": 32, "h": 24, "bat": False, "beak": "a", **spec}
    r = Rig(o["w"], o["h"], k=o["k"])
    up = math.cos(p)  # 1 wings high, -1 low
    cy = 12 + up * 0.8
    tip_y = cy - 9 * up
    if o["bat"]:
        for s_, ch in ((-1, o["dark"]), (1, o["body"])):
            r.poly([(15, cy - 1), (15 + s_ * 6, tip_y - 1), (15 + s_ * 13, tip_y + 1), (15 + s_ * 11, cy + 2 - up),
                    (15 + s_ * 8, cy + 1 - up * 2), (15 + s_ * 5, cy + 2)], ch)
        r.ell(15.5, cy + 1, 3.2, 3.8, o["body"])
        r.poly([(14, cy - 2), (13.4, cy - 6), (15.4, cy - 3)], o["body"])
        r.poly([(17, cy - 2), (17.6, cy - 6), (15.8, cy - 3)], o["body"])
    else:
        r.poly([(8, cy + 1), (1, cy - 1 + up), (2, cy + 3), (8, cy + 3)], o["dark"])  # tail
        r.poly([(13, cy - 1), (8 - up, tip_y), (4, tip_y + 2), (12, cy + 2)], o["dark"])  # far wing
        r.ell(15, cy + 1.2, 7.5, 3.6, o["body"])
        r.ell(22.5, cy - 1.4, 3.2, 3.0, o["body"])
        r.poly([(25, cy - 2.4), (30.5, cy - 0.6), (25, cy + 0.4)], o["beak"])
        r.poly([(14, cy), (12 + up * 2, tip_y - 1), (7, tip_y + 1), (17, cy + 2)], o["body"])  # near wing
    r.bake()
    if o["bat"]:
        r.put(14, cy, o["eye"])
        r.put(17, cy, o["eye"])
    else:
        r.put(23, cy - 2, o["eye"])
        r.line((16, cy + 5), (15, cy + 6.5), "k")
        r.line((18, cy + 5), (18, cy + 6.5), "k")
    return r.done()


def spider(spec: dict, p: float) -> list[str]:
    """Eight legs in two alternating sets of four."""
    o = {**BEAST, **spec}
    r = Rig(o["w"], o["h"], k=o["k"])
    by = 18 + abs(math.sin(p)) * 0.4
    for k in range(8):
        side = 1 if k < 4 else -1
        j = k % 4
        a = p + (math.pi if (j % 2) ^ (side < 0) else 0.0)
        lift = 1.4 * max(0.0, math.cos(a))
        bx = 13 + j * 2.2
        knee = (bx + side * 2 + (j - 1.5) * 2.4, by - 6 - lift)
        foot = (bx + (j - 1.5) * 4.6 + 1.6 * math.sin(a), 27.5 - lift * 0.5)
        ch = o["body"] if side > 0 else o["dark"]
        r.limb((bx, by), knee, 1.4, ch)
        r.limb(knee, foot, 1.2, ch)
    r.ell(10.5, by - 0.5, 6.5, 5.2, o["dark"])  # abdomen
    if o["belly"]:
        r.ell(9.5, by - 2, 2.5, 2.0, o["belly"])
    r.ell(19, by + 0.5, 4.2, 3.4, o["body"])  # head
    r.bake()
    for x in (20, 22):
        r.put(x, by - 1, o["eye"])
    r.put(21, by, o["eye"])
    return r.done()


# ---------------------------------------------------------------- the cast
# name -> (rig function, spec). Realm variants that only swap colours stay in make_art.RECOLOR.
TROLL = {"sc": 1.3, "bulk": 1.3, "head": "beast", "skin": "t", "top": "t", "skirt": "r", "belt": "h", "buckle": "b",
         "legs": "T", "knee": "", "boots": "T", "bracer": "r", "eye": "y", "weapon": "club", "hunch": 2.0}
FIGURES = {
    "sigrun": (hero, {"hair": "g", "hair_style": "braid", "helm": "wing", "helm_c": "l", "wings": "n", "top": "l",
                      "chain": True, "trim": "g", "sleeve": "", "pauldron": "l", "bracer": "l", "skirt": "u", "legs": "f",
                      "knee": "l", "boots": "s", "belt": "h", "buckle": "g", "weapon": "spear", "shield": "s"}),
    "ulf": (hero, {"bulk": 1.12, "hair": "a", "hair_style": "long", "beard": "a", "top": "r", "chain": True,
                   "pauldron": "s", "skirt": "r", "knee": "s", "weapon": "axe", "offhand": "axe"}),
    "kassia": (hero, {"hair": "n", "hair_style": "long", "helm": "hood", "helm_c": "t", "top": "V", "robe": "t",
                      "trim": "b", "sleeve": "t", "pauldron": "r", "bracer": "r", "belt": "h", "buckle": "b",
                      "cape": "O", "weapon": "staff", "orb": "m", "offhand": "lantern"}),
    "nikos": (hero, {"helm": "hood", "helm_c": "O", "beard": "n", "top": "O", "chain": True, "sleeve": "O", "skirt": "O",
                     "legs": "r", "knee": "", "boots": "r", "strap": "h", "belt": "h", "buckle": "g",
                     "weapon": "oar", "offhand": "lantern"}),
    "ragna": (hero, {"helm": "hood", "helm_c": "r", "mask": "o", "top": "r", "sleeve": "r", "bracer": "h", "skirt": "r",
                     "legs": "Z", "knee": "", "boots": "h", "cape": "O", "strap": "h", "buckle": "s",
                     "weapon": "dagger", "offhand": "dagger"}),
    "brokk": (hero, {"sc": 0.88, "bulk": 1.3, "hair": "a", "beard": "a", "goggles": True, "top": "s", "chain": True,
                     "apron": "h", "pauldron": "o", "skirt": "", "legs": "Z", "bracer": "h", "knee": "o",
                     "weapon": "hammer", "shield": "o", "spikes": True}),
    "mara": (hero, {"helm": "hood", "helm_c": "Z", "skin": "f", "hair": "l", "scarf": "O", "top": "r", "chain": True,
                    "sleeve": "Z", "skirt": "r", "legs": "Z", "knee": "", "boots": "h", "strap": "h", "buckle": "s",
                    "weapon": "shovel", "offhand": "lantern"}),
    "theron": (hero, {"helm": "hood", "helm_c": "h", "beard": "l", "top": "t", "chain": True, "sleeve": "", "pauldron": "r",
                      "bracer": "h", "skirt": "t", "legs": "Z", "knee": "", "boots": "h", "strap": "h",
                      "weapon": "harpoon", "offhand": "net"}),
    "loki": (hero, {"helm": "circlet", "helm_c": "g", "hair": "a", "hair_style": "long", "eye": "e", "scarf": "Z",
                    "top": "h", "chain": True, "pauldron": "g", "sleeve": "", "bracer": "h", "cape": "Z", "skirt": "Z",
                    "legs": "Z", "knee": "", "boots": "h", "buckle": "s", "weapon": "kris", "offhand": "kris"}),
    "draugr": (hero, {"skin": "z", "eye": "e", "helm": "cap", "helm_c": "s", "top": "r", "chain": True, "pauldron": "o",
                      "skirt": "r", "legs": "Z", "knee": "", "boots": "O", "bracer": "o", "weapon": "sword", "hunch": 1.0}),
    "skelett": (hero, {"head": "skull", "skin": "b", "eye": "e", "top": "3", "sleeve": "b", "bulk": 0.72, "bracer": "",
                       "belt": "r", "buckle": "", "skirt": "", "legs": "b", "knee": "", "boots": "b", "weapon": "sword"}),
    "ghul": (hero, {"sc": 0.95, "skin": "z", "eye": "y", "hunch": 4.0, "top": "Z", "bracer": "", "belt": "", "skirt": "V",
                    "legs": "V", "knee": "", "boots": "z", "weapon": "claws", "offhand": "claws"}),
    "gorgone": (hero, {"head": "serpent", "skin": "l", "eye": "e", "helm": "snakes", "helm_c": "z", "top": "s",
                       "pauldron": "g", "belt": "g", "buckle": "e", "legs": "Z", "belly": "z", "bracer": "g"}),
    "troll": (hero, TROLL),
    "minotaur": (hero, {**TROLL, "head": "bull", "skin": "h", "top": "h", "legs": "r", "boots": "O", "weapon": "axe",
                        "hunch": 0.0, "buckle": "l"}),
    "zyklop": (hero, {**TROLL, "skin": "b", "top": "b", "legs": "s", "boots": "b", "cyclops": True, "eye": "c"}),
    "grabwolf": (quad, {"body": "o", "dark": "O"}),
    "raven": (flyer, {"body": "O", "dark": "o", "beak": "l"}),
    "fledermaus": (flyer, {"body": "O", "dark": "o", "bat": True}),
    "spinne": (spider, {"body": "d", "dark": "O"}),
}
