# Headless build of the last boss summon anim (2026-11-29):
#   "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b Export/Blender/Club.blend
#       --python Export/Blender/scripts/mannequin/build_lastboss_summon.py -- [--no-export] [--no-preview]
# Loads gen_fishman_v2.py + gen_lastboss_summon.py as texts, adds the display mesh SKM_LastBoss (from LastBoss_Fit.blend,
# rebound to `root`; also used to measure the fingertips), builds MM_LastBoss_Summon, prints the CLAUDE.md checks,
# renders Export/Blender/compare/lastboss_summon.png (top: front-right 3/4, bottom: right side) + lastboss_hand.png,
# exports Export/MM_LastBoss_Summon.fbx and saves Export/Blender/LastBoss_Anims.blend (Club.blend is not overwritten).
import bpy, os, sys
import numpy as np
from mathutils import Vector, Matrix

ROOT = r"C:\Users\ykj08\Documents\Unreal Projects\Oss_TermProject"
SCR = os.path.join(ROOT, r"Export\Blender\scripts\mannequin")
MODEL = os.path.join(ROOT, r"Export\Blender\LastBoss_Fit.blend")
OUT_BLEND = os.path.join(ROOT, r"Export\Blender\LastBoss_Anims.blend")
CMP = os.path.join(ROOT, r"Export\Blender\compare")
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []

for n in ('gen_fishman_v2.py', 'gen_lastboss_summon.py'):
    t = bpy.data.texts.get(n) or bpy.data.texts.new(n)
    t.clear(); t.write(open(os.path.join(SCR, n), encoding='utf-8').read())
L = {}; exec(bpy.data.texts['gen_lastboss_summon.py'].as_string(), L)
R = L['R']; C = L['C']; arm = L['arm']; sc = bpy.context.scene

# ---------------------------------------------------------------- display mesh (same method as build_fishman_v2.py)
def add_view_mesh():
    for o in [o for o in bpy.data.objects if o.get('lb_view')]:
        bpy.data.objects.remove(o)
    col = bpy.data.collections.get('LastBoss_View') or bpy.data.collections.new('LastBoss_View')
    if col.name not in sc.collection.children: sc.collection.children.link(col)
    with bpy.data.libraries.load(MODEL) as (src, dst):
        dst.objects = ['SKM_LastBoss', 'root', 'SKM_Manny_Simple']
    mesh_o, karm, kempty = dst.objects
    for o in dst.objects:
        col.objects.link(o); o['lb_view'] = True
    mesh_o.name = 'LastBoss_View'
    arm.animation_data.action = None
    for pb in arm.pose.bones: pb.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    def depth(b):
        d = 0
        while b.parent: b = b.parent; d += 1
        return d
    for pb in karm.pose.bones: pb.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    for pb in sorted(karm.pose.bones, key=lambda p: depth(p.bone)):
        if pb.name not in arm.data.bones: continue
        pb.matrix = karm.matrix_world.inverted() @ arm.matrix_world @ arm.data.bones[pb.name].matrix_local
        bpy.context.view_layer.update()
    for o in bpy.context.view_layer.objects: o.select_set(False)
    bpy.context.view_layer.objects.active = mesh_o; mesh_o.select_set(True)
    mod = next(m for m in mesh_o.modifiers if m.type == 'ARMATURE')
    bpy.ops.object.modifier_apply(modifier=mod.name)
    mw = mesh_o.matrix_world.copy(); mesh_o.parent = None; mesh_o.matrix_world = mw
    m = mesh_o.modifiers.new('Armature', 'ARMATURE'); m.object = arm; m.use_vertex_groups = True
    bpy.data.objects.remove(karm); bpy.data.objects.remove(kempty)
    mesh_o.hide_select = True; arm.show_in_front = True
    bpy.context.view_layer.update()
    print('LB view mesh', len(mesh_o.data.vertices), 'verts')
    return mesh_o

view = add_view_mesh()
L['measure_tips'](view)

for n, k in L['ANIMS']: L['make'](n, k)
names = tuple(n for n, _ in L['ANIMS'])
print('LB check:'); C['check'](names); R['check_more'](names)
L['finger_report'](names[0], [1, 30, 41, L['THRUST_FRAME'], 82, 112])

# ---------------------------------------------------------------- previews
KEYF = [1, 20, 30, 41, 46, L['THRUST_FRAME'], 82, 96, 112]
TW, TH = 260, 330

def cam_obj():
    cam = bpy.data.objects.get('LB_cam') or bpy.data.objects.new('LB_cam', bpy.data.cameras.new('LB_cam'))
    if cam.name not in sc.collection.objects: sc.collection.objects.link(cam)
    cam.data.type = 'ORTHO'; cam.data.sensor_fit = 'VERTICAL'
    sc.camera = cam; sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'MATERIAL'
    sc.render.resolution_percentage = 100; sc.render.film_transparent = False; arm.hide_render = True
    for o in bpy.data.objects:
        if o.type == 'MESH' and o.name != 'LastBoss_View': o.hide_render = True
    return cam

def tile(cam, f, d, scale, w, h, target=None, up=0.15):
    sc.render.resolution_x = w; sc.render.resolution_y = h; cam.data.ortho_scale = scale
    sc.frame_set(f); bpy.context.view_layer.update()
    c = target() if target else arm.matrix_world @ arm.pose.bones['pelvis'].head + Vector((0, 0, up))
    d = d.normalized(); cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler(); cam.location = c + d * 6.0
    p = os.path.join(CMP, '_tile.png'); sc.render.filepath = p; bpy.ops.render.render(write_still=True)
    img = bpy.data.images.load(p); a = np.empty(w * h * 4, np.float32); img.pixels.foreach_get(a)
    bpy.data.images.remove(img); os.remove(p)
    return a.reshape(h, w, 4)

def save(arr, name):
    out = bpy.data.images.new('LB_out', arr.shape[1], arr.shape[0], alpha=True)
    out.pixels.foreach_set(arr.ravel()); out.filepath_raw = os.path.join(CMP, name); out.file_format = 'PNG'
    out.save(); bpy.data.images.remove(out)
    print('LB preview', os.path.join(CMP, name))

if '--no-preview' not in args:
    os.makedirs(CMP, exist_ok=True)
    R['set_action'](names[0]); cam = cam_obj()
    rows = []
    for d in (Vector((-0.55, -1.0, 0.25)), Vector((-1.0, 0.0, 0.1))):
        rows.append(np.concatenate([tile(cam, f, d, 2.6, TW, TH, up=0.35) for f in KEYF], axis=1))
    save(np.concatenate([rows[1], rows[0]], axis=0), 'lastboss_summon.png')     # image rows bottom-up
    hand_c = lambda: arm.matrix_world @ arm.pose.bones['hand_r'].head
    hs = []
    for f, d in ((30, Vector((-0.6, -1.0, 0.3))), (41, Vector((-0.6, -1.0, 0.3))), (L['THRUST_FRAME'], Vector((0.0, -1.0, 0.15))),
                 (L['THRUST_FRAME'], Vector((-1.0, -0.2, 0.3))), (L['THRUST_FRAME'], Vector((-0.4, -0.5, 1.0)))):
        hs.append(tile(cam, f, d, 0.45, 300, 300, target=hand_c))
    save(np.concatenate(hs, axis=1), 'lastboss_hand.png')
    arm.hide_render = False

# ---------------------------------------------------------------- export + save
if '--no-export' not in args:
    for n in names:
        fbx = os.path.join(ROOT, 'Export', n + '.fbx')
        act = R['set_action'](n)
        sc.frame_start, sc.frame_end = map(int, act.frame_range); sc.render.fps = 60
        for o in bpy.context.view_layer.objects: o.select_set(False)
        arm.hide_viewport = False; arm.hide_set(False); arm.select_set(True); bpy.context.view_layer.objects.active = arm
        bpy.ops.export_scene.fbx(filepath=fbx, use_selection=True, object_types={'ARMATURE'}, apply_scale_options='FBX_SCALE_UNITS',
                                 add_leaf_bones=False, bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                                 bake_anim_use_all_bones=True, bake_anim_force_startend_keying=True, bake_anim_step=1.0,
                                 bake_anim_simplify_factor=0.0, use_armature_deform_only=False)
        print('LB fbx', fbx, os.path.getsize(fbx))
R['set_action'](names[0]); sc.frame_set(1)
arm.hide_viewport = False; arm.hide_set(False)
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)
print('LB saved', OUT_BLEND)
