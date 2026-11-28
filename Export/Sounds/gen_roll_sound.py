# Procedural dive-roll sound, timed to MM_Roll_Fwd (0.883 s; t = 0 when the roll starts, measured from the anim's bone
# heights in UE): push-off 0.10, hands plant 0.27-0.29, shoulders / upper back hit 0.34, rolls over the back to the
# pelvis 0.35-0.50, feet land 0.53 / 0.57 (the feet + the back impact ALSO get surface footsteps from anim notifies,
# so this sound is surface-neutral: body, cloth, air, light armour).
#   Export/Sounds/Roll/SFX_Roll_0N.wav (3 variants) + _Preview_Roll.wav
# Run with Blender's python:  "...\Blender 5.2\5.2\python\bin\python.exe" -I Export/Sounds/gen_roll_sound.py
import os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_footsteps import Step, write, place, SR   # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Roll")
VARIANTS = 3


def clinks(s, t0, spread, count, amp):
    """light armour plates knocking: short inharmonic metal rings"""
    r = s.rng
    for _ in range(count):
        tc = t0 + r.gamma(1.5, spread / 1.5)
        base = r.uniform(2100, 3200)
        s.modes(tc, [base, base * 1.58, base * 2.24, base * 2.93], [0.06, 0.045, 0.03, 0.02],
                [1.0, 0.6, 0.4, 0.25], amp=amp * r.uniform(0.4, 1.0))
        s.noise(tc, 3000, 12000, 0.0002, 0.0015, amp * 0.8)


def roll(seed):
    s = Step(1.0, seed); r = s.rng; j = lambda: r.uniform(-0.008, 0.008)
    # crouch + push-off: cloth rustle and a soft scuff of the feet
    s.noise(0.0, 600, 4000, 0.04, 0.06, 0.08)
    s.noise(0.10 + j(), 400, 3000, 0.004, 0.03, 0.12)
    # dive whoosh: air past the body, swelling to the hands (two overlapping bands = a little sweep)
    s.noise(0.10, 250, 1400, 0.11, 0.05, 0.22)
    s.noise(0.14, 900, 3500, 0.09, 0.04, 0.12)
    # hands plant
    for th in (0.27 + j(), 0.29 + j()):
        s.noise(th, 150, 2000, 0.001, 0.012, 0.35)
        s.noise(th, 2000, 6000, 0.0003, 0.003, 0.1)
    clinks(s, 0.28, 0.02, 2, 0.04)
    # shoulders / back hit: soft heavy body thud (no pitched sine -> no wooden knock) + armour rattle
    tb = 0.34 + j()
    s.noise(tb, 35, 220, 0.003, 0.07, 1.0)
    s.noise(tb, 150, 1200, 0.003, 0.03, 0.45)
    s.noise(tb, 1200, 5000, 0.002, 0.02, 0.12)
    clinks(s, tb, 0.05, int(r.integers(4, 7)), 0.07)
    # rolling over the back: lumpy rumble + cloth scrape
    rum = s.band(80, 800) * s.env(tb + 0.01, 0.02, 0.1)
    mod = 1 + 0.6 * np.sin(2 * np.pi * r.uniform(14, 20) * s.t + r.uniform(0, 6.3))
    s.x += 0.35 * rum * mod
    s.noise(tb + 0.02, 600, 3500, 0.03, 0.08, 0.1)
    # pelvis comes down
    tp = 0.46 + j()
    s.noise(tp, 35, 220, 0.004, 0.05, 0.5)
    s.noise(tp, 150, 1200, 0.003, 0.02, 0.2)
    clinks(s, tp, 0.03, int(r.integers(2, 4)), 0.05)
    # getting up: cloth + a last armour settle
    s.noise(0.58, 500, 3500, 0.05, 0.08, 0.07)
    clinks(s, 0.6, 0.05, 2, 0.03)
    x = s.x.copy()
    x[-int(0.02 * SR):] *= np.linspace(1, 0, int(0.02 * SR))
    return x * (0.85 / np.max(np.abs(x)))


def main():
    rolls = []
    for v in range(VARIANTS):
        x = roll(500 + v)
        write(os.path.join(OUT, f"SFX_Roll_{v + 1:02d}.wav"), x)
        rolls.append(x)
        print(f"ROLL {v + 1:02d}  {len(x) / SR * 1000:.0f} ms  rms {20 * np.log10(np.sqrt(np.mean(x ** 2))):.1f} dB")
    prev = np.zeros(int(3 * 1.4 * SR))
    for k, x in enumerate(rolls):
        place(prev, x, k * 1.4)
    write(os.path.join(OUT, "_Preview_Roll.wav"), prev)
    print("ROLL done", OUT)


if __name__ == "__main__":
    main()
