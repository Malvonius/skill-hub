"""First-person diver arms for Tiefsee-Kolonie: neoprene gloves with five jointed fingers, built and animated by script.

Run in Blender 4.x/5.x:  blender -b -P Tools/Blender/make_diver_arms.py      (or: python with the pip "bpy" module)
Preview renders (optional):  ... make_diver_arms.py -- --preview <folder>

Writes into Tools/Art/:
  DiverArms.blend                     editable source
  SK_DiverArms.fbx                    skinned mesh + skeleton (bones *_l / *_r, plus grip_r and grip_tip_r)
  A_Idle, A_Walk, A_Press, A_Swing    .fbx, one animation each (same skeleton)

The body is a skin-modifier tree (shoulder -> elbow -> wrist -> metacarpals -> 3 phalanges per finger) smoothed by
subdivision, so knuckles, finger pads and the wrist read as one soft glove. Weights come from the distance to each bone
segment. The right hand is modelled in a "fishing rod" grip: the net pole runs through the fist from grip_r towards
grip_tip_r, and the game attaches the net along that line.
Arms reach toward -Y (Blender). Unreal turns them to the camera's forward axis. 1 unit = 1 m.
"""
import math
import os
import sys

import bpy  # first: bmesh and mathutils come with it outside Blender (pip bpy)
import bmesh
from mathutils import Matrix, Quaternion, Vector

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art")
FPS = 30
PREVIEW_ACTIONS = ("A_Idle",)

NEOPRENE = (0.012, 0.014, 0.016, 1.0)   # black glove
SUIT = (0.010, 0.060, 0.075, 1.0)       # deep teal wetsuit
TRIM = (0.85, 0.55, 0.06, 1.0)          # amber seam tape at the cuff
STEEL = (0.35, 0.37, 0.40, 1.0)         # dive computer case
SCREEN = (0.20, 1.00, 0.85, 1.0)

FWD, UP, LEFT = Vector((0, -1, 0)), Vector((0, 0, 1)), Vector((1, 0, 0))  # +X is the diver's left
FINGERS = ("index", "middle", "ring", "pinky")
# Per finger: knuckle (along hand, across hand), phalanx lengths, glove radii at knuckle/joint/joint/tip.
FINGER_DATA = {
    "index": (0.086, 0.026, (0.042, 0.026, 0.021), (0.0115, 0.0102, 0.0094, 0.0086)),
    "middle": (0.090, 0.007, (0.046, 0.029, 0.023), (0.0118, 0.0105, 0.0096, 0.0088)),
    "ring": (0.085, -0.012, (0.043, 0.027, 0.022), (0.0112, 0.0099, 0.0091, 0.0084)),
    "pinky": (0.076, -0.029, (0.033, 0.021, 0.019), (0.0098, 0.0088, 0.0081, 0.0075)),
}


def side_sign(side):
    return 1.0 if side == "l" else -1.0


def arm_joints(side):
    """Shoulder, elbow, wrist and the hand frame (F along the hand, L toward the thumb, N out of the back of the hand)."""
    s = side_sign(side)
    shoulder = Vector((0.23 * s, 0.06, -0.31))
    if side == "r":  # holds the net low on the right, rod grip: knuckles forward-down, thumb toward the pole
        elbow = Vector((-0.27, -0.21, -0.33))
        wrist = Vector((-0.19, -0.44, -0.22))
        f = (FWD * 0.45 - UP * 0.8 + LEFT * 0.2).normalized()
        l_axis = (FWD * 1.2 + UP * 0.42 + LEFT * 0.22)
    else:  # relaxed, palm down and a little inward
        elbow = Vector((0.27, -0.21, -0.34))
        wrist = Vector((0.19, -0.47, -0.22))
        f = (FWD * 0.92 - LEFT * 0.25 - UP * 0.1).normalized()
        l_axis = (-LEFT * 0.95 - UP * 0.3)  # thumb points to the right for the left hand
    l_axis = (l_axis - f * l_axis.dot(f)).normalized()
    n = f.cross(l_axis) if side == "r" else l_axis.cross(f)
    return shoulder, elbow, wrist, f, l_axis, n


def hand_point(side, along, across, out=0.0):
    _, _, wrist, f, l_axis, n = arm_joints(side)
    return wrist + f * along + l_axis * across + n * out


def finger_chain(side, name):
    """Points knuckle -> joint -> joint -> tip, with a natural slight curl toward the palm."""
    along, across, lengths, _ = FINGER_DATA[name]
    _, _, _, f, _, n = arm_joints(side)
    pts = [hand_point(side, along, across)]
    d = f.copy()
    for i, length in enumerate(lengths):
        d = (d - n * (0.12 + 0.05 * i)).normalized()
        pts.append(pts[-1] + d * length)
    return pts


def thumb_chain(side):
    _, _, _, f, l_axis, n = arm_joints(side)
    base = hand_point(side, 0.018, 0.020, -0.012)
    d = (f * 0.55 + l_axis * 0.8 - n * 0.25).normalized()
    pts = [base, base + d * 0.046]
    d = (f * 0.8 + l_axis * 0.45 - n * 0.3).normalized()
    pts.append(pts[-1] + d * 0.033)
    pts.append(pts[-1] + d * 0.029)
    return pts


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.unit_settings.system = "METRIC"


def make_material(name, color, rough=0.6, emission=0.0, sheen=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = color
    bsdf.inputs["Roughness"].default_value = rough
    if "Sheen Weight" in bsdf.inputs:
        bsdf.inputs["Sheen Weight"].default_value = sheen  # fabric-backed neoprene catches light at the edges
    if emission > 0.0:
        bsdf.inputs["Emission Color"].default_value = color
        bsdf.inputs["Emission Strength"].default_value = emission
    mat.diffuse_color = color
    return mat


def bone_list(side):
    """(name, head, tail, parent) for one side."""
    shoulder, elbow, wrist, f, _, n = arm_joints(side)
    mid = hand_point(side, FINGER_DATA["middle"][0], FINGER_DATA["middle"][1])
    bones = [
        (f"upperarm_{side}", shoulder, elbow, "root"),
        (f"lowerarm_{side}", elbow, wrist, f"upperarm_{side}"),
        (f"hand_{side}", wrist, mid, f"lowerarm_{side}"),
    ]
    for name in FINGERS:
        pts = finger_chain(side, name)
        for i in range(3):
            bones.append((f"{name}_0{i + 1}_{side}", pts[i], pts[i + 1], f"{name}_0{i}_{side}" if i else f"hand_{side}"))
    pts = thumb_chain(side)
    for i in range(3):
        bones.append((f"thumb_0{i + 1}_{side}", pts[i], pts[i + 1], f"thumb_0{i}_{side}" if i else f"hand_{side}"))
    if side == "r":
        grip, tip = grip_line()
        bones.append(("grip_r", grip, grip + (tip - grip) * 0.5, "hand_r"))
        bones.append(("grip_tip_r", tip, tip + (tip - grip) * 0.5, "grip_r"))
    return bones


def grip_line():
    """Centre of the fist and a point 10 cm along the pole (pole leaves the fist on the thumb side)."""
    _, _, _, f, l_axis, n = arm_joints("r")
    grip = hand_point("r", 0.072, 0.004, -0.030)
    pole = (l_axis * 0.92 + f * 0.25).normalized()
    return grip, grip + pole * 0.10


def build_armature():
    arm_data = bpy.data.armatures.new("DiverArmsRig")
    rig = bpy.data.objects.new("DiverArms", arm_data)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    root = arm_data.edit_bones.new("root")
    root.head, root.tail = Vector((0, 0, 0)), Vector((0, 0, 0.1))
    for side in ("l", "r"):
        n = arm_joints(side)[5]
        for name, head, tail, parent in bone_list(side):
            bone = arm_data.edit_bones.new(name)
            bone.head, bone.tail = head, tail
            bone.parent = arm_data.edit_bones[parent]
            bone.use_connect = parent != "root" and (arm_data.edit_bones[parent].tail - head).length < 1e-4
            bone.align_roll(n)  # every finger bends around the same hand axis
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def build_skin_tree(side):
    """Vertices + edges + (rx, ry) radii for the skin modifier. Vertex 0 = shoulder (skin root)."""
    shoulder, elbow, wrist, f, l_axis, n = arm_joints(side)
    verts, radii, edges = [], [], []

    def add(p, r, parent=None):
        verts.append(p)
        radii.append(r if isinstance(r, tuple) else (r, r))
        if parent is not None:
            edges.append((parent, len(verts) - 1))
        return len(verts) - 1

    i = add(shoulder, 0.060)
    i = add(shoulder.lerp(elbow, 0.5), 0.052, i)
    i = add(elbow, 0.047, i)
    i = add(elbow.lerp(wrist, 0.45), 0.044, i)
    i = add(elbow.lerp(wrist, 0.85), 0.034, i)
    cuff = add(wrist - f * 0.008, 0.030, i)
    w = add(wrist + f * 0.012, (0.027, 0.020), cuff)
    palm = add(hand_point(side, 0.045, 0.004, 0.0), (0.036, 0.016), w)
    for name in FINGERS:
        along, across, _, r = FINGER_DATA[name]
        pts = finger_chain(side, name)
        j = add(hand_point(side, along * 0.78, across * 0.9), r[0] * 1.15, palm)  # metacarpal head
        for k, p in enumerate(pts):
            j = add(p, r[k] * (0.95 if k == 3 else 1.0), j)
        tip = pts[3] + (pts[3] - pts[2]).normalized() * 0.006
        add(tip, r[3] * 0.75, j)  # rounded glove fingertip
    pts = thumb_chain(side)
    j = add(pts[0], 0.017, w)  # thenar pad
    for k, p in enumerate(pts[1:]):
        j = add(p, (0.0135, 0.0125, 0.0115)[k], j)
    add(pts[3] + (pts[3] - pts[2]).normalized() * 0.006, 0.009, j)
    return verts, radii, edges, cuff


def bone_segments(rig):
    segs = {}
    for b in rig.data.bones:
        if b.name != "root" and not b.name.startswith("grip"):
            segs[b.name] = (b.head_local.copy(), b.tail_local.copy())
    return segs


def dist_to_segment(p, a, b):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
    return (p - (a + ab * t)).length


def build_mesh(rig):
    mats = [
        make_material("M_DiverGlove", NEOPRENE, 0.55, sheen=0.4),
        make_material("M_DiverSuit", SUIT, 0.62, sheen=0.3),
        make_material("M_DiverTrim", TRIM, 0.45),
        make_material("M_DiverSteel", STEEL, 0.3),
        make_material("M_DiverScreen", SCREEN, 0.2, emission=6.0),
    ]
    parts = []
    for side in ("l", "r"):
        verts, radii, edges, cuff = build_skin_tree(side)
        mesh = bpy.data.meshes.new(f"Skin_{side}")
        mesh.from_pydata([tuple(v) for v in verts], edges, [])
        obj = bpy.data.objects.new(f"Skin_{side}", mesh)
        bpy.context.collection.objects.link(obj)
        skin = obj.modifiers.new("Skin", "SKIN")
        skin.use_smooth_shade = True
        obj.modifiers.new("Sub", "SUBSURF").levels = 2
        for k, r in enumerate(radii):
            mesh.skin_vertices[0].data[k].radius = r
        mesh.skin_vertices[0].data[0].use_root = True
        parts.append((obj, side, verts[cuff]))

    bpy.ops.object.select_all(action="DESELECT")
    for obj, _, _ in parts:
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.convert(target="MESH")
    # Seam tape ring and a dive computer on the left wrist (rigid parts, joined below).
    extras = []
    for side in ("l", "r"):
        _, elbow, wrist, f, l_axis, n = arm_joints(side)
        axis = (wrist - elbow).normalized()
        bm = bmesh.new()
        rot = axis.to_track_quat("Z", "Y").to_matrix().to_4x4()
        bmesh.ops.create_cone(bm, cap_ends=False, segments=28, radius1=0.0335, radius2=0.032, depth=0.012,
                              matrix=Matrix.Translation(wrist - axis * 0.012) @ rot)
        extras.append((bm, 2))
        if side == "l":
            bm = bmesh.new()
            c = wrist - axis * 0.055 + n * 0.031
            frame = Matrix((l_axis, axis, n)).transposed().to_4x4()
            bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(c) @ frame @ Matrix.Diagonal((0.034, 0.042, 0.012, 1)))
            bmesh.ops.bevel(bm, geom=bm.verts[:] + bm.edges[:], offset=0.004, segments=3, affect="EDGES")
            extras.append((bm, 3))
            bm = bmesh.new()
            bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(c + n * 0.0062) @ frame @ Matrix.Diagonal((0.026, 0.032, 0.001, 1)))
            extras.append((bm, 4))
    for bm, mat_index in extras:
        mesh = bpy.data.meshes.new("Extra")
        for face in bm.faces:
            face.material_index = mat_index
            face.smooth = True
        bm.to_mesh(mesh)
        bm.free()
        obj = bpy.data.objects.new("Extra", mesh)
        bpy.context.collection.objects.link(obj)
        parts.append((obj, None, None))

    for obj, _, _ in parts:
        for m in mats:
            obj.data.materials.append(m)
    bpy.ops.object.select_all(action="DESELECT")
    for obj, _, _ in parts:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = parts[0][0]
    bpy.ops.object.join()
    arms = bpy.context.view_layer.objects.active
    arms.name = arms.data.name = "SK_DiverArms"

    # Materials: hand bones = glove; suit up to the cuff. The rigid extras already carry theirs.
    segs = bone_segments(rig)
    groups = {name: arms.vertex_groups.new(name=name) for name in segs}
    hand_bones = {n for n in segs if not n.startswith(("upperarm", "lowerarm"))}
    nearest = []
    for v in arms.data.vertices:
        d = sorted((dist_to_segment(v.co, a, b), name) for name, (a, b) in segs.items())
        nearest.append(d)
        # Two nearest bones, sharp falloff: smooth joints, no finger bleeding into its neighbour.
        best = d[0][0]
        picks = [(n, 1.0 / (dist + 0.004) ** 4) for dist, n in d[:2] if dist < best + 0.02]
        total = sum(w for _, w in picks)
        for n, w in picks:
            groups[n].add([v.index], w / total, "REPLACE")
    for poly in arms.data.polygons:
        if poly.material_index >= 2:
            continue
        votes = [nearest[i][0][1] for i in poly.vertices]
        poly.material_index = 0 if sum(n in hand_bones for n in votes) * 2 > len(votes) else 1
    arms.parent = rig
    arms.modifiers.new("Armature", "ARMATURE").object = rig
    return arms


# ---------- animation ----------

def world_rot(rig, bone_name, axis, degrees):
    """Pose-basis quaternion that turns a bone around an armature-space axis (as seen in the rest pose)."""
    b = rig.data.bones[bone_name].matrix_local.to_3x3()
    q = Quaternion(axis.normalized(), math.radians(degrees)).to_matrix()
    return (b.inverted() @ q @ b).to_quaternion()


def grip_pose(rig, squeeze=0.0):
    """Right fist closed around the pole; left hand loose. squeeze 0..1 tightens during a swing."""
    pose = {}
    for side, curls, thumb in (("r", (62, 78, 55), 58), ("l", (14, 22, 16), 12)):
        _, _, _, f, _, n = arm_joints(side)
        axis = n.cross(f)  # rotating a finger about this axis bends it toward the palm
        extra = squeeze if side == "r" else 0.0
        for k, name in enumerate(FINGERS):
            spread = (k - 1.5) * (4 if side == "r" else 7)
            for i in range(3):
                pose[f"{name}_0{i + 1}_{side}"] = world_rot(rig, f"{name}_0{i + 1}_{side}", axis, curls[i] + 8 * extra + (spread if i == 0 else 0) * 0)
        tdir = (thumb_chain(side)[3] - thumb_chain(side)[1]).normalized()
        for i, share in ((1, 0.45), (2, 1.0), (3, 0.8)):  # the thumb wraps over the index finger
            pose[f"thumb_0{i}_{side}"] = world_rot(rig, f"thumb_0{i}_{side}", tdir.cross(n), share * (thumb + 6 * extra))
    return pose


def combine(*poses):
    out = {}
    for p in poses:
        for k, q in p.items():
            out[k] = out[k] @ q if k in out else q
    return out


def key_pose(rig, frame, pose):
    for pb in rig.pose.bones:
        pb.rotation_mode = "QUATERNION"
        pb.rotation_quaternion = pose.get(pb.name, Quaternion())
        pb.location = (0, 0, 0)
        pb.keyframe_insert("rotation_quaternion", frame=frame)
        pb.keyframe_insert("location", frame=frame)


def make_action(rig, name, frames, poses):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data_create()
    rig.animation_data.action = action
    for frame, pose in zip(frames, poses):
        key_pose(rig, frame, pose)
    return action, (frames[0], frames[-1])


def arm_turn(rig, side, deg_up, deg_in, deg_elbow=0.0):
    """Shoulder lifts (around the diver's left axis) and swings inward (around up); the elbow opens or bends."""
    s = side_sign(side)
    lift = world_rot(rig, f"upperarm_{side}", -LEFT, deg_up)  # positive = arm up
    swing = world_rot(rig, f"upperarm_{side}", UP, -deg_in * s)
    pose = {f"upperarm_{side}": swing @ lift}
    if deg_elbow:
        pose[f"lowerarm_{side}"] = world_rot(rig, f"lowerarm_{side}", -LEFT, deg_elbow)
    return pose


def build_actions(rig):
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="POSE")
    g = grip_pose(rig)
    breathe_out = combine(g, arm_turn(rig, "l", -2, 0), arm_turn(rig, "r", -1.5, 0))
    breathe_in = combine(g, arm_turn(rig, "l", 2.5, 1), arm_turn(rig, "r", 2, 1))
    actions = [make_action(rig, "A_Idle", [1, 36, 71], [breathe_out, breathe_in, breathe_out])]
    step_a = combine(g, arm_turn(rig, "l", 8, 0, -5), arm_turn(rig, "r", -5, 0))
    step_b = combine(g, arm_turn(rig, "l", -7, 0, 4), arm_turn(rig, "r", 4, 0))
    actions.append(make_action(rig, "A_Walk", [1, 16, 31], [step_a, step_b, step_a]))
    # Press: the free left hand reaches out and taps with straight fingers.
    reach = combine(arm_turn(rig, "l", 20, 12, -18), grip_pose(rig))
    for name in FINGERS:
        reach.pop(f"{name}_01_l", None)
    actions.append(make_action(rig, "A_Press", [1, 5, 8, 16], [g, reach, combine(reach, arm_turn(rig, "l", 3, 0)), g]))
    # Swing: right arm sweeps the net from the right through the crosshair to the left, then recovers.
    tight = grip_pose(rig, 1.0)
    wind = combine(tight, arm_turn(rig, "r", 6, -10, 4))
    hit = combine(tight, arm_turn(rig, "r", 8, 18, 6))
    follow = combine(tight, arm_turn(rig, "r", 4, 24, 2))
    actions.append(make_action(rig, "A_Swing", [1, 3, 6, 9, 15], [g, wind, hit, follow, g]))
    bpy.ops.object.mode_set(mode="OBJECT")
    return actions


def export_fbx(path, objects, bake_anim):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False,
        bake_anim=bake_anim, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True, mesh_smooth_type="FACE",
    )


def render_previews(rig, actions, folder):
    """First-person view (game FOV) and a close-up of the right hand, for checking without Unreal."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 24
    scene.cycles.device = "CPU"
    scene.render.resolution_x, scene.render.resolution_y = 640, 360
    world = bpy.data.worlds.new("Sea")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.01, 0.05, 0.07, 1)
    scene.world = world
    lamp = bpy.data.objects.new("Lamp", bpy.data.lights.new("Lamp", "AREA"))
    lamp.data.energy = 60
    lamp.data.size = 0.5
    lamp.location = (0.3, 0.2, 0.4)
    bpy.context.collection.objects.link(lamp)
    rim = bpy.data.objects.new("Rim", bpy.data.lights.new("Rim", "AREA"))
    rim.data.energy = 25
    rim.data.color = (0.4, 0.9, 1.0)
    rim.location = (-0.6, -0.9, 0.2)
    bpy.context.collection.objects.link(rim)
    pole = bpy.data.objects.new("Pole", bpy.data.meshes.new("Pole"))
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, segments=12, radius1=0.011, radius2=0.011, depth=0.9,
                          matrix=Matrix.Translation((0, 0.3, 0)) @ Matrix.Rotation(math.radians(-90), 4, "X"))
    bm.to_mesh(pole.data)
    bm.free()
    bpy.context.collection.objects.link(pole)
    pole.parent = rig
    pole.parent_type = "BONE"
    pole.parent_bone = "grip_r"  # bone Y = pole direction
    pole.matrix_parent_inverse = Matrix()
    pole.location = (0, -0.05, 0)  # bone parenting places the child at the bone tail
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    bpy.context.collection.objects.link(cam)
    scene.camera = cam
    grip = grip_line()[0]
    shots = [("fp", Vector((0, 0, 0)), Vector((0, -1, -0.12)), 92), ("close", grip + Vector((-0.22, -0.28, 0.12)), grip, 45)]
    for action, (start, end) in actions:
        rig.animation_data.action = action
        for frame in ([start, (start + end) // 2] if action.name in PREVIEW_ACTIONS else []):
            scene.frame_set(frame)
            for tag, loc, target, fov in shots:
                cam.location = loc
                cam.rotation_euler = (target - loc).to_track_quat("-Z", "Y").to_euler()
                cam.data.sensor_fit = "HORIZONTAL"
                cam.data.angle = math.radians(fov)
                scene.render.filepath = os.path.join(folder, f"{action.name}_{frame}_{tag}.png")
                bpy.ops.render.render(write_still=True)


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    preview = argv[argv.index("--preview") + 1] if "--preview" in argv else None
    os.makedirs(OUT, exist_ok=True)
    reset_scene()
    rig = build_armature()
    arms = build_mesh(rig)
    actions = build_actions(rig)
    if preview:
        render_previews(rig, actions, preview)
        return
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "DiverArms.blend"))
    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.rotation_quaternion = Quaternion()
        pb.location = (0, 0, 0)
    export_fbx(os.path.join(OUT, "SK_DiverArms.fbx"), [rig, arms], bake_anim=False)
    scene = bpy.context.scene
    for action, (start, end) in actions:
        rig.animation_data.action = action
        scene.frame_start, scene.frame_end = start, end
        export_fbx(os.path.join(OUT, f"{action.name}.fbx"), [rig], bake_anim=True)
    print("Diver arms exported to", os.path.abspath(OUT))


if __name__ == "__main__":
    main()
