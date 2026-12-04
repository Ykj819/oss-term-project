# Hit effect textures (numpy only). Run with Blender's python:
#   "C:\Program Files\Blender Foundation\Blender 5.2\5.2\python\bin\python.exe" -I Export/Blender/scripts/textures/gen_hit_fx.py
# -> Export/Textures/Effects/T_HitFX.png      4 x 3 atlas of 256 px cells (RGB = shading, A = mask), cell index:
#      0 star flash   1 dust blob   2 spark streak (head at +U)   3 ring
#      4 wood chip    5 cotton fluff   6 cloth scrap   7 soft glow
#      8 paint splat  9 paint droplet  10 brush daub  11 paint teardrop (head at +U)   (last boss)
#    Export/Textures/Effects/T_HitVignette.png  white, alpha = screen-edge vignette (tinted red in Slate)
# Import: Tools/import_hit_effects.py
import os
import struct
import zlib

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.abspath(os.path.join(HERE, "..", "..", "..", ".."))
OUT = os.path.join(PROJ, "Export", "Textures", "Effects")
N = 256
rng = np.random.default_rng(7)


def write_png(path, rgba):
    h, w, _ = rgba.shape
    data = np.clip(rgba * 255.0 + 0.5, 0, 255).astype(np.uint8)
    raw = b"".join(b"\x00" + data[y].tobytes() for y in range(h))

    def chunk(tag, payload):
        c = struct.pack(">I", len(payload)) + tag + payload
        return c + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def grid():
    v = (np.arange(N) + 0.5) / N * 2.0 - 1.0
    x, y = np.meshgrid(v, -v)		# y up
    return x, y


def smooth(e0, e1, t):
    t = np.clip((t - e0) / (e1 - e0), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def value_noise(freq, seed):
    r = np.random.default_rng(seed)
    g = r.random((freq + 1, freq + 1))
    u = np.linspace(0, freq, N, endpoint=False)
    i = u.astype(int)
    f = smooth(0.0, 1.0, u - i)
    a = g[np.ix_(i, i)] * (1 - f)[None, :] + g[np.ix_(i, i + 1)] * f[None, :]
    b = g[np.ix_(i + 1, i)] * (1 - f)[None, :] + g[np.ix_(i + 1, i + 1)] * f[None, :]
    return a * (1 - f)[:, None] + b * f[:, None]


def fbm(seed, octaves=4, base=4):
    s = np.zeros((N, N)); amp = 1.0; tot = 0.0
    for o in range(octaves):
        s += value_noise(base * 2 ** o, seed + o) * amp
        tot += amp; amp *= 0.5
    return s / tot


def edge_fade(a, margin=0.9):
    # keeps every cell's content away from its border (mip bleeding between atlas cells)
    x, y = grid()
    return a * (1.0 - smooth(margin, 0.99, np.maximum(np.abs(x), np.abs(y))))


def lit_shading(mask_height, light=(-0.45, 0.6, 0.66)):
    # fake top-left lighting from a height field
    gy, gx = np.gradient(mask_height)
    nx, ny, nz = -gx * 18.0, gy * 18.0, np.ones_like(gx)
    ln = np.sqrt(nx * nx + ny * ny + nz * nz)
    l = np.array(light) / np.linalg.norm(light)
    return np.clip((nx * l[0] + ny * l[1] + nz * l[2]) / ln, 0.0, 1.0)


def star():
    x, y = grid()
    r = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x)
    a = np.zeros_like(r)
    # 4 long + 4 short spikes, slightly uneven
    for k in range(8):
        th = k * np.pi / 4 + 0.08 * np.sin(k * 2.3)
        length = 0.95 if k % 2 == 0 else 0.55
        d = np.abs(np.sin(ang - th)) * r
        along = np.cos(ang - th) * r
        width = 0.045 * (1.0 - np.clip(along / length, 0, 1)) + 0.004
        spike = np.exp(-(d / width) ** 2) * np.clip(1.0 - along / length, 0, 1) ** 1.5 * (along > 0)
        a = np.maximum(a, spike)
    core = np.exp(-(r / 0.16) ** 2)
    halo = np.exp(-(r / 0.45) ** 2) * 0.35
    a = np.clip(a + core + halo, 0, 1)
    return np.ones_like(r), edge_fade(a)


def dust():
    x, y = grid()
    n = fbm(11, 4, 3)
    r = np.sqrt(x * x + y * y) + (n - 0.5) * 0.45
    a = smooth(0.85, 0.25, r) * (0.55 + 0.45 * fbm(21, 3, 6))
    sh = 0.7 + 0.3 * lit_shading(a * 0.25)
    return sh, edge_fade(a)


def spark():
    x, y = grid()
    u = (x + 1.0) * 0.5						# 0 tail -> 1 head
    width = 0.035 + 0.06 * u
    a = np.exp(-(y / width) ** 2) * smooth(0.0, 0.75, u) * smooth(1.0, 0.9, u)
    head = np.exp(-(((u - 0.88) / 0.07) ** 2) - (y / 0.09) ** 2)
    a = np.clip(a + head, 0, 1)
    return np.ones_like(x), edge_fade(a, 0.95)


def ring():
    x, y = grid()
    r = np.sqrt(x * x + y * y)
    a = np.exp(-((r - 0.78) / 0.07) ** 2) + 0.25 * np.exp(-((r - 0.7) / 0.18) ** 2)
    return np.ones_like(r), edge_fade(np.clip(a, 0, 1))


def polygon_mask(points, x, y):
    # points: counter-clockwise convex-ish polygon; signed distance by half planes (soft edge)
    d = np.full(x.shape, 10.0)
    for i in range(len(points)):
        p0, p1 = np.array(points[i]), np.array(points[(i + 1) % len(points)])
        e = p1 - p0
        nrm = np.array([e[1], -e[0]]) / np.linalg.norm(e)		# outward for CCW
        d = np.minimum(d, -((x - p0[0]) * nrm[0] + (y - p0[1]) * nrm[1]))
    return d


def chip():
    x, y = grid()
    pts = [(-0.75, -0.18), (-0.2, -0.42), (0.55, -0.3), (0.82, 0.05), (0.35, 0.36), (-0.4, 0.28)]
    d = polygon_mask(pts, x, y)
    a = smooth(-0.01, 0.03, d)
    grain = 0.88 + 0.12 * np.sin((y + 0.12 * fbm(5, 3, 4)) * 55.0)
    sh = (0.65 + 0.35 * smooth(0.0, 0.25, d)) * grain			# lighter middle, darker cut edges
    return sh, edge_fade(a)


def fluff():
    x, y = grid()
    a = np.zeros_like(x); h = np.zeros_like(x)
    blobs = [(0.0, 0.0, 0.42), (-0.33, 0.12, 0.3), (0.32, 0.15, 0.32), (0.05, 0.36, 0.28), (-0.12, -0.3, 0.3),
             (0.28, -0.25, 0.26), (-0.42, -0.18, 0.22)]
    for bx, by, br in blobs:
        rr = np.sqrt((x - bx) ** 2 + (y - by) ** 2) / br
        h = np.maximum(h, np.sqrt(np.clip(1 - rr * rr, 0, 1)) * br)
    n = fbm(31, 4, 8)
    a = smooth(0.0, 0.1, h + (n - 0.5) * 0.1) * (h > 0)		# fuzzy edge, nothing outside the blobs
    sh = 0.72 + 0.28 * lit_shading(h * 0.6)
    sh *= 0.9 + 0.1 * fbm(41, 3, 16)
    return sh, edge_fade(a)


def cloth():
    x, y = grid()
    pts = [(-0.62, -0.4), (0.55, -0.48), (0.66, 0.38), (-0.5, 0.5)]
    d = polygon_mask(pts, x, y)
    fray = (fbm(51, 3, 24) - 0.5) * 0.08
    a = smooth(-0.01, 0.02, d + fray)
    weave = 0.88 + 0.06 * np.sin(x * 160) + 0.06 * np.sin(y * 160)
    # dashed stitch line along one edge
    sd = np.abs(polygon_mask([(-0.62, -0.4), (0.55, -0.48), (0.55, 10), (-0.62, 10)], x, y) - 0.12)
    dash = (np.sin(x * 40.0) > 0.1)
    stitch = (sd < 0.025) & dash & (d > 0.05)
    sh = weave * (0.8 + 0.2 * smooth(0, 0.2, d))
    sh = np.where(stitch, 0.35, sh)
    return sh, edge_fade(a)


def glow():
    x, y = grid()
    r = np.sqrt(x * x + y * y)
    return np.ones_like(r), edge_fade(np.exp(-(r / 0.42) ** 2))


def glossy(h, light=(-0.45, 0.6, 0.66)):
    # wet paint: soft shading + a sharp highlight from a height field
    l = lit_shading(h, light)
    spec = np.clip((l - 0.93) / 0.07, 0, 1) ** 2
    return np.clip(0.62 + 0.38 * l + 0.6 * spec, 0, 1.3) / 1.3


def splat():
    # paint splat: blob with radial spikes and satellite droplets
    x, y = grid()
    r = np.sqrt(x * x + y * y)
    ang = np.arctan2(y, x)
    rr = np.random.default_rng(61)
    edge = 0.42 + 0.05 * np.sin(ang * 5 + 1.0) + 0.04 * np.sin(ang * 9 + 2.0)
    for _ in range(7):
        th = rr.uniform(-np.pi, np.pi)
        ln = rr.uniform(0.15, 0.4)
        edge = edge + ln * np.exp(-((np.angle(np.exp(1j * (ang - th)))) / 0.09) ** 2)
    h = np.clip(1 - r / edge, 0, 1)
    for _ in range(9):
        a = rr.uniform(-np.pi, np.pi)
        d = rr.uniform(0.6, 0.85)
        s = rr.uniform(0.03, 0.07)
        cx, cy = np.cos(a) * d, np.sin(a) * d
        h = np.maximum(h, np.clip(1 - np.sqrt((x - cx) ** 2 + (y - cy) ** 2) / s, 0, 1) * 0.6)
    a = smooth(0.0, 0.04, h)
    return glossy(np.sqrt(h) * 0.35), edge_fade(a)


def droplet():
    x, y = grid()
    r = np.sqrt(x * x + y * y) / 0.55
    h = np.sqrt(np.clip(1 - r * r, 0, 1))
    return glossy(h * 0.5), edge_fade(smooth(0.0, 0.06, h))


def daub():
    # short brush daub with bristle lines along it
    x, y = grid()
    ex = (x / 0.8) ** 2 + (y / 0.32) ** 2
    bristle = 0.75 + 0.25 * np.sin(y * 70 + 3 * np.sin(x * 4))
    taper = smooth(-0.95, -0.4, x) * (0.6 + 0.4 * smooth(0.9, 0.3, x))
    h = np.clip(1 - ex, 0, 1) * taper
    a = smooth(0.02, 0.12, h * bristle)
    return glossy(h * 0.3) * (0.85 + 0.15 * bristle), edge_fade(a)


def teardrop():
    # flying paint drop: round head at +U, thin tail
    x, y = grid()
    u = (x + 1.0) * 0.5
    width = 0.015 + 0.08 * smooth(0.0, 0.75, u)
    body = np.exp(-(y / width) ** 2) * smooth(0.05, 0.6, u) * smooth(0.8, 0.74, u)
    head = np.clip(1 - np.sqrt(((u - 0.76) / 0.1) ** 2 + (y / 0.2) ** 2), 0, 1)
    h = np.maximum(body * 0.6, np.sqrt(head))
    a = smooth(0.05, 0.25, h) * smooth(0.98, 0.94, u)
    return glossy(h * 0.4), edge_fade(a, 0.95)


cells = [star, dust, spark, ring, chip, fluff, cloth, glow, splat, droplet, daub, teardrop]
ROWS = 3
atlas = np.zeros((ROWS * N, 4 * N, 4))
for i, f in enumerate(cells):
    sh, a = f()
    r, c = divmod(i, 4)
    blk = atlas[r * N:(r + 1) * N, c * N:(c + 1) * N]
    blk[..., 0] = blk[..., 1] = blk[..., 2] = np.clip(sh, 0, 1)
    blk[..., 3] = np.clip(a, 0, 1)
os.makedirs(OUT, exist_ok=True)
write_png(os.path.join(OUT, "T_HitFX.png"), atlas)

# screen vignette (2:1 so it stretches less on 16:9), alpha only
W, H = 512, 256
u = (np.arange(W) + 0.5) / W * 2 - 1
v = (np.arange(H) + 0.5) / H * 2 - 1
X, Y = np.meshgrid(u, v)
rv = np.sqrt((X * 1.0) ** 2 + (Y * 1.15) ** 2)
va = smooth(0.55, 1.35, rv) ** 1.3
vig = np.ones((H, W, 4)); vig[..., 3] = va
write_png(os.path.join(OUT, "T_HitVignette.png"), vig)

# preview on a dark grey background
prev = atlas[..., :3] * atlas[..., 3:4] + 0.18 * (1 - atlas[..., 3:4])
write_png(os.path.join(PROJ, "Export", "Blender", "compare", "hit_fx_atlas.png"), np.dstack([prev, np.ones(prev.shape[:2])]))
print("HITFX OK", OUT)
