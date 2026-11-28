# Rig the user's last boss (Tripo mesh, A-pose, no armature; the user's edited Export/Blender/LastBoss.blend) onto the UE
# mannequin skeleton (Export/Reference/SKM_Manny_Simple.fbx) -> Export/SKM_LastBoss.fbx, imported onto SK_Mannequin by
# Tools/import_last_boss.py.
# Headless:  blender -b --factory-startup --python <this file> [-- --no-export]
#   saves Export/Blender/LastBoss_Fit.blend, previews Export/Blender/compare/last_boss_*.png
# Method:
#   1. boss scaled uniformly to Manny's height (incl. headpiece), centred, feet on the ground (it already faces -Y, A-pose)
#   2. forearms + hands turned about Manny's elbow so the hand lands on Manny's hand (Manny's hands hang ~15 cm forward)
#   3. weights copied from the Manny mesh (Data Transfer, nearest face interpolated, Manny in REST)
#   4. long skirt: away from the legs (>10-16 cm from the leg bones) the weights become pelvis + both thighs (thigh share
#      growing towards the knees, split left/right smoothly across the middle) so the cloth doesn't tear between the legs
import bpy, math, os, sys
from mathutils import Vector, Matrix, Quaternion
from mathutils.geometry import intersect_point_line

ROOT = r"C:\Users\ykj08\Documents\Unreal Projects\Oss_TermProject"
REF = os.path.join(ROOT, r"Export\Reference\SKM_Manny_Simple.fbx")
SRC = os.path.join(ROOT, r"Export\Blender\LastBoss.blend")
OUT_BLEND = os.path.join(ROOT, r"Export\Blender\LastBoss_Fit.blend")
OUT_FBX = os.path.join(ROOT, r"Export\SKM_LastBoss.fbx")
CMP = os.path.join(ROOT, r"Export\Blender\compare")
args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
V = Vector
log = lambda *a: print('LBFIT', *a)


def smoothstep(a, b, x):
    t = min(max((x - a) / (b - a), 0.0), 1.0)
    return t * t * (3 - 2 * t)


for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)

# ---- mannequin
bpy.ops.import_scene.fbx(filepath=REF, ignore_leaf_bones=False, automatic_bone_orientation=False)
arm = next(o for o in bpy.data.objects if o.type == 'ARMATURE')
arm.name = 'root'
if arm.animation_data:
    arm.animation_data.action = None
arm.data.pose_position = 'REST'
manny = next(o for o in bpy.data.objects if o.type == 'MESH')
manny.name = 'Manny_Compare'
bpy.context.view_layer.update()
mh = {b.name: arm.matrix_world @ b.head_local for b in arm.data.bones}
mb = [manny.matrix_world @ V(c) for c in manny.bound_box]
H = max(p.z for p in mb) - min(p.z for p in mb)

# ---- boss
with bpy.data.libraries.load(SRC) as (src, dst):
    dst.objects = [n for n in src.objects]
boss = next(o for o in dst.objects if o and o.type == 'MESH')
boss = boss.copy(); boss.data = boss.data.copy()        # local copy (not linked to the library)
bpy.context.scene.collection.objects.link(boss)
for img in bpy.data.images:                              # texture path relative to LastBoss.blend
    if img.filepath:
        p = bpy.path.abspath(img.filepath, library=img.library)
        if not os.path.exists(p):
            p = os.path.normpath(os.path.join(os.path.dirname(SRC), img.filepath.lstrip('/').replace('//', '')))
        img.filepath = p
        log('image', img.name, os.path.exists(p), p)
me = boss.data
me.transform(boss.matrix_basis); boss.matrix_basis = Matrix.Identity(4)   # matrix_world isn't evaluated yet here
ws = [v.co for v in me.vertices]
zmin, zmax = min(p.z for p in ws), max(p.z for p in ws)
S = H / (zmax - zmin)
cx = sum(p.x for p in ws) / len(ws); cy = sum(p.y for p in ws) / len(ws)
me.transform(Matrix.Translation((0, 0, -zmin * S)) @ Matrix.Scale(S, 4) @ Matrix.Translation((-cx, -cy, 0)))
me.name = boss.name = 'SKM_LastBoss'
log(f'scale {S:.3f} height {H:.3f} m verts {len(me.vertices)}')

# ---- 2. forearms / hands onto Manny's
manny_groups = {g.index: g.name for g in manny.vertex_groups}
for s, sx in (('l', 1), ('r', -1)):
    E = mh[f'lowerarm_{s}']
    hand_bones = {n for n in mh if n.endswith(f'_{s}') and (n.startswith('hand') or any(
        f in n for f in ('thumb', 'index', 'middle', 'ring', 'pinky')))}
    mp = [manny.matrix_world @ v.co for v in manny.data.vertices
          if v.groups and manny_groups[max(v.groups, key=lambda g: g.weight).group] in hand_bones]
    Mc = sum(mp, V()) / len(mp)
    bp = [v.co.copy() for v in me.vertices if sx * v.co.x > 0.38 and 0.78 < v.co.z < 1.12]
    Bc = sum(bp, V()) / len(bp)
    q = (Bc - E).rotation_difference(Mc - E)
    r = (Mc - E).length / (Bc - E).length
    u = (Bc - E).normalized()
    log(f'arm {s}: boss hand {tuple(round(c, 3) for c in Bc)} ({len(bp)} v)  manny hand {tuple(round(c, 3) for c in Mc)}  '
        f'turn {math.degrees(q.angle):.1f} deg  length ratio {r:.3f}')
    moved = 0
    for v in me.vertices:
        p = v.co
        if sx * p.x < 0.22 or p.z < 0.75 or (p.z < 1.0 and sx * p.x < 0.3):
            continue
        t = (p - E).dot(u)
        cl, f = intersect_point_line(p, E, E + u * 0.6)
        if (p - cl).length > 0.14 and t > 0:
            continue
        w = smoothstep(-0.04, 0.05, t)
        if w <= 0:
            continue
        d = p - E
        d = d + u * (d.dot(u) * (r - 1.0) * w)                       # stretch along the forearm
        v.co = E + Quaternion().slerp(q, w) @ d
        moved += 1
    log(f'arm {s}: moved {moved} verts')

# ---- 3. weights from the Manny mesh
bpy.context.view_layer.objects.active = boss
bpy.ops.object.select_all(action='DESELECT'); boss.select_set(True)
for g in list(boss.vertex_groups):
    boss.vertex_groups.remove(g)
dt = boss.modifiers.new('DT', 'DATA_TRANSFER')
dt.object = manny; dt.use_object_transform = True
dt.use_vert_data = True; dt.data_types_verts = {'VGROUP_WEIGHTS'}; dt.vert_mapping = 'POLYINTERP_NEAREST'
dt.layers_vgroup_select_src = 'ALL'; dt.layers_vgroup_select_dst = 'NAME'
bpy.ops.object.datalayout_transfer(modifier='DT')
bpy.ops.object.modifier_apply(modifier='DT')
log('groups after transfer', len(boss.vertex_groups))

# ---- 4. skirt
gi = {g.name: g.index for g in boss.vertex_groups}
for n in ('pelvis', 'thigh_l', 'thigh_r'):
    if n not in gi:
        gi[n] = boss.vertex_groups.new(name=n).index
# v2: the WHOLE skirt (all layers + the hidden legs inside) gets the skirt weights so the layers move together; only
# the boots / lower shins (visible under the hem) keep the copied foot weights, and arms / hands are left alone
boot_segs, arm_segs = [], []
for s in ('l', 'r'):
    ball = mh[f'ball_{s}']; toe = ball + (ball - mh[f'foot_{s}']).normalized() * 0.08
    shin = mh[f'calf_{s}'].lerp(mh[f'foot_{s}'], 0.55)
    boot_segs += [(shin, mh[f'foot_{s}']), (mh[f'foot_{s}'], ball), (ball, toe)]
    tip = mh[f'middle_03_{s}'] + (mh[f'middle_03_{s}'] - mh[f'hand_{s}']).normalized() * 0.04
    arm_segs += [(mh[f'upperarm_{s}'], mh[f'lowerarm_{s}']), (mh[f'lowerarm_{s}'], mh[f'hand_{s}']), (mh[f'hand_{s}'], tip)]
PZ, KZ = mh['pelvis'].z, mh['calf_l'].z


def seg_dist(p, a, b):
    cl, f = intersect_point_line(p, a, b)
    f = min(max(f, 0.0), 1.0)
    return (p - (a + (b - a) * f)).length


name_of = {g.index: g.name for g in boss.vertex_groups}
skirt_n = 0
for v in me.vertices:
    p = v.co
    if p.z > PZ + 0.02 or min(seg_dist(p, a, b) for a, b in arm_segs) < 0.12:
        continue
    bl = smoothstep(PZ + 0.02, PZ - 0.12, p.z)            # waist: fade from the copied weights into the skirt's
    bl *= smoothstep(0.08, 0.14, min(seg_dist(p, a, b) for a, b in boot_segs))
    if bl <= 0:
        continue
    a = 0.15 + 0.5 * smoothstep(PZ, KZ, p.z)             # thigh share: 0.15 at the hips -> 0.65 from the knees down
    sl = smoothstep(-0.12, 0.12, p.x)                     # left = +X
    skirt = {'pelvis': 1 - a, 'thigh_l': a * sl, 'thigh_r': a * (1 - sl)}
    old = {name_of[g.group]: g.weight for g in v.groups}
    tot = sum(old.values()) or 1.0
    new = {n: (1 - bl) * w / tot for n, w in old.items()}
    for n, w in skirt.items():
        new[n] = new.get(n, 0.0) + bl * w
    for n, w in new.items():
        if n not in gi:
            gi[n] = boss.vertex_groups.new(name=n).index; name_of[gi[n]] = n
        if w > 0.005:
            boss.vertex_groups[gi[n]].add([v.index], w, 'REPLACE')
        else:
            boss.vertex_groups[gi[n]].remove([v.index])
    skirt_n += 1
log(f'skirt verts reweighted {skirt_n}')
bpy.ops.object.vertex_group_clean(group_select_mode='ALL', limit=0.01)
bpy.ops.object.vertex_group_limit_total(group_select_mode='ALL', limit=8)
bpy.ops.object.vertex_group_normalize_all(group_select_mode='ALL', lock_active=False)
unw = sum(1 for v in me.vertices if not v.groups)
bad = [g.name for g in boss.vertex_groups if g.name not in arm.data.bones]
log(f'unweighted verts {unw}  groups without a bone {bad}')

# ---- bind
boss.parent = arm
boss.matrix_parent_inverse = arm.matrix_world.inverted()
mod = boss.modifiers.new('Armature', 'ARMATURE'); mod.object = arm
arm.data.pose_position = 'POSE'
bpy.context.view_layer.update()


# ---- previews
def preview():
    os.makedirs(CMP, exist_ok=True)
    sc = bpy.context.scene
    cam = bpy.data.objects.new('_cam', bpy.data.cameras.new('_cam')); sc.collection.objects.link(cam)
    cam.data.type = 'ORTHO'; cam.data.ortho_scale = 2.1; sc.camera = cam
    sc.render.engine = 'BLENDER_WORKBENCH'
    sc.display.shading.light = 'STUDIO'; sc.display.shading.color_type = 'TEXTURE'
    sc.render.resolution_x = 420; sc.render.resolution_y = 480
    manny.hide_render = True; arm.hide_render = True
    poses = {
        'rest': {},
        'walk': {'thigh_l': ('Z', 45), 'calf_l': ('Z', -60), 'thigh_r': ('Z', -25), 'upperarm_l': ('X', -40),
                 'upperarm_r': ('X', 40)},
        'arms': {'upperarm_l': ('X', -60), 'lowerarm_l': ('Z', 70), 'upperarm_r': ('Z', 60), 'lowerarm_r': ('Z', 90),
                 'hand_r': ('X', 40), 'spine_03': ('X', 20), 'neck_01': ('Z', 25)},
    }
    outs = []
    for tag, pose in poses.items():
        for pb in arm.pose.bones:
            pb.matrix_basis = Matrix.Identity(4)
        for n, (ax, deg) in pose.items():
            pb = arm.pose.bones[n]; pb.rotation_mode = 'XYZ'
            setattr(pb.rotation_euler, 'xyz'['XYZ'.index(ax)], math.radians(deg))
        bpy.context.view_layer.update()
        for view, d in (('front', V((0.0, -1, 0.05))), ('side', V((1, 0, 0.05)))):
            d = d.normalized(); cam.location = V((0, 0, 0.92)) + d * 6
            cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
            p = os.path.join(CMP, f'last_boss_{tag}_{view}.png')
            sc.render.filepath = p; bpy.ops.render.render(write_still=True); outs.append(p)
    for pb in arm.pose.bones:
        pb.matrix_basis = Matrix.Identity(4)
    bpy.data.objects.remove(cam)
    return outs


log('previews', preview())
manny.hide_set(True); manny.hide_render = True
bpy.ops.wm.save_as_mainfile(filepath=OUT_BLEND)

if '--no-export' not in args:
    bpy.ops.object.select_all(action='DESELECT')
    arm.hide_set(False); arm.select_set(True); boss.select_set(True)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.export_scene.fbx(filepath=OUT_FBX, use_selection=True, object_types={'ARMATURE', 'MESH'},
                             apply_scale_options='FBX_SCALE_UNITS', add_leaf_bones=False, bake_anim=False,
                             mesh_smooth_type='FACE', use_armature_deform_only=False, path_mode='STRIP')
    log('fbx', OUT_FBX, os.path.getsize(OUT_FBX))
