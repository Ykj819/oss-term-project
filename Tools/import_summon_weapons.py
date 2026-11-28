# Last boss assets (2026-11-29):
#   - Export/SM_Summon{Sword,Spear,Axe,Arrow}.fbx (Export/Blender/scripts/props/gen_summon_weapons.py)
#       -> /Game/Characters/LastBoss/Weapons/SM_Summon* (Nanite off, no collision)
#   - M_SummonWeapon (masked): BaseColor = VertexColor^2.2, Metallic = VertexColor A, Roughness 0.3,
#       Emissive = (Fresnel rim + 0.08) * GlowColor * Glow, OpacityMask = DitherTemporalAA(Fade) (appear / vanish).
#       ASummonedWeapon sets Glow (scaled by the level's sun, physical exposure) and Fade.
#   - M_SummonWarning (unlit translucent, for the engine Plane): Shape 0 = ring + faint disc, 1 = rectangle outline + fill;
#       params Color, Glow, Opacity.
#   - Export/MM_LastBoss_Summon.fbx (Export/Blender/scripts/mannequin/build_lastboss_summon.py)
#       -> /Game/Characters/LastBoss/Anims/MM_LastBoss_Summon on SK_Mannequin
# Headless (editor closed):
#   UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript="<abs/forward/slash/path>" -unattended -nullrhi -nosplash -stdout
import os
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
WDIR = "/Game/Characters/LastBoss/Weapons"
ADIR = "/Game/Characters/LastBoss/Anims"
MESHES = ("SM_SummonSword", "SM_SummonSpear", "SM_SummonAxe", "SM_SummonArrow")
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda m: unreal.log_warning("SUMMONIMP " + str(m))


def new_material(name):
    path = f"{WDIR}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, WDIR, unreal.Material, unreal.MaterialFactoryNew()), path


def scalar(m, n, v, x, y):
    e = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", v); return e


def vector(m, n, c, x, y):
    e = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, x, y)
    e.set_editor_property("parameter_name", n); e.set_editor_property("default_value", unreal.LinearColor(*c)); return e


def C(a, ao, b, bi):
    if not mel.connect_material_expressions(a, ao, b, bi):
        log(f"(warn) connect failed -> {bi}")


# ---------------------------------------------------------------- M_SummonWeapon
mat, MAT = new_material("M_SummonWeapon")
E = lambda cls, x, y: mel.create_material_expression(mat, cls, x, y)
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
vc = E(unreal.MaterialExpressionVertexColor, -1000, 0)
pw = E(unreal.MaterialExpressionPower, -800, 0); pw.set_editor_property("const_exponent", 2.2)
C(vc, "", pw, "Base")
mel.connect_material_property(pw, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(vc, "A", unreal.MaterialProperty.MP_METALLIC)
mel.connect_material_property(scalar(mat, "Roughness", 0.3, -800, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
fr = E(unreal.MaterialExpressionFresnel, -1000, 400); fr.set_editor_property("exponent", 2.5)
add = E(unreal.MaterialExpressionAdd, -800, 400); C(fr, "", add, "A"); add.set_editor_property("const_b", 0.08)
gc = vector(mat, "GlowColor", (0.55, 0.32, 1.0, 1), -800, 550)
m1 = E(unreal.MaterialExpressionMultiply, -600, 450); C(add, "", m1, "A"); C(gc, "", m1, "B")
m2 = E(unreal.MaterialExpressionMultiply, -400, 450); C(m1, "", m2, "A"); C(scalar(mat, "Glow", 1.0, -600, 650), "", m2, "B")
mel.connect_material_property(m2, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
dither_fn = unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA")
dith = E(unreal.MaterialExpressionMaterialFunctionCall, -400, 800)
dith.set_editor_property("material_function", dither_fn)
fade = scalar(mat, "Fade", 1.0, -650, 800)
if not mel.connect_material_expressions(fade, "", dith, "Alpha Threshold"):
    C(fade, "", dith, "AlphaThreshold")
mel.connect_material_property(dith, "", unreal.MaterialProperty.MP_OPACITY_MASK)
mel.recompile_material(mat); eal.save_asset(MAT, only_if_is_dirty=False)

# ---------------------------------------------------------------- M_SummonWarning
wm, WMAT = new_material("M_SummonWarning")
E = lambda cls, x, y: mel.create_material_expression(wm, cls, x, y)
wm.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
wm.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
wm.set_editor_property("two_sided", True)
tc = E(unreal.MaterialExpressionTextureCoordinate, -1800, 0)
s05 = E(unreal.MaterialExpressionSubtract, -1650, 0); C(tc, "", s05, "A"); s05.set_editor_property("const_b", 0.5)
uv2 = E(unreal.MaterialExpressionMultiply, -1500, 0); C(s05, "", uv2, "A"); uv2.set_editor_property("const_b", 2.0)
dp = E(unreal.MaterialExpressionDotProduct, -1350, -150); C(uv2, "", dp, "A"); C(uv2, "", dp, "B")
ln = E(unreal.MaterialExpressionSquareRoot, -1200, -150); C(dp, "", ln, "")     # Length node gave float2 -> compile error
ab = E(unreal.MaterialExpressionAbs, -1350, 100); C(uv2, "", ab, "")
# x / y of |uv| as dot products with (1,0) / (0,1) (component masks here still left a float2 -> compile error)
ex = E(unreal.MaterialExpressionConstant2Vector, -1350, 250); ex.set_editor_property("r", 1.0); ex.set_editor_property("g", 0.0)
ey = E(unreal.MaterialExpressionConstant2Vector, -1350, 350); ey.set_editor_property("r", 0.0); ey.set_editor_property("g", 1.0)
mr = E(unreal.MaterialExpressionDotProduct, -1200, 50); C(ab, "", mr, "A"); C(ex, "", mr, "B")
mg = E(unreal.MaterialExpressionDotProduct, -1200, 150); C(ab, "", mg, "A"); C(ey, "", mg, "B")
bx = E(unreal.MaterialExpressionMax, -1050, 100); C(mr, "", bx, "A"); C(mg, "", bx, "B")
d = E(unreal.MaterialExpressionLinearInterpolate, -900, 0)
C(ln, "", d, "A"); C(bx, "", d, "B"); C(scalar(wm, "Shape", 0.0, -1050, 250), "", d, "Alpha")
one_m = E(unreal.MaterialExpressionOneMinus, -750, -100); C(d, "", one_m, "")
edge = E(unreal.MaterialExpressionMultiply, -600, -100); C(one_m, "", edge, "A"); edge.set_editor_property("const_b", 25.0)
inside = E(unreal.MaterialExpressionSaturate, -450, -100); C(edge, "", inside, "")
rs = E(unreal.MaterialExpressionSubtract, -750, 100); C(d, "", rs, "A"); rs.set_editor_property("const_b", 0.8)
rm = E(unreal.MaterialExpressionMultiply, -600, 100); C(rs, "", rm, "A"); rm.set_editor_property("const_b", 5.0)
rim = E(unreal.MaterialExpressionSaturate, -450, 100); C(rm, "", rim, "")
rim2 = E(unreal.MaterialExpressionMultiply, -300, 100); C(rim, "", rim2, "A"); rim2.set_editor_property("const_b", 0.8)
fill = E(unreal.MaterialExpressionAdd, -150, 100); C(rim2, "", fill, "A"); fill.set_editor_property("const_b", 0.2)
val = E(unreal.MaterialExpressionMultiply, 0, 0); C(inside, "", val, "A"); C(fill, "", val, "B")
col = vector(wm, "Color", (1.0, 0.3, 0.85, 1), -300, 300)
cg = E(unreal.MaterialExpressionMultiply, 0, 300); C(col, "", cg, "A"); C(scalar(wm, "Glow", 1.0, -300, 450), "", cg, "B")
em = E(unreal.MaterialExpressionMultiply, 200, 200); C(cg, "", em, "A"); C(val, "", em, "B")
mel.connect_material_property(em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
op = E(unreal.MaterialExpressionMultiply, 200, 0); C(val, "", op, "A"); C(scalar(wm, "Opacity", 0.8, 0, 450), "", op, "B")
mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
mel.recompile_material(wm); eal.save_asset(WMAT, only_if_is_dirty=False)

# ---------------------------------------------------------------- meshes
existing = set(a.split(".")[0] for a in eal.list_assets(WDIR, recursive=False))
for name in MESHES:
    path = f"{WDIR}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(PROJ, "Export", f"{name}.fbx"))
    task.set_editor_property("destination_path", WDIR); task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True); task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    mesh = unreal.load_asset(path)
    if not mesh:
        log(f"FAILED import {name}"); continue
    for i in range(len(mesh.get_editor_property("static_materials"))):
        mesh.set_material(i, mat)
    ns = mesh.get_editor_property("nanite_settings"); ns.set_editor_property("enabled", False)
    mesh.set_editor_property("nanite_settings", ns)
    mesh.get_editor_property("body_setup").set_editor_property("agg_geom", unreal.KAggregateGeom())
    eal.save_asset(path, only_if_is_dirty=False)
    b = mesh.get_bounding_box()
    log(f"OK {name} size_cm=({b.max.x - b.min.x:.0f},{b.max.y - b.min.y:.0f},{b.max.z - b.min.z:.0f}) z=({b.min.z:.0f}..{b.max.z:.0f})")
for a in eal.list_assets(WDIR, recursive=False):          # materials Interchange may have made from the FBX
    p = a.split(".")[0]; n = p.split("/")[-1]
    if p not in existing and n not in MESHES + ("M_SummonWeapon", "M_SummonWarning"):
        eal.delete_asset(a); log("removed leftover " + n)

# ---------------------------------------------------------------- summon animation
ui = unreal.FbxImportUI()
ui.set_editor_property("import_mesh", False); ui.set_editor_property("import_animations", True)
ui.set_editor_property("import_as_skeletal", True)
ui.set_editor_property("skeleton", unreal.load_asset("/Game/Characters/Mannequins/Meshes/SK_Mannequin"))
ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
ui.set_editor_property("import_materials", False); ui.set_editor_property("import_textures", False)
task = unreal.AssetImportTask()
task.set_editor_property("filename", os.path.join(PROJ, "Export", "MM_LastBoss_Summon.fbx"))
task.set_editor_property("destination_path", ADIR); task.set_editor_property("destination_name", "MM_LastBoss_Summon")
task.set_editor_property("automated", True); task.set_editor_property("replace_existing", True)
task.set_editor_property("save", False); task.set_editor_property("options", ui)
tools.import_asset_tasks([task])
anim = unreal.load_asset(f"{ADIR}/MM_LastBoss_Summon")
if not anim:
    log("FAILED anim import")
else:
    anim.set_editor_property("enable_root_motion", False)
    AL = unreal.AnimationLibrary
    n = AL.get_num_frames(anim)
    z = [round(AL.get_bone_pose_for_frame(anim, "pelvis", fr, False).translation.z, 1) for fr in (0, n // 2, n - 1)]
    eal.save_asset(f"{ADIR}/MM_LastBoss_Summon", only_if_is_dirty=False)
    log(f"OK anim frames={n} length={anim.get_play_length():.3f}s pelvis_z={z}")

if "executepythonscript" in unreal.SystemLibrary.get_command_line().lower():
    unreal.SystemLibrary.quit_editor()
