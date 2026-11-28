
# Last boss summon anim (2026-11-29): MM_LastBoss_Summon. The right hand is pulled back to the side of the chest, then
# thrown forward at shoulder height with the fingers spread wide (the weapons are summoned at THRUST_FRAME), held,
# and brought back. Built on gen_club.py v4.7 through gen_fishman_v2.py (analytic arm IK solve_arm3, continuous elbow
# base directions, elbow swing chosen over the whole anim with Viterbi + Gaussian smoothing, solve_leg2 legs,
# clavicles follow the arms, every frame keyed, quaternion signs fixed). Differences to gen_fishman_v2.make:
#  - the hand keeps its authored twist (SKM_LastBoss has Manny's twist-bone weights): the swing part of the wrist is
#    tanh-limited to WRIST_MAX, the twist is shared with lowerarm_twist_01/02 (spread_twist v4.5);
#  - fingers are posed analytically from the hand frame: openness 0 = relaxed curl, 1 = flat and spread
#    (params 'or' / 'ol'); each finger segment is turned (shortest arc) onto its target direction, tips are measured
#    from the display mesh (FINGER_TIP, set by the build script; fallback = previous segment's direction).
# Load into a .blend that already holds gen_club.py / fishman_helpers.py / kneel_helpers.py / pose_helpers.py texts
# (Club.blend) and gen_fishman_v2.py; build headless with build_lastboss_summon.py.
import bpy, math
from mathutils import Vector, Matrix, Quaternion
R = {}; exec(bpy.data.texts['gen_fishman_v2.py'].as_string(), R)
C = R['C']; V = Vector; arm = R['arm']; P = R['P']; H = R['H']; KN = R['KN']; BASE = R['BASE']; STANCE = R['STANCE']
sc = bpy.context.scene; W = arm.matrix_world; Wi = W.inverted(); W3 = W.to_3x3()
lerp = R['lerp']; smooth = R['smooth']
WRIST_MAX = 60.0
THRUST_FRAME = 50          # hand fully forward, fingers open -> AnimNotify / summon time (frame 50 of 1..112 @ 60 fps)

# ================================================================ hand orientation helper
def hand(s, F, N):
    """K (pinky->index) / N (back of the hand) for fingers pointing along F, back of the hand toward N"""
    F = V(F).normalized(); N = V(N); N = (N - F * N.dot(F)).normalized()
    K = N.cross(F) if s == 'r' else F.cross(N)
    return {'K' + s: K, 'N' + s: N}

# ================================================================ keys (world m; faces -Y, right = -X)
NEUTRAL = dict(STANCE, pel=V((0, 0.02, -0.07)), spine=6.0, neck=-10.0, spine_twist=0.0,
               hl=V((0.25, -0.03, 0.80)), el=V((0.7, 0.4, 1.1)), hr=V((-0.25, -0.03, 0.80)), er=V((-0.7, 0.4, 1.1)),
               **hand('l', (0.1, -0.15, -1), (1, 0.1, 0)), **hand('r', (-0.1, -0.15, -1), (-1, 0.1, 0)),
               ol=0.0, or_=0.0)
def key(**kw):
    d = dict(NEUTRAL); d.update(kw); return d
def between(a, b, t, **over):
    d = {n: lerp(a[n], b[n], t) for n in a if n != '_pass'}; d.update(over); d['_pass'] = True
    return d

# wind-up: weight back, chest turned to the right, right hand pulled back beside the chest, palm up-inward, half closed
GATHER = key(pel=V((0, 0.05, -0.09)), spine=4.0, spine_twist=-22.0, neck=-6.0,
             hr=V((-0.24, -0.02, 1.30)), er=V((-0.55, 0.55, 0.85)), **hand('r', (0.1, -1, 0.3), (-0.7, 0, -0.7)), or_=0.15,
             hl=V((0.30, -0.22, 0.98)), el=V((0.75, 0.2, 1.0)), **hand('l', (0.2, -0.6, -0.8), (1, -0.2, 0.2)), ol=0.25)
# thrust: chest turned left (right shoulder forward), leaning in, right foot half a step forward, arm straight out at
# shoulder height, fingers pointing forward-up, palm toward the target, fingers spread
THRUST = key(pel=V((0, -0.01, -0.10)), spine=24.0, spine_twist=16.0, neck=-14.0,
             ar=V((-0.19, -0.22, 0.094)), pr=0.0,
             hr=V((-0.08, -0.75, 1.36)), er=V((-0.7, -0.2, 0.8)), **hand('r', (0.08, -0.72, 0.69), (-0.4, 0.66, 0.69)), or_=1.0,
             hl=V((0.30, -0.12, 0.88)), el=V((0.7, 0.5, 1.0)), **hand('l', (0.1, -0.1, -1), (1, 0.1, 0)), ol=0.3)
# pass key on the way out: hand at mid chest in front, palm facing inward (handshake), opening; the right foot lifted
SWING = between(GATHER, THRUST, 0.5, hr=V((-0.22, -0.40, 1.30)), er=V((-0.7, 0.2, 0.8)),
                **hand('r', (0.02, -1, 0.35), (-1, 0.2, 0.3)), or_=0.45,
                ar=V((-0.195, -0.11, 0.17)), pr=12.0)
SETTLE = dict(THRUST, hr=THRUST['hr'] + V((0, 0.03, 0.02)), spine=22.0, spine_twist=14.0, pel=V((0, -0.01, -0.11)))
HOLD = dict(SETTLE, spine=20.0, spine_twist=12.0, hr=SETTLE['hr'] + V((0, 0.0, -0.02)), or_=0.95)
BACK_STEP = between(HOLD, NEUTRAL, 0.55, ar=V((-0.195, -0.10, 0.16)), pr=10.0, or_=0.3,
                    hr=V((-0.24, -0.30, 1.05)), er=V((-0.7, 0.3, 0.9)), **hand('r', (-0.05, -0.6, -0.8), (-1, 0.2, -0.2)))
SUMMON = [(1, NEUTRAL), (30, GATHER), (41, SWING), (THRUST_FRAME, THRUST), (56, SETTLE), (82, HOLD), (96, BACK_STEP),
          (112, NEUTRAL)]
ANIMS = [('MM_LastBoss_Summon', SUMMON)]

# ================================================================ fingers
FINGERS = ('index', 'middle', 'ring', 'pinky')
SPREAD_OPEN = {'index': 11.0, 'middle': 0.0, 'ring': -9.0, 'pinky': -20.0}
SPREAD_RELAX = {'index': 3.0, 'middle': 0.0, 'ring': -3.0, 'pinky': -6.0}
BEND_OPEN = (3.0, 5.0, 4.0)          # MCP, PIP, DIP (deg toward the palm)
BEND_RELAX = (22.0, 34.0, 22.0)
FINGER_TIP = {}                      # bone name -> tip point in that bone's space (set by the build script)

def measure_tips(mesh_ob):
    """fingertips from the display mesh, in the REST pose: farthest vertex mostly weighted to each *_03 bone"""
    for pb in P: pb.matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()
    dg = bpy.context.evaluated_depsgraph_get(); ev = mesh_ob.evaluated_get(dg); me = ev.to_mesh()
    M = Wi @ mesh_ob.matrix_world
    for s in 'lr':
        for f in FINGERS + ('thumb',):
            name = f'{f}_03_{s}'; vg = mesh_ob.vertex_groups.get(name)
            if vg is None: continue
            head = P[name].head; best = None
            for v in mesh_ob.data.vertices:
                w = next((g.weight for g in v.groups if g.group == vg.index), 0.0)
                if w < 0.5: continue
                p = M @ me.vertices[v.index].co; d = (p - head).length
                if best is None or d > best[0]: best = (d, p)
            if best: FINGER_TIP[name] = P[name].matrix.inverted() @ best[1]
    ev.to_mesh_clear()
    print('LB fingertips measured:', len(FINGER_TIP))

def _seg_end(name, nxt):
    if nxt: return P[nxt].head.copy()
    if name in FINGER_TIP: return P[name].matrix @ FINGER_TIP[name]
    par = P[name].parent
    return P[name].head + (P[name].head - par.head)

def _aim(name, nxt, d):
    pb = P[name]; h = pb.head.copy(); cur = _seg_end(name, nxt) - h
    if cur.length < 1e-6: return
    rq = cur.rotation_difference(d)
    pb.matrix = Matrix.Translation(h) @ rq.to_matrix().to_4x4() @ Matrix.Translation(-h) @ pb.matrix
    bpy.context.view_layer.update()

def pose_fingers(s, o):
    o = max(0.0, min(1.0, o))
    hm = P['hand_' + s].matrix.to_3x3(); K, N, _ = H['hand_local'](s)
    Kw = (hm @ K).normalized(); Nw = (hm @ N).normalized()
    Fw = P['middle_01_' + s].head - P['hand_' + s].head; Fw = (Fw - Kw * Fw.dot(Kw)).normalized()
    Pn = -Nw                                                # palm side
    for f in FINGERS:
        a = math.radians(lerp(SPREAD_RELAX[f], SPREAD_OPEN[f], o))
        D0 = (Fw * math.cos(a) + Kw * math.sin(a)).normalized()
        A = D0.cross(Pn).normalized(); cum = 0.0
        names = [f'{f}_0{i}_{s}' for i in (1, 2, 3)]
        for i, name in enumerate(names):
            cum += lerp(BEND_RELAX[i], BEND_OPEN[i], o)
            d = Quaternion(A, math.radians(cum)) @ D0
            _aim(name, names[i + 1] if i < 2 else None, d)
    # thumb: out to the index side, a little toward the palm; more across the palm when relaxed
    T0 = (Fw * lerp(0.62, 0.45, o) + Kw * lerp(0.42, 0.85, o) + Pn * lerp(0.62, 0.30, o)).normalized()
    A = T0.cross(Pn).normalized(); cum = 0.0
    names = [f'thumb_0{i}_{s}' for i in (1, 2, 3)]
    for i, name in enumerate(names):
        cum += (0.0, lerp(18.0, 6.0, o), lerp(24.0, 8.0, o))[i]
        _aim(name, names[i + 1] if i < 2 else None, Quaternion(A, math.radians(cum)) @ T0)

# ================================================================ hands: keep the twist, limit the bend
def limit_wrist(s):
    La = P['lowerarm_' + s].matrix.to_3x3(); BR = C['BASE_REL'][s]
    q = (BR.inverted() @ (La.inverted() @ P['hand_' + s].matrix.to_3x3())).to_quaternion()
    ax = (BR.transposed() @ C['BASE_AXIS'][s]).normalized()
    tw = Quaternion(ax, 2.0 * math.atan2(V((q.x, q.y, q.z)).dot(ax), q.w))
    sw = q @ tw.inverted()
    if sw.w < 0: sw = -sw
    a = sw.angle; lim = math.radians(WRIST_MAX)
    sw2 = Quaternion(sw.axis, lim * math.tanh(a / lim)) if a > 1e-6 else Quaternion()
    M = (La @ BR @ (sw2 @ tw).to_matrix()).to_4x4(); M.translation = P['hand_' + s].matrix.translation.copy()
    P['hand_' + s].matrix = M; bpy.context.view_layer.update()

def full(keys):
    out = []
    for f, p in keys:
        d = dict(p); d.setdefault('_pass', False)
        d['Ql'] = R['hand_q'](d['Kl'], d['Nl']); d['Qr'] = R['hand_q'](d['Kr'], d['Nr'])
        out.append((f, d))
    return out

def pose(q, bd, sw):
    R['body'](q)
    for s in 'lr':
        G, K, N = R['arm_target'](s, q)
        C['solve_arm3'](s, q, G, K, N, bd[s], sw[s])
        limit_wrist(s)
        C['spread_twist'](s)
        pose_fingers(s, q['o' + s] if s == 'l' else q['or_'])
    H['tilt_bone']('neck_01', q['neck'])

DEBUG = {}
def make(name, keys):
    fk = full(keys); f0, f1 = fk[0][0], fk[-1][0]
    frames = list(range(f0, f1 + 1)); qs = [R['blend'](fk, f) for f in frames]
    arm.animation_data.action = None; arm.location = (0, 0, 0); arm.hide_viewport = False
    bds = []; prev = None                            # pass 1: continuous elbow base directions
    for q in qs:
        R['body'](q); cur = {}
        for s in 'lr':
            G, K, N = R['arm_target'](s, q)
            S = P['upperarm_' + s].head.copy(); T = C['hand_head_target'](s, G, K, N)
            cur[s] = C['elbow_dir'](s, q, S, T, prev[s] if prev else None)
        bds.append(cur); prev = cur
    paths = {}                                       # pass 2: elbow swing over the whole anim
    for s in 'lr':
        costs = []
        for q, b in zip(qs, bds):
            R['body'](q); G, K, N = R['arm_target'](s, q); row = []
            for swv in R['SW_STATES']:
                C['solve_arm3'](s, q, G, K, N, b[s], swv); row.append(R['arm_cost'](s, swv))
            costs.append(row)
        paths[s] = [v[0] for v in C['smooth_path']([(v,) for v in R['viterbi1'](costs, R['SW_STATES'], R['SW_LAMBDA'])])]
    DEBUG[name] = dict(frames=frames, bds=bds, paths=paths)
    poses = []
    for i, (f, q) in enumerate(zip(frames, qs)):
        pose(q, bds[i], {s: paths[s][i] for s in 'lr'})
        poses.append((f, {pb.name: pb.matrix_basis.copy() for pb in P}))
    act = bpy.data.actions.get(name)
    if act: bpy.data.actions.remove(act)
    act = bpy.data.actions.new(name); act.use_fake_user = True
    arm.animation_data.action = act
    for f, mats in poses:
        for pb in P: pb.matrix_basis = mats[pb.name]
        KN['key_all'](f)
    arm.location = (0, 0, 0); arm.keyframe_insert('location', frame=f0); arm.keyframe_insert('location', frame=f1)
    sc.frame_start = f0; sc.frame_end = f1
    print(name, 'quat flips fixed:', C['fix_quat_signs'](act), '| elbow swing range l',
          (round(min(paths['l'])), round(max(paths['l']))), 'r', (round(min(paths['r'])), round(max(paths['r']))))
    return act

def finger_report(name, frames):
    """per frame: average joint bend of the right fingers (deg) and index-pinky spread (deg)"""
    R['set_action'](name)
    for f in frames:
        sc.frame_set(f); bends = []
        for fn in FINGERS:
            pts = [P[f'{fn}_0{i}_r'].head for i in (1, 2, 3)] + [_seg_end(f'{fn}_03_r', None)]
            segs = [pts[i + 1] - pts[i] for i in range(3)]
            bends += [math.degrees(segs[i].angle(segs[i + 1])) for i in range(2)]
        a = P['index_02_r'].head - P['index_01_r'].head; b = P['pinky_02_r'].head - P['pinky_01_r'].head
        print(f'LB fingers f{f}: mean PIP/DIP bend {sum(bends) / len(bends):.0f} deg | index-pinky spread {math.degrees(a.angle(b)):.0f} deg')
