# Title screen images (user's hand-painted screenshots on black) -> clean RGBA textures.
# Run: blender -b --factory-startup --python prep_title_images.py -- [--report]
#  - alpha = brightness above the screenshot's black floor, colour un-multiplied from black (looks the same on black,
#    but can now be tinted / faded / drawn over anything)
#  - stray blobs (screenshot UI bits at the borders) removed: only components listed in KEEP_MIN_AREA survive
#  - cropped to the painted letters + a small margin
# Output: Export/Textures/Title/T_Title_<Name>.png

import os
import sys
from collections import deque

import bpy
import numpy as np

SRC = r"C:\Users\ykj08\Desktop\이미지"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "Textures", "Title")
OUT = os.path.normpath(OUT)

IMAGES = {
    "Logo": "스크린샷 2026-12-05 183146.png",
    "NewGame": "스크린샷 2026-12-06 000952.png",
    "Continue": "스크린샷 2026-12-06 000958.png",
    "Setting": "스크린샷 2026-12-06 001002.png",
    "QuitGame": "스크린샷 2026-12-06 001005.png",
}

FLOOR = 0.06       # screenshot black level (linear-ish byte value / 255)
MASK = 0.10        # component detection threshold
MIN_AREA = 400     # smaller components are dropped
MARGIN = 12

REPORT = "--report" in sys.argv


def components(mask):
    h, w = mask.shape
    labels = np.zeros((h, w), np.int32)
    comps = []
    cur = 0
    ys, xs = np.nonzero(mask)
    for y0, x0 in zip(ys, xs):
        if labels[y0, x0]:
            continue
        cur += 1
        q = deque([(y0, x0)])
        labels[y0, x0] = cur
        area = 0
        minx = maxx = x0
        miny = maxy = y0
        while q:
            y, x = q.popleft()
            area += 1
            minx = min(minx, x); maxx = max(maxx, x); miny = min(miny, y); maxy = max(maxy, y)
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                ny, nx = y + dy, x + dx
                if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not labels[ny, nx]:
                    labels[ny, nx] = cur
                    q.append((ny, nx))
        comps.append((cur, area, (minx, miny, maxx, maxy)))
    return labels, comps


def process(name, file):
    img = bpy.data.images.load(os.path.join(SRC, file))
    img.colorspace_settings.name = "Non-Color"     # raw byte values
    w, h = img.size
    px = np.array(img.pixels[:], np.float32).reshape(h, w, 4)[::-1]   # top row first
    rgb = px[..., :3]
    lum = rgb.max(axis=2)

    labels, comps = components(lum > MASK)
    keep = np.zeros((h, w), bool)
    for lab, area, box in comps:
        ok = area >= MIN_AREA
        if REPORT and area >= 20:
            print(f"  {name}: comp area {area:6d} box {box} {'keep' if ok else 'DROP'}")
        if ok:
            keep |= labels == lab
    # grow the kept mask a little so the soft brush edges below MASK stay
    grown = keep.copy()
    for _ in range(6):
        g = grown.copy()
        g[1:] |= grown[:-1]; g[:-1] |= grown[1:]; g[:, 1:] |= grown[:, :-1]; g[:, :-1] |= grown[:, 1:]
        grown = g

    a = np.clip((lum - FLOOR) / (1.0 - FLOOR), 0.0, 1.0) * grown
    # colour on black = C * a  ->  C = rgb_above_floor / a
    above = np.clip((rgb - FLOOR) / (1.0 - FLOOR), 0.0, 1.0)
    col = np.where(a[..., None] > 1e-3, np.clip(above / np.maximum(a, 1e-3)[..., None], 0, 1), 0)

    ys, xs = np.nonzero(a > 0.02)
    x0 = max(xs.min() - MARGIN, 0); x1 = min(xs.max() + MARGIN + 1, w)
    y0 = max(ys.min() - MARGIN, 0); y1 = min(ys.max() + MARGIN + 1, h)
    out = np.concatenate([col, a[..., None]], axis=2)[y0:y1, x0:x1]
    oh, ow = out.shape[:2]

    res = bpy.data.images.new(f"T_Title_{name}", ow, oh, alpha=True)
    res.colorspace_settings.name = "Non-Color"
    res.pixels[:] = out[::-1].reshape(-1)
    res.filepath_raw = os.path.join(OUT, f"T_Title_{name}.png")
    res.file_format = "PNG"
    res.save()
    print(f"TITLE_IMG {name}: {ow}x{oh} (crop {x0},{y0})")


os.makedirs(OUT, exist_ok=True)
for n, f in IMAGES.items():
    process(n, f)
print("TITLE_IMG done")
