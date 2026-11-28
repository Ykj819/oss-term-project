# Procedural footstep test set: 4 surfaces x 4 variants, 48 kHz 16-bit mono WAV.
#   Export/Sounds/Footsteps/<Surface>/SFX_Step_<Surface>_0N.wav  (one step = heel strike + toe contact ~70 ms later)
#   Export/Sounds/Footsteps/_Preview_<Surface>.wav               (8 walking steps, for listening)
#   Export/Sounds/Footsteps/_Preview_All.wav                     (all surfaces one after another)
# Needs numpy only. Run with Blender's python:
#   "C:\Program Files\Blender Foundation\Blender 5.2\5.2\python\bin\python.exe" Export/Sounds/gen_footsteps.py
# Each surface = sum of: pitch-dropping low thump (weight), band-limited noise bursts (body / scuff), short noise
# grains (grass blades, grit, gravel), decaying sine modes (wood planks, stone ring). Variants change seed, pitch,
# toe delay and levels.
import os, wave
import numpy as np

SR = 48000
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "Footsteps")
VARIANTS = 4


class Step:
    def __init__(self, dur, seed):
        self.n = int(dur * SR)
        self.t = np.arange(self.n) / SR
        self.x = np.zeros(self.n)
        self.rng = np.random.default_rng(seed)
        self._noise = {}

    # stationary band-limited noise (filtered in the frequency domain, then enveloped -> no wrap-around artefacts)
    def band(self, lo, hi, order=2):
        key = (lo, hi, order)
        if key not in self._noise:
            w = self.rng.standard_normal(self.n)
            f = np.fft.rfftfreq(self.n, 1 / SR); f[0] = 1e-3
            g = np.ones_like(f)
            if lo:
                g /= np.sqrt(1 + (lo / f) ** (2 * order))
            if hi:
                g /= np.sqrt(1 + (f / hi) ** (2 * order))
            y = np.fft.irfft(np.fft.rfft(w) * g, n=self.n)
            self._noise[key] = y / (np.std(y) + 1e-12)
        return self._noise[key]

    def env(self, t0, attack, decay):
        u = self.t - t0
        e = np.where(u < 0, 0.0, np.where(u < attack, u / max(attack, 1e-6), np.exp(-(u - attack) / decay)))
        return e

    def noise(self, t0, lo, hi, attack, decay, amp):
        self.x += amp * self.band(lo, hi) * self.env(t0, attack, decay)

    def thump(self, t0, f0, decay, amp):
        u = np.clip(self.t - t0, 0, None)
        freq = f0 * (1 + 1.2 * np.exp(-u / 0.012))                   # quick pitch drop = soft impact
        ph = 2 * np.pi * np.cumsum(freq) / SR
        self.x += amp * np.sin(ph) * self.env(t0, 0.002, decay)

    def modes(self, t0, freqs, decays, amps, amp=1.0):
        u = self.t - t0
        on = u >= 0
        for f, d, a in zip(freqs, decays, amps):
            ph = self.rng.uniform(0, 2 * np.pi)
            self.x += amp * a * on * np.sin(2 * np.pi * f * u + ph) * np.exp(-np.clip(u, 0, None) / d) \
                * np.clip(u / 0.0008, 0, 1)

    def grains(self, t0, spread, count, lo, hi, dmin, dmax, amin, amax, shape=1.0, fade=True):
        """shape 1 = most grains right at t0 (exponential); shape > 1 = they build up, peak, then thin out (gamma)"""
        src = self.band(lo, hi)
        for _ in range(count):
            tg = t0 + self.rng.gamma(shape, spread / shape)
            if tg >= self.t[-1] - 0.01:
                continue
            fade = np.exp(-(tg - t0) / (spread * 2.5)) if fade else 1.0
            self.x += self.rng.uniform(amin, amax) * fade * src * self.env(tg, 0.0004, self.rng.uniform(dmin, dmax))

    def finish(self, target_rms=0.12, peak_cap=0.89):
        x = self.x.copy()
        x[-int(0.02 * SR):] *= np.linspace(1, 0, int(0.02 * SR))
        cut = np.nonzero(np.abs(x) > 1e-4 * np.max(np.abs(x)))[0]      # trim the silent tail
        x = x[:cut[-1] + 1] if len(cut) else x
        active = x[:int(0.15 * SR)]
        x *= target_rms / (np.sqrt(np.mean(active ** 2)) + 1e-12)
        pk = np.max(np.abs(x))
        if pk > peak_cap:
            x *= peak_cap / pk
        return x


def grass(seed):
    # v2 (spectrogram): no pitched thump (read as a 'boing'), mids 300 Hz-2.5 kHz filled so thud + rustle are one
    # sound, rustle capped lower (less hiss above 10 kHz)
    s = Step(0.5, seed); r = s.rng; p = r.uniform(0.92, 1.08); toe = r.uniform(0.07, 0.1)
    s.noise(0.0, 40, 260 * p, 0.005, 0.04, 0.45)                     # soft weight
    s.noise(0.0, 300, 2500 * p, 0.004, 0.05, 0.3)                    # body: blades pressed flat
    s.noise(0.0, 1200, 6000, 0.012, 0.08, 0.18)                      # swish of the blades
    s.grains(0.0, 0.06, int(r.integers(45, 70)), 1800, 7000, 0.0015, 0.006, 0.08, 0.4, shape=1.4)
    s.noise(toe, 40, 260 * p, 0.004, 0.03, 0.22)
    s.noise(toe, 300, 2500 * p, 0.004, 0.035, 0.15)
    s.grains(toe, 0.05, int(r.integers(20, 35)), 1800, 7000, 0.0015, 0.005, 0.05, 0.28)
    return s.finish(0.10)


def dirt(seed):
    # v3: solid ground does not ring -> the low / mid body decays in ~10 ms (v2's 35-45 ms tails read as a hollow
    # wooden floor). The step is carried by the soil compressing (slow-attack broad 'shff') and a dense crunch.
    s = Step(0.5, seed); r = s.rng; p = r.uniform(0.92, 1.08); toe = r.uniform(0.07, 0.095)
    s.noise(0.0, 40, 200 * p, 0.003, 0.012, 0.5)                     # short dry weight
    s.noise(0.0, 500, 5000 * p, 0.008, 0.05, 0.25)                   # soil compressing
    s.grains(0.0, 0.06, int(r.integers(90, 140)), 1500, 7000, 0.0006, 0.002, 0.05, 0.2, shape=2.0, fade=False)
    s.grains(0.0, 0.05, int(r.integers(15, 25)), 600, 2500, 0.0015, 0.004, 0.05, 0.15, shape=1.5)  # clods
    s.noise(0.02, 1500, 6000, 0.02, 0.05, 0.12)                      # scuff slide
    s.noise(toe, 40, 200 * p, 0.003, 0.01, 0.25)
    s.noise(toe, 500, 5000 * p, 0.006, 0.035, 0.12)
    s.grains(toe, 0.04, int(r.integers(30, 50)), 1500, 7000, 0.0006, 0.002, 0.04, 0.15, shape=1.5)
    return s.finish(0.12)


def stone(seed):
    # v4: no ringing at all (v2/v3's resonant modes + 20-60 ms low/mid tails read as a wooden floor). A hard heel
    # 'tk' (tight, bright), a strong but DRY low hit for the weight (decays in ~14 ms), then fine grit scraping.
    s = Step(0.45, seed); r = s.rng; p = r.uniform(0.94, 1.06); toe = r.uniform(0.06, 0.08)
    s.noise(0.0, 1200, 9000 * p, 0.0002, 0.0025, 0.6)                # heel 'tk'
    s.noise(0.0, 40, 250, 0.0015, 0.014, 0.9)                        # dry weight
    s.noise(0.0, 300, 3000 * p, 0.0004, 0.006, 0.35)                 # short body
    s.grains(0.002, 0.05, int(r.integers(25, 40)), 2500, 10000, 0.0005, 0.0015, 0.04, 0.14, shape=1.6)  # grit
    s.noise(0.01, 2000, 8000, 0.01, 0.04, 0.08)                      # sole scrape
    s.noise(toe, 1200, 9000 * p, 0.0002, 0.002, 0.35)
    s.noise(toe, 40, 250, 0.0015, 0.01, 0.45)
    s.noise(toe, 300, 3000 * p, 0.0004, 0.005, 0.2)
    s.grains(toe, 0.03, int(r.integers(10, 16)), 2500, 10000, 0.0005, 0.0015, 0.03, 0.1)
    return s.finish(0.13)


def snow(seed):
    # packed snow: muffled low body, then a dense crunch that builds up for ~40 ms and fades (the snow compressing),
    # plus a short squeaky train of evenly spaced grains (cold snow creak)
    s = Step(0.55, seed); r = s.rng; p = r.uniform(0.92, 1.08); toe = r.uniform(0.09, 0.12)
    s.noise(0.0, 35, 220 * p, 0.006, 0.05, 0.4)                      # weight (v2: noise, not a pitched thump)
    s.noise(0.0, 80, 500, 0.004, 0.05, 0.35)                         # muffled
    s.noise(0.0, 700, 3200 * p, 0.03, 0.06, 0.12)                    # crunch bed
    s.grains(0.0, 0.07, int(r.integers(160, 230)), 700, 3800 * p, 0.002, 0.005, 0.05, 0.22, shape=2.5, fade=False)
    sq = r.uniform(0.03, 0.06); rate = r.uniform(380, 560) * p
    src = s.band(1200, 3500)
    for k in range(int(r.uniform(0.03, 0.05) * rate)):               # squeak
        tg = sq + k / rate
        s.x += 0.12 * np.sin(np.pi * k / max(1, int(0.04 * rate))) ** 2 * src * s.env(tg, 0.0003, 0.0012)
    s.noise(toe, 35, 220 * p, 0.005, 0.035, 0.2)
    s.grains(toe, 0.05, int(r.integers(60, 100)), 700, 3800 * p, 0.002, 0.005, 0.04, 0.16, shape=2.0, fade=False)
    return s.finish(0.11)


def leaves(seed):
    # dry autumn leaves: soft thump on the ground below, crispy cracks in little clusters (leaves snapping) over a
    # papery rustle; brighter and crackier than grass, with some lower crunch
    s = Step(0.6, seed); r = s.rng; p = r.uniform(0.92, 1.08); toe = r.uniform(0.08, 0.11)
    s.noise(0.0, 35, 240 * p, 0.005, 0.04, 0.4)                      # weight (v2: noise, not a pitched thump)
    s.noise(0.0, 200, 1000, 0.002, 0.03, 0.2)
    s.noise(0.0, 1800, 8000, 0.015, 0.07, 0.2)                       # papery rustle (v2: shorter tail)
    for c in range(int(r.integers(7, 12))):                          # crack clusters
        tc = r.gamma(1.6, 0.06)
        lo = r.choice([900, 1500, 2500])
        s.grains(tc, 0.008, int(r.integers(4, 10)), lo, 11000, 0.0006, 0.003, 0.15, 0.6)
    s.grains(0.0, 0.08, int(r.integers(30, 50)), 2000, 10000, 0.001, 0.004, 0.04, 0.2)
    s.noise(toe, 35, 240 * p, 0.004, 0.03, 0.2)
    for c in range(int(r.integers(3, 6))):
        s.grains(toe + r.gamma(1.6, 0.04), 0.008, int(r.integers(3, 7)), 1500, 11000, 0.0006, 0.003, 0.1, 0.4)
    return s.finish(0.11)


SURFACES = {"Grass": grass, "Dirt": dirt, "Stone": stone, "Snow": snow, "Leaves": leaves}


def write(path, x):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    pcm = (np.clip(x, -1, 1) * 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())


def centroid(x):
    m = np.abs(np.fft.rfft(x)); f = np.fft.rfftfreq(len(x), 1 / SR)
    return float(np.sum(m * f) / np.sum(m))


def place(buf, x, at):
    i = int(at * SR)
    buf[i:i + len(x)] += x[:max(0, len(buf) - i)]


def main():
    everything = []
    for si, (name, fn) in enumerate(SURFACES.items()):
        steps = []
        for v in range(VARIANTS):
            x = fn(1000 * si + v)
            write(os.path.join(OUT, name, f"SFX_Step_{name}_{v + 1:02d}.wav"), x)
            steps.append(x)
            print(f"STEP {name}_{v + 1:02d}  {len(x) / SR * 1000:5.0f} ms  peak {np.max(np.abs(x)):.2f}  "
                  f"rms {20 * np.log10(np.sqrt(np.mean(x[:int(0.15 * SR)] ** 2))):5.1f} dB  centroid {centroid(x):5.0f} Hz")
        walk = np.zeros(int(8 * 0.48 * SR + SR))
        for k in range(8):
            place(walk, steps[k % VARIANTS] * (0.85 if k % 2 else 1.0), k * 0.48)
        write(os.path.join(OUT, f"_Preview_{name}.wav"), walk)
        everything.append(walk)
    gap = np.zeros(int(0.4 * SR))
    write(os.path.join(OUT, "_Preview_All.wav"), np.concatenate(sum(([w, gap] for w in everything), [])))
    print("STEP done", OUT)


if __name__ == "__main__":      # importable (gen_roll_sound.py reuses Step / write)
    main()
