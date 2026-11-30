# Procedural combat sounds (priority 1 set), 48 kHz 16-bit mono WAV:
#   Export/Sounds/Combat/<Name>/SFX_<Name>_0N.wav  +  Export/Sounds/Combat/_Preview_<Name>.wav (variants in a row)
# Names (= folders under /Game/Audio/Combat, = ECombatSound in CombatAudio.h):
#   SwingLight / SwingHeavy / SwingFist   weapon / fist whooshes (enemies reuse them at lower pitch)
#   HitWood / HitIron / HitFist           player weapon hitting a (plush) body
#   BlockWood / BlockIron                 player guard takes a hit (wood sword / iron sword)
#   PerfectBlock / GuardBreak             parry 'shing' / guard crushed
#   PlayerHurt                            knight hit: body thud + armour rattle
#   ShieldBlock                           enemy iron shield stops the player's attack
#   RockImpact                            thrown rock breaks on the ground
#   DeathPoof                             death smoke burst (ADeathSmoke)
# Run with Blender's python:  "...\Blender 5.2\5.2\python\bin\python.exe" -I Export/Sounds/gen_combat_sounds.py
# Check with spectrogram.py (Claude can't hear).
import os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_footsteps import Step, write, place, SR   # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Combat")


# ---------------------------------------------------------------- building blocks
def curve(pts, u, log=False):
    """piecewise-linear curve through (fraction, value) points, sampled at fractions u"""
    xs = np.array([p[0] for p in pts]); ys = np.array([p[1] for p in pts], float)
    return np.exp(np.interp(u, xs, np.log(ys))) if log else np.interp(u, xs, ys)


def whoosh(s, t0, dur, fc_pts, amp_pts, bw=0.55, amp=1.0, flutter=(0.0, 0.0)):
    """time-varying band of noise (overlap-added random-phase frames): centre frequency follows fc_pts (Hz, log
    interpolated), gain follows amp_pts, band width bw in octaves. flutter = (depth, Hz) amplitude wobble."""
    N, hop = 1024, 128
    win = np.hanning(N)
    f = np.fft.rfftfreq(N, 1 / SR); f[0] = 1.0
    y = np.zeros(s.n + N)
    i0 = int(t0 * SR) - N // 2
    frames = int(dur * SR / hop) + 1
    for k in range(frames):
        u = k / max(frames - 1, 1)
        fc = curve(fc_pts, u, log=True); g = curve(amp_pts, u)
        if g <= 1e-4:
            continue
        mag = g * np.exp(-0.5 * (np.log2(f / fc) / bw) ** 2)
        spec = mag * (s.rng.standard_normal(len(f)) + 1j * s.rng.standard_normal(len(f)))
        a = i0 + k * hop
        if a < 0 or a + N > len(y):
            continue
        y[a:a + N] += np.fft.irfft(spec, n=N) * win
    y = y[:s.n]
    if flutter[0] > 0:
        y *= 1 + flutter[0] * np.sin(2 * np.pi * flutter[1] * s.t + s.rng.uniform(0, 6.3))
    # level: peak short-term rms of the band = 1
    w = int(0.02 * SR)
    rms = np.sqrt(np.convolve(y ** 2, np.ones(w) / w, mode="same").max()) + 1e-12
    s.x += amp * y / rms


def clinks(s, t0, spread, count, amp, lo=2100, hi=3300):
    """armour plates knocking: short inharmonic metal rings (as in the roll sound)"""
    r = s.rng
    for _ in range(count):
        tc = t0 + r.gamma(1.5, spread / 1.5)
        base = r.uniform(lo, hi)
        s.modes(tc, [base, base * 1.58, base * 2.24, base * 2.93], [0.06, 0.045, 0.03, 0.02],
                [1.0, 0.6, 0.4, 0.25], amp=amp * r.uniform(0.4, 1.0))
        s.noise(tc, 3000, 12000, 0.0002, 0.0015, amp * 0.8)


def thud(s, t0, amp, decay=0.03, hi=230, p=1.0):
    """dry body weight: low-passed noise, no pitched sine (a sine reads as a wooden 'boing')"""
    s.noise(t0, 35, hi * p, 0.0015, decay, amp)


def finish(s, target_db, peak_cap=0.95):
    """loudness = loudest 50 ms rms (dBFS), peak capped; trims the silent tail"""
    x = s.x.copy()
    tail = len(x) // 6                                               # smooth end even if something still rings
    x[-tail:] *= np.cos(np.linspace(0, np.pi / 2, tail)) ** 2
    cut = np.nonzero(np.abs(x) > 3e-4 * np.max(np.abs(x)))[0]
    x = x[:min(cut[-1] + int(0.01 * SR), len(x))] if len(cut) else x
    w = int(0.05 * SR)
    st = np.sqrt(np.convolve(x ** 2, np.ones(w) / w, mode="same").max()) + 1e-12
    x *= 10 ** (target_db / 20) / st
    pk = np.max(np.abs(x))
    if pk > peak_cap:
        x *= peak_cap / pk
    fade = int(0.004 * SR)
    x[-fade:] *= np.linspace(1, 0, fade)
    return x


# ---------------------------------------------------------------- swings
def swing_light(seed):
    # quick sword swish, peak ~70 ms in (the hit window opens on the fast part of the swing)
    s = Step(0.4, seed); r = s.rng; p = r.uniform(0.9, 1.12); d = r.uniform(0.2, 0.26)
    whoosh(s, 0.0, d, [(0, 500 * p), (0.35, 2300 * p), (1, 700 * p)], [(0, 0), (0.3, 1), (0.55, 0.6), (1, 0)], 0.6, 1.0)
    whoosh(s, 0.0, d, [(0, 300 * p), (0.35, 900 * p), (1, 300 * p)], [(0, 0), (0.32, 1), (1, 0)], 0.7, 0.55)
    return finish(s, -17)


def swing_heavy(seed):
    # big two-handed swing: longer, lower, with a slow air flutter, rises then drops
    s = Step(0.7, seed); r = s.rng; p = r.uniform(0.9, 1.1); d = r.uniform(0.4, 0.48)
    whoosh(s, 0.0, d, [(0, 250 * p), (0.4, 1300 * p), (1, 350 * p)], [(0, 0), (0.38, 1), (0.6, 0.7), (1, 0)], 0.65,
           1.0, flutter=(0.35, r.uniform(28, 40)))
    whoosh(s, 0.0, d, [(0, 120 * p), (0.4, 420 * p), (1, 150 * p)], [(0, 0), (0.4, 1), (1, 0)], 0.8, 0.8)
    whoosh(s, 0.05, d * 0.7, [(0, 1500), (0.4, 4000 * p), (1, 1800)], [(0, 0), (0.4, 1), (1, 0)], 0.5, 0.25)
    return finish(s, -15)


def swing_fist(seed):
    # short arm whoosh + sleeve cloth
    s = Step(0.3, seed); r = s.rng; p = r.uniform(0.9, 1.12); d = r.uniform(0.13, 0.17)
    whoosh(s, 0.0, d, [(0, 350 * p), (0.4, 1200 * p), (1, 450 * p)], [(0, 0), (0.35, 1), (1, 0)], 0.7, 1.0)
    s.noise(0.0, 800, 4000, 0.03, 0.04, 0.12)                        # cloth
    return finish(s, -19)


# ---------------------------------------------------------------- hits on bodies
def hit_wood(seed):
    # wooden sword on a plush body: short woody 'tok', a dry heavy thump, fabric 'fwump'
    s = Step(0.4, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    s.noise(0.0, 1200, 7000, 0.0002, 0.003, 0.55)                    # contact click
    base = r.uniform(600, 760) * p
    s.modes(0.0, [base, base * 2.35, base * 4.1], [0.02, 0.012, 0.007], [1.0, 0.5, 0.25], amp=0.35)
    s.noise(0.0, 400, 1600 * p, 0.0005, 0.012, 0.45)                 # knock body
    thud(s, 0.001, 1.0, 0.035, p=p)
    s.noise(0.002, 300, 2500, 0.004, 0.045, 0.35)                    # plush fabric compressing
    s.grains(0.004, 0.03, int(r.integers(15, 25)), 1500, 6000, 0.001, 0.004, 0.04, 0.12)   # fluff
    return finish(s, -12)


def hit_iron(seed):
    # iron blade on a body: bright cut transient, tearing 'shk', thump, a faint blade ring
    s = Step(0.6, seed); r = s.rng; p = r.uniform(0.94, 1.06)
    s.noise(0.0, 2500, 12000, 0.0002, 0.004, 0.65)
    whoosh(s, 0.0, 0.09, [(0, 6000 * p), (1, 2800 * p)], [(0, 1), (0.3, 0.7), (1, 0)], 0.7, 0.35)   # cut through
    thud(s, 0.001, 0.9, 0.03, p=p)
    s.noise(0.002, 300, 2500, 0.004, 0.04, 0.3)                      # fabric
    base = r.uniform(2400, 3200)
    s.modes(0.0, [base, base * 1.47, base * 2.09, base * 2.81], [0.22, 0.16, 0.1, 0.07], [1.0, 0.7, 0.45, 0.3], amp=0.06)
    return finish(s, -12)


def hit_fist(seed):
    # punch: dry thump + skin/cloth slap
    s = Step(0.3, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    thud(s, 0.0, 1.0, 0.03, hi=200, p=p)
    s.noise(0.0, 500, 3500 * p, 0.0004, 0.008, 0.45)
    s.noise(0.001, 1500, 6000, 0.002, 0.02, 0.1)
    return finish(s, -13)


# ---------------------------------------------------------------- guard
def block_wood(seed):
    # enemy blow on the wooden sword: hard wooden clack with real wood modes, the arms take the weight, a little scrape
    s = Step(0.6, seed); r = s.rng; p = r.uniform(0.93, 1.07)
    s.noise(0.0, 1000, 8000, 0.0002, 0.0025, 0.75)
    base = r.uniform(380, 470) * p
    s.modes(0.0, [base, base * 2.27, base * 3.9, base * 6.1], [0.06, 0.035, 0.02, 0.012], [1.0, 0.7, 0.45, 0.25], amp=0.4)
    s.noise(0.0, 300, 2000, 0.0005, 0.015, 0.4)
    thud(s, 0.002, 0.8, 0.04, hi=300, p=p)
    s.noise(0.01, 1500, 5000, 0.01, 0.06, 0.08)                      # scrape
    clinks(s, 0.01, 0.04, int(r.integers(2, 4)), 0.04)               # armour shakes
    return finish(s, -11)


def block_iron(seed):
    # enemy blow on the iron sword: metal clang (inharmonic bar modes), thump, scrape
    # v2: shorter ring (v1's 0.35 s modes were still loud when the buffer ended -> hard cut)
    s = Step(1.3, seed); r = s.rng; p = r.uniform(0.95, 1.05)
    s.noise(0.0, 2000, 12000, 0.0002, 0.003, 0.7)
    base = r.uniform(820, 980) * p
    s.modes(0.0, [base, base * 2.32, base * 3.86, base * 5.1, base * 6.9], [0.18, 0.13, 0.09, 0.06, 0.04],
            [0.8, 1.0, 0.6, 0.4, 0.25], amp=0.2)
    thud(s, 0.002, 0.8, 0.035, hi=300, p=p)
    s.noise(0.005, 2000, 7000, 0.01, 0.08, 0.07)
    clinks(s, 0.01, 0.04, int(r.integers(2, 4)), 0.04)
    return finish(s, -11)


def perfect_block(seed):
    # parry reward: crisp 'shing' that rings out bright and long, smaller impact underneath
    s = Step(2.2, seed); r = s.rng; p = r.uniform(0.97, 1.03)
    s.noise(0.0, 3000, 14000, 0.0002, 0.003, 0.7)
    whoosh(s, 0.0, 0.18, [(0, 9000), (1, 5000)], [(0, 1), (0.2, 0.6), (1, 0)], 0.6, 0.25)   # blade slide 'shh'
    base = 1750 * p
    s.modes(0.0, [base, base * 1.5, base * 2.01, base * 2.76, base * 4.03], [0.45, 0.36, 0.28, 0.2, 0.13],
            [1.0, 0.55, 0.7, 0.35, 0.2], amp=0.25)
    s.noise(0.0, 5000, 14000, 0.01, 0.2, 0.04)                       # shimmer
    thud(s, 0.0, 0.45, 0.025, hi=280)
    return finish(s, -12)


def guard_break(seed):
    # guard crushed: heavy crash, low whomp, the weapon knocked aside (wood + metal mix), long armour rattle
    s = Step(1.0, seed); r = s.rng; p = r.uniform(0.94, 1.06)
    s.noise(0.0, 800, 9000, 0.0003, 0.004, 0.9)
    thud(s, 0.0, 1.3, 0.06, hi=180, p=p)
    s.noise(0.0, 40, 120, 0.01, 0.12, 0.5)                           # whomp (v1 0.25 s rumbled to the end)
    s.noise(0.0, 250, 2500, 0.001, 0.05, 0.5)                        # crunch
    s.grains(0.0, 0.05, int(r.integers(30, 45)), 700, 5000, 0.001, 0.006, 0.05, 0.25, shape=1.3)
    base = r.uniform(300, 360)
    s.modes(0.0, [base, base * 2.3, base * 3.8], [0.08, 0.05, 0.03], [1.0, 0.6, 0.3], amp=0.35)
    whoosh(s, 0.03, 0.3, [(0, 1500), (1, 400)], [(0, 1), (1, 0)], 0.6, 0.25)    # arms flung back
    clinks(s, 0.02, 0.12, int(r.integers(7, 10)), 0.06)
    return finish(s, -10)


# ---------------------------------------------------------------- player hurt / enemy shield / rock / poof
def player_hurt(seed):
    # knight takes a hit: body thud, cloth/padding, armour plates rattling, a little chainmail jingle
    s = Step(0.6, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    s.noise(0.0, 600, 6000, 0.0003, 0.004, 0.5)
    thud(s, 0.0, 1.0, 0.045, hi=220, p=p)
    s.noise(0.0, 200, 1500, 0.002, 0.03, 0.45)
    clinks(s, 0.0, 0.05, int(r.integers(4, 7)), 0.09)
    s.grains(0.005, 0.06, int(r.integers(25, 40)), 4500, 12000, 0.002, 0.008, 0.02, 0.07, shape=1.5)   # mail
    return finish(s, -12)


def shield_block(seed):
    # sword stopped by a big iron shield: plate gong (low modes), hard clank, the blade skidding off
    # v2: quieter, shorter gong (v1 rang at full level to the hard cut at 1.2 s)
    s = Step(1.5, seed); r = s.rng; p = r.uniform(0.94, 1.06)
    s.noise(0.0, 1500, 11000, 0.0002, 0.003, 0.8)
    base = r.uniform(340, 420) * p
    s.modes(0.0, [base, base * 1.59, base * 2.14, base * 2.71, base * 3.6, base * 5.2],
            [0.26, 0.2, 0.16, 0.12, 0.09, 0.06], [1.0, 0.8, 0.7, 0.5, 0.4, 0.25], amp=0.13)
    thud(s, 0.001, 0.9, 0.04, hi=320, p=p)
    s.noise(0.01, 2500, 8000, 0.015, 0.07, 0.09)
    return finish(s, -11)


def rock_impact(seed):
    # thrown rock smashing on the ground: dry thump, crack, grit, a few pebbles bouncing away
    s = Step(0.7, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    s.noise(0.0, 1000, 9000, 0.0002, 0.0025, 0.7)
    thud(s, 0.0, 0.9, 0.02, hi=250, p=p)
    s.noise(0.0, 300, 3000, 0.0005, 0.01, 0.35)
    s.grains(0.001, 0.04, int(r.integers(35, 55)), 1500, 9000, 0.0005, 0.002, 0.05, 0.25, shape=1.4)
    for _ in range(int(r.integers(3, 6))):                           # pebbles
        tp = r.uniform(0.08, 0.4)
        s.noise(tp, 1500, 9000, 0.0002, 0.0015, r.uniform(0.08, 0.2) * np.exp(-tp / 0.25))
    return finish(s, -13)


def death_poof(seed):
    # smoke burst: soft low 'pfoomf' swelling out, air rushing outward and falling in pitch, airy hiss tail
    # v2: shorter tails (v1 stayed loud and broadband for the whole 1.3 s)
    s = Step(1.0, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    s.noise(0.0, 40, 280 * p, 0.012, 0.09, 0.8)
    s.noise(0.0, 200, 1800 * p, 0.02, 0.12, 0.45)
    whoosh(s, 0.0, 0.5, [(0, 1600 * p), (0.25, 900 * p), (1, 300 * p)], [(0, 0), (0.08, 1), (0.35, 0.4), (1, 0)], 0.8, 0.6)
    s.noise(0.02, 2000, 8000, 0.04, 0.15, 0.12)
    return finish(s, -15)


SOUNDS = {
    "SwingLight": (swing_light, 4), "SwingHeavy": (swing_heavy, 3), "SwingFist": (swing_fist, 3),
    "HitWood": (hit_wood, 4), "HitIron": (hit_iron, 4), "HitFist": (hit_fist, 3),
    "BlockWood": (block_wood, 3), "BlockIron": (block_iron, 3),
    "PerfectBlock": (perfect_block, 2), "GuardBreak": (guard_break, 2),
    "PlayerHurt": (player_hurt, 4), "ShieldBlock": (shield_block, 3),
    "RockImpact": (rock_impact, 3), "DeathPoof": (death_poof, 3),
}


def main():
    only = sys.argv[1:]
    for si, (name, (fn, count)) in enumerate(SOUNDS.items()):
        if only and name not in only:
            continue
        xs = []
        for v in range(count):
            x = fn(7000 + 100 * si + v)
            write(os.path.join(OUT, name, f"SFX_{name}_{v + 1:02d}.wav"), x)
            xs.append(x)
            print(f"COMBAT {name}_{v + 1:02d}  {len(x) / SR * 1000:5.0f} ms  peak {np.max(np.abs(x)):.2f}")
        gap = max(len(x) for x in xs) / SR + 0.25
        prev = np.zeros(int(gap * count * SR + SR))
        for k, x in enumerate(xs):
            place(prev, x, k * gap)
        write(os.path.join(OUT, f"_Preview_{name}.wav"), prev)
    print("COMBAT done", OUT)


if __name__ == "__main__":
    main()
