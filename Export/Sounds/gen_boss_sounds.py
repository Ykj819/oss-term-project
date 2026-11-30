# Procedural boss sounds (priority 2 set), 48 kHz 16-bit mono WAV, same layout as gen_combat_sounds.py:
#   Export/Sounds/Combat/<Name>/SFX_<Name>_0N.wav  (+ _Preview_<Name>.wav)  -> /Game/Audio/Combat/<Name> (ECombatSound)
# Fishman: BossSlam BossSlamBig BossStomp HeavyStep FishRoar RainLoop (loop, phase-2 rain)
# Wolf:    PawStep WolfBite WolfClaw WolfCharge WolfGrowl
# Tree:    BranchSwing TreeGroan RootRumble RootBurst StormWind (loop)
# Last:    SummonCast WeaponAppear BladeSweep SwordWhistle BladeImpact SpearThrust AxeChop ArrowWhiz ArrowImpact
# Common:  FogPass BossVictory BossMusic (loop, placeholder music)
# Loops (StormWind, BossMusic) are made seamless; Tools/import_combat_sounds.py marks them looping.
# Run: "...\Blender 5.2\5.2\python\bin\python.exe" -I Export/Sounds/gen_boss_sounds.py [Name ...]
import os, sys
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_footsteps import Step, write, place, SR                     # noqa: E402
from gen_combat_sounds import whoosh, clinks, thud, finish, curve    # noqa: E402

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Combat")


# ---------------------------------------------------------------- extra building blocks
def fft_filter(x, gain_fn):
    # f[0] must stay ~0: with 1 Hz there, low-pass filters on control curves (gusts) killed their mean value
    f = np.fft.rfftfreq(len(x), 1 / SR); f[0] = 1e-3
    return np.fft.irfft(np.fft.rfft(x) * gain_fn(f), n=len(x))


def formant_gain(formants):
    """sum of log-frequency gaussians: [(centre Hz, width oct, gain)]"""
    return lambda f: sum(g * np.exp(-0.5 * (np.log2(f / c) / w) ** 2) for c, w, g in formants) + 0.02


def voice(s, t0, dur, f0_pts, amp_pts, formants, breath=0.4, sub=0.0, jitter=0.04, pulse_w=0.25):
    """creature voice: glottal pulse train (f0 contour + jitter, optional period doubling = growly roughness) plus
    breath noise, shaped by formants, enveloped by amp_pts"""
    r = s.rng
    n = int(dur * SR); i0 = int(t0 * SR)
    u = np.linspace(0, 1, n)
    walk = np.cumsum(r.standard_normal(n)) / np.sqrt(SR * 0.02)
    walk = fft_filter(walk - walk.mean(), lambda f: 1 / (1 + (f / 8.0) ** 2))
    f0 = curve(f0_pts, u, log=True) * (1 + jitter * walk / (np.std(walk) + 1e-9))
    ph = np.cumsum(f0) / SR
    frac = ph % 1.0
    k = np.floor(ph).astype(int)
    pulse = np.where(frac < pulse_w, 0.5 - 0.5 * np.cos(2 * np.pi * frac / pulse_w), 0.0)
    pulse *= np.where(k % 2 == 0, 1.0, 1.0 - sub)
    pulse -= pulse.mean()
    src = pulse / (np.std(pulse) + 1e-9) + breath * r.standard_normal(n)
    y = fft_filter(src, formant_gain(formants))
    y *= curve(amp_pts, u)
    y /= np.sqrt(np.mean(y ** 2)) + 1e-9
    end = min(i0 + n, s.n)
    s.x[i0:end] += y[:end - i0]


def creaks(s, t0, dur, rate_pts, amp_pts, modes=((230, 0.03), (520, 0.02), (1150, 0.012), (2300, 0.006)), amp=1.0):
    """wood stick-slip creak: an irregular click train (rate in Hz follows rate_pts) through a wooden body resonance"""
    r = s.rng
    n = int(dur * SR); i0 = int(t0 * SR)
    u = np.linspace(0, 1, n)
    rate = curve(rate_pts, u, log=True) * (1 + 0.25 * r.standard_normal(n).cumsum() / np.sqrt(n))
    ph = np.cumsum(rate) / SR
    clicks = np.zeros(n)
    idx = np.nonzero(np.diff(np.floor(ph)) > 0)[0]
    clicks[idx] = r.uniform(0.5, 1.0, len(idx))
    kn = int(0.06 * SR); tk = np.arange(kn) / SR
    kernel = sum(np.sin(2 * np.pi * f * tk) * np.exp(-tk / d) for f, d in modes)
    y = np.convolve(clicks, kernel)[:n] * curve(amp_pts, u)
    y /= np.max(np.abs(y)) + 1e-9
    end = min(i0 + n, s.n)
    s.x[i0:end] += amp * y[:end - i0]


def tones(s, t0, dur, freqs, amp_pts, amp=1.0, trem=(0.0, 5.0), detune=0.003):
    """sustained sine partials (chimes / chords), slightly detuned pairs for shimmer"""
    r = s.rng
    n = int(dur * SR); i0 = int(t0 * SR)
    t = np.arange(n) / SR
    u = np.linspace(0, 1, n)
    y = np.zeros(n)
    for f in freqs:
        for d in (-detune, detune):
            y += np.sin(2 * np.pi * f * (1 + d) * t + r.uniform(0, 6.3))
    y *= curve(amp_pts, u) * (1 + trem[0] * np.sin(2 * np.pi * trem[1] * t))
    y /= len(freqs) * 2
    end = min(i0 + n, s.n)
    s.x[i0:end] += amp * y[:end - i0]


def debris(s, t0, spread, count, amp, lo=700, hi=7000):
    s.grains(t0, spread, count, lo, hi, 0.0008, 0.005, 0.05 * amp, 0.25 * amp, shape=1.4)


# ---------------------------------------------------------------- Fishman
def boss_slam(seed):
    # two giant fists / a branch into the ground: crack, deep boom, sub, debris and a dirt shower
    s = Step(1.5, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    s.noise(0.0, 600, 6000, 0.0003, 0.006, 0.8)
    # v2: shorter sub + dirt shower (v1 stayed bright and broadband for the whole 1.4 s)
    thud(s, 0.0, 1.4, 0.1, hi=160, p=p)
    s.noise(0.0, 25, 70, 0.005, 0.22, 0.6)                           # sub boom
    s.noise(0.0, 150, 1200, 0.001, 0.05, 0.6)
    debris(s, 0.002, 0.1, int(r.integers(70, 100)), 1.0)
    s.noise(0.03, 1000, 6000, 0.02, 0.12, 0.06)                      # dirt shower
    for _ in range(int(r.integers(4, 8))):                           # clods landing
        tp = r.uniform(0.25, 0.8)
        s.noise(tp, 200, 2500, 0.001, 0.02, r.uniform(0.05, 0.15))
    return finish(s, -9)


def boss_slam_big(seed):
    # jump slam landing: a bigger boom with a shockwave blast of air and a long ground rumble
    s = Step(2.2, seed); r = s.rng; p = r.uniform(0.95, 1.05)
    s.noise(0.0, 500, 7000, 0.0003, 0.008, 0.9)
    thud(s, 0.0, 1.6, 0.16, hi=150, p=p)
    s.noise(0.0, 22, 60, 0.008, 0.35, 0.8)
    s.noise(0.0, 30, 200, 0.02, 0.35, 0.4)                           # rumble
    s.noise(0.0, 150, 1200, 0.001, 0.08, 0.6)
    whoosh(s, 0.01, 0.5, [(0, 2500), (1, 250)], [(0, 1), (0.3, 0.5), (1, 0)], 0.8, 0.3)   # shockwave
    debris(s, 0.002, 0.15, int(r.integers(120, 160)), 1.0)
    s.noise(0.05, 1000, 6000, 0.03, 0.18, 0.06)
    for _ in range(int(r.integers(8, 12))):
        tp = r.uniform(0.3, 1.2)
        s.noise(tp, 200, 2500, 0.001, 0.02, r.uniform(0.05, 0.12))
    return finish(s, -8)


def boss_stomp(seed):
    s = Step(1.0, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    s.noise(0.0, 700, 6000, 0.0003, 0.004, 0.6)
    thud(s, 0.0, 1.3, 0.08, hi=180, p=p)
    s.noise(0.0, 25, 70, 0.005, 0.2, 0.5)
    s.noise(0.0, 200, 1500, 0.001, 0.03, 0.4)
    debris(s, 0.002, 0.08, int(r.integers(40, 60)), 0.8)
    return finish(s, -10)


def heavy_step(seed):
    # big wet fish-man foot: dry low thump + a damp slap, a little grit
    s = Step(0.5, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    thud(s, 0.0, 1.0, 0.05, hi=170, p=p)
    s.noise(0.0, 25, 60, 0.004, 0.08, 0.3)
    s.noise(0.002, 400, 2500 * p, 0.001, 0.015, 0.35)                # slap
    s.grains(0.004, 0.03, int(r.integers(8, 14)), 1500, 6000, 0.001, 0.004, 0.03, 0.1)   # squelch drips
    debris(s, 0.0, 0.04, int(r.integers(10, 20)), 0.4)
    return finish(s, -15)


def fish_roar(seed):
    # deep wet roar: low f0 with period doubling (gurgly), open 'aah' formants, lots of breath, swells and drops
    s = Step(2.6, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    voice(s, 0.0, 2.2, [(0, 70 * p), (0.25, 105 * p), (0.7, 95 * p), (1, 60 * p)],
          [(0, 0), (0.08, 0.8), (0.3, 1), (0.75, 0.8), (1, 0)],
          [(420, 0.5, 1.0), (950, 0.4, 0.8), (2300, 0.5, 0.35), (3400, 0.4, 0.15)], breath=0.9, sub=0.55, jitter=0.06)
    s.x[:int(2.2 * SR)] *= 1 + 0.25 * np.sin(2 * np.pi * r.uniform(11, 16) * s.t[:int(2.2 * SR)])   # gurgle
    s.noise(0.0, 40, 200, 0.2, 0.8, 0.25)                            # chest
    return finish(s, -10)


# ---------------------------------------------------------------- Wolf
def paw_step(seed):
    # giant wolf paw: padded thump, claws clicking, fur brushing
    s = Step(0.4, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    thud(s, 0.0, 1.0, 0.035, hi=220, p=p)
    s.noise(0.0, 300, 1500, 0.002, 0.02, 0.3)
    for _ in range(int(r.integers(2, 4))):
        s.noise(r.uniform(0.005, 0.03), 2000, 9000, 0.0002, 0.0012, r.uniform(0.15, 0.3))
    s.noise(0.0, 1000, 5000, 0.01, 0.04, 0.08)
    debris(s, 0.0, 0.03, int(r.integers(8, 14)), 0.35)
    return finish(s, -15)


def wolf_bite(seed):
    # lunge whoosh, then the jaws snap shut: two hard teeth clacks + bony knock + low thump
    s = Step(0.6, seed); r = s.rng; p = r.uniform(0.92, 1.08); tc = 0.07 + r.uniform(-0.01, 0.01)
    whoosh(s, 0.0, 0.14, [(0, 300 * p), (1, 1200 * p)], [(0, 0), (0.6, 1), (1, 0.3)], 0.7, 0.6)
    for dt, a in ((0.0, 1.0), (r.uniform(0.006, 0.012), 0.6)):
        s.noise(tc + dt, 1500, 11000, 0.0001, 0.0018, 0.9 * a)
        base = r.uniform(850, 1050)
        s.modes(tc + dt, [base, base * 2.4, base * 4.1], [0.018, 0.01, 0.006], [1.0, 0.5, 0.25], amp=0.3 * a)
    thud(s, tc, 0.7, 0.03, hi=250, p=p)
    s.noise(tc, 200, 1500, 0.002, 0.04, 0.2)                         # lips / saliva
    return finish(s, -11)


def wolf_claw(seed):
    # big paw swipe: low heavy whoosh, then claws raking (fast gated bright noise in 3 slightly offset strokes)
    s = Step(0.7, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    whoosh(s, 0.0, 0.32, [(0, 250 * p), (0.45, 1300 * p), (1, 350 * p)], [(0, 0), (0.4, 1), (1, 0)], 0.7, 1.0)
    for k in range(3):
        t0 = 0.1 + 0.012 * k + r.uniform(-0.004, 0.004)
        rate = r.uniform(160, 240)
        gate = 0.5 + 0.5 * np.sign(np.sin(2 * np.pi * rate * (s.t - t0)))
        s.x += 0.35 * gate * s.band(2500, 9000) * s.env(t0, 0.005, 0.06)
    return finish(s, -12)


def wolf_charge(seed):
    # rushing body: long heavy air rush with a fur flutter, low ground rumble
    s = Step(1.2, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    whoosh(s, 0.0, 0.9, [(0, 200 * p), (0.5, 800 * p), (1, 250 * p)], [(0, 0), (0.35, 1), (1, 0)], 0.8, 1.0,
           flutter=(0.4, r.uniform(18, 26)))
    s.noise(0.0, 30, 150, 0.2, 0.3, 0.5)
    return finish(s, -13)


def wolf_growl(seed):
    # low rattling growl: very low pulse rate (rattle), closed-mouth formants, rising into a snarl
    s = Step(2.0, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    voice(s, 0.0, 1.7, [(0, 38 * p), (0.6, 46 * p), (0.85, 70 * p), (1, 55 * p)],
          [(0, 0), (0.15, 0.7), (0.6, 0.8), (0.85, 1), (1, 0)],
          [(280, 0.45, 1.0), (750, 0.4, 0.7), (1900, 0.5, 0.4), (3200, 0.4, 0.2)], breath=0.5, sub=0.35, jitter=0.08,
          pulse_w=0.12)
    return finish(s, -12)


# ---------------------------------------------------------------- Tree
def branch_swing(seed):
    # a huge branch swinging: deep wooden whoosh, a creak at the start, leaves rattling along
    s = Step(1.0, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    whoosh(s, 0.0, 0.55, [(0, 150 * p), (0.45, 700 * p), (1, 200 * p)], [(0, 0), (0.45, 1), (1, 0)], 0.75, 1.0,
           flutter=(0.3, r.uniform(20, 30)))
    creaks(s, 0.0, 0.3, [(0, 25), (1, 60)], [(0, 0), (0.2, 1), (1, 0)], amp=0.25)
    s.grains(0.05, 0.25, int(r.integers(60, 90)), 2000, 9000, 0.001, 0.005, 0.03, 0.12, shape=2.0, fade=False)
    return finish(s, -12)


def tree_groan(seed):
    # the tree roars: long low wooden groan (slow creak + resonant body), rumble, leaves shaking
    s = Step(2.6, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    creaks(s, 0.0, 2.2, [(0, 18), (0.4, 45), (0.8, 30), (1, 15)], [(0, 0), (0.15, 0.8), (0.5, 1), (1, 0)],
           modes=((110 * p, 0.05), (240 * p, 0.04), (520 * p, 0.025), (1100, 0.012)), amp=0.9)
    voice(s, 0.1, 2.0, [(0, 55 * p), (0.4, 72 * p), (1, 48 * p)], [(0, 0), (0.3, 1), (0.8, 0.7), (1, 0)],
          [(250, 0.5, 1.0), (600, 0.4, 0.6), (1500, 0.5, 0.2)], breath=1.4, sub=0.3, jitter=0.1)
    s.noise(0.0, 30, 120, 0.3, 0.8, 0.3)
    s.grains(0.2, 0.6, int(r.integers(150, 200)), 2000, 9000, 0.001, 0.005, 0.02, 0.08, shape=2.0, fade=False)
    return finish(s, -11)


def root_rumble(seed):
    # warning under the player (~1.1 s): ground rumble swelling, soil crackling faster and faster
    s = Step(1.3, seed); r = s.rng
    rum = s.band(28, 140) * np.clip(s.t / 1.05, 0, 1) ** 1.5 * np.where(s.t < 1.05, 1, np.exp(-(s.t - 1.05) / 0.05))
    s.x += 0.9 * rum * (1 + 0.5 * np.sin(2 * np.pi * 9 * s.t))
    for _ in range(int(r.integers(50, 70))):
        tg = 1.05 * np.sqrt(r.uniform(0, 1))                          # denser toward the end
        s.noise(tg, 800, 6000, 0.0003, r.uniform(0.002, 0.008), r.uniform(0.05, 0.2) * tg)
    return finish(s, -14)


def root_burst(seed):
    # roots tearing out of the ground: crack, wooden splinters, thump, dirt shower
    s = Step(1.1, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    s.noise(0.0, 800, 8000, 0.0003, 0.005, 0.8)
    thud(s, 0.0, 1.1, 0.07, hi=200, p=p)
    s.noise(0.0, 200, 1500, 0.002, 0.04, 0.5)
    for _ in range(int(r.integers(6, 10))):                          # splinters
        tc = r.gamma(1.5, 0.02)
        base = r.uniform(500, 1400)
        s.modes(tc, [base, base * 2.3, base * 3.9], [0.015, 0.009, 0.005], [1.0, 0.5, 0.3], amp=r.uniform(0.1, 0.25))
        s.noise(tc, 1500, 9000, 0.0002, 0.002, r.uniform(0.15, 0.35))
    debris(s, 0.01, 0.1, int(r.integers(60, 90)), 0.8)
    s.noise(0.04, 1000, 6000, 0.03, 0.2, 0.1)
    return finish(s, -10)


def storm_wind(seed):
    # 8 s seamless loop: gusting wind (bands wandering in pitch and level) + dry leaves rattling in waves
    L = 8.0; X = 1.5
    s = Step(L + X, seed); r = s.rng
    for lo_hz, hi_hz, a in ((180, 700, 1.0), (500, 1800, 0.6), (1500, 5000, 0.25)):
        k = int((L + X) * 0.8) + 2                                    # a new gust level every ~1.2 s
        g = np.interp(s.t, np.linspace(0, L + X, k), r.uniform(0.15, 1.0, k))
        g = fft_filter(g, lambda f: 1 / (1 + (f / 0.6) ** 4))
        fc = np.interp(s.t, np.linspace(0, L + X, k), np.exp(r.uniform(np.log(lo_hz), np.log(hi_hz), k)))
        fc = fft_filter(fc, lambda f: 1 / (1 + (f / 0.4) ** 4))
        # time-varying band via a few fixed bands crossfaded by fc
        y = np.zeros(s.n)
        centres = np.geomspace(lo_hz, hi_hz, 5)
        for c in centres:
            w = np.exp(-0.5 * (np.log2(np.clip(fc, 50, 20000) / c) / 0.5) ** 2)
            y += w * s.band(c / 1.4, c * 1.4)
        s.x += a * g * y / 5
    leaves = np.zeros(s.n)
    for _ in range(int(r.integers(400, 500))):
        tg = r.uniform(0, L + X - 0.02)
        leaves += r.uniform(0.01, 0.04) * s.band(2500, 10000) * s.env(tg, 0.0005, r.uniform(0.002, 0.008))
    s.x += leaves * (0.6 + 0.4 * np.sin(2 * np.pi * s.t / 2.7))
    x = s.x
    n, nx = int(L * SR), int(X * SR)
    fade = np.sin(np.linspace(0, np.pi / 2, nx)) ** 2
    out = x[:n].copy()
    out[:nx] = x[:nx] * fade + x[n:n + nx] * (1 - fade)           # tail crossfaded into the head
    out *= 10 ** (-17 / 20) / (np.sqrt(np.mean(out ** 2)) + 1e-12)
    pk = np.max(np.abs(out))
    return out * (0.95 / pk) if pk > 0.95 else out


def rain_loop(seed):
    # 8 s seamless loop of heavy rain (Fishman phase 2): broadband hiss, low roar, thousands of tiny drop ticks and
    # fewer bigger splats (impulse trains convolved with short decaying noise bursts -> fast), slow swells
    L = 8.0; X = 1.5
    s = Step(L + X, seed); r = s.rng; n = s.n
    swell = lambda k, lo, hi: fft_filter(np.interp(s.t, np.linspace(0, L + X, k), r.uniform(lo, hi, k)),
                                         lambda f: 1 / (1 + (f / 0.5) ** 4))
    s.x += 1.0 * s.band(500, 9000) * swell(12, 0.75, 1.0)            # hiss
    s.x += 0.35 * s.band(80, 400) * swell(10, 0.7, 1.0)              # heavy-rain roar

    def drops(rate, kern_ms, lo, hi, amin, amax):
        imp = np.zeros(n)
        idx = r.integers(0, n, int(rate * (L + X)))
        imp[idx] = r.uniform(amin, amax, len(idx)) * np.sign(r.standard_normal(len(idx)))
        m = int(kern_ms / 1000 * SR); tk = np.arange(m) / SR
        k = r.standard_normal(m) * np.exp(-tk / (kern_ms / 4000))
        k = fft_filter(k, lambda f: 1 / np.sqrt(1 + (lo / f) ** 4) / np.sqrt(1 + (f / hi) ** 4))
        size = 1 << int(np.ceil(np.log2(n + m)))
        return np.fft.irfft(np.fft.rfft(imp, size) * np.fft.rfft(k / (np.std(k) + 1e-9), size), size)[:n]

    s.x += 0.5 * drops(900, 2.0, 2500, 11000, 0.2, 1.0)             # fine drops
    s.x += 0.45 * drops(120, 7.0, 700, 5000, 0.3, 1.0)              # splats nearby
    x = s.x
    nl, nx = int(L * SR), int(X * SR)
    fade = np.sin(np.linspace(0, np.pi / 2, nx)) ** 2
    out = x[:nl].copy()
    out[:nx] = x[:nx] * fade + x[nl:nl + nx] * (1 - fade)
    out *= 10 ** (-18 / 20) / (np.sqrt(np.mean(out ** 2)) + 1e-12)
    pk = np.max(np.abs(out))
    return out * (0.95 / pk) if pk > 0.95 else out


# ---------------------------------------------------------------- Last boss (summoned weapons)
def summon_cast(seed):
    # magic gathering in her hand (~1 s): rising airy swell + a shimmering minor chord fading in, cut at the summon
    s = Step(1.2, seed); r = s.rng; p = r.uniform(0.98, 1.02)
    whoosh(s, 0.0, 1.0, [(0, 400), (1, 3500)], [(0, 0), (0.85, 1), (1, 0.2)], 0.6, 0.8)
    tones(s, 0.0, 1.0, [440 * p, 523.3 * p, 659.3 * p, 987.8 * p, 1318.5 * p], [(0, 0), (0.85, 1), (1, 0)], 0.7,
          trem=(0.35, 7.0))
    s.noise(0.0, 4000, 12000, 0.6, 0.1, 0.06)
    return finish(s, -14)


def weapon_appear(seed):
    # a glowing weapon forms out of smoke: soft puff + glassy bright ring
    s = Step(1.0, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    s.noise(0.0, 200, 2000, 0.01, 0.1, 0.5)
    base = 2600 * p
    s.modes(0.0, [base, base * 1.5, base * 2.24, base * 3.1], [0.35, 0.25, 0.18, 0.1], [1.0, 0.6, 0.45, 0.3], amp=0.18)
    whoosh(s, 0.0, 0.25, [(0, 7000), (1, 4000)], [(0, 1), (1, 0)], 0.5, 0.15)
    return finish(s, -15)


def blade_sweep(seed):
    # giant blade sweeping through the air: deep whoosh with a thin metallic whistle riding on top
    s = Step(0.9, seed); r = s.rng; p = r.uniform(0.92, 1.08); d = r.uniform(0.45, 0.55)
    whoosh(s, 0.0, d, [(0, 200 * p), (0.45, 1100 * p), (1, 300 * p)], [(0, 0), (0.45, 1), (1, 0)], 0.7, 1.0)
    whoosh(s, 0.0, d, [(0, 1200 * p), (0.45, 3300 * p), (1, 1500 * p)], [(0, 0), (0.45, 1), (1, 0)], 0.08, 0.3)
    return finish(s, -12)


def sword_whistle(seed):
    # sword falling point-first: descending whistle that grows louder
    s = Step(0.6, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    whoosh(s, 0.0, 0.4, [(0, 3200 * p), (1, 1400 * p)], [(0, 0.1), (0.9, 1), (1, 0.3)], 0.12, 0.6)
    whoosh(s, 0.0, 0.4, [(0, 1500), (1, 600)], [(0, 0), (0.9, 1), (1, 0)], 0.6, 0.5)
    return finish(s, -15)


def blade_impact(seed):
    # blade stabbing into the ground: metallic shing, deep thud, dirt, short ring
    s = Step(0.9, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    s.noise(0.0, 2500, 12000, 0.0002, 0.004, 0.7)
    thud(s, 0.0, 1.0, 0.05, hi=200, p=p)
    s.noise(0.0, 300, 2000, 0.001, 0.03, 0.4)
    base = r.uniform(1100, 1400)
    s.modes(0.0, [base, base * 2.32, base * 3.86, base * 5.1], [0.2, 0.14, 0.09, 0.06], [0.8, 1.0, 0.6, 0.3], amp=0.15)
    debris(s, 0.002, 0.06, int(r.integers(30, 45)), 0.6)
    return finish(s, -11)


def spear_thrust(seed):
    # very fast straight thrust: sharp short whoosh with a hum of the shaft
    s = Step(0.5, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    whoosh(s, 0.0, 0.2, [(0, 700 * p), (0.3, 2600 * p), (1, 900 * p)], [(0, 0), (0.2, 1), (1, 0)], 0.6, 1.0)
    whoosh(s, 0.0, 0.25, [(0, 180 * p), (1, 140 * p)], [(0, 0), (0.25, 1), (1, 0)], 0.15, 0.3)
    return finish(s, -12)


def axe_chop(seed):
    # giant axe biting into the ground: crack, deep thud, crunch, dirt shower, a dull metal ring
    s = Step(1.3, seed); r = s.rng; p = r.uniform(0.92, 1.08)
    s.noise(0.0, 800, 8000, 0.0003, 0.006, 0.9)
    thud(s, 0.0, 1.4, 0.1, hi=170, p=p)
    s.noise(0.0, 25, 70, 0.005, 0.2, 0.5)
    s.noise(0.0, 200, 2000, 0.001, 0.05, 0.6)
    base = r.uniform(500, 620)
    s.modes(0.0, [base, base * 2.4, base * 3.9], [0.18, 0.1, 0.06], [1.0, 0.6, 0.3], amp=0.12)
    debris(s, 0.003, 0.1, int(r.integers(70, 100)), 0.9)
    s.noise(0.03, 1000, 6000, 0.02, 0.12, 0.05)
    return finish(s, -9)


def arrow_whiz(seed):
    # arrow flying past: band with a doppler drop and the fletching flutter
    s = Step(0.5, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    whoosh(s, 0.0, 0.32, [(0, 2800 * p), (0.5, 2400 * p), (1, 1300 * p)], [(0, 0), (0.5, 1), (1, 0)], 0.35, 1.0,
           flutter=(0.5, r.uniform(70, 110)))
    return finish(s, -15)


def arrow_impact(seed):
    # arrow sticking into the ground / a wall: hard thunk and the shaft vibrating
    s = Step(0.6, seed); r = s.rng; p = r.uniform(0.9, 1.1)
    s.noise(0.0, 1200, 8000, 0.0002, 0.003, 0.7)
    thud(s, 0.0, 0.7, 0.025, hi=250, p=p)
    f = r.uniform(160, 220)
    # v2: quieter + shorter shaft vibration (v1's 0.12 s 180 Hz tone dominated -> a 'boing')
    vib = np.sin(2 * np.pi * f * np.clip(s.t - 0.002, 0, None)) * np.exp(-np.clip(s.t - 0.002, 0, None) / 0.06)
    s.x += 0.1 * vib * (1 + 0.6 * np.sin(2 * np.pi * f * 2.02 * s.t)) * (s.t > 0.002)
    return finish(s, -13)


# ---------------------------------------------------------------- common
def fog_pass(seed):
    # walking into the fog wall: soft misty swell, two airy bands sweeping past, low hum
    s = Step(1.6, seed); r = s.rng
    whoosh(s, 0.0, 1.3, [(0, 300), (0.5, 1200), (1, 400)], [(0, 0), (0.45, 1), (1, 0)], 0.9, 1.0)
    whoosh(s, 0.1, 1.2, [(0, 2000), (0.5, 5000), (1, 2500)], [(0, 0), (0.5, 1), (1, 0)], 0.7, 0.35)
    tones(s, 0.0, 1.4, [73.4, 110.0, 146.8], [(0, 0), (0.4, 1), (1, 0)], 0.5)
    return finish(s, -16)


def boss_victory(seed):
    # 'great enemy felled': reversed swell into a deep boom, then a long, bright, slowly fading chord
    s = Step(5.5, seed); r = s.rng
    whoosh(s, 0.0, 0.6, [(0, 300), (1, 2500)], [(0, 0), (0.95, 1), (1, 0)], 0.8, 0.5)
    t0 = 0.6
    thud(s, t0, 1.2, 0.25, hi=120)
    s.noise(t0, 20, 60, 0.01, 0.9, 0.6)
    s.noise(t0, 400, 6000, 0.001, 0.02, 0.4)
    tones(s, t0, 4.8, [73.4, 146.8, 220.0, 293.7, 370.0, 440.0, 587.3], [(0, 0), (0.03, 1), (0.4, 0.6), (1, 0)], 0.9,
          trem=(0.1, 4.0), detune=0.002)
    tones(s, t0 + 0.2, 4.4, [1174.7, 1480.0, 1760.0], [(0, 0), (0.1, 1), (1, 0)], 0.25, trem=(0.3, 6.0))
    s.noise(t0, 3000, 12000, 0.3, 1.2, 0.05)
    return finish(s, -10)


# ---------------------------------------------------------------- placeholder boss music (seamless loop)
def saw(freq, dur, n_harm=30, bright=1.0):
    t = np.arange(int(dur * SR)) / SR
    y = np.zeros(len(t))
    for k in range(1, n_harm + 1):
        if freq * k > 9000:
            break
        y += np.sin(2 * np.pi * freq * k * t) / k * np.exp(-(k - 1) * 0.08 / bright)
    return y


def note_env(n, a, d, sustain, rel):
    t = np.arange(n) / SR
    e = np.where(t < a, t / a, sustain + (1 - sustain) * np.exp(-(t - a) / d))
    e[-int(rel * SR):] *= np.linspace(1, 0, int(rel * SR))
    return e


def boss_music(seed):
    # 84 BPM, 8 bars in D minor (Dm Dm Bb A twice). Drone, taiko pattern, low string ostinato, a choir-ish pad on
    # the second half. Rendered with an extra bar whose spill-over is folded back into the start -> seamless loop.
    r = np.random.default_rng(seed)
    beat = 60 / 84; bar = 4 * beat; L = 8 * bar
    n = int((L + bar) * SR)
    mix = {"drone": np.zeros(n), "drum": np.zeros(n), "ost": np.zeros(n), "pad": np.zeros(n)}
    D1, A1 = 36.71, 55.0
    hz = lambda name: {"D": 73.42, "E": 82.41, "F": 87.31, "C#": 69.30, "C": 65.41, "Bb": 58.27, "A": 55.0,
                       "G": 49.0, "G#": 51.91}[name]
    # drone
    t = np.arange(n) / SR
    drone = sum(np.sin(2 * np.pi * f * t + r.uniform(0, 6)) * a for f, a in ((D1, 1.0), (D1 * 1.003, 0.8), (A1, 0.6), (73.42, 0.3)))
    mix["drone"] += drone * (0.7 + 0.3 * np.sin(2 * np.pi * t / L))
    # taiko pattern (16ths per bar)
    hits = {0: 1.0, 6: 0.7, 8: 0.9, 11: 0.5, 12: 0.8, 14: 0.6}
    for b in range(9):
        for pos, a in hits.items():
            t0 = b * bar + pos * beat / 4
            m = int(0.6 * SR); tt = np.arange(m) / SR
            f = 62 * (1 + 0.5 * np.exp(-tt / 0.03))
            body = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-tt / 0.22)
            skin = r.standard_normal(m) * np.exp(-tt / 0.012)
            skin = fft_filter(skin, lambda fr: 1 / np.sqrt(1 + (fr / 1500) ** 4) / np.sqrt(1 + (100 / fr) ** 4))
            hit = a * (body + 0.6 * skin / (np.std(skin) + 1e-9) * 0.3)
            i = int(t0 * SR); mix["drum"][i:i + m] += hit[:n - i]
    # ostinato: 8th notes
    pats = {"D": ["D", "D", "F", "D", "E", "D", "C#", "D"], "Bb": ["Bb", "Bb", "D", "Bb", "C", "Bb", "A", "Bb"],
            "A": ["A", "A", "C#", "A", "D", "C#", "Bb", "A"]}
    chords = ["D", "D", "Bb", "A"] * 2 + ["D"]
    for b, c in enumerate(chords):
        for k, nm in enumerate(pats[c]):
            t0 = b * bar + k * beat / 2
            y = saw(hz(nm), beat * 0.48, bright=0.8)
            y *= note_env(len(y), 0.005, 0.08, 0.5, 0.04) * (1.0 if k % 2 == 0 else 0.75)
            i = int(t0 * SR); mix["ost"][i:i + len(y)] += y[:n - i]
    mix["ost"] = fft_filter(mix["ost"], lambda f: 1 / np.sqrt(1 + (f / 1100) ** 4))
    # pad (bars 4..8 = second half, plus the spill bar), choir formants
    pad_ch = {"D": [146.83, 174.61, 220.0], "Bb": [116.54, 146.83, 174.61], "A": [110.0, 138.59, 164.81]}
    for b in list(range(4, 9)):
        c = chords[b]
        y = sum(saw(f, bar + 0.3, bright=0.6) + saw(f * 1.004, bar + 0.3, bright=0.6) for f in pad_ch[c])
        y *= note_env(len(y), 0.4, 1.0, 0.8, 0.3)
        i = int(b * bar * SR); mix["pad"][i:i + len(y)] += y[:n - i]
    mix["pad"] = fft_filter(mix["pad"], formant_gain([(500, 0.5, 1.0), (1000, 0.4, 0.6), (2600, 0.5, 0.25)]))
    levels = {"drone": 0.35, "drum": 1.0, "ost": 0.45, "pad": 0.3}
    out = sum(levels[k] * v / (np.sqrt(np.mean(v ** 2)) + 1e-12) for k, v in mix.items())
    nL = int(L * SR)
    loop = out[:nL].copy()
    loop[:n - nL] += out[nL:]                                         # fold the spill-over back to the start
    loop *= 10 ** (-16 / 20) / (np.sqrt(np.mean(loop ** 2)) + 1e-12)
    pk = np.max(np.abs(loop))
    return loop * (0.95 / pk) if pk > 0.95 else loop


SOUNDS = {
    "BossSlam": (boss_slam, 3), "BossSlamBig": (boss_slam_big, 2), "BossStomp": (boss_stomp, 3),
    "HeavyStep": (heavy_step, 4), "FishRoar": (fish_roar, 2), "RainLoop": (rain_loop, 1),
    "PawStep": (paw_step, 4), "WolfBite": (wolf_bite, 3), "WolfClaw": (wolf_claw, 3), "WolfCharge": (wolf_charge, 2),
    "WolfGrowl": (wolf_growl, 2),
    "BranchSwing": (branch_swing, 3), "TreeGroan": (tree_groan, 2), "RootRumble": (root_rumble, 2),
    "RootBurst": (root_burst, 3), "StormWind": (storm_wind, 1),
    "SummonCast": (summon_cast, 2), "WeaponAppear": (weapon_appear, 3), "BladeSweep": (blade_sweep, 3),
    "SwordWhistle": (sword_whistle, 3), "BladeImpact": (blade_impact, 3), "SpearThrust": (spear_thrust, 3),
    "AxeChop": (axe_chop, 3), "ArrowWhiz": (arrow_whiz, 3), "ArrowImpact": (arrow_impact, 3),
    "FogPass": (fog_pass, 2), "BossVictory": (boss_victory, 1), "BossMusic": (boss_music, 1),
}


def main():
    only = sys.argv[1:]
    for si, (name, (fn, count)) in enumerate(SOUNDS.items()):
        if only and name not in only:
            continue
        xs = []
        for v in range(count):
            x = fn(9000 + 100 * si + v)
            write(os.path.join(OUT, name, f"SFX_{name}_{v + 1:02d}.wav"), x)
            xs.append(x)
            print(f"BOSS {name}_{v + 1:02d}  {len(x) / SR * 1000:6.0f} ms  peak {np.max(np.abs(x)):.2f}")
        gap = max(len(x) for x in xs) / SR + 0.25
        prev = np.zeros(int(gap * count * SR + SR))
        for k, x in enumerate(xs):
            place(prev, x, k * gap)
        write(os.path.join(OUT, f"_Preview_{name}.wav"), prev)
    print("BOSS done", OUT)


if __name__ == "__main__":
    main()
