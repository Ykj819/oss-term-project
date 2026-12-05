
# Player sword block v2 (2026-12-04): MM_Stick_Block = held guard pose (looped by C++ while RMB is held).
# Upper body: the sword is held diagonally across the front (right grip low-right, tip up-left), flat facing outward
# (edges up / down), the left palm presses the inner flat of the blade like a brace. Lower body: lunge as if pushing
# something - left foot forward with the knee bent, right leg back, right knee lowered almost to the ground, heel up.
# On top of gen_club.py v4.7 (analytic arm/leg IK, wrist cost). The free angles (right hand roll about the blade
# within the 'flat outward' constraint, left palm finger direction, elbow swings) are searched once on the key pose
# for the least wrist strain and kept for every frame (the loop only breathes).
# Weapon contract (C++ UpdateHandAttachments): axis = knuckle line pinky->index of hand_r, grip = lerp(hand_r,
# middle_01_r, 0.6), edge = wrist->middle knuckle orthogonalised to the axis, sword 95 cm, grip 30 cm from the bottom.
import bpy, math
from mathutils import Vector, Matrix, Quaternion
C = {}; exec(bpy.data.texts['gen_club.py'].as_string(), C)
V = Vector; arm = C['arm']; P = C['P']; H = C['H']; STANCE = C['STANCE']; KN = C['KN']
sc = bpy.context.scene
NAME = 'MM_Stick_Block'; F0, F1 = 1, 61
W = arm.matrix_world; Wi = W.inverted()

BLADE_AT = 0.34          # m from the right grip along the blade: where the left palm presses
BLADE_HALF_T = 0.010     # m, half the blade thickness (+ a little air)
PALM_DEPTH = 2.2         # cm from the palm centre to the palm skin (hand local)
REAR_BALL_Z = 0.022      # m, rear foot ball height (on the ground)

POSE = dict(pel=V((0.0, -0.07, -0.36)), spine=34.0, spine_side=0.0, spine_twist=0.0, neck=-28.0,
            al=V((0.20, -0.52, 0.094)), pl=0.0, ar=V((-0.17, 0.46, 0.13)), pr=40.0,
            el=V((0.60, -0.30, 0.45)), er=V((-0.70, -0.05, 0.55)))
SWORD_G = V((-0.24, -0.50, 0.82))                  # right grip, world m
SWORD_K = V((0.62, -0.12, 0.78)).normalized()      # blade axis (toward the tip)

FINGERS_L = [f'{n}_0{i}_l' for n in ('index', 'middle', 'ring', 'pinky') for i in (1, 2, 3)]


def local_frames(s):
    K, N, grip = H['hand_local'](s)
    mid = P['hand_' + s].matrix.inverted() @ P['middle_01_' + s].head
    E = (mid - K * mid.dot(K)).normalized()
    return K, N, grip, mid, E


def solve_arm_R(s, q, R, pl, pw, swing=0.0):
    """analytic two-bone IK: hand_s rotation R (armature 3x3), hand-local point pl (cm) at world point pw"""
    r = C['REST_ARM'][s]; frame2 = C['frame2']
    S = P['upperarm_' + s].head.copy(); T = Wi @ V(pw) - R @ pl
    dv = T - S; reach = dv.length / (r['a'] + r['b'])
    ax = dv.normalized(); d = min(dv.length, (r['a'] + r['b']) * 0.999); T = S + ax * d
    base_dir = C['elbow_dir'](s, q, S, T, None)
    pd = base_dir - ax * base_dir.dot(ax)
    pd = pd.normalized() if pd.length > 1e-6 else ax.orthogonal().normalized()
    pdt = Quaternion(ax, math.radians(swing)) @ pd if swing else pd
    x = (r['a'] ** 2 - r['b'] ** 2 + d * d) / (2 * d); y = math.sqrt(max(r['a'] ** 2 - x * x, 0.0))
    E = S + ax * x + pdt * y
    n = (E - S).cross(T - E)
    if n.length < 1e-6: n = ax.cross(pdt)
    M = (frame2(E - S, n) @ frame2(r['u'], r['n0']).transposed() @ r['Ru']).to_4x4(); M.translation = S
    P['upperarm_' + s].matrix = M; bpy.context.view_layer.update()
    M = (frame2(T - E, n) @ frame2(r['l'], r['n0']).transposed() @ r['Rl']).to_4x4(); M.translation = E
    P['lowerarm_' + s].matrix = M; bpy.context.view_layer.update()
    M = R.to_4x4(); M.translation = T
    P['hand_' + s].matrix = M; bpy.context.view_layer.update()
    return reach


def sword_frame(K):
    fwd = V((0, -1, 0))
    n_out = (fwd - K * fwd.dot(K)).normalized()       # flat normal facing the enemy
    edge = K.cross(n_out).normalized()
    return n_out, edge


def right_R(K, edge, sign, delta):
    Kl, Nl, grip, mid, El = local_frames('r')
    e = Quaternion(K, math.radians(delta)) @ (edge * sign)
    return H['frame'](K, e) @ H['frame'](Kl, El).transposed(), grip


def left_R(n_out, ang):
    Kl, Nl, grip, mid, El = local_frames('l')
    up = V((0, 0, 1)); D = (up - n_out * up.dot(n_out)).normalized()
    D = Quaternion(n_out, math.radians(ang)) @ D
    Fl = mid.normalized()
    R = H['frame'](D, -n_out) @ H['frame'](Fl, Nl).transposed()      # palm (-N) toward the blade
    contact = mid * 0.5 - Nl * PALM_DEPTH
    return R, contact


def pose_at(f):
    b = 0.5 - 0.5 * math.cos(2 * math.pi * (f - F0) / (F1 - F0))     # breathing 0 -> 1 -> 0
    q = dict(STANCE); q.update(POSE)
    q['pel'] = POSE['pel'] + V((0, 0, -0.010 * b)); q['spine'] = POSE['spine'] + 1.5 * b
    return q, V((0, 0, -0.012 * b))


def flatten_left_fingers():
    for n in FINGERS_L:
        if n in P: P[n].matrix_basis = Matrix.Identity(4)
    bpy.context.view_layer.update()


def apply_pose(q, dG, ch):
    C['apply_body'](q)
    G = SWORD_G + dG; K = SWORD_K
    n_out, edge = sword_frame(K)
    Rr, gr = right_R(K, edge, ch['sign'], ch['delta'])
    rr = solve_arm_R('r', q, Rr, gr, G, ch['swr'])
    Rl, cl = left_R(n_out, ch['ang'])
    pw = G + K * BLADE_AT - n_out * BLADE_HALF_T
    flatten_left_fingers()
    rl = solve_arm_R('l', q, Rl, cl, pw, ch['swl'])
    flatten_left_fingers()
    C['spread_twist']('l'); C['spread_twist']('r')
    H['tilt_bone']('neck_01', q['neck'])
    return rr, rl


def fit_rear_foot():
    """lift / lower the rear ankle so the ball of the foot touches the ground"""
    for _ in range(3):
        q, _ = pose_at(F0); C['apply_body'](q)
        bz = (W @ P['ball_r'].head).z
        POSE['ar'] = POSE['ar'] + V((0, 0, REAR_BALL_Z - bz))
    return (W @ P['ball_r'].head).z, (W @ P['calf_r'].head).z


def search():
    q, dG = pose_at(F0)
    best_r = None
    for sign in (1, -1):
        for delta in range(-30, 31, 10):
            for swr in range(-90, 91, 10):
                C['apply_body'](q)
                n_out, edge = sword_frame(SWORD_K)
                Rr, gr = right_R(SWORD_K, edge, sign, delta)
                reach = solve_arm_R('r', q, Rr, gr, SWORD_G, swr)
                c = C['wrist_cost']('r') + 0.15 * abs(swr) + 0.4 * abs(delta) + 200 * max(0.0, reach - C['REACH'])
                if best_r is None or c < best_r[0]: best_r = (c, sign, delta, swr)
    best_l = None
    for ang in range(-180, 180, 15):
        for swl in range(-90, 91, 10):
            ch = dict(sign=best_r[1], delta=best_r[2], swr=best_r[3], ang=ang, swl=swl)
            rr, rl = apply_pose(q, dG, ch)
            c = C['wrist_cost']('l') + 0.15 * abs(swl) + 200 * max(0.0, rl - C['REACH'])
            if best_l is None or c < best_l[0]: best_l = (c, ang, swl)
    ch = dict(sign=best_r[1], delta=best_r[2], swr=best_r[3], ang=best_l[1], swl=best_l[2])
    return ch, best_r[0], best_l[0]


def make_block():
    arm.animation_data.action = None; arm.location = (0, 0, 0); arm.hide_viewport = False
    foot = fit_rear_foot()
    ch, cr, cl = search()
    info = dict(choice=ch, cost_r=round(cr, 1), cost_l=round(cl, 1), rear_ball_z=round(foot[0], 3), rear_knee_z=round(foot[1], 3))
    poses = []
    for f in range(F0, F1 + 1):
        q, dG = pose_at(f)
        rr, rl = apply_pose(q, dG, ch)
        if f == F0:
            info.update(reach_r=round(rr, 3), reach_l=round(rl, 3), skin_r=round(C['skin_twist']('r'), 1),
                        skin_l=round(C['skin_twist']('l'), 1), bend_r=round(C['wrist_swing']('r'), 1),
                        bend_l=round(C['wrist_swing']('l'), 1), leg_twist=(round(C['leg_twist']('l'), 1), round(C['leg_twist']('r'), 1)))
        poses.append((f, {pb.name: pb.matrix_basis.copy() for pb in P}))
    old = bpy.data.actions.get(NAME)
    if old:
        if not bpy.data.actions.get(NAME + '_v1'):
            old.name = NAME + '_v1'; old.use_fake_user = True
        else:
            bpy.data.actions.remove(old)
    act = bpy.data.actions.new(NAME); act.use_fake_user = True
    arm.animation_data.action = act
    for f, mats in poses:
        for pb in P: pb.matrix_basis = mats[pb.name]
        KN['key_all'](f)
    arm.location = (0, 0, 0)
    arm.keyframe_insert('location', frame=F0); arm.keyframe_insert('location', frame=F1)
    sc.frame_start = F0; sc.frame_end = F1
    info['quat_flips'] = C['fix_quat_signs'](act)
    return act, info


def build_sword_preview():
    """sword in the C++ weapon frame: +Z = axis, X = edge, origin = grip (cm, child of hand_r)"""
    import bmesh
    ob = bpy.data.objects.get('SwordPrev')
    if ob: bpy.data.objects.remove(ob)
    me = bpy.data.meshes.new('SwordPrev'); bm = bmesh.new()
    def box(x, y, z0, z1):
        bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation((0, 0, (z0 + z1) / 2)) @ Matrix.Diagonal((2 * x, 2 * y, z1 - z0, 1)))
    box(1.6, 1.6, -30.0, 7.5)       # handle + pommel
    box(9.0, 1.6, 6.0, 8.5)         # cross guard
    box(2.6, 0.5, 8.5, 60.0)        # blade
    box(1.2, 0.5, 60.0, 65.0)       # tip
    bm.to_mesh(me); bm.free()
    ob = bpy.data.objects.new('SwordPrev', me); sc.collection.objects.link(ob)
    c = ob.constraints.new('CHILD_OF'); c.target = arm; c.subtarget = 'hand_r'; c.inverse_matrix = Matrix.Identity(4)
    C['H']['reset_base'](C['BASE'])
    K, N, grip, mid, E = local_frames('r')
    Y = K.cross(E)
    M = Matrix((E, Y, K)).transposed().to_4x4(); M.translation = grip
    ob.matrix_basis = M
    return ob
