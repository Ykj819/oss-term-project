# Hit effects: textures from Export/Blender/scripts/textures/gen_hit_fx.py -> /Game/Effects/Hit
#   T_HitFX        4 x 3 atlas (RGB = shading, A = mask; cells listed in gen_hit_fx.py)
#   T_HitVignette  white + alpha vignette, UI texture (Slate brush of UCombatFXComponent)
# Materials (deleted + rebuilt each run), all with a "Brightness" param that C++ sets from the level's sun:
#   M_HitFX_Add    unlit additive cards (AHitEffect glows: star, sparks, ring). Per instance custom data:
#                  0 = atlas cell, 1 = opacity, 2..4 = colour
#   M_HitFX_Bits   lit translucent cards (dust, chips, fluff, cloth), same custom data
#   M_WeaponTrail  unlit additive, vertex colour RGB * A (UCombatFXComponent's procedural ribbon)
#   M_HitFlash     unlit additive overlay material: Color * Flash * (0.3 + fresnel)
# Editor closed:
#   UnrealEditor-Cmd.exe <uproject> -run=pythonscript -script="<abs/forward/slash>/Tools/import_hit_effects.py" -unattended -nosplash -stdout
import os
import unreal

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DEST = "/Game/Effects/Hit"
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
log = lambda m: unreal.log_warning("HITFX " + m)
ROWS = 3        # atlas rows (4 columns): gen_hit_fx.py


def import_tex(name, ui=False):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(PROJ, "Export", "Textures", "Effects", name + ".png"))
    task.set_editor_property("destination_path", DEST); task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True); task.set_editor_property("save", False)
    tools.import_asset_tasks([task])
    t = unreal.load_asset(f"{DEST}/{name}")
    t.set_editor_property("srgb", True)
    if ui:
        t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        t.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    eal.save_asset(f"{DEST}/{name}", only_if_is_dirty=False)
    return t


tex = import_tex("T_HitFX")
import_tex("T_HitVignette", ui=True)


def new_material(name):
    path = f"{DEST}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    return tools.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew()), path


class Builder:
    def __init__(self, m):
        self.m = m

    def E(self, cls, x, y):
        return mel.create_material_expression(self.m, cls, x, y)

    def C(self, a, aout, b, bin_):
        mel.connect_material_expressions(a, aout, b, bin_)

    def op(self, cls, a, b, x, y, const=None, aout="", bout=""):
        e = self.E(cls, x, y)
        self.C(a, aout, e, "A")
        if const is None:
            self.C(b, bout, e, "B")
        else:
            e.set_editor_property("const_b", const)
        return e

    def custom(self, i, x, y):
        e = self.E(unreal.MaterialExpressionPerInstanceCustomData, x, y); e.set_editor_property("data_index", i); return e

    def sparam(self, name, v, x, y):
        e = self.E(unreal.MaterialExpressionScalarParameter, x, y)
        e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", v); return e

    def vparam(self, name, v, x, y):
        e = self.E(unreal.MaterialExpressionVectorParameter, x, y)
        e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", v); return e

    def out(self, e, prop, o=""):
        mel.connect_material_property(e, o, prop)


def atlas_card(b):
    """texture sample of the cell in custom data 0, colour from custom data 2..4, opacity custom data 1"""
    tc = b.E(unreal.MaterialExpressionTextureCoordinate, -1800, -200)
    cell = b.custom(0, -1800, 0)
    row = b.E(unreal.MaterialExpressionFloor, -1450, 60)
    b.C(b.op(unreal.MaterialExpressionMultiply, cell, None, -1600, 60, const=0.25), "", row, "")
    col = b.op(unreal.MaterialExpressionSubtract, cell, b.op(unreal.MaterialExpressionMultiply, row, None, -1300, 120, const=4.0), -1150, 0)
    ap = b.E(unreal.MaterialExpressionAppendVector, -1000, 0); b.C(col, "", ap, "A"); b.C(row, "", ap, "B")
    uv = b.op(unreal.MaterialExpressionAdd, tc, ap, -850, 0)
    sc = b.E(unreal.MaterialExpressionConstant2Vector, -850, 120)
    sc.set_editor_property("r", 0.25); sc.set_editor_property("g", 1.0 / ROWS)
    uv2 = b.op(unreal.MaterialExpressionMultiply, uv, sc, -700, 0)
    s = b.E(unreal.MaterialExpressionTextureSampleParameter2D, -550, 0)
    s.set_editor_property("parameter_name", "Atlas"); s.set_editor_property("texture", tex)
    b.C(uv2, "", s, "UVs")
    rg = b.E(unreal.MaterialExpressionAppendVector, -550, 300); b.C(b.custom(2, -750, 280), "", rg, "A"); b.C(b.custom(3, -750, 340), "", rg, "B")
    rgb = b.E(unreal.MaterialExpressionAppendVector, -400, 300); b.C(rg, "", rgb, "A"); b.C(b.custom(4, -550, 400), "", rgb, "B")
    opac = b.custom(1, -400, 450)
    return s, rgb, opac


def card_material(name, additive):
    m, path = new_material(name)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    b = Builder(m)
    s, rgb, opac = atlas_card(b)
    col = b.op(unreal.MaterialExpressionMultiply, s, rgb, -200, 100, aout="RGB")
    if additive:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
        m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        k = b.op(unreal.MaterialExpressionMultiply, s, opac, -200, 300, aout="A")
        e1 = b.op(unreal.MaterialExpressionMultiply, col, k, 0, 150)
        e2 = b.op(unreal.MaterialExpressionMultiply, e1, b.sparam("Brightness", 1.0, 0, 300), 200, 150)
        b.out(e2, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
        b.out(col, unreal.MaterialProperty.MP_BASE_COLOR)
        em = b.op(unreal.MaterialExpressionMultiply, col, b.sparam("EmissiveBoost", 0.35, 0, 0), 200, 50)
        b.out(em, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
        k = b.op(unreal.MaterialExpressionMultiply, s, opac, -200, 300, aout="A")
        df = b.E(unreal.MaterialExpressionDepthFade, 200, 300); df.set_editor_property("fade_distance_default", 8.0)
        b.C(k, "", df, "Opacity")
        b.out(df, unreal.MaterialProperty.MP_OPACITY)
        r = b.E(unreal.MaterialExpressionConstant, 200, 450); r.set_editor_property("r", 0.9)
        b.out(r, unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(m)
    eal.save_asset(path, only_if_is_dirty=False)
    return m


card_material("M_HitFX_Add", True)
card_material("M_HitFX_Bits", False)

# weapon trail: vertex colour RGB * A, additive
m, path = new_material("M_WeaponTrail")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("two_sided", True)
b = Builder(m)
vc = b.E(unreal.MaterialExpressionVertexColor, -600, 0)
e1 = b.op(unreal.MaterialExpressionMultiply, vc, vc, -400, 0, aout="", bout="A")
e2 = b.op(unreal.MaterialExpressionMultiply, e1, b.sparam("Brightness", 1.0, -400, 200), -200, 0)
b.out(e2, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(m)
eal.save_asset(path, only_if_is_dirty=False)

# hit flash overlay
m, path = new_material("M_HitFlash")
m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
m.set_editor_property("used_with_skeletal_mesh", True)
b = Builder(m)
fr = b.E(unreal.MaterialExpressionFresnel, -800, 200); fr.set_editor_property("exponent", 2.5)
rim = b.op(unreal.MaterialExpressionAdd, fr, None, -600, 200, const=0.3)
col = b.vparam("Color", unreal.LinearColor(1, 1, 1, 1), -800, 0)
fl = b.sparam("Flash", 0.0, -800, 400)
br = b.sparam("Brightness", 1.0, -800, 500)
e1 = b.op(unreal.MaterialExpressionMultiply, col, rim, -400, 0)
e2 = b.op(unreal.MaterialExpressionMultiply, e1, fl, -250, 100)
e3 = b.op(unreal.MaterialExpressionMultiply, e2, br, -100, 100)
b.out(e3, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(m)
eal.save_asset(path, only_if_is_dirty=False)

log("OK " + " ".join(f"{n}={eal.does_asset_exist(DEST + '/' + n)}" for n in
                    ["T_HitFX", "T_HitVignette", "M_HitFX_Add", "M_HitFX_Bits", "M_WeaponTrail", "M_HitFlash"]))
