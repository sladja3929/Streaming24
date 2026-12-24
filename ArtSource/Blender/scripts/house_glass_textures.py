"""Textures of the study window glass (M_House_Glass, study instance). Plain numpy, no scans.

    blender -b --factory-startup -P house_glass_textures.py

T_House_Glass_Mask.png       1.0 m tile, 512 px    R = thin film / wiping smears, G = vertical run marks, B = break-up of the edge dirt
T_House_GlassDrops_Mask.png  0.5 m tile, 1024 px   RG = slope of the drop (0.5 = flat), B = drop coverage
The slope points outwards. The material turns it round: a drop shows the scene behind it inverted (sky at the bottom), and the glass
gets that look by reflecting the sky with the turned slope instead of paying for refraction.
"""
import os
import struct
import zlib

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Export", "House")
rng = np.random.default_rng(24)


def save(name, *ch):
    a = (np.clip(np.dstack(ch), 0, 1) * 255 + 0.5).astype(np.uint8)
    h, w = a.shape[:2]
    raw = np.concatenate([np.zeros((h, 1), np.uint8), a.reshape(h, -1)], axis=1).tobytes()

    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    with open(os.path.join(OUT, name), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
    print("saved", name, a.shape, [round(float(c.mean()), 3) for c in ch])


def noise(n, fx, fy, beta=1.6, lo=1.0, hi=None):
    """Tileable noise: white noise filtered in the frequency domain. fx, fy stretch the spectrum (bigger = finer along that axis)."""
    s = np.fft.fft2(rng.standard_normal((n, n)))
    ky, kx = np.meshgrid(np.fft.fftfreq(n) * n, np.fft.fftfreq(n) * n, indexing="ij")
    r = np.sqrt((kx / fx) ** 2 + (ky / fy) ** 2)
    g = np.where(r < lo, 0.0, 1.0 / np.maximum(r, 1e-6) ** beta)
    if hi:
        g = g * np.exp(-((r / hi) ** 2))
    a = np.fft.ifft2(s * g).real
    return (a - a.mean()) / a.std()


def step(a, lo, hi):
    t = np.clip((a - lo) / (hi - lo), 0, 1)
    return t * t * (3 - 2 * t)


def dirt(n=512):
    film = step(noise(n, 1.0, 1.0, 1.8, 2.0), -1.2, 2.2) * 0.75 + step(noise(n, 3.0, 1.2, 1.3, 3.0), -1.0, 2.5) * 0.25
    # run marks: narrow in x, long in z, broken up along their length and only here and there
    lines = step(noise(n, 40.0, 1.2, 1.2, 0.6, 2.5), 0.9, 2.4)
    runs = lines * step(noise(n, 6.0, 2.0, 2.0, 0.6, 3.0), -0.3, 1.5)
    edge = step(noise(n, 6.0, 6.0, 1.2, 0.5, 8.0), -2.0, 2.0)
    save("T_House_Glass_Mask.png", film, runs, edge)


def drops(n=1024, size=0.5):
    px = size / n
    sx, sy, cov = (np.zeros((n, n)) for _ in range(3))
    used = np.zeros((n, n), bool)

    def drop(cx, cy, r, stretch=1.0, gap=1.15):
        """r in metres, cy grows downwards. False when it would touch another drop."""
        rp = r / px
        m = int(np.ceil(rp * stretch * 1.4)) + 2
        yy, xx = np.mgrid[-m:m + 1, -m:m + 1].astype(float)
        fx, fy = cx % 1.0, cy % 1.0
        xx, yy = xx - fx, yy - fy
        ang = np.arctan2(yy, xx)
        k = [rng.normal(0, 0.055 / j ** 0.5) for j in (2, 3, 4)]
        ph = rng.uniform(0, 6.28, 3)
        wob = 1 + sum(a * np.cos(j * ang + p) for a, j, p in zip(k, (2, 3, 4), ph))
        # heavier towards the bottom, the way water hangs on a pane
        ys = np.where(yy < 0, yy / (stretch * 1.12), yy / (stretch * 0.92))
        d = np.sqrt(xx ** 2 + ys ** 2) / (rp * wob)
        iy, ix = (np.arange(-m, m + 1) + int(cy)) % n, (np.arange(-m, m + 1) + int(cx)) % n
        sel = np.ix_(iy, ix)
        if (used[sel] & (d < gap)).any():
            return False
        used[sel] |= d < 1.0
        c = np.clip((1 - d) * rp / 1.2 + 0.5, 0, 1)
        s = np.clip(d, 0, 1) ** 1.6                            # flat top, steep rim
        sx[sel] = sx[sel] * (1 - c) + c * s * xx / np.maximum(np.hypot(xx, ys), 1e-6)
        sy[sel] = sy[sel] * (1 - c) + c * s * ys / np.maximum(np.hypot(xx, ys), 1e-6)
        cov[sel] = np.maximum(cov[sel], c)
        return True

    # a few drops that ran: one big drop with a trail of small ones above it
    for _ in range(3):
        x, y = rng.uniform(0, n, 2)
        drop(x, y, rng.uniform(0.0026, 0.0034), 1.35)
        t = y - 0.008 / px
        for _ in range(rng.integers(9, 16)):
            drop(x + rng.normal(0, 1.2), t, rng.uniform(0.0005, 0.0013), 1.2, 1.0)
            x += rng.normal(0, 1.0)
            t -= rng.uniform(0.004, 0.011) / px
    # standing drops: few big, many small
    for r0, r1, count in ((0.0024, 0.0036, 150), (0.0014, 0.0024, 900), (0.0007, 0.0014, 3800), (0.0004, 0.0007, 6000)):
        for _ in range(count):
            drop(*rng.uniform(0, n, 2), rng.uniform(r0, r1), rng.uniform(1.0, 1.15))
    save("T_House_GlassDrops_Mask.png", 0.5 + 0.5 * sx * cov, 0.5 + 0.5 * sy * cov, cov)


if __name__ == "__main__":
    dirt()
    drops()
