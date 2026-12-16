"""The merfolk keeper of the gear tree: torso, head with hair, arms holding a coral staff, curled fish tail.

Run:  blender -b -P Tools/Blender/make_merfolk.py   (or python with the pip "bpy" module)
Preview:  ... make_merfolk.py -- --preview <file.png>
Writes Tools/Art/Props/SM_Merfolk.fbx. Vertex colours (M_TKVertex), 1 unit = 1 m, faces +X, tail tip on z = 0.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_sea_props as sp  # noqa: E402  (imports bpy first)
import bmesh  # noqa: E402
from mathutils import Matrix, Vector  # noqa: E402

SKIN = (0.86, 0.62, 0.50)
HAIR = (0.75, 0.16, 0.10)
TAIL_DARK = (0.02, 0.30, 0.32)
TAIL_LIGHT = (0.20, 0.85, 0.70)
SHELL = (0.95, 0.80, 0.55)
STAFF = (1.0, 0.45, 0.25)
GLOW = (0.5, 1.0, 0.95)

HIP_Z = 1.15  # waist height: the tail curls below it


def tail_path(t):
    """Centre line of the tail from the waist (t=0) to the fluke (t=1): down, then curled forward."""
    return Vector((-0.3 * math.sin(math.pi * t) + 0.3 * t * t, 0.0, (HIP_Z - 0.12) * (1 - t) + 0.12))


def merfolk():
    bm = bmesh.new()
    # Tail: rings of a tapered tube along the curve, then a forked fluke.
    steps, sides = 18, 14
    rings = []
    for i in range(steps + 1):
        t = i / steps
        c = tail_path(t)
        ahead = (tail_path(min(1.0, t + 0.02)) - tail_path(max(0.0, t - 0.02))).normalized()
        side = Vector((0, 1, 0))  # the curve lies in the XZ plane: a stable frame, no twist
        out = ahead.cross(side).normalized()
        r = 0.19 * (1 - 0.82 * t) + 0.04 * math.sin(t * math.pi)  # hips swell, tip thin
        rings.append([bm.verts.new(c + out * (r * 1.15 * math.cos(a)) + side * (r * math.sin(a)))
                      for a in (2 * math.pi * k / sides for k in range(sides))])
    for i in range(steps):
        for k in range(sides):
            k2 = (k + 1) % sides
            bm.faces.new((rings[i][k], rings[i][k2], rings[i + 1][k2], rings[i + 1][k]))
    bm.faces.new(rings[-1][::-1])
    # Fluke lies flat (merfolk tails beat up and down): two lobes spreading sideways from the tip.
    fluke = sp.fin(bm, [(0, 0, 0), (0.30, 0, 0.32), (0.14, 0, 0.0), (0.30, 0, -0.32), (0, 0, -0.02)], 0.025)
    bmesh.ops.rotate(bm, verts=fluke, cent=(0, 0, 0), matrix=Matrix.Rotation(math.radians(90), 3, "X"))
    bmesh.ops.translate(bm, verts=fluke, vec=tail_path(1.0) - Vector((0.03, 0, 0)))
    # Torso, chest shells, head, hair.
    for v in sp.blob(bm, (0, 0, HIP_Z + 0.3), (0.13, 0.17, 0.36), 18, 12):
        v.co.y *= 1.0 + 0.25 * max(0.0, v.co.z - (HIP_Z + 0.45)) / 0.2  # shoulders wider than the waist
    for side in (-1, 1):
        sp.blob(bm, (0.13, 0.09 * side, HIP_Z + 0.42), (0.06, 0.07, 0.06), 10, 6)  # shell top
    sp.limb(bm, (0, 0, HIP_Z + 0.66), (0, 0, HIP_Z + 0.76), 0.06, 0.055, 10)  # neck
    sp.blob(bm, (0.01, 0, HIP_Z + 0.88), (0.12, 0.1, 0.13), 16, 12)          # head
    for side in (-1, 1):
        sp.blob(bm, (0.105, 0.04 * side, HIP_Z + 0.9), (0.012, 0.014, 0.014), 8, 5)  # eyes
    for k in range(9):  # long hair drifting back in the current
        a = (k - 4) / 4
        start = Vector((-0.06, 0.08 * a, HIP_Z + 0.97))
        sp.limb(bm, start, start + Vector((-0.14 - 0.04 * abs(a), 0.1 * a, -0.5 + 0.08 * abs(a))), 0.045, 0.012, 6)
    # Arms: left rests on the hip, right holds a coral staff.
    sp.limb(bm, (0, 0.24, HIP_Z + 0.55), (0.05, 0.33, HIP_Z + 0.25), 0.05, 0.04, 8)
    sp.limb(bm, (0.05, 0.33, HIP_Z + 0.25), (0.12, 0.2, HIP_Z + 0.1), 0.04, 0.032, 8)
    sp.limb(bm, (0, -0.24, HIP_Z + 0.55), (0.18, -0.36, HIP_Z + 0.4), 0.05, 0.04, 8)
    sp.limb(bm, (0.18, -0.36, HIP_Z + 0.4), (0.36, -0.36, HIP_Z + 0.5), 0.04, 0.032, 8)
    sp.limb(bm, (0.4, -0.36, 0.1), (0.4, -0.36, HIP_Z + 1.15), 0.025, 0.02, 8)  # staff
    sp.blob(bm, (0.4, -0.36, HIP_Z + 1.2), (0.08, 0.08, 0.08), 12, 8)            # glowing pearl on top

    def color(co):
        if abs(co.x - 0.4) < 0.1 and abs(co.y + 0.36) < 0.1:
            return GLOW if co.z > HIP_Z + 1.1 else STAFF
        if co.z > HIP_Z + 0.95 or (co.x < -0.07 and co.z > HIP_Z + 0.62):
            return HAIR
        if co.x > 0.1 and HIP_Z + 0.86 < co.z < HIP_Z + 0.93 and 0.025 < abs(co.y) < 0.06:
            return (0.02, 0.05, 0.08)  # eyes
        if co.x > 0.08 and abs(co.z - (HIP_Z + 0.42)) < 0.07 and abs(co.y) < 0.17:
            return SHELL
        if co.z > HIP_Z - 0.02:
            return SKIN
        stripe = 0.5 + 0.5 * math.sin(co.z * 40)  # scale bands down the tail
        return sp.lerp(TAIL_DARK, TAIL_LIGHT, 0.35 + 0.4 * stripe + 0.25 * co.x)
    return sp.finish("SM_Merfolk", bm, color)


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    preview = argv[argv.index("--preview") + 1] if "--preview" in argv else None
    os.makedirs(sp.OUT, exist_ok=True)
    sp.bpy.ops.wm.read_factory_settings(use_empty=True)
    obj = merfolk()
    sp.export(obj)
    if preview:
        sp.render_preview([obj], os.path.abspath(preview), cam_distance=5.0)


if __name__ == "__main__":
    main()
