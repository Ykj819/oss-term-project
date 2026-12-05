# Hand-drawn game UI (user's screenshots on black, Desktop\이미지) -> clean RGBA textures, same method as
# prep_title_images.py (alpha = brightness above the black floor, colour un-multiplied, small stray blobs dropped,
# cropped). Optional CROP = source rectangle (x0, y0, x1, y1) to cut several pieces out of one image.
# Run: blender -b --factory-startup --python prep_hand_ui.py -- [--report] [Name ...]
# Output: Export/Textures/UI/HandDrawn/T_HD_<Name>.png  -> Tools/import_hand_ui.py -> /Game/UI/HandDrawn

import os
import sys
from collections import deque

import bpy
import numpy as np

SRC = r"C:\Users\ykj08\Desktop\이미지"
OUT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "Textures", "UI", "HandDrawn"))

# name: (file, crop or None)
IMAGES = {
    "Bang": ("!!.png", None),
    "Percent": ("%.png", None),
    "Dot": ("..png", None),
    "Plus": ("+.png", None),
    **{f"D{i}": (f"{i}.png", None) for i in range(10)},
    "X": ("x.png", None),
    "Slash": ("slash.png", None),
    "Back": ("BACK.png", None),
    "KeyE": ("E KEY.png", None),
    "KeyR": ("R.png", None),
    "BossFishman": ("FISHMAN.png", None),
    "BossWolf": ("GREATGREYWOLF.png", None),
    "BossTree": ("CRIMSONGROVE.png", None),
    "BossPainter": ("THE_PAINTER.png", None),
    "EnemyFelled": ("GREATENEMYFELLED.png", None),
    "YouDied": ("YOUDIED.png", None),
    "BarHP": ("hp_bar.png", None),
    "BarTrail": ("hp_late.png", None),
    "BarStamina": ("ste_bar.png", None),
    "Interact": ("INTERACT.png", None),
    "Rest": ("REST.png", None),
    "StandUp": ("STAND UP.png", None),
    "Talk": ("TALK.png", None),
    "Soul": ("SOUL.png", None),
    "MasterVolume": ("MASTERVOLUME.png", None),
    "MouseSensitivity": ("MOUSESENSITIVITY.png", None),
    "UIScale": ("UISCALE.png", None),
    "ToTitle": ("TOTITLE.png", None),
    "LockOn": ("ROCKON.png", None),
    "SliderHandle": ("slider_bar_and_handle.png", (0, 0, 220, 128)),
    "SliderBar": ("slider_bar_and_handle.png", (0, 128, 10000, 10000)),
    "Potion": ("water.png", None),
    "PotionEmpty": ("water_empty.png", None),
    # level-up / bonfire menus
    "Bonfire": ("BONFIRE.png", None),
    "Close": ("CLOSE.png", None),
    "Cost": ("COST.png", None),
    "Damage": ("DAMAGE.png", None),
    "Endurance": ("ENDURANCE.png", None),
    "Level": ("LEVEL.png", None),
    "LevelUp": ("LEVELUP.png", None),
    "MaxHP": ("MAXHP.png", None),
    "MaxStamina": ("MAXSTAMINA.png", None),
    "Strength": ("STRENGTH.png", None),
    "Travel": ("TRAVEL.png", None),
    "Vigor": ("VIGOR.png", None),
    # ending
    "BackToRealWorld": ("BACKTOREALWORLD.png", None),
    "PainterSlayed": ("PAINTERISSLAYED.png", None),
    "Congratulation": ("!!CONGRETULATION!!.png", None),
}

FLOOR = 0.06
MASK = 0.10
MIN_AREA = 150
MARGIN = 6

REPORT = "--report" in sys.argv
ONLY = [a for a in (sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []) if not a.startswith("--")]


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
        while q:
            y, x = q.popleft()
            area += 1
            for dy, dx in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
                ny, nx = y + dy, x + dx
                if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not labels[ny, nx]:
                    labels[ny, nx] = cur
                    q.append((ny, nx))
        comps.append((cur, area))
    return labels, comps


def process(name, file, crop):
    img = bpy.data.images.load(os.path.join(SRC, file))
    img.colorspace_settings.name = "Non-Color"
    w, h = img.size
    px = np.array(img.pixels[:], np.float32).reshape(h, w, 4)[::-1]   # top row first
    if crop:
        x0, y0, x1, y1 = crop
        px = px[y0:min(y1, h), x0:min(x1, w)]
        h, w = px.shape[:2]
    rgb = px[..., :3]
    lum = rgb.max(axis=2)

    labels, comps = components(lum > MASK)
    keep = np.zeros((h, w), bool)
    dropped = 0
    for lab, area in comps:
        if area >= MIN_AREA:
            keep |= labels == lab
        elif area >= 10:
            dropped += 1
    grown = keep.copy()
    for _ in range(6):
        g = grown.copy()
        g[1:] |= grown[:-1]; g[:-1] |= grown[1:]; g[:, 1:] |= grown[:, :-1]; g[:, :-1] |= grown[:, 1:]
        grown = g

    a = np.clip((lum - FLOOR) / (1.0 - FLOOR), 0.0, 1.0) * grown
    above = np.clip((rgb - FLOOR) / (1.0 - FLOOR), 0.0, 1.0)
    col = np.where(a[..., None] > 1e-3, np.clip(above / np.maximum(a, 1e-3)[..., None], 0, 1), 0)

    ys, xs = np.nonzero(a > 0.02)
    x0 = max(xs.min() - MARGIN, 0); x1 = min(xs.max() + MARGIN + 1, w)
    y0 = max(ys.min() - MARGIN, 0); y1 = min(ys.max() + MARGIN + 1, h)
    out = np.concatenate([col, a[..., None]], axis=2)[y0:y1, x0:x1]
    oh, ow = out.shape[:2]

    res = bpy.data.images.new(f"T_HD_{name}", ow, oh, alpha=True)
    res.colorspace_settings.name = "Non-Color"
    res.pixels[:] = out[::-1].reshape(-1)
    res.filepath_raw = os.path.join(OUT, f"T_HD_{name}.png")
    res.file_format = "PNG"
    res.save()
    print(f"HANDUI {name}: {ow}x{oh} (dropped {dropped} small blobs)")


os.makedirs(OUT, exist_ok=True)
for n, (f, c) in IMAGES.items():
    if not ONLY or n in ONLY:
        process(n, f, c)
print("HANDUI done")
