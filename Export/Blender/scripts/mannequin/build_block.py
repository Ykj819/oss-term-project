# Headless build of the player sword block (MM_Stick_Block v2):
#   "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b Export/Blender/Roll.blend
#       --python Export/Blender/scripts/mannequin/build_block.py -- [--no-export]
# Roll.blend is used for its display knight (PlayerKnight_View on `root`); it is NOT overwritten: the result is saved
# as Export/Blender/Block.blend. Previews -> Export/Blender/compare/block_{front,side,three}.png. Export ->
# Export/MM_Stick_Block.fbx (first run keeps the old one as MM_Stick_Block_v1_backup.fbx).
import bpy, os, sys, math, shutil
from mathutils import Vector, Matrix

ROOT = r"C:\Users\ykj08\Documents\Unreal Projects\Oss_TermProject"
SRC = os.path.join(ROOT, r"Export\Blender\scripts\mannequin\gen_block.py")
OUT_BLEND = os.path.join(ROOT, r"Export\Blender\Block.blend")
FBX = os.path.join(ROOT, r"Export\MM_Stick_Block.fbx")
CMP = os.path.join(ROOT, r"Export\Blender\compare")
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []

txt = bpy.data.texts.get('gen_block.py') or bpy.data.texts.new('gen_block.py')
txt.clear(); txt.write(open(SRC, encoding='utf-8').read())
B = {}; exec(txt.as_string(), B)
arm = B['arm']; sc = bpy.context.scene; C = B['C']

sword = B['build_sword_preview']()
act, info = B['make_block']()
for k, v in info.items():
    print('BLOCK', k, v)
print('BLOCK check:'); C['check']((B['NAME'],))

# ---------------------------------------------------------------- previews (knight + sword)
for o in bpy.data.objects:
    if o.type == 'MESH' and o.name not in ('PlayerKnight_View', 'SwordPrev'):
        o.hide_render = True
arm.animation_data.action = act
try: arm.animation_data.action_slot = act.slots[0]
except Exception: pass
sc.frame_set(1); bpy.context.view_layer.update()
SM = sword.matrix_world
_r = lambda v: tuple(round(x, 3) for x in v)
print('BLOCK sword grip', _r(SM.translation), 'axis', _r(SM.col[2].xyz.normalized()), 'edge', _r(SM.col[0].xyz.normalized()),
      'tip', _r(SM @ Vector((0, 0, 65))), 'pommel', _r(SM @ Vector((0, 0, -30))))
for n in ('hand_l', 'hand_r', 'middle_01_l', 'upperarm_l', 'upperarm_r', 'head'):
    print('BLOCK bone', n, _r(arm.matrix_world @ arm.pose.bones[n].head))
me =bpy.data.meshes.new('BPrev_ground')
me.from_pydata([(-1.5, -1.5, 0), (1.5, -1.5, 0), (1.5, 1.5, 0), (-1.5, 1.5, 0)], [], [(0, 1, 2, 3)])
gnd = bpy.data.objects.new('BPrev_ground', me); sc.collection.objects.link(gnd)
cam = bpy.data.objects.new('BPrev_cam', bpy.data.cameras.new('BPrev_cam')); sc.collection.objects.link(cam)
sc.camera = cam; sc.render.engine = 'BLENDER_WORKBENCH'
sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'TEXTURE'
sc.render.resolution_x = 520; sc.render.resolution_y = 520
os.makedirs(CMP, exist_ok=True)
target = Vector((0, -0.15, 0.7))
views = {'front': (Vector((0, -5, 0.75)), True), 'side': (Vector((-5, -0.1, 0.75)), True),
         'three': (Vector((-2.4, -2.8, 1.5)), False), 'back': (Vector((1.6, 3.0, 1.6)), False), 'close': (Vector((-1.2, -2.2, 1.3)), False)}
for name, (loc, ortho) in views.items():
    cam.data.type = 'ORTHO' if ortho else 'PERSP'; cam.data.ortho_scale = 2.3; cam.data.lens = 50
    cam.location = loc
    cam.data.lens = 85 if name == 'close' else 50
    cam.rotation_euler = (target - loc).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = os.path.join(CMP, f'block_{name}.png'); bpy.ops.render.render(write_still=True)
    print('BLOCK preview', sc.render.filepath)
bpy.data.objects.remove(cam); bpy.data.objects.remove(gnd)

# ---------------------------------------------------------------- export + save
if '--no-export' not in args:
    bak = FBX.replace('.fbx', '_v1_backup.fbx')
    if os.path.exists(FBX) and not os.path.exists(bak):
        shutil.copy2(FBX, bak)
    sc.frame_start, sc.frame_end = B['F0'], B['F1']
    for o in bpy.context.view_layer.objects: o.select_set(False)
    arm.hide_viewport = False; arm.hide_set(False); arm.select_set(True); bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=FBX, use_selection=True, object_types={'ARMATURE'}, apply_scale_options='FBX_SCALE_UNITS',
                             add_leaf_bones=False, bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_use_all_bones=True, bake_anim_force_startend_keying=True, bake_anim_step=1.0,
                             bake_anim_simplify_factor=0.0, use_armature_deform_only=False)
    print('BLOCK fbx', os.path.getsize(FBX))
    bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)
    print('BLOCK saved', OUT_BLEND)
