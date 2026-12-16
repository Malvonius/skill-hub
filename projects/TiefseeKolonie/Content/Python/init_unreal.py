"""Tiefsee-Kolonie editor setup. Unreal runs this file at every editor start (PythonScriptPlugin).

Creates, only when missing:
  /Game/Diver2/SK_DiverArms, A_Idle, A_Walk, A_Press, A_Swing   from Tools/Art/*.fbx (made by Tools/Blender/make_diver_arms.py)
  /Game/Tiefsee/M_TKNeon                               glowing material: Color (vector) + Glow (scalar) -> emissive
  /Game/Tiefsee/M_TKVertex                             vertex-colour material for the sea props: VertexColor * Color
  /Game/Props/SM_ReefFish, SM_Crab, SM_Coral, ...      from Tools/Art/Props/*.fbx (made by Tools/Blender/make_sea_props.py)
  /Game/Props/SM_StoneBlock, SM_Dome, SM_House, ...    Atlantis building kit (Tools/Blender/make_atlantis_kit.py)
The C++ code loads these by path and falls back to simple shapes and the engine material when they are missing.
Delete an asset to have it re-created at the next editor start.
"""
import os

import unreal

ART_DIR = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Tools", "Art")
DIVER_DIR = "/Game/Diver2"  # v2: glove hands with fingers; a new folder so old imports never shadow it
LOOK_DIR = "/Game/Tiefsee"
ANIMS = ("A_Idle", "A_Walk", "A_Press", "A_Swing")
PROPS_DIR = "/Game/Props"
PROPS = ("SM_ReefFish", "SM_Crab", "SM_Coral", "SM_FanCoral", "SM_BrainCoral", "SM_Anemone", "SM_SeaGrass", "SM_Starfish", "SM_Merfolk")
KIT = ("SM_StoneBlock", "SM_FlutedColumn", "SM_Dome", "SM_Spire", "SM_Tower", "SM_House")  # Tools/Blender/make_atlantis_kit.py


def _import(fbx_name, dest_name, options, dest_dir=DIVER_DIR):
    path = os.path.join(ART_DIR, fbx_name)
    if not os.path.isfile(path):
        unreal.log_warning(f"Tiefsee: {path} missing, run the scripts in Tools/Blender")
        return []
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", path)
    task.set_editor_property("destination_path", dest_dir)
    task.set_editor_property("destination_name", dest_name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return list(task.get_editor_property("imported_object_paths"))


def _import_diver():
    assets = unreal.EditorAssetLibrary
    mesh_path = f"{DIVER_DIR}/SK_DiverArms"
    if not assets.does_asset_exist(mesh_path):
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("import_animations", False)
        ui.set_editor_property("import_materials", True)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        _import("SK_DiverArms.fbx", "SK_DiverArms", ui)
    mesh = unreal.load_asset(mesh_path)
    if not mesh:
        unreal.log_warning("Tiefsee: SK_DiverArms import failed; the diver uses its fallback gloves")
        return
    skeleton = mesh.get_editor_property("skeleton")
    for anim in ANIMS:
        target = f"{DIVER_DIR}/{anim}"
        if assets.does_asset_exist(target):
            continue
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", False)
        ui.set_editor_property("import_animations", True)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("skeleton", skeleton)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
        imported = _import(f"{anim}.fbx", anim, ui)
        # The importer may append the Blender take name ("A_Idle_DiverArms_A_Idle"): give it the exact name the C++ loads.
        if not assets.does_asset_exist(target):
            for obj_path in imported:
                obj = unreal.load_asset(obj_path)
                if obj and obj.get_class().get_name() == "AnimSequence":
                    assets.rename_asset(obj_path.split(".")[0], target)
                    break
        if not assets.does_asset_exist(target):
            unreal.log_warning(f"Tiefsee: animation {anim} not imported")


def _import_props():
    for name in PROPS + KIT:
        if unreal.EditorAssetLibrary.does_asset_exist(f"{PROPS_DIR}/{name}"):
            continue
        ui = unreal.FbxImportUI()
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", False)
        ui.set_editor_property("import_materials", False)
        ui.set_editor_property("import_textures", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
        ui.static_mesh_import_data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
        ui.static_mesh_import_data.set_editor_property("combine_meshes", True)
        _import(os.path.join("Props", f"{name}.fbx"), name, ui, PROPS_DIR)
        mesh = unreal.load_asset(f"{PROPS_DIR}/{name}")
        if mesh and name in KIT:
            # The diver walks on the ruins: collide with the real shape, not an auto-made hull.
            body = mesh.get_editor_property("body_setup")
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            unreal.EditorAssetLibrary.save_loaded_asset(mesh)


def _make_vertex():
    """Opaque material for the sea props: their colours are painted into the vertices."""
    path = f"{LOOK_DIR}/M_TKVertex"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return
    lib = unreal.MaterialEditingLibrary
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_TKVertex", LOOK_DIR, unreal.Material, unreal.MaterialFactoryNew())
    vcol = lib.create_material_expression(mat, unreal.MaterialExpressionVertexColor, -700, 0)
    color = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 200)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    base = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -400, 100)
    lib.connect_material_expressions(vcol, "", base, "A")
    lib.connect_material_expressions(color, "", base, "B")
    glow = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 400)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.0)
    emissive = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -200, 300)
    lib.connect_material_expressions(base, "", emissive, "A")
    lib.connect_material_expressions(glow, "", emissive, "B")
    rough = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -200, 500)
    rough.set_editor_property("r", 0.6)
    lib.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)


def _make_neon():
    path = f"{LOOK_DIR}/M_TKNeon"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return
    lib = unreal.MaterialEditingLibrary
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_TKNeon", LOOK_DIR, unreal.Material, unreal.MaterialFactoryNew())
    color = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    glow = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, 250)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.0)
    emissive = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 200)
    lib.connect_material_expressions(color, "", emissive, "A")
    lib.connect_material_expressions(glow, "", emissive, "B")
    rough = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -350, 400)
    rough.set_editor_property("r", 0.55)
    lib.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("used_with_skeletal_mesh", True)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)


def _make_jelly():
    """Translucent jelly flesh: clear centre, glowing rim (fresnel), like a real medusa bell."""
    path = f"{LOOK_DIR}/M_TKJelly"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return
    lib = unreal.MaterialEditingLibrary
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_TKJelly", LOOK_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("two_sided", True)
    color = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, 0)
    color.set_editor_property("parameter_name", "Color")
    color.set_editor_property("default_value", unreal.LinearColor(0.6, 0.8, 1.0, 1.0))
    glow = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 250)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 2.0)
    fresnel = lib.create_material_expression(mat, unreal.MaterialExpressionFresnel, -900, 450)
    fresnel.set_editor_property("exponent", 2.5)
    fresnel.set_editor_property("base_reflect_fraction", 0.08)
    color_glow = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -600, 150)
    lib.connect_material_expressions(color, "", color_glow, "A")
    lib.connect_material_expressions(glow, "", color_glow, "B")
    emissive = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 250)
    lib.connect_material_expressions(color_glow, "", emissive, "A")
    lib.connect_material_expressions(fresnel, "", emissive, "B")
    opacity = lib.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -350, 500)
    opacity.set_editor_property("const_a", 0.12)
    opacity.set_editor_property("const_b", 0.85)
    lib.connect_material_expressions(fresnel, "", opacity, "Alpha")
    spec = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -350, 700)
    spec.set_editor_property("r", 0.9)
    lib.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    lib.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    lib.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)


def _setup():
    # Use the classic FBX importer: its options (skeleton, mesh type) are what this script sets.
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX false")
    for step in (_make_neon, _make_jelly, _make_vertex, _import_diver, _import_props):
        try:
            step()
        except Exception as error:  # one failed step must not block the other or the editor
            unreal.log_error(f"Tiefsee setup {step.__name__}: {error}")


_tick_handle = None


def _on_tick(_delta):
    # Wait until the editor and the asset registry are ready, then run once.
    if unreal.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
        return
    unreal.unregister_slate_post_tick_callback(_tick_handle)
    _setup()


if hasattr(unreal, "EditorAssetLibrary") and hasattr(unreal, "register_slate_post_tick_callback"):
    _tick_handle = unreal.register_slate_post_tick_callback(_on_tick)
