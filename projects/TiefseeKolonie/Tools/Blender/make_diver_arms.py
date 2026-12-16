"""First-person diver arms for Tiefsee-Kolonie, built and animated entirely by script.

Run in Blender 4.x/5.x:  blender -b -P Tools/Blender/make_diver_arms.py
Or open Blender > Scripting > Open > Run Script.

Writes into Tools/Art/:
  DiverArms.blend      editable source (tweak poses or colors, then re-run the export part)
  SK_DiverArms.fbx     skinned mesh + skeleton
  A_Idle.fbx, A_Walk.fbx, A_Press.fbx   one animation each (same skeleton)

Arms reach toward -Y (Blender convention). Unreal imports them reaching toward +Y; the game turns
them to the camera's forward axis. 1 Blender unit = 1 m = 100 cm in Unreal.
"""
import math
import os

import bpy  # first: bmesh and mathutils come with it outside Blender (pip bpy)
import bmesh
from mathutils import Matrix, Vector

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Art")
FPS = 30

# Palette (matches TKLook in the game): deep teal suit, amber gloves, brass cuffs, cyan gadget glow.
SUIT = (0.02, 0.16, 0.20, 1.0)
STRIPE = (0.10, 0.85, 1.00, 1.0)
GLOVE = (1.00, 0.55, 0.08, 1.0)
BRASS = (0.80, 0.55, 0.18, 1.0)
SCREEN = (0.20, 1.00, 0.85, 1.0)

# Rest pose joints per side (x is mirrored): shoulder -> elbow -> wrist -> knuckles -> fingertip.
JOINTS = {
    "upperarm": (Vector((0.24, 0.05, -0.30)), Vector((0.27, -0.22, -0.34))),
    "lowerarm": (Vector((0.27, -0.22, -0.34)), Vector((0.19, -0.48, -0.24))),
    "hand": (Vector((0.19, -0.48, -0.24)), Vector((0.17, -0.58, -0.22))),
    "fingers": (Vector((0.17, -0.58, -0.22)), Vector((0.16, -0.66, -0.23))),
}
BONE_ORDER = ("upperarm", "lowerarm", "hand", "fingers")


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.fps = FPS
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 1.0


def make_material(name, color, emission=0.0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = color
    bsdf.inputs["Roughness"].default_value = 0.45
    if emission > 0.0:
        bsdf.inputs["Emission Color"].default_value = color
        bsdf.inputs["Emission Strength"].default_value = emission
    mat.diffuse_color = color
    return mat


def mirrored(v, side):
    return Vector((v.x if side == "l" else -v.x, v.y, v.z))  # looking along -Y, +X is the left


def build_armature():
    arm_data = bpy.data.armatures.new("DiverArmsRig")
    rig = bpy.data.objects.new("DiverArms", arm_data)
    bpy.context.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    root = arm_data.edit_bones.new("root")
    root.head, root.tail = Vector((0, 0, 0)), Vector((0, 0, 0.1))
    for side in ("l", "r"):
        parent = root
        for name in BONE_ORDER:
            head, tail = JOINTS[name]
            bone = arm_data.edit_bones.new(f"{name}_{side}")
            bone.head, bone.tail = mirrored(head, side), mirrored(tail, side)
            bone.parent = parent
            bone.use_connect = name != "upperarm"
            parent = bone
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def tube(bm, a, b, r0, r1, segments=12):
    """Tapered closed cylinder from a to b."""
    axis = b - a
    rot = axis.normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
    mat = Matrix.Translation((a + b) * 0.5) @ rot
    bmesh.ops.create_cone(bm, cap_ends=True, segments=segments, radius1=r0, radius2=r1, depth=axis.length, matrix=mat)


def blob(bm, center, size, segments=10):
    mat = Matrix.Translation(center) @ Matrix.Diagonal((size.x, size.y, size.z, 1.0))
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=8, radius=1.0, matrix=mat)


def build_mesh(rig):
    mats = [
        make_material("M_DiverSuit", SUIT),
        make_material("M_DiverStripe", STRIPE, 4.0),
        make_material("M_DiverGlove", GLOVE),
        make_material("M_DiverBrass", BRASS),
        make_material("M_DiverScreen", SCREEN, 8.0),
    ]
    mesh = bpy.data.meshes.new("SK_DiverArms")
    obj = bpy.data.objects.new("SK_DiverArms", mesh)
    bpy.context.collection.objects.link(obj)
    for m in mats:
        mesh.materials.append(m)
    groups = {bone.name: obj.vertex_groups.new(name=bone.name).index for bone in rig.data.bones}

    bm = bmesh.new()
    layer = bm.verts.layers.deform.verify()

    def part(bone, mat_index, make):
        """Adds geometry via make(bm), binds every new vertex rigidly to one bone, sets its material."""
        old_verts, old_faces = set(bm.verts), set(bm.faces)
        make(bm)
        for v in bm.verts:
            if v not in old_verts:
                v[layer][groups[bone]] = 1.0
        for f in bm.faces:
            if f not in old_faces:
                f.material_index = mat_index
                f.smooth = True

    for side in ("l", "r"):
        sh, el = (mirrored(v, side) for v in JOINTS["upperarm"])
        wr = mirrored(JOINTS["lowerarm"][1], side)
        kn = mirrored(JOINTS["hand"][1], side)
        tip = mirrored(JOINTS["fingers"][1], side)
        palm = wr.lerp(kn, 0.55)
        thumb = palm + Vector((0.045 if side == "r" else -0.045, -0.02, 0.02))
        part(f"upperarm_{side}", 0, lambda b: tube(b, sh, el, 0.075, 0.065))
        part(f"upperarm_{side}", 1, lambda b: tube(b, el.lerp(sh, 0.35), el.lerp(sh, 0.28), 0.079, 0.079))
        part(f"lowerarm_{side}", 0, lambda b: tube(b, el, wr, 0.064, 0.052))
        part(f"lowerarm_{side}", 3, lambda b: tube(b, wr.lerp(el, 0.12), wr, 0.067, 0.067))
        part(f"hand_{side}", 2, lambda b: blob(b, palm, Vector((0.055, 0.075, 0.03))))
        part(f"hand_{side}", 2, lambda b: blob(b, thumb, Vector((0.018, 0.04, 0.018)), 8))
        part(f"fingers_{side}", 2, lambda b: blob(b, kn.lerp(tip, 0.5), Vector((0.05, 0.055, 0.026))))
        if side == "l":  # wrist gadget: the plankton counter with a glowing screen
            gadget = wr.lerp(el, 0.3) + Vector((0.0, 0.0, 0.06))
            part("lowerarm_l", 3, lambda b: blob(b, gadget, Vector((0.05, 0.07, 0.022)), 12))
            part("lowerarm_l", 4, lambda b: blob(b, gadget + Vector((0, 0, 0.016)), Vector((0.038, 0.055, 0.01)), 12))

    bm.to_mesh(mesh)
    bm.free()
    obj.parent = rig
    obj.modifiers.new("Armature", "ARMATURE").object = rig
    return obj


def key_pose(rig, frame, pose):
    """pose: {bone: (euler_xyz_degrees, location_offset)}; unlisted bones go to rest."""
    for pb in rig.pose.bones:
        rot, loc = pose.get(pb.name, ((0, 0, 0), (0, 0, 0)))
        pb.rotation_mode = "XYZ"
        pb.rotation_euler = [math.radians(a) for a in rot]
        pb.location = loc
        pb.keyframe_insert("rotation_euler", frame=frame)
        pb.keyframe_insert("location", frame=frame)


def both(name, rot_l, rot_r):
    return {f"{name}_l": (rot_l, (0, 0, 0)), f"{name}_r": (rot_r, (0, 0, 0))}


def make_action(rig, name, frames, poses):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    rig.animation_data_create()
    rig.animation_data.action = action
    for frame, pose in zip(frames, poses):
        key_pose(rig, frame, pose)
    return action, (frames[0], frames[-1])


def build_actions(rig):
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="POSE")
    # Idle: slow breathing, arms float in the water. Loops: first key == last key.
    out_ = {**both("upperarm", (-3, 0, -1), (-3, 0, 1)), **both("lowerarm", (4, 0, 0), (4, 0, 0)), **both("fingers", (2, 0, 0), (2, 0, 0))}
    in_ = {**both("upperarm", (4, 0, 2), (4, 0, -2)), **both("lowerarm", (-3, 0, 0), (-3, 0, 0)), **both("fingers", (8, 0, 0), (8, 0, 0))}
    actions = [make_action(rig, "A_Idle", [1, 31, 61], [out_, in_, out_])]
    # Walk: heavy seafloor steps, arms swing opposite.
    a = {**both("upperarm", (14, 0, 3), (-12, 0, -3)), **both("lowerarm", (-8, 0, 0), (6, 0, 0))}
    b = {**both("upperarm", (-12, 0, 3), (14, 0, -3)), **both("lowerarm", (6, 0, 0), (-8, 0, 0))}
    actions.append(make_action(rig, "A_Walk", [1, 16, 31], [a, b, a]))
    # Press: right hand reaches forward, taps, returns. Plays once.
    reach = {"upperarm_r": ((-28, 0, 6), (0, 0, 0)), "lowerarm_r": ((22, 0, 0), (0, 0, 0)), "fingers_r": ((-20, 0, 0), (0, 0, 0))}
    tap = {"upperarm_r": ((-34, 0, 6), (0, -0.04, 0)), "lowerarm_r": ((26, 0, 0), (0, 0, 0)), "fingers_r": ((10, 0, 0), (0, 0, 0))}
    actions.append(make_action(rig, "A_Press", [1, 5, 8, 16], [{}, reach, tap, {}]))
    bpy.ops.object.mode_set(mode="OBJECT")
    return actions


def export_fbx(path, objects, bake_anim):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(
        filepath=path,
        use_selection=True,
        object_types={"ARMATURE", "MESH"},
        add_leaf_bones=False,
        bake_anim=bake_anim,
        bake_anim_use_all_actions=False,
        bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True,
        mesh_smooth_type="FACE",
    )


def main():
    os.makedirs(OUT, exist_ok=True)
    reset_scene()
    rig = build_armature()
    arms = build_mesh(rig)
    actions = build_actions(rig)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "DiverArms.blend"))

    rig.animation_data.action = None
    for pb in rig.pose.bones:
        pb.rotation_euler = (0, 0, 0)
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
