"""Vector figure rig in the Dungeon Crawler style: shapes are painted on a supersampled index image,
baked to a palette char grid (majority per cell), detailed at low res and ringed with a 'k' outline.
Every figure is a function of a walk phase, so walk strips are real poses, not shifted pixels."""
import math

import numpy as np
from PIL import Image, ImageDraw

TAU = math.tau
# near-arm sleeve shade so the arm reads against a torso of the same colour
SLEEVE = {"s": "l", "d": "s", "o": "d", "O": "o", "r": "h", "h": "r", "c": "C", "C": "c", "v": "V", "V": "v",
          "z": "Z", "Z": "z", "u": "t", "t": "T", "T": "t", "b": "w", "a": "h", "f": "n", "n": "f"}
PHASES = [k * TAU / 4 for k in range(4)]  # 4 walk frames: pass, stride, pass, stride


class Rig:
    def __init__(self, w: int = 32, h: int = 32, s: int = 8) -> None:
        self.w, self.h, self.s = w, h, s
        self.img = Image.new("L", (w * s, h * s), 0)
        self.d = ImageDraw.Draw(self.img)
        self.chars = ["."]
        self.g: list[list[str]] = []

    def _i(self, ch: str) -> int:
        if ch not in self.chars:
            self.chars.append(ch)
        return self.chars.index(ch)

    def _box(self, cx: float, cy: float, rx: float, ry: float) -> list[float]:
        s = self.s
        return [(cx - rx) * s, (cy - ry) * s, (cx + rx) * s - 1, (cy + ry) * s - 1]

    def ell(self, cx: float, cy: float, rx: float, ry: float, ch: str) -> None:
        self.d.ellipse(self._box(cx, cy, rx, ry), fill=self._i(ch))

    def cap(self, cx: float, cy: float, rx: float, ry: float, ch: str) -> None:
        """Upper half of an ellipse (helmets, domes)."""
        self.d.pieslice(self._box(cx, cy, rx, ry), 180, 360, fill=self._i(ch))

    def poly(self, pts: list, ch: str) -> None:
        self.d.polygon([(x * self.s, y * self.s) for x, y in pts], fill=self._i(ch))

    def limb(self, a: tuple, b: tuple, wd: float, ch: str) -> None:
        s = self.s
        self.d.line([(a[0] * s, a[1] * s), (b[0] * s, b[1] * s)], fill=self._i(ch), width=max(1, round(wd * s)))
        for x, y in (a, b):
            self.ell(x, y, wd / 2, wd / 2, ch)

    def bake(self, cover: float = 0.42) -> None:
        """Hi-res index image -> char grid; a cell takes its most common shape when shapes cover enough of it."""
        a = np.asarray(self.img).reshape(self.h, self.s, self.w, self.s).transpose(0, 2, 1, 3).reshape(self.h, self.w, -1)
        counts = (a[..., None] == np.arange(len(self.chars))).sum(2)
        filled = counts[..., 1:].sum(-1) / (self.s * self.s)
        best = counts[..., 1:].argmax(-1) + 1
        self.g = [[self.chars[best[y, x]] if filled[y, x] >= cover else "." for x in range(self.w)] for y in range(self.h)]

    def put(self, x: float, y: float, ch: str) -> None:
        xi, yi = int(math.floor(x)), int(math.floor(y))
        if 0 <= xi < self.w and 0 <= yi < self.h:
            self.g[yi][xi] = ch

    def line(self, a: tuple, b: tuple, ch: str) -> None:
        steps = max(1, int(max(abs(b[0] - a[0]), abs(b[1] - a[1])) + 0.5))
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


# ---------------------------------------------------------------- humanoids
HUMAN = {
    "w": 32, "h": 32, "sc": 1.0, "bulk": 1.0, "lean": 0.0,
    "skin": "f", "eye": "k", "hair": "", "hair_style": "short", "beard": "",
    "top": "s", "trim": "", "arm": "", "legs": "d", "legs2": "O", "boots": "r", "belt": "r",
    "cape": "", "robe": "", "helm": "none", "helm_c": "s", "head": "human",
    "weapon": "none", "shield": "", "tail": "",
}


def human(spec: dict, p: float) -> list[str]:
    o = {**HUMAN, **spec}
    sc, bulk = o["sc"], o["bulk"]
    r = Rig(o["w"], o["h"])
    cx0 = o["w"] / 2 - 1

    def T(x: float, y: float) -> tuple:  # rig units (32 high, ground 31) -> canvas
        return (cx0 + (x - 15) * sc, o["h"] - (32 - y) * sc)

    bob = -abs(math.cos(p)) * 0.9 + 0.45
    lean = o["lean"]

    def B(x: float, y: float) -> tuple:  # body point: bob and forward lean above the hips
        k = max(0.0, (21 - y) / 14)
        return T(x + lean * k, y + bob * (1 if y < 21 else 0.5))

    def L(x: float, y: float) -> tuple:
        return T(x, y)

    hip = (15.0, 20.5)
    W = lambda v: v * sc
    if o["cape"]:  # trails behind
        sw = 1.0 + 0.8 * abs(math.sin(p))
        r.poly([B(12.6, 12), B(15, 12), B(11.5 - sw, 27.5), B(8.6 - sw, 26.5)], o["cape"])
    if o["tail"]:
        r.limb(B(12, 19), B(7.5, 23 + math.sin(p) * 1.2), W(1.6), o["tail"])
    if o["head"] != "serpent":  # legs: back leg first, darker
        for back in (True, False):
            pl = p + (math.pi if back else 0.0)
            lift = 1.5 * max(0.0, math.cos(pl))
            fx = hip[0] + 3.4 * math.sin(pl) + (0.6 if back else 0.0)
            fy = 30.6 - lift
            knee = (hip[0] + 1.7 * math.sin(pl) + 1.1 + (0.4 if back else 0.0), 25.5 - lift * 0.6)
            ch = o["legs2"] if back else o["legs"]
            r.limb(L(hip[0] + (0.6 if back else -0.4), hip[1]), L(*knee), W(2.7 * bulk), ch)
            r.limb(L(*knee), L(fx, fy), W(2.3 * bulk), ch)
            if o["boots"]:
                r.ell(*L(fx + 0.7, fy + 0.1), W(1.7 * bulk), W(1.0), o["boots"])
    else:  # snake body: coils behind, tip sways
        sway = math.sin(p) * 1.3
        r.limb(B(15, 19), L(14, 27), W(4.2), o["legs"])
        r.limb(L(14, 27), L(9 + sway, 30), W(3.4), o["legs"])
        r.limb(L(9 + sway, 30), L(4 + sway * 1.5, 28.5), W(2.2), o["legs"])
        r.ell(*L(17, 29.5), W(4.5), W(2.0), o["legs2"])
    sh = (15.0, 13.2)
    arm = o["arm"] or SLEEVE.get(o["top"], o["top"])
    far = o["legs2"] if not o["arm"] else arm
    brute = bulk >= 1.4  # trolls: hunched barrel torso, long knuckle-dragging arms
    bh = (sh[0] - 2.6 * math.sin(p) - 0.5, 22.0 if brute else 19.0)
    el = ((sh[0] + bh[0]) / 2 - 0.4, 17.5 if brute else 16.2)
    aw = 1.5 if brute else 1.0
    r.limb(B(*sh), B(*el), W(2.0 * bulk * aw / 1.2 if brute else 2.0 * bulk), far)
    r.limb(B(*el), B(*bh), W(1.8 * bulk * aw / 1.2 if brute else 1.8 * bulk), far)
    hw = 3.4 * bulk
    if brute:
        r.ell(*B(15, 16), W(hw * 0.95), W(5.6), o["top"])
        r.ell(*B(15.5, 12.6), W(hw * 0.8), W(3.2), o["top"])
    else:
        r.poly([B(15 - hw, 11.8), B(15 + hw, 11.8), B(15 + hw * 0.9, 21), B(15 - hw * 0.9, 21)], o["top"])
    if o["trim"]:
        r.poly([B(15.2, 12.5), B(15 + hw * 0.95, 12.5), B(15 + hw * 0.85, 21.5), B(15.5, 21.5)], o["trim"])
    if o["robe"]:
        r.poly([B(15 - hw, 13), B(15 + hw, 13), L(15 + hw + 2.2, 30.8), L(15 - hw - 2.4, 30.8)], o["robe"])
        if o["trim"]:
            r.poly([L(15 + hw + 2.0, 29.6), L(15 - hw - 2.2, 29.6), L(15 - hw - 2.4, 30.8), L(15 + hw + 2.2, 30.8)], o["trim"])
    elif o["belt"]:
        r.poly([B(15 - hw * 0.95, 19.4), B(15 + hw * 0.95, 19.4), B(15 + hw * 0.93, 20.6), B(15 - hw * 0.93, 20.6)], o["belt"])
    hc = (19.0, 10.4) if brute else (15.6 + 0.6 * bulk, 7.3)
    hr = 3.3
    if o["hair"] and o["hair_style"] in ("long", "braid"):
        r.ell(*B(hc[0] - 1.6, hc[1] + 1.2), W(2.8), W(3.6), o["hair"])
        if o["hair_style"] == "braid":
            r.limb(B(hc[0] - 2.6, hc[1] + 3), B(hc[0] - 3.6, 15.5), W(1.5), o["hair"])
    if o["head"] in ("human", "serpent"):
        r.ell(*B(*hc), W(hr), W(hr * 1.05), o["skin"])
    elif o["head"] == "skull":
        r.ell(*B(hc[0], hc[1] - 0.3), W(hr), W(hr * 0.95), o["skin"])
        r.poly([B(hc[0] - 1.5, hc[1] + 1.5), B(hc[0] + 3, hc[1] + 1.5), B(hc[0] + 2.6, hc[1] + 4), B(hc[0] - 0.8, hc[1] + 4)], o["skin"])
    elif o["head"] == "bull":
        r.ell(*B(hc[0] + 0.6, hc[1]), W(hr * 1.1), W(hr), o["skin"])
        r.ell(*B(hc[0] + 3.4, hc[1] + 1.6), W(2.2), W(1.8), o["skin"])
        for s_ in (-1, 1):  # horns
            bx = hc[0] + s_ * 2.4
            r.poly([B(bx - 0.9, hc[1] - 1.6), B(bx + s_ * 3.4, hc[1] - 5.6), B(bx + s_ * 1.2 + 0.6, hc[1] - 1.2)], "b")
    elif o["head"] == "beast":  # trolls: low, wide skull with a jutting jaw
        r.ell(*B(hc[0] + 0.5, hc[1] + 1.2), W(hr * 1.15), W(hr * 0.95), o["skin"])
        r.ell(*B(hc[0] + 2.6, hc[1] + 3.0), W(2.4), W(1.6), o["skin"])
    if o["hair"] and o["helm"] in ("none", "crown", "snakes"):
        r.cap(*B(hc[0] - 0.9, hc[1] - 0.8), W(hr + 0.3), W(hr - 0.3), o["hair"])
    if o["beard"]:
        r.poly([B(hc[0] - 0.2, hc[1] + 1.2), B(hc[0] + 3.6, hc[1] + 1.2), B(hc[0] + 2.8, hc[1] + 6.2), B(hc[0] + 0.4, hc[1] + 6.8)], o["beard"])
    helm, hcol = o["helm"], o["helm_c"]
    if helm in ("wing", "horn", "crest", "cap"):
        r.cap(*B(hc[0] - 0.3, hc[1] - 0.6), W(hr + 0.5), W(hr + 0.3), hcol)
        r.poly([B(hc[0] - hr - 0.8, hc[1] - 1.4), B(hc[0] + hr + 0.4, hc[1] - 1.4), B(hc[0] + hr + 0.2, hc[1] - 0.5), B(hc[0] - hr - 0.6, hc[1] - 0.5)], hcol)
        r.poly([B(hc[0] - hr - 0.6, hc[1] - 1), B(hc[0] - 0.8, hc[1] - 1), B(hc[0] - 1, hc[1] + 2.6), B(hc[0] - hr - 0.2, hc[1] + 2.2)], hcol)  # neck guard
    if helm == "wing":
        for dx in (-1.0, 0.0):
            r.poly([B(hc[0] - 2 + dx, hc[1] - 1.5), B(hc[0] - 6.5 + dx, hc[1] - 6.5), B(hc[0] - 5 + dx, hc[1] - 3.3),
                    B(hc[0] - 6.8 + dx, hc[1] - 3.6), B(hc[0] - 2.5 + dx, hc[1] - 0.2)], "w")
    elif helm == "horn":
        for s_ in (-1, 1):
            bx = hc[0] + s_ * 2.6
            r.poly([B(bx - 0.8, hc[1] - 1.8), B(bx + s_ * 2.6, hc[1] - 6.4), B(bx + s_ * 0.6 + 0.7, hc[1] - 2)], "b")
    elif helm == "crest":
        r.ell(*B(hc[0] - 1, hc[1] - 3.8), W(4.2), W(1.5), "c")
    elif helm == "hood":
        r.ell(*B(hc[0] - 0.5, hc[1] - 0.2), W(hr + 0.9), W(hr + 1.0), hcol)
        r.poly([B(hc[0] - 3.5, hc[1] + 2), B(hc[0] + 1, hc[1] + 3.5), B(hc[0] - 2, 13.5), B(hc[0] - 5, 12)], hcol)
        r.ell(*B(hc[0] + 1.6, hc[1] + 0.6), W(2.0), W(2.4), o["skin"])
    elif helm == "hat":
        r.ell(*B(hc[0], hc[1] - 2.1), W(5.6), W(1.1), hcol)
        r.cap(*B(hc[0], hc[1] - 2.1), W(2.8), W(2.4), hcol)
    elif helm == "crown":
        r.poly([B(hc[0] - 3, hc[1] - 2), B(hc[0] + 3, hc[1] - 2), B(hc[0] + 3.2, hc[1] - 4.8), B(hc[0] + 1.5, hc[1] - 3.2),
                B(hc[0], hc[1] - 5.2), B(hc[0] - 1.5, hc[1] - 3.2), B(hc[0] - 3.2, hc[1] - 4.8)], hcol)
    elif helm == "snakes":
        for k in range(5):
            a = -2.6 + k * 0.55
            r.limb(B(hc[0] + math.cos(a) * 2.5, hc[1] + math.sin(a) * 2.5),
                   B(hc[0] + math.cos(a) * 5.2, hc[1] + math.sin(a) * 5.2 + math.sin(p + k) * 0.6), W(1.3), hcol)
    elif helm == "jester":
        for s_ in (-1, 1):
            r.poly([B(hc[0] - 2, hc[1] - 1.5), B(hc[0] + 2, hc[1] - 1.5), B(hc[0] + s_ * 5.5, hc[1] - 5.8)], hcol)
    hand = (20.6 + 0.8 * math.sin(p), 22.4) if brute else (18.8 + 0.5 * math.sin(p), 17.6)
    if o["shield"]:  # on the near side, weapon goes to the far hand
        r.ell(*B(17.6, 16.6), W(3.6), W(4.4), "g")
        r.ell(*B(17.6, 16.6), W(2.8), W(3.6), o["shield"])
    else:
        el2 = (19.0, 18.0) if brute else (17.0, 16.6)
        r.limb(B(17.0, 12.8) if brute else B(*sh), B(*el2), W(2.0 * bulk * (0.85 if brute else 1)), arm)
        r.limb(B(*el2), B(*hand), W(1.8 * bulk * (0.85 if brute else 1)), arm)
        r.ell(*B(*hand), W(1.0 * bulk), W(1.0 * bulk), arm if brute else o["skin"])
    r.bake()
    ex, ey = B(hc[0] + 1.6, hc[1] + 0.2)
    r.put(ex, ey, o["eye"])
    if o["head"] in ("beast", "bull") and sc > 1.2 and not o.get("cyclops"):
        r.put(ex - 1.6 * sc, ey, o["eye"])
    _weapon(r, o, B, (14.0, 16.5) if o["shield"] else hand, sc, p)
    return r.done()


def _weapon(r: Rig, o: dict, B, hand: tuple, sc: float, p: float) -> None:
    kind = o["weapon"]
    hx, hy = hand
    thick = sc > 1.3

    def ln(a: tuple, b: tuple, ch: str) -> None:
        r.line(B(*a), B(*b), ch)
        if thick:
            r.line(B(a[0] + 0.7, a[1]), B(b[0] + 0.7, b[1]), ch)

    if kind == "spear":
        ln((hx - 1.8, hy + 7), (hx + 3.2, hy - 12), "h")
        ln((hx + 3.2, hy - 12), (hx + 4.1, hy - 15.5), "l")
        r.put(*B(hx + 2.6, hy - 12.6), "l")
        r.put(*B(hx + 4.0, hy - 12.4), "l")
    elif kind == "axe":
        ln((hx - 0.8, hy + 3), (hx + 2.2, hy - 8), "h")
        for k in range(4):
            ln((hx + 2.8, hy - 9.5 + k), (hx + 5.2, hy - 10.5 + k * 1.4), "l")
    elif kind == "hammer":
        ln((hx - 0.6, hy + 3), (hx + 1.8, hy - 7), "h")
        for k in range(3):
            ln((hx - 0.6 + k * 0.1, hy - 8 + k), (hx + 4.2, hy - 8.8 + k), "T")
    elif kind == "staff":
        ln((hx + 0.5, hy + 12), (hx + 0.5, hy - 11), "h")
        for dx, dy in ((0, -12), (1, -12), (0, -13), (1, -13)):
            r.put(*B(hx + dx, hy + dy), o.get("orb", "m"))
    elif kind in ("sword", "dagger"):
        n = 8 if kind == "sword" else 4
        ln((hx + 0.6, hy - 0.4), (hx + 0.6 + n * 0.8, hy - 0.4 - n * 0.6), "l")
        r.put(*B(hx + 0.2, hy + 0.6), "g")
        r.put(*B(hx + 1.2, hy - 1.2), "g")
    elif kind == "scythe":
        ln((hx - 1.5, hy + 8), (hx + 2.5, hy - 11), "h")
        ln((hx + 2.5, hy - 11), (hx - 4.5, hy - 12.5), "l")
        ln((hx - 4.5, hy - 12.5), (hx - 6.5, hy - 10.5), "l")
    elif kind == "trident":
        ln((hx - 1.5, hy + 8), (hx + 2.8, hy - 11), "h")
        for dx in (-1.5, 0, 1.5):
            ln((hx + 2.8 + dx, hy - 11), (hx + 3.4 + dx, hy - 14), "l")
        ln((hx + 1.3, hy - 11), (hx + 4.3, hy - 11), "l")
    elif kind == "chain":
        for k in range(6):
            r.put(*B(hx + 1 + k * 0.9, hy - 1 + math.sin(p + k) * 1.2), "s" if k % 2 else "l")
    elif kind == "claws":
        for k in range(3):
            r.put(*B(hx + 1.4, hy - 0.8 + k * 0.8), "b")
    elif kind == "flame":
        for dx, dy, ch in ((1.5, -1.5, "y"), (2.0, -2.6, "a"), (1.0, -2.8, "y"), (1.6, -3.8, "g")):
            r.put(*B(hx + dx, hy + dy), ch)


# ---------------------------------------------------------------- beasts
BEAST = {"w": 32, "h": 32, "body": "o", "dark": "O", "belly": "", "eye": "y", "mane": "", "teeth": "w", "tail": True}


def quad(spec: dict, p: float) -> list[str]:
    """Wolf-like runner facing right: diagonal legs move together (trot)."""
    o = {**BEAST, **spec}
    r = Rig(o["w"], o["h"])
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
    r = Rig(o["w"], o["h"])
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
    r = Rig(o["w"], o["h"])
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
TROLL = {"w": 48, "h": 48, "sc": 1.45, "bulk": 1.6, "head": "beast", "skin": "t", "arm": "T", "top": "t",
         "legs": "T", "legs2": "O", "boots": "", "belt": "r", "eye": "y", "weapon": "none", "lean": 0.0}
FIGURES = {
    "sigrun": (human, {"top": "s", "trim": "c", "cape": "C", "hair": "b", "hair_style": "braid", "helm": "wing",
                       "weapon": "spear", "legs": "d", "legs2": "O", "boots": "r"}),
    "ulf": (human, {"top": "r", "arm": "f", "bulk": 1.15, "beard": "a", "hair": "a", "hair_style": "long", "helm": "horn",
                    "cape": "h", "weapon": "axe", "legs": "d", "boots": "r", "belt": "s"}),
    "kassia": (human, {"top": "v", "robe": "V", "trim": "u", "hair": "O", "hair_style": "long", "weapon": "staff", "orb": "m"}),
    "nikos": (human, {"top": "c", "arm": "f", "legs": "f", "legs2": "f", "boots": "d", "helm": "crest", "helm_c": "a",
                      "shield": "a", "weapon": "spear", "belt": "g"}),
    "ragna": (human, {"top": "o", "legs": "O", "legs2": "k", "helm": "hood", "helm_c": "O", "weapon": "dagger",
                      "boots": "d", "cape": "O"}),
    "brokk": (human, {"sc": 0.85, "bulk": 1.3, "top": "r", "arm": "f", "beard": "h", "hair": "h", "weapon": "hammer",
                      "legs": "d", "belt": "s"}),
    "mara": (human, {"top": "Z", "robe": "z", "helm": "hood", "helm_c": "Z", "skin": "n", "weapon": "scythe", "eye": "e"}),
    "theron": (human, {"top": "u", "arm": "f", "legs": "t", "legs2": "T", "helm": "hat", "helm_c": "b", "hair": "h",
                       "beard": "h", "weapon": "trident"}),
    "loki": (human, {"top": "Z", "trim": "g", "cape": "z", "helm": "jester", "helm_c": "z", "legs": "z", "legs2": "Z",
                     "weapon": "chain", "boots": "o", "eye": "e"}),
    "draugr": (human, {"skin": "z", "eye": "e", "top": "r", "arm": "z", "legs": "Z", "legs2": "O", "boots": "",
                       "helm": "cap", "helm_c": "s", "weapon": "sword", "lean": 1.2, "belt": "o"}),
    "skelett": (human, {"head": "skull", "skin": "b", "eye": "e", "top": "n", "arm": "b", "bulk": 0.7, "legs": "b",
                        "legs2": "n", "boots": "", "belt": "", "weapon": "sword"}),
    "ghul": (human, {"skin": "z", "eye": "y", "top": "Z", "arm": "z", "legs": "V", "legs2": "O", "boots": "", "belt": "",
                     "lean": 2.6, "sc": 0.92, "weapon": "claws"}),
    "gorgone": (human, {"head": "serpent", "skin": "l", "eye": "e", "top": "s", "arm": "l", "legs": "Z", "legs2": "z",
                        "helm": "snakes", "helm_c": "z", "belt": "g"}),
    "troll": (human, TROLL),
    "minotaur": (human, {**TROLL, "head": "bull", "skin": "h", "arm": "r", "top": "h", "legs": "r", "weapon": "axe"}),
    "zyklop": (human, {**TROLL, "skin": "b", "arm": "n", "top": "b", "legs": "s", "eye": "c", "cyclops": True,
                       "weapon": "hammer"}),
    "grabwolf": (quad, {"body": "o", "dark": "O"}),
    "raven": (flyer, {"body": "O", "dark": "o", "beak": "l"}),
    "fledermaus": (flyer, {"body": "O", "dark": "o", "bat": True}),
    "spinne": (spider, {"body": "d", "dark": "O"}),
}
