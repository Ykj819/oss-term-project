# Procedural ambience loops (priority 4 set), same layout as gen_combat_sounds.py:
#   Export/Sounds/Combat/<Name>/SFX_<Name>_01.wav -> /Game/Audio/Combat/<Name> (ECombatSound), all seamless loops:
# AmbForest  (20 s) outdoor bed: soft gusting wind, leaves, birds now and then   (UAmbienceComponent, 2D)
# AmbCave    (16 s) inside StoneTunnel / StoneShaft: dark air, low moan, echoing water drips
# SnowWind   (8 s)  Wolf phase-2 blizzard: howling whistles + snow hiss            (BossWeatherComponent)
# TitleMusic (32 s) placeholder title screen music: slow D minor pad, bass, sparse bells
# Run: "...\Blender 5.2\5.2\python\bin\python.exe" -I Export/Sounds/gen_ambience_sounds.py [Name ...]
import os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_footsteps import Step, write, SR                                 # noqa: E402
from gen_boss_sounds import fft_filter, saw, note_env                     # noqa: E402
from gen_world_sounds import seamless                                     # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Combat")


def slow_curve(s, period, lo, hi, smooth_hz):
    """random control curve: a new value every ~period s, low-passed"""
    r = s.rng
    total = s.n / SR
    k = int(total / period) + 2
    c = np.interp(s.t, np.linspace(0, total, k), r.uniform(lo, hi, k))
    return fft_filter(c, lambda f: 1 / (1 + (f / smooth_hz) ** 4))


def wander_band(s, lo, hi, period, width=0.45, n_bands=6):
    """noise whose centre frequency wanders between lo and hi (crossfaded fixed bands)"""
    fc = np.exp(slow_curve(s, period, np.log(lo), np.log(hi), 0.4))
    y = np.zeros(s.n)
    for c in np.geomspace(lo, hi, n_bands):
        w = np.exp(-0.5 * (np.log2(np.clip(fc, 20, 20000) / c) / width) ** 2)
        y += w * s.band(c / 2 ** (width / 2), c * 2 ** (width / 2))
    return y / n_bands


def tone_at(s, t0, freq_fn, dur, env, amp, harmonics=((1, 1.0),)):
    """pitched event: freq_fn(u) gives Hz over u in 0..1, env(u) the amplitude"""
    n = int(dur * SR); i0 = int(t0 * SR)
    if i0 + n > s.n:
        n = s.n - i0
    u = np.linspace(0, 1, n)
    ph = 2 * np.pi * np.cumsum(freq_fn(u)) / SR
    y = sum(a * np.sin(h * ph) for h, a in harmonics) * env(u)
    s.x[i0:i0 + n] += amp * y


# ---------------------------------------------------------------- forest
def bird_call(s, t0, kind, amp):
    r = s.rng
    if kind == 0:     # chirp series
        f0 = r.uniform(3200, 4800); up = r.uniform(0, 1) < 0.5
        for k in range(int(r.integers(3, 7))):
            tc = t0 + k * r.uniform(0.09, 0.15)
            a, b = (f0, f0 * 1.35) if up else (f0 * 1.35, f0)
            tone_at(s, tc, lambda u, a=a, b=b: a + (b - a) * u, r.uniform(0.04, 0.07),
                    lambda u: np.sin(np.pi * u) ** 2, amp * r.uniform(0.6, 1.0), ((1, 1.0), (2, 0.12)))
    elif kind == 1:   # whistle with vibrato, gliding
        f0 = r.uniform(2000, 2800); f1 = f0 * r.uniform(0.85, 1.25); vib = r.uniform(15, 25)
        d = r.uniform(0.25, 0.45)
        tone_at(s, t0, lambda u: (f0 + (f1 - f0) * u) * (1 + 0.02 * np.sin(2 * np.pi * vib * u * d)), d,
                lambda u: np.sin(np.pi * u) ** 1.5, amp, ((1, 1.0), (2, 0.1)))
        if r.uniform() < 0.6:     # answered by a second note
            tone_at(s, t0 + d + 0.08, lambda u: f1 * 1.12 + 0 * u, d * 0.6, lambda u: np.sin(np.pi * u) ** 1.5,
                    amp * 0.8, ((1, 1.0), (2, 0.1)))
    else:             # trill
        f0 = r.uniform(3800, 5200); rate = r.uniform(18, 28); d = r.uniform(0.5, 0.9)
        tone_at(s, t0, lambda u: f0 * (1 + 0.04 * np.sin(2 * np.pi * rate * u * d)), d,
                lambda u: np.sin(np.pi * u) * (0.5 + 0.5 * np.sin(2 * np.pi * rate * u * d)) ** 2, amp * 0.8,
                ((1, 1.0), (2, 0.08)))


def amb_forest(seed):
    L, X = 20.0, 2.0
    s = Step(L + X, seed); r = s.rng
    gust = slow_curve(s, 3.0, 0.3, 1.0, 0.25)
    s.x += 0.8 * wander_band(s, 180, 700, 4.0) * gust
    s.x += 0.25 * s.band(600, 2500) * gust ** 2
    leaves = np.zeros(s.n)
    for _ in range(int((L + X) * 40)):
        tg = r.uniform(0, L + X - 0.02)
        leaves += r.uniform(0.01, 0.05) * s.band(2500, 9000) * s.env(tg, 0.0005, r.uniform(0.002, 0.006))
    s.x += leaves * gust ** 2
    base = np.sqrt(np.mean(s.x ** 2))
    t = 0.8
    while t < L - 1.0:                                                 # birds: a call every 1.5-4 s, near or far
        bird_call(s, t, int(r.integers(0, 3)), base * r.uniform(1.0, 3.0))   # v3: half of v2 (user)
        t += r.uniform(1.5, 4.0)
    return seamless(s.x, L, X, -24)


# ---------------------------------------------------------------- cave
def drip(s, t0, amp):
    r = s.rng
    f0 = r.uniform(700, 1300)
    for k, (dl, a) in enumerate(((0.0, 1.0), (0.13, 0.35), (0.27, 0.2), (0.43, 0.12), (0.62, 0.07))):
        tone_at(s, t0 + dl, lambda u: f0 * (1 + 0.9 * u), 0.05, lambda u: np.exp(-u * 5) * np.clip(u * 40, 0, 1),
                amp * a, ((1, 1.0), (2, 0.2)))


def amb_cave(seed):
    L, X = 16.0, 2.0
    s = Step(L + X, seed); r = s.rng
    s.x += 1.0 * s.band(30, 180) * slow_curve(s, 4.0, 0.6, 1.0, 0.2)        # dark air
    s.x += 0.35 * wander_band(s, 200, 600, 5.0, width=0.3) * slow_curve(s, 3.0, 0.2, 1.0, 0.2)  # distant moan
    base = np.sqrt(np.mean(s.x ** 2))
    t = 0.5
    while t < L - 1.0:
        drip(s, t, base * r.uniform(0.8, 2.5))
        t += r.uniform(0.7, 2.5)
    return seamless(s.x, L, X, -24)


# ---------------------------------------------------------------- blizzard
def snow_wind(seed):
    L, X = 8.0, 1.5
    s = Step(L + X, seed); r = s.rng
    gust = slow_curve(s, 1.2, 0.2, 1.0, 0.6)
    s.x += 0.8 * wander_band(s, 350, 950, 1.5, width=0.15, n_bands=8) * gust            # howl (narrow = whistling)
    s.x += 0.5 * wander_band(s, 500, 1400, 2.0, width=0.12, n_bands=8) * slow_curve(s, 1.5, 0.1, 1.0, 0.6)
    s.x += 0.45 * s.band(1500, 8000) * (0.4 + 0.6 * gust)                               # snow hiss
    s.x += 0.4 * s.band(30, 150) * gust                                                  # rumble
    # v2: real howl = two breathy whistles with wandering pitch (narrow noise bands alone read as plain wind)
    for lo, hi, a in ((380, 850, 0.5), (600, 1300, 0.3)):
        fc = np.exp(slow_curve(s, 1.3, np.log(lo), np.log(hi), 0.5))
        breath = 0.55 + 0.45 * fft_filter(r.standard_normal(s.n), lambda f: 1 / (1 + (f / 25) ** 2))
        breath /= np.max(np.abs(breath)) + 1e-9
        s.x += a * np.sin(2 * np.pi * np.cumsum(fc) / SR) * breath * gust ** 1.5 * np.sqrt(np.mean(s.x ** 2)) * 3
    return seamless(s.x, L, X, -18)


# ---------------------------------------------------------------- title music (placeholder)
def bell(freq, dur, amp):
    t = np.arange(int(dur * SR)) / SR
    y = sum(a * np.sin(2 * np.pi * freq * h * t) * np.exp(-t / d)
            for h, a, d in ((1, 1.0, 2.2), (2.0, 0.4, 1.2), (3.01, 0.25, 0.7), (4.2, 0.15, 0.4)))
    return amp * y * np.clip(t / 0.003, 0, 1)


def title_music(seed):
    # 60 BPM, 8 bars of 4 s in D minor: Dm Bb Gm A | Dm Bb Gm A. Soft pad, long bass notes, a sparse bell melody.
    r = np.random.default_rng(seed)
    bar = 4.0; L = 8 * bar
    n = int((L + bar) * SR)
    pad = np.zeros(n); bass = np.zeros(n); mel = np.zeros(n)
    chords = {"Dm": ([146.83, 174.61, 220.0], 73.42), "Bb": ([116.54, 146.83, 174.61], 58.27),
              "Gm": ([98.0, 116.54, 146.83], 49.0), "A": ([110.0, 138.59, 164.81], 55.0)}
    seq = ["Dm", "Bb", "Gm", "A"] * 2 + ["Dm"]
    for b, c in enumerate(seq):
        notes, root = chords[c]
        y = sum(saw(f, bar + 1.0, bright=0.5) + saw(f * 1.003, bar + 1.0, bright=0.5) for f in notes)
        y *= note_env(len(y), 1.2, 2.0, 0.85, 1.0)
        i = int(b * bar * SR); pad[i:i + len(y)] += y[:n - i]
        t = np.arange(int((bar + 0.8) * SR)) / SR
        yb = (np.sin(2 * np.pi * root * t) + 0.3 * np.sin(4 * np.pi * root * t)) * note_env(len(t), 0.3, 3.0, 0.7, 0.8)
        bass[i:i + len(yb)] += yb[:n - i]
    pad = fft_filter(pad, lambda f: 1 / np.sqrt(1 + (f / 900) ** 4))
    N = {"F4": 349.23, "G4": 392.0, "A4": 440.0, "Bb4": 466.16, "C5": 523.25, "C#5": 554.37, "D5": 587.33,
         "E5": 659.26, "F5": 698.46, "E4": 329.63}
    melody = [(0, "A4"), (2, "F4"), (4, "D5"), (6, "C5"), (8, "Bb4"), (10.5, "A4"), (12, "E4"), (14, "C#5"),
              (16, "F5"), (17, "E5"), (18, "D5"), (20, "D5"), (22, "F4"), (24, "G4"), (26, "Bb4"), (28, "A4")]
    for beat, nm in melody:
        y = bell(N[nm], 3.5, r.uniform(0.8, 1.0))
        i = int(beat * SR); mel[i:i + len(y)] += y[:n - i]
    levels = {"pad": (pad, 0.5), "bass": (bass, 0.45), "mel": (mel, 0.5)}
    out = sum(a * v / (np.sqrt(np.mean(v ** 2)) + 1e-12) for v, a in levels.values())
    nl = int(L * SR)
    loop = out[:nl].copy()
    loop[:n - nl] += out[nl:]
    loop *= 10 ** (-18 / 20) / (np.sqrt(np.mean(loop ** 2)) + 1e-12)
    pk = np.max(np.abs(loop))
    return loop * (0.95 / pk) if pk > 0.95 else loop


# TitleMusic is now the user's track (Export/Sounds/Music/Start theme.m4a -> Combat/TitleMusic/SFX_TitleMusic_01.wav):
# the placeholder title_music() is no longer written (old wav: Export/Sounds/Music/TitleMusic_placeholder_backup.wav)
SOUNDS = {"AmbForest": amb_forest, "AmbCave": amb_cave, "SnowWind": snow_wind}


def main():
    only = sys.argv[1:]
    for si, (name, fn) in enumerate(SOUNDS.items()):
        if only and name not in only:
            continue
        x = fn(15000 + 100 * si)
        write(os.path.join(OUT, name, f"SFX_{name}_01.wav"), x)
        print(f"AMB {name}  {len(x) / SR:5.1f} s  peak {np.max(np.abs(x)):.2f}")
    print("AMB done", OUT)


if __name__ == "__main__":
    main()
