# Import the last boss rigged onto the mannequin (Export/SKM_LastBoss.fbx, made by
# Export/Blender/scripts/characters/fit_last_boss.py from the user's Export/Blender/LastBoss.blend)
# -> /Game/Characters/LastBoss/SKM_LastBoss on the existing skeleton SK_Mannequin + T_LastBoss_BC / M_LastBoss
# (base colour only, from the Tripo texture). Nothing else (not placed, no BP, no physics asset).
# Headless:  UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="<this file>" -unattended -nullrhi -nosplash -stdout
import os
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DEST = "/Game/Characters/LastBoss"
NAME = "SKM_LastBoss"
TEX_SRC = os.path.join(PROJ, "Export", "Textures", "LastBoss", "T_LastBoss_BC.jpg")
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda m: unreal.log_warning("LASTBOSS " + m)

skeleton = unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin")

# ---- texture
t = unreal.AssetImportTask()
t.set_editor_property("filename", TEX_SRC); t.set_editor_property("destination_path", DEST)
t.set_editor_property("automated", True); t.set_editor_property("replace_existing", True); t.set_editor_property("save", True)
tools.import_asset_tasks([t])
tex = unreal.load_asset(f"{DEST}/T_LastBoss_BC")
log(f"texture {'OK' if tex else 'FAILED'}")

# ---- mesh
if eal.does_asset_exist(f"{DEST}/{NAME}"):
    eal.delete_asset(f"{DEST}/{NAME}")   # re-import keeps stored settings: start clean
ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", True)
ui.set_editor_property("import_as_skeletal", True)
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
ui.set_editor_property("skeleton", skeleton)
ui.set_editor_property("import_materials", False)
ui.set_editor_property("import_textures", False)
ui.set_editor_property("import_animations", False)
ui.set_editor_property("create_physics_asset", False)
task = unreal.AssetImportTask()
task.set_editor_property("filename", os.path.join(PROJ, "Export", NAME + ".fbx"))
task.set_editor_property("destination_path", DEST)
task.set_editor_property("automated", True); task.set_editor_property("replace_existing", True)
task.set_editor_property("save", False); task.set_editor_property("options", ui)
tools.import_asset_tasks([task])
mesh = unreal.load_asset(f"{DEST}/{NAME}")
if not mesh:
    log("FAILED import")
    raise SystemExit

# ---- material: base colour texture
MAT = f"{DEST}/M_LastBoss"
if eal.does_asset_exist(MAT):
    eal.delete_asset(MAT)
mat = tools.create_asset("M_LastBoss", DEST, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("used_with_skeletal_mesh", True)
bc = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
bc.set_editor_property("parameter_name", "BaseColorMap"); bc.set_editor_property("texture", tex)
mel.connect_material_property(bc, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
rough = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -500, 300)
rough.set_editor_property("parameter_name", "Roughness"); rough.set_editor_property("default_value", 0.8)
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mat); eal.save_asset(MAT, only_if_is_dirty=False)

mats = []
for m in mesh.get_editor_property("materials"):   # elements are copies: edit and set the whole list back
    m.set_editor_property("material_interface", mat)
    mats.append(m)
mesh.set_editor_property("materials", mats)
eal.save_asset(f"{DEST}/{NAME}", only_if_is_dirty=False)
for a in eal.list_assets(DEST, recursive=False):   # anything else the importer made
    n = a.split(".")[-1]
    if n not in (NAME, "M_LastBoss", "T_LastBoss_BC"):
        log("leftover asset (kept): " + n)
b = mesh.get_bounds()
sk = mesh.get_editor_property("skeleton")
log(f"mesh OK skeleton={sk.get_name() if sk else None} slots={len(mats)} "
    f"extent=({b.box_extent.x:.0f},{b.box_extent.y:.0f},{b.box_extent.z:.0f}) origin_z={b.origin.z:.0f}")

if "executepythonscript" in unreal.SystemLibrary.get_command_line().lower():
    unreal.SystemLibrary.quit_editor()
