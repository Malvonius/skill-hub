"""Atlantis building kit for Tiefsee-Kolonie: masonry block, fluted column, ribbed dome, spire, city tower, temple house.

Run in Blender 4.x/5.x:  blender -b -P Tools/Blender/make_atlantis_kit.py      (or: python with the pip "bpy" module)
Preview render (optional):  ... make_atlantis_kit.py -- --preview <file.png>

Every piece fills the same 1 m box centred on its pivot as the engine's basic shapes (Cube, Cylinder, Sphere, Cone),
so the game swaps them in without moving anything: BuildAtlantis scales each piece to its size in cm / 100.
Vertex colours carry the detail shading (grooves, ribs, weathering) near white; the game tints them with its own colours.
Writes Tools/Art/Props/SM_*.fbx next to the sea props.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy  # noqa: E402  (first of the Blender modules)
import bmesh  # noqa: E402
from mathutils import Vector, noise  # noqa: E402

from make_sea_props import OUT, export, finish, lerp, render_preview  # noqa: E402

ALGAE = (0.55, 0.68, 0.5)


def weather(co, base):
    """Stone with soft mottling and a green algae rim near the floor."""
    shade = base * (0.9 + 0.1 * noise.noise(co * 6.0))
    rgb = (shade, shade, shade * 0.97)
    return lerp(ALGAE, rgb, (co.z + 0.5) / 0.15)


def lathe(bm, profile, segments, radial=lambda phi, z: 1.0):
    """Surface of revolution from (radius, z) pairs, bottom to top; ends with r = 0 close into a point, others get caps."""
    rings = []
    for r, z in profile:
        ring = [bm.verts.new((r * radial(2 * math.pi * k / segments, z) * math.cos(2 * math.pi * k / segments),
                              r * radial(2 * math.pi * k / segments, z) * math.sin(2 * math.pi * k / segments), z))
                for k in range(segments)]
        rings.append(ring)
    for lo, hi in zip(rings, rings[1:]):
        for k in range(segments):
            bm.faces.new((lo[k], lo[(k + 1) % segments], hi[(k + 1) % segments], hi[k]))
    for ring, flip in ((rings[0], True), (rings[-1], False)):
        face = bm.faces.new(list(reversed(ring)) if flip else ring)
        bmesh.ops.poke(bm, faces=[face])  # a fan instead of one n-gon: clean shading and triangulation


def box(bm, lo, hi):
    res = bmesh.ops.create_cube(bm, size=1.0)
    for v in res["verts"]:
        v.co = Vector((lo[i] + (hi[i] - lo[i]) * (v.co[i] + 0.5) for i in range(3)))
    return res["verts"]


def flutes(count, depth):
    return lambda phi, z: 1.0 - depth * max(0.0, math.cos(count * phi)) ** 2


def stone_block():
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.bevel(bm, geom=bm.edges[:], offset=0.025, segments=2, affect="EDGES", profile=0.5)
    for v in bm.verts:  # chipped, uneven faces
        v.co += v.normal * 0.006 * noise.noise(v.co * 9.0)
    return finish("SM_StoneBlock", bm, lambda co: weather(co, 0.95))


def fluted_column():
    bm = bmesh.new()
    profile = [(0.5 * (0.9 - 0.08 * t + 0.03 * math.sin(math.pi * t)) / 0.92, -0.5 + t) for t in (i / 10 for i in range(11))]
    lathe(bm, profile, 96, flutes(24, 0.07))

    def color(co):
        r = Vector((co.x, co.y)).length
        groove = 1.0 - min(1.0, r / (0.5 * (0.9 - 0.08 * (co.z + 0.5)) / 0.92 + 1e-6))
        return weather(co, 0.98 - 3.0 * groove)
    return finish("SM_FlutedColumn", bm, color)


def dome():
    """Drum with pilasters, cornice, ribbed cupola and a lantern on top."""
    bm = bmesh.new()
    cupola = [(0.46 * math.cos(a), -0.26 + 0.6 * math.sin(a)) for a in (math.radians(d) for d in range(0, 90, 6))]
    profile = [(0.46, -0.5), (0.46, -0.31), (0.5, -0.3), (0.5, -0.27)] + cupola + [(0.07, 0.34), (0.07, 0.43), (0.09, 0.44), (0.0, 0.5)]

    def radial(phi, z):
        if z < -0.31:
            return 1.0 + 0.04 * max(0.0, math.cos(12 * phi)) ** 12  # pilasters on the drum
        if -0.26 < z < 0.33:
            return 1.0 + 0.03 * max(0.0, math.cos(16 * phi)) ** 16  # ribs on the cupola
        return 1.0
    lathe(bm, profile, 128, radial)

    def color(co):
        phi = math.atan2(co.y, co.x)
        if co.z > -0.26:
            rib = max(0.0, math.cos(16 * phi)) ** 16
            return lerp((0.78, 0.74, 0.68), (1.0, 0.97, 0.9), rib + max(0.0, co.z - 0.3) * 5)
        return weather(co, 0.9 + 0.1 * max(0.0, math.cos(12 * phi)) ** 12)
    return finish("SM_Dome", bm, color)


def spire():
    """Octagonal spire on a moulded base with a collar ring and a finial."""
    bm = bmesh.new()
    profile = [(0.5, -0.5), (0.5, -0.43), (0.4, -0.41), (0.36, -0.12), (0.43, -0.1), (0.43, -0.05), (0.3, -0.03),
               (0.06, 0.4), (0.08, 0.42), (0.08, 0.45), (0.0, 0.5)]
    lathe(bm, profile, 8)
    return finish("SM_Spire", bm, lambda co: weather(co, 0.85 + 0.15 * (co.z > 0.38) + 0.1 * (-0.12 < co.z < -0.03)), smooth=False)


def tower():
    """City tower: tall pilastered base, cornices, a set-back upper storey, dark window recesses."""
    bm = bmesh.new()
    box(bm, (-0.45, -0.45, -0.5), (0.45, 0.45, 0.12))       # main shaft
    box(bm, (-0.5, -0.5, 0.12), (0.5, 0.5, 0.16))           # cornice
    box(bm, (-0.36, -0.36, 0.16), (0.36, 0.36, 0.42))       # upper storey
    box(bm, (-0.42, -0.42, 0.42), (0.42, 0.42, 0.45))       # upper cornice
    box(bm, (-0.3, -0.3, 0.45), (0.3, 0.3, 0.5))            # parapet
    for sx in (-1, 1):  # corner pilasters
        for sy in (-1, 1):
            box(bm, (sx * 0.5 - 0.06 if sx > 0 else -0.5, sy * 0.5 - 0.06 if sy > 0 else -0.5, -0.5),
                (0.5 if sx > 0 else -0.44, 0.5 if sy > 0 else -0.44, 0.12))
    for axis in range(2):  # recessed window strips on all four faces
        for side in (-1, 1):
            for k in (-0.2, 0.0, 0.2):
                lo, hi = [0, 0, -0.2], [0, 0, 0.08]
                lo[axis], hi[axis] = side * 0.455 - 0.004, side * 0.455 + 0.004
                lo[1 - axis], hi[1 - axis] = k - 0.04, k + 0.04
                box(bm, lo, hi)

    def color(co):
        on_face = max(abs(co.x), abs(co.y))
        if -0.2 <= co.z <= 0.08 and abs(on_face - 0.455) < 0.006:
            return (0.18, 0.2, 0.22)  # window recess
        return weather(co, 1.0 if co.z > 0.11 and abs(co.z - 0.14) < 0.03 else 0.88)
    return finish("SM_Tower", bm, color, smooth=False)


def temple_house():
    """Small temple house facing +X: two-step base, walled cella with a door, four-column porch, pediment roof."""
    bm = bmesh.new()
    box(bm, (-0.5, -0.5, -0.5), (0.5, 0.5, -0.43))
    box(bm, (-0.47, -0.47, -0.43), (0.47, 0.47, -0.37))
    box(bm, (-0.42, -0.34, -0.37), (0.16, 0.34, 0.17))     # cella
    box(bm, (0.16, -0.08, -0.37), (0.172, 0.08, 0.02))      # door (dark)
    col = [(0.05 * (1 - 0.1 * t), -0.37 + 0.53 * t) for t in (i / 4 for i in range(5))]
    for y in (-0.36, -0.12, 0.12, 0.36):
        start = len(bm.verts)
        lathe(bm, col, 24, flutes(12, 0.1))
        bm.verts.ensure_lookup_table()
        bmesh.ops.translate(bm, verts=bm.verts[start:], vec=(0.39, y, 0))
    box(bm, (-0.48, -0.44, 0.16), (0.48, 0.44, 0.25))       # entablature
    eave = [bm.verts.new((x, y, 0.25)) for x, y in ((-0.5, -0.46), (0.5, -0.46), (0.5, 0.46), (-0.5, 0.46))]
    ridge = [bm.verts.new((x, 0.0, 0.47)) for x in (-0.5, 0.5)]
    bm.faces.new((eave[0], eave[1], ridge[1], ridge[0]))    # roof sides
    bm.faces.new((eave[2], eave[3], ridge[0], ridge[1]))
    bm.faces.new((eave[1], eave[2], ridge[1]))              # front pediment
    bm.faces.new((eave[3], eave[0], ridge[0]))              # back pediment
    bm.faces.new((eave[3], eave[2], eave[1], eave[0]))      # soffit

    def color(co):
        if co.x > 0.155 and abs(co.y) < 0.081 and co.z < 0.03 and co.x < 0.175:
            return (0.05, 0.06, 0.07)  # doorway
        if co.z > 0.25:
            return weather(co, 0.7)    # roof tiles, darker
        return weather(co, 0.95 if co.x > 0.3 else 0.85)
    return finish("SM_House", bm, color, smooth=False)


KIT = (stone_block, fluted_column, dome, spire, tower, temple_house)
# Typical game sizes (m) for the preview: plaza slab, column shaft, temple dome, spire, city tower, house.
PREVIEW_SCALE = {"SM_StoneBlock": (2.4, 1.2, 0.3), "SM_FlutedColumn": (0.56, 0.56, 3.4), "SM_Dome": (5.6, 5.6, 3.8),
                 "SM_Spire": (0.7, 0.7, 3.2), "SM_Tower": (4.0, 4.0, 12.0), "SM_House": (9.0, 6.0, 5.5)}


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    preview = argv[argv.index("--preview") + 1] if "--preview" in argv else None
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    objects = [make() for make in KIT]
    for obj in objects:
        export(obj)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "AtlantisKit.blend"))
    if preview:
        for obj in objects:
            obj.scale = PREVIEW_SCALE[obj.name]
        render_preview(objects, os.path.abspath(preview), spacing=7.0, cam_distance=30.0)


if __name__ == "__main__":
    main()
