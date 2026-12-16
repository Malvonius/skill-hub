"""Sea-floor life for Tiefsee-Kolonie: reef fish, crab, corals, anemone, sea grass and starfish, built by script.

Run in Blender 4.x/5.x:  blender -b -P Tools/Blender/make_sea_props.py      (or: python with the pip "bpy" module)
Preview render (optional):  ... make_sea_props.py -- --preview <file.png>

Writes Tools/Art/Props/SM_*.fbx (static meshes). Colours live in vertex colours, so one material
(/Game/Tiefsee/M_TKVertex: VertexColor * Color) shades them all. 1 unit = 1 m.
Fish face +X with their centre at the origin; everything else stands on z = 0 (the sea floor).
"""
import math
import os
import random
import sys

import bpy  # first: bmesh and mathutils come with it outside Blender (pip bpy)
import bmesh
from mathutils import Matrix, Vector, noise

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art", "Props")


def lerp(a, b, t):
    return tuple(x + (y - x) * max(0.0, min(1.0, t)) for x, y in zip(a, b))


def limb(bm, a, b, r1, r2, segments=8):
    """Tapered cylinder from a to b."""
    a, b = Vector(a), Vector(b)
    d = b - a
    rot = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segments, radius1=r1, radius2=r2, depth=d.length,
                          matrix=Matrix.Translation((a + b) / 2) @ rot)


def blob(bm, center, scale, segs=16, rings=10):
    res = bmesh.ops.create_uvsphere(bm, u_segments=segs, v_segments=rings, radius=1.0,
                                    matrix=Matrix.Translation(center) @ Matrix.Diagonal((*scale, 1.0)))
    return res["verts"]


def fin(bm, outline, thickness=0.012):
    """A flat fin from a closed outline in the XZ plane, thickened so it shows from both sides."""
    verts = [bm.verts.new(p) for p in outline]
    face = bm.faces.new(verts)
    ext = bmesh.ops.extrude_face_region(bm, geom=[face])
    moved = [e for e in ext["geom"] if isinstance(e, bmesh.types.BMVert)]
    bmesh.ops.translate(bm, verts=moved, vec=(0, thickness, 0))
    bmesh.ops.translate(bm, verts=verts + moved, vec=(0, -thickness / 2, 0))
    return verts + moved


def finish(name, bm, color_of, smooth=True):
    """bmesh -> object with a corner colour attribute computed per vertex position."""
    bmesh.ops.dissolve_degenerate(bm, dist=1e-5, edges=bm.edges)  # zero-area faces break tangents
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    # Box-projected UVs: Unreal builds tangents (MikkTSpace) from UVs; without them they degenerate.
    uv = mesh.uv_layers.new(name="UVMap")
    for poly in mesh.polygons:
        axis = max(range(3), key=lambda i: abs(poly.normal[i]))
        a, b = (i for i in range(3) if i != axis)
        for li in poly.loop_indices:
            co = mesh.vertices[mesh.loops[li].vertex_index].co
            uv.data[li].uv = (co[a], co[b])
    attr = mesh.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
    for loop in mesh.loops:
        attr.data[loop.index].color = (*color_of(mesh.vertices[loop.vertex_index].co), 1.0)
    mesh.polygons.foreach_set("use_smooth", [smooth] * len(mesh.polygons))
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def reef_fish():
    """Blue-backed reef fish, silver belly, yellow lateral stripe and fins. 1 m long."""
    bm = bmesh.new()
    for v in blob(bm, (0, 0, 0), (0.5, 0.14, 0.22), 24, 14):
        x = v.co.x
        if x < 0:  # taper into a thin tail stalk
            k = max(0.16, 1.0 + x * 1.75)
            v.co.y *= k
            v.co.z *= k
        else:  # blunt head
            v.co.z *= 1.0 - 0.25 * (x / 0.5) ** 3
        v.co.z += 0.03 * (1 - (x / 0.5) ** 2)  # arched back
    fin(bm, [(-0.40, 0, 0.03), (-0.66, 0, 0.24), (-0.58, 0, 0.0), (-0.66, 0, -0.22), (-0.40, 0, -0.03)])  # forked tail
    fin(bm, [(0.18, 0, 0.20), (-0.05, 0, 0.36), (-0.32, 0, 0.12), (0.0, 0, 0.18)])                        # dorsal
    fin(bm, [(-0.08, 0, -0.17), (-0.20, 0, -0.30), (-0.30, 0, -0.09)])                                     # anal
    for side in (-1, 1):
        pec = fin(bm, [(0.16, 0, -0.04), (-0.02, 0, -0.02), (0.02, 0, -0.16)], 0.008)
        bmesh.ops.rotate(bm, verts=pec, cent=(0.16, 0, -0.04), matrix=Matrix.Rotation(math.radians(-35 * side), 3, "X"))
        bmesh.ops.translate(bm, verts=pec, vec=(0, 0.11 * side, 0))
        blob(bm, (0.33, 0.085 * side, 0.05), (0.035, 0.02, 0.035), 10, 6)  # eye

    def color(co):
        if abs(co.y) > 0.075 and co.x > 0.29 and abs(co.z - 0.05) < 0.04:
            return (0.01, 0.01, 0.02)  # eye
        if abs(co.y) < 0.02 and (co.x < -0.4 or co.z > 0.2 or co.z < -0.16):
            return (1.0, 0.78, 0.12)  # fins
        if abs(co.z) < 0.035 and co.x < 0.3:
            return (1.0, 0.85, 0.2)   # lateral stripe
        return lerp((0.85, 0.88, 0.92), (0.04, 0.18, 0.55), (co.z + 0.06) / 0.16)
    return finish("SM_ReefFish", bm, color)


def crab():
    """Shore crab, 1.5 m across the legs (scaled down in game); walks sideways (+-Y), claws toward +X."""
    bm = bmesh.new()
    for v in blob(bm, (0, 0, 0.24), (0.27, 0.36, 0.12), 20, 12):  # bumpy carapace, lower front edge
        v.co.z += 0.015 * noise.noise(v.co * 14.0)
        if v.co.x > 0.18:
            v.co.z -= 0.03
    for side in (-1, 1):
        for i, x in enumerate((0.12, 0.03, -0.07, -0.16)):
            hip = Vector((x, 0.30 * side, 0.22))
            knee = Vector((x * 1.3 - 0.03 * i, 0.56 * side, 0.36))
            foot = Vector((x * 1.5 - 0.06 * i, 0.74 * side, 0.0))
            limb(bm, hip, knee, 0.035, 0.028)
            limb(bm, knee, foot, 0.028, 0.008)
            blob(bm, knee, (0.03, 0.03, 0.03), 8, 5)
        limb(bm, (0.2, 0.2 * side, 0.22), (0.36, 0.33 * side, 0.26), 0.045, 0.04)
        blob(bm, (0.50, 0.34 * side, 0.27), (0.15, 0.075, 0.075), 14, 8)          # claw palm
        limb(bm, (0.6, 0.34 * side, 0.29), (0.74, 0.31 * side, 0.28), 0.03, 0.006, 6)  # fixed finger
        limb(bm, (0.6, 0.36 * side, 0.24), (0.72, 0.33 * side, 0.22), 0.025, 0.006, 6)  # moving finger
        limb(bm, (0.22, 0.07 * side, 0.3), (0.27, 0.09 * side, 0.38), 0.012, 0.012, 6)  # eye stalk
        blob(bm, (0.27, 0.09 * side, 0.39), (0.022, 0.022, 0.022), 8, 5)

    def color(co):
        if co.z > 0.37 and co.x > 0.24:
            return (0.01, 0.01, 0.01)  # eyes
        if co.x > 0.66:
            return (0.08, 0.04, 0.03)  # dark claw tips
        if co.z > 0.2 and abs(co.y) < 0.37 and co.x < 0.3:
            return lerp((0.95, 0.55, 0.3), (0.75, 0.16, 0.05), (co.z - 0.2) / 0.14)  # shell, paler rim
        return (0.92, 0.42, 0.18)  # legs and claws
    return finish("SM_Crab", bm, color)


def branch(bm, rng, base, direction, length, radius, depth):
    end = base + direction * length
    limb(bm, base, end, radius, radius * 0.72, 7)
    blob(bm, end, (radius * 0.72,) * 3, 7, 4)
    if depth == 0:
        return
    for _ in range(rng.choice((2, 2, 3))):
        turn = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(0.4, 1.0)))
        branch(bm, rng, end, (direction + 0.7 * turn).normalized(), length * rng.uniform(0.7, 0.85), radius * 0.72, depth - 1)


def staghorn_coral():
    rng = random.Random(7)
    bm = bmesh.new()
    for k in range(5):
        a = k / 5 * 2 * math.pi
        d = Vector((math.cos(a) * 0.45, math.sin(a) * 0.45, 1.0)).normalized()
        branch(bm, rng, Vector((math.cos(a) * 0.05, math.sin(a) * 0.05, 0)), d, 0.3, 0.05, 3)
    return finish("SM_Coral", bm, lambda co: lerp((0.55, 0.18, 0.28), (1.0, 0.62, 0.72), co.z / 0.9))


def fan_coral():
    """Gorgonian sea fan: a flat branching lattice in the XZ plane."""
    rng = random.Random(3)
    bm = bmesh.new()

    def grow(base, angle, length, radius, depth):
        end = base + Vector((math.sin(angle), 0, math.cos(angle))) * length
        limb(bm, base, end, radius, radius * 0.8, 5)
        if depth:
            for spread in (-0.45, 0.4):
                grow(end, angle + spread + rng.uniform(-0.15, 0.15), length * 0.8, radius * 0.75, depth - 1)
    grow(Vector((0, 0, 0)), 0.0, 0.25, 0.035, 5)
    return finish("SM_FanCoral", bm, lambda co: lerp((0.45, 0.05, 0.25), (0.85, 0.25, 0.55), co.z / 1.0))


def brain_groove(p):
    """-1..1 meandering ridges, like the valleys of a brain coral."""
    n = p.normalized()
    return math.sin(16 * (n.x + 0.5 * noise.noise(n * 2.5))) * math.sin(16 * (n.y + 0.5 * noise.noise(n * 2.5 + Vector((5, 5, 5)))))


def brain_coral():
    bm = bmesh.new()
    for v in blob(bm, (0, 0, 0), (0.5, 0.5, 0.36), 64, 36):
        v.co.z = max(v.co.z, -0.02)
        v.co += v.co.normalized() * 0.03 * brain_groove(v.co)
    return finish("SM_BrainCoral", bm, lambda co: lerp((0.22, 0.28, 0.1), (0.85, 0.78, 0.42), 0.5 + 0.5 * brain_groove(co)))


def anemone():
    bm = bmesh.new()
    limb(bm, (0, 0, 0), (0, 0, 0.28), 0.14, 0.12, 16)  # column
    blob(bm, (0, 0, 0.28), (0.13, 0.13, 0.03), 16, 6)   # oral disc
    rng = random.Random(11)
    for ring, (count, r, lift) in enumerate(((22, 0.12, 0.25), (14, 0.07, 0.4))):
        for k in range(count):
            a = (k + 0.5 * ring) / count * 2 * math.pi
            out = Vector((math.cos(a), math.sin(a), 0))
            root = Vector((0, 0, 0.29)) + out * r
            mid = root + out * 0.1 + Vector((0, 0, 0.12 + lift * 0.2))
            tip = mid + out * rng.uniform(0.05, 0.12) + Vector((0, 0, rng.uniform(0.08, 0.16)))
            limb(bm, root, mid, 0.022, 0.016, 6)
            limb(bm, mid, tip, 0.016, 0.004, 6)
    return finish("SM_Anemone", bm, lambda co: (0.9, 0.35, 0.12) if co.z < 0.3 else lerp((0.95, 0.45, 0.65), (0.75, 0.3, 1.0), (co.z - 0.3) / 0.3))


def sea_grass():
    rng = random.Random(5)
    bm = bmesh.new()
    for _ in range(11):
        a = rng.uniform(0, 2 * math.pi)
        out = Vector((math.cos(a), math.sin(a), 0))
        base = out * rng.uniform(0, 0.12)
        lean = out * rng.uniform(0.1, 0.35)
        side = Vector((-math.sin(a), math.cos(a), 0))
        height, width, steps = rng.uniform(0.6, 1.0), 0.035, 6
        rows = []
        for s in range(steps + 1):
            t = s / steps
            c = base + lean * t * t + Vector((0, 0, height * t))
            w = width * (1 - 0.85 * t)
            rows.append((bm.verts.new(c - side * w), bm.verts.new(c + side * w)))
        for (a0, b0), (a1, b1) in zip(rows, rows[1:]):
            bm.faces.new((a0, b0, b1, a1))
    bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=0.006)  # blades show from both sides
    return finish("SM_SeaGrass", bm, lambda co: lerp((0.06, 0.22, 0.08), (0.35, 0.62, 0.22), co.z / 0.9))


def starfish():
    bm = bmesh.new()
    blob(bm, (0, 0, 0.03), (0.09, 0.09, 0.035), 14, 8)
    for k in range(5):
        a = k / 5 * 2 * math.pi
        d = Vector((math.cos(a), math.sin(a), 0))
        limb(bm, d * 0.04 + Vector((0, 0, 0.03)), d * 0.32 + Vector((0, 0, 0.012)), 0.055, 0.012, 8)
    for v in bm.verts:
        v.co.z = max(0.0, v.co.z * 0.7) + 0.006 * noise.noise(v.co * 40)
    return finish("SM_Starfish", bm, lambda co: lerp((0.85, 0.3, 0.08), (1.0, 0.6, 0.25), co.z / 0.05))


PROPS = (reef_fish, crab, staghorn_coral, fan_coral, brain_coral, anemone, sea_grass, starfish)


def export(obj):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, obj.name + ".fbx"), use_selection=True, object_types={"MESH"},
                             mesh_smooth_type="FACE", colors_type="SRGB")


def render_preview(objects, path, spacing=1.25, cam_distance=6.2):
    """All props in a row on sand under blue light, for checking without Unreal."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 32
    scene.cycles.device = "CPU"
    scene.render.resolution_x, scene.render.resolution_y = 1280, 520
    world = bpy.data.worlds.new("Sea")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.01, 0.05, 0.08, 1)
    scene.world = world
    mat = bpy.data.materials.new("VertexColour")
    mat.use_nodes = True
    attr = mat.node_tree.nodes.new("ShaderNodeVertexColor")
    attr.layer_name = "Col"
    mat.node_tree.links.new(attr.outputs[0], mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
    for i, obj in enumerate(objects):
        obj.data.materials.append(mat)
        floor_z = -min(v.co.z for v in obj.data.vertices) * obj.scale.z  # stand on the floor, centred or not
        obj.location = (0, (i - (len(objects) - 1) / 2) * spacing, floor_z + (0.35 if obj.name == "SM_ReefFish" else 0))
        obj.rotation_euler = (0, 0, math.radians(-60 if obj.name in ("SM_ReefFish", "SM_Crab") else 0))
    sand = bpy.data.materials.new("Sand")
    sand.use_nodes = True
    sand.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.45, 0.4, 0.3, 1)
    floor = bpy.data.objects.new("Floor", bpy.data.meshes.new("Floor"))
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=15)
    bm.to_mesh(floor.data)
    bm.free()
    floor.data.materials.append(sand)
    bpy.context.collection.objects.link(floor)
    for name, loc, energy, color in (("Key", (4, -3, 6), 900, (0.8, 0.95, 1.0)), ("Fill", (5, 6, 3), 300, (0.3, 0.7, 1.0))):
        lamp = bpy.data.objects.new(name, bpy.data.lights.new(name, "AREA"))
        lamp.data.energy, lamp.data.size, lamp.data.color = energy, 4, color
        lamp.location = loc
        lamp.rotation_euler = (-Vector(loc)).to_track_quat("-Z", "Y").to_euler()
        bpy.context.collection.objects.link(lamp)
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    bpy.context.collection.objects.link(cam)
    scene.camera = cam
    cam.location = (cam_distance, 0, cam_distance * 0.42)
    cam.rotation_euler = (Vector((0, 0, 0.35)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    cam.data.angle = math.radians(80)
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    preview = argv[argv.index("--preview") + 1] if "--preview" in argv else None
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    objects = [make() for make in PROPS]
    for obj in objects:
        export(obj)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "SeaProps.blend"))
    if preview:
        render_preview(objects, os.path.abspath(preview))


if __name__ == "__main__":
    main()
