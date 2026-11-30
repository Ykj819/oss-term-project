# Procedural soulslike-system sounds (priority 3 set), same layout as gen_combat_sounds.py:
#   Export/Sounds/Combat/<Name>/SFX_<Name>_0N.wav -> /Game/Audio/Combat/<Name> (ECombatSound)
# BonfireLoop (loop, 3D on every bonfire)  BonfireRest (sitting down: the fire flares)
# PotionSlosh (bottle raised)  PotionDrink (two gulps + warm heal shimmer, played at the heal moment)
# SoulGain (enemy souls)  SoulRetrieve (dropped souls picked up)  LevelUp
# MenuOpen  MenuClose  MenuConfirm  YouDied  FenceFall (2 s swing, thud at ~1.9 s)  TravelWhoosh (bonfire travel)
# Run: "...\Blender 5.2\5.2\python\bin\python.exe" -I Export/Sounds/gen_world_sounds.py [Name ...]
import os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_footsteps import Step, write, place, SR                     # noqa: E402
from gen_combat_sounds import whoosh, thud, finish                    # noqa: E402
from gen_boss_sounds import fft_filter, tones, creaks, debris         # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Combat")


def clicks(s, rate, dur, kern_ms, lo, hi, amin, amax, t0=0.0, cluster=0.0):
    """random impulse train (optionally clustered) convolved with a short decaying noise burst: crackles, drops"""
    r = s.rng
    n = s.n
    i0, i1 = int(t0 * SR), min(int((t0 + dur) * SR), n)
    count = int(rate * dur)
    idx = r.integers(i0, i1, count)
    if cluster > 0:        # each crackle brings a few quick neighbours
        extra = np.concatenate([idx + r.integers(1, int(cluster * SR), len(idx)) for _ in range(2)])
        idx = np.concatenate([idx, extra[r.uniform(0, 1, len(extra)) < 0.5]])
        idx = idx[idx < n]
    imp = np.zeros(n)
    imp[idx] = r.uniform(amin, amax, len(idx)) * np.sign(r.standard_normal(len(idx)))
    m = int(kern_ms / 1000 * SR); tk = np.arange(m) / SR
    k = r.standard_normal(m) * np.exp(-tk / (kern_ms / 4000))
    k = fft_filter(k, lambda f: 1 / np.sqrt(1 + (lo / f) ** 4) / np.sqrt(1 + (f / hi) ** 4))
    size = 1 << int(np.ceil(np.log2(n + m)))
    s.x += np.fft.irfft(np.fft.rfft(imp, size) * np.fft.rfft(k / (np.std(k) + 1e-9), size), size)[:n]


def seamless(x, L, X, target_db):
    nl, nx = int(L * SR), int(X * SR)
    fade = np.sin(np.linspace(0, np.pi / 2, nx)) ** 2
    out = x[:nl].copy()
    out[:nx] = x[:nx] * fade + x[nl:nl + nx] * (1 - fade)
    out *= 10 ** (target_db / 20) / (np.sqrt(np.mean(out ** 2)) + 1e-12)
    pk = np.max(np.abs(out))
    return out * (0.95 / pk) if pk > 0.95 else out


# ---------------------------------------------------------------- bonfire
def bonfire_loop(seed):
    # 10 s seamless: breathing low flame roar, soft hiss, wood crackles in little clusters, a few bigger pops
    L, X = 10.0, 1.5
    s = Step(L + X, seed); r = s.rng
    k = int((L + X) * 1.5) + 2
    breath = fft_filter(np.interp(s.t, np.linspace(0, L + X, k), r.uniform(0.5, 1.0, k)), lambda f: 1 / (1 + (f / 1.2) ** 4))
    s.x += 0.7 * s.band(60, 500) * breath                            # flame roar
    s.x += 0.12 * s.band(1000, 5000) * (0.6 + 0.4 * breath)         # hiss
    clicks(s, 7, L + X, 1.5, 1500, 10000, 0.3, 1.0, cluster=0.03)    # crackles
    for _ in range(int((L + X) * 0.7)):                              # bigger pops
        tp = r.uniform(0, L + X - 0.1)
        s.noise(tp, 400, 6000, 0.0002, 0.006, r.uniform(1.5, 3.0))
        s.noise(tp, 60, 300, 0.001, 0.02, r.uniform(0.5, 1.0))
    return seamless(s.x, L, X, -20)


def bonfire_rest(seed):
    # sitting at the fire: it flares up (low 'whoomph' + rising flame rush), a burst of crackles, a faint warm chord
    s = Step(2.6, seed); r = s.rng
    s.noise(0.0, 50, 600, 0.08, 0.4, 1.0)
    whoosh(s, 0.0, 1.0, [(0, 300), (0.35, 1500), (1, 500)], [(0, 0), (0.3, 1), (1, 0)], 0.8, 0.7)
    clicks(s, 40, 1.2, 1.5, 1500, 10000, 0.2, 0.8, t0=0.05, cluster=0.02)
    tones(s, 0.1, 2.3, [146.8, 220.0, 293.7, 370.0], [(0, 0), (0.2, 1), (1, 0)], 0.25, trem=(0.15, 3.0))
    return finish(s, -14)


# ---------------------------------------------------------------- potion
def potion_slosh(seed):
    # bottle raised: liquid sloshing (bubbly low band, wobbling) + a light glass clink
    s = Step(0.8, seed); r = s.rng
    wob = 0.5 + 0.5 * np.sin(2 * np.pi * r.uniform(12, 18) * s.t + r.uniform(0, 6)) ** 2
    s.x += 0.8 * s.band(250, 1400) * wob * s.env(0.02, 0.06, 0.18)
    clicks(s, 60, 0.35, 3.0, 600, 2500, 0.2, 0.6, t0=0.03)           # bubbles
    base = r.uniform(2600, 3000)
    s.modes(0.01, [base, base * 1.83, base * 2.7], [0.12, 0.08, 0.05], [1.0, 0.5, 0.3], amp=0.15)
    return finish(s, -20)


def potion_drink(seed):
    # two gulps (soft throat thump + falling 'glk'), then a warm healing shimmer swelling up
    s = Step(1.6, seed); r = s.rng
    for tg in (0.0, 0.3 + r.uniform(-0.03, 0.03)):
        s.noise(tg, 80, 500, 0.004, 0.05, 0.9)
        s.noise(tg + 0.01, 300, 1500, 0.003, 0.03, 0.4)
        u = np.clip(s.t - tg, 0, None)
        f = 380 * np.exp(-u / 0.05) + 180
        s.x += 0.25 * np.sin(2 * np.pi * np.cumsum(f) / SR) * s.env(tg, 0.002, 0.025)
    tones(s, 0.45, 1.1, [523.3, 659.3, 784.0, 1046.5], [(0, 0), (0.3, 1), (1, 0)], 0.45, trem=(0.25, 6.0))
    whoosh(s, 0.45, 0.8, [(0, 1500), (1, 5000)], [(0, 0), (0.4, 1), (1, 0)], 0.6, 0.2)
    return finish(s, -16)


# ---------------------------------------------------------------- souls
def soul_gain(seed):
    # souls flowing in: airy inward swell and a faint high chime
    s = Step(1.0, seed); r = s.rng
    whoosh(s, 0.0, 0.7, [(0, 5000), (1, 1800)], [(0, 0), (0.7, 1), (1, 0)], 0.6, 1.0)
    tones(s, 0.35, 0.6, [1318.5, 1760.0, 2637.0], [(0, 0), (0.15, 1), (1, 0)], 0.5, trem=(0.3, 9.0))
    return finish(s, -20)


def soul_retrieve(seed):
    # dropped souls back: bigger swell, a low warm hum and a bright chord ringing out
    s = Step(2.2, seed); r = s.rng
    whoosh(s, 0.0, 0.9, [(0, 4000), (1, 900)], [(0, 0), (0.75, 1), (1, 0)], 0.7, 1.0)
    tones(s, 0.0, 1.2, [73.4, 146.8], [(0, 0), (0.7, 1), (1, 0)], 0.5)
    tones(s, 0.65, 1.5, [587.3, 740.0, 880.0, 1174.7, 1480.0], [(0, 0), (0.08, 1), (1, 0)], 0.6, trem=(0.2, 5.0))
    return finish(s, -15)


def level_up(seed):
    # deep resonant swell + bright sparkles: power gained
    s = Step(2.4, seed); r = s.rng
    whoosh(s, 0.0, 0.35, [(0, 400), (1, 2000)], [(0, 0), (0.9, 1), (1, 0)], 0.7, 0.4)
    t0 = 0.3
    thud(s, t0, 0.6, 0.15, hi=150)
    tones(s, t0, 2.0, [146.8, 220.0, 293.7, 440.0, 587.3], [(0, 0), (0.03, 1), (1, 0)], 0.8, trem=(0.1, 4.0))
    s.grains(t0, 0.5, 60, 4000, 12000, 0.002, 0.01, 0.02, 0.08, shape=1.5)
    return finish(s, -14)


# ---------------------------------------------------------------- menus
def menu_open(seed):
    s = Step(0.6, seed)
    whoosh(s, 0.0, 0.3, [(0, 600), (1, 2500)], [(0, 0), (0.7, 1), (1, 0)], 0.7, 0.8)
    tones(s, 0.18, 0.35, [440.0, 659.3], [(0, 0), (0.05, 1), (1, 0)], 0.6)
    return finish(s, -20)


def menu_close(seed):
    s = Step(0.5, seed)
    whoosh(s, 0.0, 0.28, [(0, 2500), (1, 600)], [(0, 0), (0.3, 1), (1, 0)], 0.7, 0.8)
    tones(s, 0.0, 0.3, [329.6, 220.0], [(0, 0), (0.05, 1), (1, 0)], 0.4)
    return finish(s, -21)


def menu_confirm(seed):
    s = Step(0.4, seed); r = s.rng
    s.noise(0.0, 1500, 8000, 0.0003, 0.003, 0.5)
    s.modes(0.0, [660.0, 990.0, 1320.0], [0.15, 0.1, 0.06], [1.0, 0.5, 0.3], amp=0.5)
    return finish(s, -18)


# ---------------------------------------------------------------- death / world
def you_died(seed):
    # 'YOU DIED': dark reversed swell into a deep boom and a slow inharmonic bell toll over a low minor cluster
    s = Step(4.5, seed); r = s.rng
    whoosh(s, 0.0, 0.5, [(0, 200), (1, 900)], [(0, 0), (0.95, 1), (1, 0)], 0.8, 0.5)
    t0 = 0.5
    thud(s, t0, 1.3, 0.3, hi=110)
    s.noise(t0, 20, 55, 0.01, 0.8, 0.7)
    base = 98.0
    s.modes(t0, [base, base * 2.0, base * 2.4, base * 3.0, base * 4.2, base * 5.4], [2.2, 1.6, 1.4, 1.0, 0.7, 0.5],
            [1.0, 0.6, 0.5, 0.4, 0.25, 0.15], amp=0.35)
    tones(s, t0, 3.9, [73.4, 87.3, 103.8], [(0, 0), (0.05, 1), (1, 0)], 0.35)
    return finish(s, -12)


def fence_fall(seed):
    # the fence swings down over 2 s: creaking that speeds up, air rush, heavy thud + rattle + dust at ~1.9 s
    s = Step(3.0, seed); r = s.rng
    creaks(s, 0.0, 1.85, [(0, 8), (0.7, 30), (1, 60)], [(0, 0.2), (0.6, 0.8), (1, 1)],
           modes=((150, 0.05), (330, 0.035), (720, 0.02), (1500, 0.01)), amp=0.6)
    whoosh(s, 1.1, 0.8, [(0, 200), (1, 700)], [(0, 0), (0.9, 1), (1, 0)], 0.8, 0.5)
    tl = 1.88
    s.noise(tl, 600, 6000, 0.0003, 0.006, 0.8)
    thud(s, tl, 1.5, 0.12, hi=160)
    s.noise(tl, 22, 60, 0.008, 0.3, 0.6)
    base = r.uniform(180, 220)
    s.modes(tl, [base, base * 2.3, base * 3.9], [0.15, 0.08, 0.05], [1.0, 0.5, 0.3], amp=0.3)
    s.modes(tl + 0.12, [base * 1.1, base * 2.5], [0.08, 0.05], [1.0, 0.5], amp=0.12)    # bounce
    debris(s, tl, 0.15, 70, 0.8)
    s.noise(tl + 0.05, 800, 5000, 0.05, 0.3, 0.06)                   # dust
    return finish(s, -10)


def travel_whoosh(seed):
    # bonfire travel (fade out, teleport, fade in): long swell up and back down with a low warm drone
    s = Step(2.0, seed)
    whoosh(s, 0.0, 1.6, [(0, 300), (0.45, 2500), (1, 400)], [(0, 0), (0.4, 1), (1, 0)], 0.9, 1.0)
    tones(s, 0.0, 1.8, [110.0, 165.0, 220.0], [(0, 0), (0.4, 1), (1, 0)], 0.4)
    return finish(s, -17)


def enemy_step(seed):
    # plush enemy footstep: only a soft padded thump + a little fabric, NO grit / clicks / rattle (user: no clatter)
    s = Step(0.35, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    thud(s, 0.0, 1.0, 0.04, hi=220, p=p)
    s.noise(0.0, 200, 1200 * p, 0.003, 0.03, 0.25)
    return finish(s, -16)


SOUNDS = {
    "EnemyStep": (enemy_step, 4),
    "BonfireLoop": (bonfire_loop, 1), "BonfireRest": (bonfire_rest, 1),
    "PotionSlosh": (potion_slosh, 2), "PotionDrink": (potion_drink, 2),
    "SoulGain": (soul_gain, 2), "SoulRetrieve": (soul_retrieve, 1), "LevelUp": (level_up, 1),
    "MenuOpen": (menu_open, 1), "MenuClose": (menu_close, 1), "MenuConfirm": (menu_confirm, 1),
    "YouDied": (you_died, 1), "FenceFall": (fence_fall, 1), "TravelWhoosh": (travel_whoosh, 1),
}


def main():
    only = sys.argv[1:]
    for si, (name, (fn, count)) in enumerate(SOUNDS.items()):
        if only and name not in only:
            continue
        xs = []
        for v in range(count):
            x = fn(12000 + 100 * si + v)
            write(os.path.join(OUT, name, f"SFX_{name}_{v + 1:02d}.wav"), x)
            xs.append(x)
            print(f"WORLD {name}_{v + 1:02d}  {len(x) / SR * 1000:6.0f} ms  peak {np.max(np.abs(x)):.2f}")
        gap = max(len(x) for x in xs) / SR + 0.25
        prev = np.zeros(int(gap * count * SR + SR))
        for k, x in enumerate(xs):
            place(prev, x, k * gap)
        write(os.path.join(OUT, f"_Preview_{name}.wav"), prev)
    print("WORLD done", OUT)


if __name__ == "__main__":
    main()
