# Last boss summoned weapons (2026-11-29, temporary "plain weapons" set, all oversized). Every mesh points along +Z
# (tip at +Z), vertex colours RGB = albedo (sRGB), A = metallic (M_SummonWeapon adds a coloured glow rim in UE):
#   SM_SummonSword  4.1 m   origin = grip centre (pivot of the horizontal sweep), blade 0.20..3.62 m, edge along X
#   SM_SummonSpear  5.4 m   origin = grip (1.6 m from the butt), leaf head 2.85..3.80 m, edge along X
#   SM_SummonAxe    3.4 m   origin = butt of the handle (pivot of the chop), head at 2.5..3.2 m, cutting edge +X
#   SM_SummonArrow  1.8 m   origin = centre, head at +Z, three vanes at -Z
# Headless:  blender -b --factory-startup --python <this file> [-- --no-export]
#   saves Export/Blender/SummonWeapons.blend, preview Export/Blender/compare/summon_weapons.png,
#   exports Export/SM_Summon*.fbx. UE import: Tools/import_summon_weapons.py
import bpy, bmesh, math, os, sys
from mathutils import Vector, Matrix

ROOT = r"C:\Users\ykj08\Documents\Unreal Projects\Oss_TermProject"
CMP = os.path.join(ROOT, r"Export\Blender\compare")
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
V = Vector
log = lambda *a: print('SUMMON', *a)

for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)

STEEL, EDGE, DARK = (0.72, 0.74, 0.80), (0.93, 0.94, 0.97), (0.38, 0.40, 0.48)
GOLD, GOLD_D = (0.86, 0.66, 0.30), (0.55, 0.38, 0.16)
WOOD, WOOD_D = (0.36, 0.22, 0.14), (0.22, 0.13, 0.08)
LEATHER = (0.20, 0.10, 0.12)


def lerp(a, b, t):
    t = max(0.0, min(1.0, t))
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def loft(name, rings, cap0=True, cap1=True):
    bm = bmesh.new()
    vs = [[bm.verts.new(p) for p in ring] for ring in rings]
    n = len(rings[0])
    for a, b in zip(vs[:-1], vs[1:]):
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((a[i], a[j], b[j], b[i]))
    if cap0:
        bm.faces.new(list(reversed(vs[0])))
    if cap1:
        bm.faces.new(vs[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    return ob


def prim(name, build):
    bm = bmesh.new(); build(bm)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    return ob


def smooth(ob, levels=2):
    if levels:
        m = ob.modifiers.new('sub', 'SUBSURF'); m.levels = levels; m.render_levels = levels
        bpy.context.view_layer.objects.active = ob
        bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True)
        bpy.ops.object.modifier_apply(modifier='sub')
    for p in ob.data.polygons:
        p.use_smooth = True
    return ob


def colour(ob, fn):
    """fn(p) -> (r, g, b, metallic)"""
    me = ob.data
    col = me.color_attributes.get('Col') or me.color_attributes.new('Col', 'BYTE_COLOR', 'CORNER')
    for loop in me.loops:
        r, g, b, m = fn(me.vertices[loop.vertex_index].co)
        col.data[loop.index].color_srgb = (r, g, b, m)
    me.color_attributes.active_color = col
    return ob


def ring(r, z, n=12, sx=1.0, sy=1.0, cx=0.0, cy=0.0):
    return [V((cx + r * sx * math.cos(2 * math.pi * i / n), cy + r * sy * math.sin(2 * math.pi * i / n), z)) for i in range(n)]


def tube(name, prof, n=12, levels=1):
    """prof = [(z, r)]"""
    return smooth(loft(name, [ring(r, z, n) for z, r in prof]), levels)


def ball(name, r, z, sz=1.0):
    return smooth(prim(name, lambda bm: bmesh.ops.create_uvsphere(
        bm, u_segments=16, v_segments=10, radius=r, matrix=Matrix.Translation((0, 0, z)) @ Matrix.Diagonal((1, 1, sz, 1)))), 1)


SECTION = ((1, 0), (0.86, 0.2), (0.45, 0.62), (0, 1), (-0.45, 0.62), (-0.86, 0.2),
           (-1, 0), (-0.86, -0.2), (-0.45, -0.62), (0, -1), (0.45, -0.62), (0.86, -0.2))


def blade(name, z0, z1, width, thick, tip_len, belly=0.0, N=40):
    """flat double-edged blade along +Z, edge along X; width(s) / thick(s) are half sizes at s = 0..1"""
    rings = []
    for k in range(N + 1):
        s = k / N; z = z0 + (z1 - z0) * s
        w = width(s); t = thick(s)
        zt = z1 - tip_len
        if z > zt:
            u = (z - zt) / tip_len
            f = (1 - u ** 1.2) ** 0.8 if u < 1 else 0.0
            w *= max(f, 0.02); t *= max(f ** 0.6, 0.2)
        rings.append([V((x * w, y * t, z)) for x, y in SECTION])
    ob = loft(name, rings)
    smooth(ob)
    return ob


def blade_colour(width, z0, z1, fuller_end):
    def fn(p):
        s = (p.z - z0) / (z1 - z0)
        e = abs(p.x) / max(width(max(0.0, min(1.0, s))), 1e-4)
        c = lerp(STEEL, EDGE, (e - 0.7) / 0.3)
        c = lerp(c, (0.64, 0.66, 0.74), 0.2 * (0.5 + 0.5 * math.sin(p.z * 25 + p.x * 80)))
        if e < 0.12 and p.z < fuller_end:
            c = lerp(c, DARK, 0.8)
        return (*c, 1.0)
    return fn


def join(name, parts):
    bpy.ops.object.select_all(action='DESELECT')
    for o in parts:
        o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active
    ob.name = name; ob.data.name = name
    if not ob.data.uv_layers:
        ob.data.uv_layers.new(name='UVMap')
    mat = bpy.data.materials.get('M_SummonWeapon') or bpy.data.materials.new('M_SummonWeapon')
    mat.use_nodes = True
    bsdf = next(n for n in mat.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    if not any(n.type == 'VERTEX_COLOR' for n in mat.node_tree.nodes):
        vc = mat.node_tree.nodes.new('ShaderNodeVertexColor'); vc.layer_name = 'Col'
        mat.node_tree.links.new(vc.outputs['Color'], bsdf.inputs['Base Color'])
        mat.node_tree.links.new(vc.outputs['Alpha'], bsdf.inputs['Metallic'])
    ob.data.materials.clear(); ob.data.materials.append(mat)
    return ob


# ================================================================ sword
def make_sword():
    z0, z1 = 0.20, 3.62
    width = lambda s: 0.17 - 0.03 * s + 0.012 * math.sin(math.pi * min(s / 0.7, 1.0))
    thick = lambda s: 0.034 - 0.012 * s
    bl = colour(blade('SwordBlade', z0, z1, width, thick, 0.55), blade_colour(width, z0, z1, z1 - 0.7))
    # handle with a spiral leather wrap
    rings = []
    for k in range(37):
        z = -0.42 + 0.64 * k / 36
        rr = []
        for i in range(12):
            a = 2 * math.pi * i / 12
            ph = (z / 0.09 + a / (2 * math.pi)) % 1.0
            r = 0.052 * (1.0 + 0.08 * math.sin(math.pi * min(ph / 0.85, 1.0)))
            rr.append(V((r * math.cos(a) * 1.1, r * math.sin(a) * 0.9, z)))
        rings.append(rr)
    hd = smooth(loft('SwordHandle', rings), 1)
    colour(hd, lambda p: (*(WOOD_D if ((p.z / 0.09 + math.atan2(p.y, p.x) / (2 * math.pi)) % 1.0) > 0.85 else LEATHER), 0.0))
    # cross guard: bar along X with upturned ends and a centre gem block
    rings = []
    for k in range(25):
        x = -0.50 + 1.0 * k / 24
        e = abs(x) / 0.5
        zc = 0.16 + 0.10 * e ** 3
        s = 1.0 + 0.5 * max(0.0, (e - 0.75) / 0.25) ** 2
        rings.append([V((x, y * 0.06 * s, zc + zz * 0.05 * s)) for y, zz in
                      ((1, 0), (0.75, 0.75), (0, 1), (-0.75, 0.75), (-1, 0), (-0.75, -0.75), (0, -1), (0.75, -0.75))])
    gd = colour(smooth(loft('SwordGuard', rings), 1), lambda p: (*lerp(GOLD_D, GOLD, abs(p.x) / 0.5 + 0.3), 1.0))
    gem = colour(ball('SwordGem', 0.065, 0.17, 1.2), lambda p: (0.35, 0.12, 0.55, 0.0))
    gem.location.y = -0.05
    gem2 = colour(ball('SwordGem2', 0.065, 0.17, 1.2), lambda p: (0.35, 0.12, 0.55, 0.0))
    gem2.location.y = 0.05
    pm = colour(ball('SwordPommel', 0.10, -0.50, 0.9), lambda p: (*GOLD, 1.0))
    return join('SM_SummonSword', [bl, hd, gd, gem, gem2, pm])


# ================================================================ spear
def make_spear():
    shaft = tube('SpearShaft', [(-1.60, 0.055), (-1.55, 0.065), (2.70, 0.06), (2.80, 0.055)], 12, 1)
    colour(shaft, lambda p: (*lerp(WOOD, WOOD_D, 0.5 + 0.5 * math.sin(p.z * 3 + math.atan2(p.y, p.x) * 2)), 0.0))
    parts = [shaft]
    for z in (-1.55, -0.45, 0.45, 2.55):                       # gold rings
        parts.append(colour(tube(f'SpearRing{z}', [(z - 0.06, 0.07), (z - 0.04, 0.085), (z + 0.04, 0.085), (z + 0.06, 0.07)], 16, 1),
                            lambda p: (*GOLD, 1.0)))
    parts.append(colour(tube('SpearSocket', [(2.70, 0.075), (2.78, 0.095), (2.92, 0.07), (2.98, 0.05)], 16, 1), lambda p: (*GOLD_D, 1.0)))
    parts.append(colour(ball('SpearButt', 0.08, -1.66, 1.4), lambda p: (*GOLD_D, 1.0)))
    z0, z1 = 2.90, 3.82
    width = lambda s: 0.05 + 0.17 * math.sin(math.pi * min(s / 0.55, 1.0) * 0.5) ** 1.5
    thick = lambda s: 0.045 - 0.02 * s
    parts.append(colour(blade('SpearHead', z0, z1, width, thick, 0.42), blade_colour(width, z0, z1, z1 - 0.3)))
    return join('SM_SummonSpear', parts)


# ================================================================ axe
def make_axe():
    handle = tube('AxeHandle', [(0.0, 0.06), (0.04, 0.075), (3.05, 0.07), (3.15, 0.06)], 12, 1)
    colour(handle, lambda p: (*lerp(WOOD, WOOD_D, 0.5 + 0.5 * math.sin(p.z * 4 + math.atan2(p.y, p.x) * 3)), 0.0))
    parts = [handle]
    for z in (0.10, 0.55, 2.35):
        parts.append(colour(tube(f'AxeRing{z}', [(z - 0.06, 0.08), (z - 0.04, 0.095), (z + 0.04, 0.095), (z + 0.06, 0.08)], 16, 1),
                            lambda p: (*GOLD, 1.0)))
    zc = 2.82
    # crescent head: lofted along +X, cross-section in Y (thickness) and Z (height), edge at x = 1.05
    rings = []
    N = 28
    for k in range(N + 1):
        u = k / N; x = 0.02 + 1.03 * u
        h = 0.22 + 0.36 * u ** 1.6                      # half height grows toward the edge (crescent)
        t = 0.10 * (1 - u) ** 0.8 + 0.012              # thins to the cutting edge
        bend = -0.10 * u * u                            # edge sits a little lower (heavier chop look)
        rr = []
        for i in range(16):
            a = 2 * math.pi * i / 16
            cz, cy = math.cos(a), math.sin(a)
            # flattened rounded rectangle
            zz = math.copysign(abs(cz) ** 0.5, cz); yy = math.copysign(abs(cy) ** 0.5, cy)
            rr.append(V((x, yy * t, zc + bend + zz * h)))
        rings.append(rr)
    head = smooth(loft('AxeHead', rings), 1)
    colour(head, lambda p: (*(lerp(STEEL, EDGE, (p.x - 0.78) / 0.25) if p.x > 0.2 else DARK), 1.0))
    # back spike and top spike
    back = []
    for k in range(13):
        u = k / 12; x = -0.02 - 0.42 * u
        r = 0.09 * (1 - u) ** 0.9 + 0.004
        back.append(ring(r, 0, 10, 1.0, 0.7))
        back[-1] = [V((x, q.y, zc + q.x)) for q in back[-1]]
    spike_b = colour(smooth(loft('AxeBack', back), 1), lambda p: (*DARK, 1.0))
    top = colour(tube('AxeTop', [(3.12, 0.075), (3.20, 0.07), (3.38, 0.025), (3.44, 0.004)], 10, 1), lambda p: (*STEEL, 1.0))
    collar = colour(tube('AxeCollar', [(2.48, 0.085), (2.52, 0.12), (3.12, 0.12), (3.16, 0.085)], 16, 1), lambda p: (*GOLD_D, 1.0))
    return join('SM_SummonAxe', parts + [head, spike_b, top, collar])


# ================================================================ arrow
def make_arrow():
    shaft = colour(tube('ArrowShaft', [(-0.90, 0.026), (0.62, 0.03)], 10, 1), lambda p: (*lerp(WOOD, WOOD_D, 0.3), 0.0))
    z0, z1 = 0.58, 0.92
    width = lambda s: 0.04 + 0.08 * min(s / 0.35, 1.0)
    thick = lambda s: 0.022
    head = colour(blade('ArrowHead', z0, z1, width, thick, 0.26, N=20), blade_colour(width, z0, z1, z0))
    vanes = []
    for i in range(3):
        a = 2 * math.pi * i / 3
        d = V((math.cos(a), math.sin(a), 0)); n = V((-math.sin(a), math.cos(a), 0))
        def build(bm, d=d, n=n):
            pts = [(-0.88, 0.02), (-0.80, 0.11), (-0.58, 0.10), (-0.52, 0.02)]
            vs = []
            for z, r in pts:
                for side in (-1, 1):
                    vs.append(bm.verts.new(d * r + n * 0.006 * side + V((0, 0, z))))
            f = [vs[k] for k in (0, 2, 4, 6)]; b = [vs[k] for k in (1, 3, 5, 7)]
            bm.faces.new(f); bm.faces.new(list(reversed(b)))
            for k in range(4):
                j = (k + 1) % 4
                bm.faces.new((f[k], b[k], b[j], f[j]))
            bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        vanes.append(colour(smooth(prim(f'ArrowVane{i}', build), 0), lambda p: (0.85, 0.82, 0.78, 0.0)))
    nock = colour(tube('ArrowNock', [(-0.95, 0.02), (-0.92, 0.035), (-0.86, 0.035), (-0.84, 0.026)], 10, 1), lambda p: (*GOLD, 1.0))
    return join('SM_SummonArrow', [shaft, head, nock] + vanes)


objs = [make_sword(), make_spear(), make_axe(), make_arrow()]
for ob in objs:
    bb = [ob.matrix_world @ V(c) for c in ob.bound_box]
    tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    log(f'{ob.name} tris {tris} size_m x {max(b.x for b in bb) - min(b.x for b in bb):.2f} '
        f'y {max(b.y for b in bb) - min(b.y for b in bb):.2f} z {min(b.z for b in bb):.2f}..{max(b.z for b in bb):.2f}')


def preview():
    os.makedirs(CMP, exist_ok=True)
    sc = bpy.context.scene
    for i, ob in enumerate(objs):
        ob.location.x = i * 2.0 - 3.0
    cam = bpy.data.objects.new('_cam', bpy.data.cameras.new('_cam')); sc.collection.objects.link(cam)
    cam.data.type = 'ORTHO'; sc.camera = cam; cam.data.ortho_scale = 6.4
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'VERTEX'
    sc.render.resolution_x, sc.render.resolution_y = 1000, 1100
    d = V((0.35, -1, 0.2)).normalized(); cam.location = V((0, 0, 1.6)) + d * 10
    cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
    p = os.path.join(CMP, 'summon_weapons.png'); sc.render.filepath = p; bpy.ops.render.render(write_still=True)
    bpy.data.objects.remove(cam)
    for ob in objs:
        ob.location.x = 0.0
    return p


log('preview', preview())
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ROOT, r"Export\Blender\SummonWeapons.blend"))
if '--no-export' not in args:
    for ob in objs:
        bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True); bpy.context.view_layer.objects.active = ob
        out = os.path.join(ROOT, 'Export', ob.name + '.fbx')
        bpy.ops.export_scene.fbx(filepath=out, use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_UNITS',
                                 mesh_smooth_type='FACE', colors_type='SRGB', bake_anim=False, add_leaf_bones=False)
        log('fbx', out, os.path.getsize(out))
