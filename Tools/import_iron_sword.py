# Import the player's iron sword (Export/SM_IronSword.fbx, made by Export/Blender/scripts/props/gen_iron_sword.py)
#   -> /Game/Characters/PlayerKnight/Weapon/SM_IronSword (Nanite off, no collision) + material M_IronSword
#   (BaseColor = VertexColor^2.2 * Tint, Metallic = VertexColor A, Roughness param; no camera-occlusion dither).
# Given to the player with the knight body by AModelSwapVolume::NewWeapon.
# Headless:  UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="<this file>" -unattended -nullrhi -nosplash -stdout
import os
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DEST = "/Game/Characters/PlayerKnight/Weapon"
NAME = "SM_IronSword"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda m: unreal.log_warning("IRONSWORD " + m)

MAT = f"{DEST}/M_IronSword"
if eal.does_asset_exist(f"{DEST}/{NAME}"):
    eal.delete_asset(f"{DEST}/{NAME}")
if eal.does_asset_exist(MAT):
    eal.delete_asset(MAT)
existing = set(a.split(".")[0] for a in eal.list_assets(DEST, recursive=False))
mat = tools.create_asset("M_IronSword", DEST, unreal.Material, unreal.MaterialFactoryNew())
E = lambda cls, x, y: mel.create_material_expression(mat, cls, x, y)


def scalar(n, v, x, y):
    e = E(unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", v); return e


vc = E(unreal.MaterialExpressionVertexColor, -900, 0)
pw = E(unreal.MaterialExpressionPower, -650, 0); pw.set_editor_property("const_exponent", 2.2)
mel.connect_material_expressions(vc, "", pw, "Base")
tint = E(unreal.MaterialExpressionVectorParameter, -650, 200)
tint.set_editor_property("parameter_name", "Tint"); tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
bm = E(unreal.MaterialExpressionMultiply, -400, 0)
mel.connect_material_expressions(pw, "", bm, "A"); mel.connect_material_expressions(tint, "", bm, "B")
mel.connect_material_property(bm, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(vc, "A", unreal.MaterialProperty.MP_METALLIC)
mel.connect_material_property(scalar("Roughness", 0.35, -400, 300), "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.recompile_material(mat); eal.save_asset(MAT, only_if_is_dirty=False)

task = unreal.AssetImportTask()
task.set_editor_property("filename", os.path.join(PROJ, "Export", f"{NAME}.fbx"))
task.set_editor_property("destination_path", DEST); task.set_editor_property("automated", True)
task.set_editor_property("replace_existing", True); task.set_editor_property("save", False)
tools.import_asset_tasks([task])
path = f"{DEST}/{NAME}"
mesh = unreal.load_asset(path)
if not mesh:
    log("FAILED import")
    raise SystemExit
for i in range(len(mesh.get_editor_property("static_materials"))):
    mesh.set_material(i, mat)
ns = mesh.get_editor_property("nanite_settings"); ns.set_editor_property("enabled", False)
mesh.set_editor_property("nanite_settings", ns)
mesh.get_editor_property("body_setup").set_editor_property("agg_geom", unreal.KAggregateGeom())   # no collision
eal.save_asset(path, only_if_is_dirty=False)
for a in eal.list_assets(DEST, recursive=False):                    # material Interchange may have made from the FBX
    p = a.split(".")[0]
    n = p.split("/")[-1]
    if p not in existing and n not in (NAME, "M_IronSword"):
        eal.delete_asset(a); log("removed leftover " + n)
b = mesh.get_bounding_box()
log(f"OK size_cm=({b.max.x - b.min.x:.1f},{b.max.y - b.min.y:.1f},{b.max.z - b.min.z:.1f}) z=({b.min.z:.1f}..{b.max.z:.1f})")
wood = unreal.load_asset(f"{DEST}/SM_WoodSword")
if wood:
    w = wood.get_bounding_box()
    log(f"wood z=({w.min.z:.1f}..{w.max.z:.1f})")

if "executepythonscript" in unreal.SystemLibrary.get_command_line().lower():
    unreal.SystemLibrary.quit_editor()
