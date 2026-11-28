# Spectrogram sheet of WAV files (so Claude can SEE the sounds): one row per group, one panel per file.
# Each panel: waveform strip (top) + spectrogram (log frequency 40 Hz..20 kHz, bottom = low; dB colour, shared scale
# across the sheet so loudness compares; white tick lines at 100 Hz, 1 kHz, 10 kHz; grey time ticks every 100 ms).
# Needs numpy only (writes PNG with zlib). Run with Blender's python:
#   python.exe -I Export/Sounds/spectrogram.py <out.png> <seconds> <group1_glob> [<group2_glob> ...]
# Example: ... spectrogram.py Export/Sounds/Footsteps/_spec.png 0.6 "Export/Sounds/Footsteps/Grass/*.wav" ...
import glob, struct, sys, wave, zlib
import numpy as np

W_PER_SEC = 500          # px per second
SPEC_H, WAVE_H, GAP = 256, 48, 6
FMIN, FMAX = 40.0, 20000.0
N_FFT, HOP_S = 2048, 0.002


def read_wav(path):
    with wave.open(path, "rb") as w:
        sr, ch, sw = w.getframerate(), w.getnchannels(), w.getsampwidth()
        raw = w.readframes(w.getnframes())
    x = np.frombuffer(raw, dtype={2: "<i2", 4: "<i4"}[sw]).astype(np.float64) / (2 ** (8 * sw - 1))
    if ch > 1:
        x = x.reshape(-1, ch).mean(axis=1)
    return x, sr


def stft_db(x, sr, cols):
    hop = int(HOP_S * sr)
    pad = np.concatenate([np.zeros(N_FFT // 2), x, np.zeros(max(N_FFT, cols * hop + N_FFT - len(x)))])
    win = np.hanning(N_FFT)
    frames = [np.abs(np.fft.rfft(pad[i * hop:i * hop + N_FFT] * win)) for i in range(cols)]
    S = np.array(frames).T                                       # (bins, cols)
    f = np.fft.rfftfreq(N_FFT, 1 / sr)
    rows = np.exp(np.linspace(np.log(FMAX), np.log(FMIN), SPEC_H))   # top row = high
    out = np.empty((SPEC_H, cols))
    for c in range(cols):
        out[:, c] = np.interp(rows, f, S[:, c])
    return 20 * np.log10(out + 1e-9), rows


def colormap(v):                                                 # v 0..1 -> RGB (black, purple, red, orange, white)
    stops = np.array([[0, 0, 0], [60, 10, 110], [190, 40, 80], [250, 140, 30], [255, 250, 210]], float)
    p = np.clip(v, 0, 1) * (len(stops) - 1)
    i = np.minimum(p.astype(int), len(stops) - 2)
    t = (p - i)[..., None]
    return (stops[i] * (1 - t) + stops[i + 1] * t).astype(np.uint8)


def write_png(path, img):
    h, w, _ = img.shape
    raw = b"".join(b"\x00" + img[y].tobytes() for y in range(h))
    chunk = lambda tag, data: struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    out, secs, groups = sys.argv[1], float(sys.argv[2]), sys.argv[3:]
    files = [sorted(glob.glob(g)) for g in groups]
    cols = int(secs * W_PER_SEC)
    ncol = max(len(fs) for fs in files)
    ph = WAVE_H + SPEC_H
    img = np.full((len(files) * (ph + GAP) + GAP, ncol * (cols + GAP) + GAP, 3), 40, np.uint8)
    data = [[(read_wav(p), p) for p in fs] for fs in files]
    gmax = max(stft_db(x, sr, cols)[0].max() for row in data for (x, sr), _ in row)
    for r, row in enumerate(data):
        for c, ((x, sr), path) in enumerate(row):
            y0, x0 = GAP + r * (ph + GAP), GAP + c * (cols + GAP)
            db, rows = stft_db(x, sr, cols)
            img[y0 + WAVE_H:y0 + ph, x0:x0 + cols] = colormap((db - (gmax - 80)) / 80)
            for fl in (100, 1000, 10000):
                yy = int(np.argmin(np.abs(rows - fl)))
                img[y0 + WAVE_H + yy, x0:x0 + cols:4] = 255
            img[y0:y0 + WAVE_H, x0:x0 + cols] = 18
            spc = sr / W_PER_SEC
            for k in range(cols):
                seg = x[int(k * spc):int((k + 1) * spc)]
                if len(seg):
                    a, b = seg.min(), seg.max()
                    ya = int((1 - (b + 1) / 2) * (WAVE_H - 1)); yb = int((1 - (a + 1) / 2) * (WAVE_H - 1))
                    img[y0 + ya:y0 + yb + 1, x0 + k] = (120, 220, 140)
            for tk in range(0, cols, W_PER_SEC // 10):
                img[y0:y0 + ph:3, x0 + tk] = 110
            print("SPEC", r, c, path)
    write_png(out, img)
    print("SPEC out", out, img.shape)


main()
