"""House tiling PBR texture generator (numpy only, every map tiles seamlessly).

Run headless:
    blender -b --python ArtSource/Blender/scripts/house_textures.py
Output: ArtSource/Export/House/T_House_<Name>_BC.png / _N.png (DirectX) / _ORM.png

Arrays are indexed [v, u] with v = 0 at the bottom of the image (UV space).
Noise is FFT-filtered, so it is periodic by construction.
"""
import os
import struct
import zlib

import numpy as np

OUT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Export", "House")).replace("\\", "/")


# ------------------------------------------------------------------ io
def save_png(path, arr):
    a = (np.clip(arr, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)[::-1]
    h, w, _ = a.shape
    raw = np.concatenate([np.zeros((h, 1), np.uint8), a.reshape(h, w * 3)], axis=1).tobytes()

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(raw, 6)))
        f.write(chunk(b"IEND", b""))


# ------------------------------------------------------------------ noise
def fbm(n, beta=2.0, seed=0, sx=1.0, sy=1.0, lo=0.0, hi=None):
    """Periodic 1/f^beta noise, zero mean / unit std. sx > 1 stretches features along u, sy along v."""
    rng = np.random.default_rng(seed)
    fx = np.fft.fftfreq(n, 1.0 / n)[None, :] * sx
    fy = np.fft.fftfreq(n, 1.0 / n)[:, None] * sy
    f = np.sqrt(fx * fx + fy * fy)
    f[0, 0] = 1.0
    amp = f ** (-beta / 2.0)
    amp[0, 0] = 0.0
    if lo:
        amp[f < lo] = 0.0
    if hi:
        amp[f > hi] = 0.0
    z = np.fft.ifft2(amp * np.exp(2j * np.pi * rng.random((n, n)))).real
    z -= z.mean()
    return z / (z.std() + 1e-9)


def n01(z, k=2.5):
    return np.clip(z / (2.0 * k) + 0.5, 0.0, 1.0)


def blur(a, su, sv=None):
    sv = su if sv is None else sv
    nv, nu = a.shape
    fx = np.fft.fftfreq(nu)[None, :]
    fy = np.fft.fftfreq(nv)[:, None]
    g = np.exp(-2.0 * np.pi ** 2 * ((su * fx) ** 2 + (sv * fy) ** 2))
    return np.fft.ifft2(np.fft.fft2(a) * g).real


def rgb(r, g, b):
    return np.array([r, g, b], dtype=np.float64)[None, None, :]


def mix(a, b, t):
    return a * (1.0 - t) + b * t


def normal_dx(h, tile, strength=1.0):
    nv, nu = h.shape
    du = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2.0 * tile[0] / nu)
    dv = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / (2.0 * tile[1] / nv)
    nx, ny = -du * strength, -dv * strength
    ln = np.sqrt(nx * nx + ny * ny + 1.0)
    return np.stack([nx / ln * 0.5 + 0.5, -ny / ln * 0.5 + 0.5, 1.0 / ln * 0.5 + 0.5], -1)


def write(name, bc, h, rough, tile, metal=0.0, nstr=1.0, ao_amt=0.5, ao_px=5.0, ao_ref=None, ao_mul=None):
    os.makedirs(OUT, exist_ok=True)
    ref = ao_ref or max(float(h.max() - h.min()), 1e-6) * 0.5
    ao = 1.0 - ao_amt * np.clip((blur(h, ao_px) - h) / ref, 0.0, 1.0)
    if ao_mul is not None:
        ao = ao * ao_mul
    orm = np.stack([np.clip(ao, 0, 1), np.clip(rough, 0.04, 1), np.full_like(h, metal)], -1)
    save_png(f"{OUT}/T_House_{name}_BC.png", bc)
    save_png(f"{OUT}/T_House_{name}_N.png", normal_dx(h, tile, nstr))
    save_png(f"{OUT}/T_House_{name}_ORM.png", orm)
    print(f"tex {name} {bc.shape[1]}px tile={tile} bc_mean={bc.mean(axis=(0, 1)).round(3)} rough={rough.mean():.2f}")
    return bc


# ------------------------------------------------------------------ wood helpers
def plank_layout(n, rows, rng, jmin, jmax):
    """Rows of planks running along u. Returns plank id, px distance to plank ends / long edges, count."""
    w = n // rows
    pid = np.zeros((n, n), np.int32)
    du = np.full((n, n), 1e6)
    k = 0
    for r in range(rows):
        band = slice(r * w, (r + 1) * w)
        nj = int(rng.integers(jmin, jmax + 1))
        if nj == 0:
            pid[band, :] = k
            k += 1
            continue
        js = ((rng.random(nj) * 0.6 + np.arange(nj) + 0.2) / nj * n).astype(int)
        js = np.sort((js + int(rng.integers(0, n))) % n)
        for i in range(nj):
            a, b = js[i], js[(i + 1) % nj]
            ln = (b - a) % n or n
            cols = (a + np.arange(ln)) % n
            pid[band, cols] = k
            du[band, cols] = (np.minimum(np.arange(ln), ln - 1 - np.arange(ln)) + 0.5)[None, :]
            k += 1
    vin = np.arange(n) % w
    dv = np.repeat((np.minimum(vin, w - 1 - vin) + 0.5)[:, None], n, 1)
    return pid, du, dv, k


def per_plank(field, pid, count, rng):
    """Give every plank its own piece of a periodic field (random roll per plank)."""
    n = field.shape[0]
    out = np.empty_like(field)
    for k in range(count):
        m = pid == k
        out[m] = np.roll(field, (int(rng.integers(0, n)), int(rng.integers(0, n))), (0, 1))[m]
    return out


def wood_grain(n, seed, stretch=14.0, rings=18.0):
    base = fbm(n, 2.4, seed, sx=stretch, hi=n / 6)
    r = (base * rings) % 1.0
    line = np.exp(-(((r - 0.5) / 0.16) ** 2))          # dark latewood lines
    fine = fbm(n, 0.7, seed + 1, sx=45.0, lo=24)         # fibre streaks
    return line, fine


# ------------------------------------------------------------------ materials
def siding():
    n, rows = 1024, 16
    tile = (2.0, 2.0)                                    # 16 courses of 125 mm
    w = n // rows
    rng = np.random.default_rng(11)
    v = np.arange(n)
    t = ((v % w) + 0.5) / w
    row = v // w
    h = np.repeat((0.011 * (1.0 - t))[:, None], n, 1)
    joint = np.zeros((n, n))
    for r in range(rows):
        if rng.random() < 0.45:
            u0 = int(rng.integers(0, n))
            joint[r * w:(r + 1) * w, [(u0 - 1) % n, u0, (u0 + 1) % n]] = 1.0
    grain = fbm(n, 1.4, 1, sx=30.0)
    fine = fbm(n, 0.8, 2, sx=60.0, lo=20)
    line, _ = wood_grain(n, 12, stretch=26.0, rings=12.0)
    streak = n01(fbm(n, 2.2, 3, sy=14.0))
    blotch = n01(fbm(n, 2.6, 4, hi=6))
    rowvar = rng.normal(0.0, 0.045, rows)[row][:, None]
    under = np.clip((t - 0.80) / 0.20, 0, 1)[:, None] * np.ones((1, n))
    butt = np.clip(1.0 - t / 0.10, 0, 1)[:, None] * np.ones((1, n))
    low = np.clip(1.0 - t / 0.45, 0, 1)[:, None] * np.ones((1, n))      # exposed lower half of each course
    # weathered stain: thinned patches (mostly on the exposed lower edge) show grey wood and its grain
    worn = np.clip((n01(fbm(n, 1.7, 5, sx=7.0)) - 0.42) * 2.4, 0, 1) * (0.30 + 0.70 * low)
    h = blur(h + grain * 0.00020 + fine * 0.00012 - line * 0.00018 * (0.3 + worn) - joint * 0.002, 0.6)
    lum = (1.0 + rowvar + (blotch - 0.5) * 0.10 - streak ** 2 * 0.07 - under * 0.16 + grain * 0.02 + butt * 0.03
           - line * 0.10 * (0.25 + worn) - joint * 0.30)
    stain = mix(rgb(0.250, 0.268, 0.193), rgb(0.330, 0.335, 0.260), (blotch * 0.55)[..., None])   # muted moss green, sun-faded patches
    bc = mix(stain, rgb(0.36, 0.33, 0.285), (worn * 0.55)[..., None]) * lum[..., None]
    bc = mix(bc, rgb(0.25, 0.225, 0.19) * lum[..., None], (streak ** 3 * 0.26)[..., None])           # rain / dirt runs
    rough = 0.70 + (blotch - 0.5) * 0.10 + streak * 0.10 + under * 0.08 + worn * 0.10
    return write("Siding", bc, h, rough, tile, ao_amt=0.25, ao_mul=1.0 - under * 0.35)


def roof():
    n, courses, tabs = 1024, 16, 8
    tile = (2.4, 2.24)                                   # 300 mm tabs, 140 mm exposure
    w, tw = n // courses, n // tabs
    rng = np.random.default_rng(21)
    vv, uu = np.mgrid[0:n, 0:n]
    course = vv // w
    t = ((vv % w) + 0.5) / w
    ul = (uu + (course % 2) * (tw // 2)) % n
    tab = ul // tw
    tu = ul % tw
    slot = (tu < 4).astype(np.float64)
    tid = course * tabs + tab
    tone = rng.normal(0.0, 0.055, courses * tabs)[tid]
    lift = rng.random(courses * tabs)[tid] * 0.0012
    gran = fbm(n, 0.3, 22, lo=70)
    h = 0.0045 * (1.0 - t) ** 0.8 + lift * (1.0 - t) - slot * 0.004 + gran * 0.00035
    h = blur(h, 0.55)
    blotch = fbm(n, 2.4, 23, hi=7)
    streak = n01(fbm(n, 2.0, 24, sy=10.0))
    spark = np.clip((fbm(n, 0.0, 25, lo=120) - 1.7) * 1.2, 0, 1)
    under = np.clip((t - 0.86) / 0.14, 0, 1)
    butt = np.clip(1.0 - t / 0.07, 0, 1)
    lum = 1.0 + tone * 1.3 + gran * 0.09 + blotch * 0.03 - streak ** 2 * 0.16 - slot * 0.45 - under * 0.22 + butt * 0.05 + spark * 0.18
    bc = rgb(0.185, 0.168, 0.150) * lum[..., None]                      # weathered brown-grey shingles
    # needle litter / dirt washed down the slope, then moss and lichen in the damp joints
    litter = n01(fbm(n, 2.0, 27, sy=5.0, hi=40)) ** 2 * (0.4 + 0.6 * under)
    bc = mix(bc, rgb(0.24, 0.19, 0.13) * lum[..., None], (litter * 0.22)[..., None])
    moss = np.clip((fbm(n, 2.2, 26, hi=10) - 0.25) * 0.7, 0, 1) * (0.35 + 0.65 * np.maximum(under, slot))
    bc = mix(bc, rgb(0.20, 0.235, 0.13) * lum[..., None], (moss * 0.30)[..., None])
    lichen = blur(np.clip((fbm(n, 0.6, 28, lo=18, hi=70) - 2.0) * 2.0, 0, 1), 1.0)
    bc = mix(bc, rgb(0.36, 0.37, 0.30), (lichen * 0.5)[..., None])
    rough = 0.92 + gran * 0.02 - spark * 0.06
    return write("Roof", bc, h, rough, tile, ao_amt=0.35, ao_mul=1.0 - under * 0.30 - slot * 0.3)


def floor():
    n, rows = 1024, 16
    tile = (2.0, 2.0)                                    # 125 mm oak boards
    rng = np.random.default_rng(31)
    pid, du, dv, cnt = plank_layout(n, rows, rng, 1, 2)
    line, fine = wood_grain(n, 32, stretch=14.0, rings=20.0)
    line, fine = per_plank(line, pid, cnt, rng), per_plank(fine, pid, cnt, rng)
    tone = rng.normal(1.0, 0.05, cnt)[pid]
    warm = rng.normal(0.0, 0.02, cnt)[pid]
    d = np.minimum(du, dv)
    gap = np.clip(1.0 - d / 1.3, 0, 1)
    bevel = np.clip(1.0 - d / 3.0, 0, 1)
    h = blur(-0.0012 * bevel ** 2 - line * 0.00006 + fine * 0.00004, 0.5)
    lum = tone * (1.0 - 0.17 * line - 0.035 * fine) * (1.0 - gap * 0.6)
    base = rgb(0.57, 0.43, 0.29)
    bc = base * lum[..., None] * np.stack([1.0 + warm, np.ones_like(warm), 1.0 - warm * 1.4], -1)
    wear = n01(fbm(n, 2.4, 33, hi=5))
    rough = 0.40 + line * 0.10 + fine * 0.02 + (wear - 0.5) * 0.14 + gap * 0.35
    return write("Floor", bc, h, rough, tile, ao_amt=0.3, ao_px=2.0, ao_ref=0.0008)


def deck():
    n, rows = 1024, 16
    tile = (2.24, 2.24)                                  # 140 mm deck boards, joists at 560 mm
    w = n // rows
    rng = np.random.default_rng(41)
    pid, du, dv, cnt = plank_layout(n, rows, rng, 0, 1)
    line, fine = wood_grain(n, 42, stretch=18.0, rings=16.0)
    line, fine = per_plank(line, pid, cnt, rng), per_plank(fine, pid, cnt, rng)
    crack = per_plank(np.clip((fbm(n, 0.9, 43, sx=70.0, lo=10) - 1.9) * 1.5, 0, 1), pid, cnt, rng)
    tone = rng.normal(1.0, 0.085, cnt)[pid]
    d = np.minimum(du, dv)
    gap = np.clip(1.0 - (d - 0.6) / 1.0, 0, 1)
    edge = np.clip(1.0 - d / 5.0, 0, 1)
    vv, uu = np.mgrid[0:n, 0:n]
    su = (uu - 64) % 256
    su = np.minimum(su, 256 - su)
    sv = np.minimum(np.abs((vv % w) - 0.22 * w), np.abs((vv % w) - 0.78 * w))
    screw = np.clip(1.0 - (np.sqrt(su ** 2 + sv ** 2) - 1.6) / 1.2, 0, 1)
    h = -0.006 * gap - 0.0022 * edge ** 2 - line * 0.00022 + fine * 0.00012 - crack * 0.0009 - screw * 0.0012
    h = blur(h, 0.6)
    bleach = n01(fbm(n, 2.3, 44, hi=6))
    lum = tone * (1.0 - 0.24 * line - 0.05 * fine - 0.5 * crack) * (1.0 - gap * 0.85) * (1.0 - screw * 0.6)
    # silvered outdoor boards (close to the yard fence poles) with a little brown left in the grain and dirt in the gaps
    bc = mix(rgb(0.285, 0.230, 0.180), rgb(0.350, 0.330, 0.295), (0.35 + bleach * 0.55)[..., None]) * lum[..., None]
    dirt = np.clip(edge * 0.6 + n01(fbm(n, 2.0, 45, hi=12)) ** 2 * 0.5, 0, 1)
    bc = mix(bc, rgb(0.23, 0.20, 0.16) * lum[..., None], (dirt * 0.35)[..., None])
    rough = 0.82 + line * 0.06 + (bleach - 0.5) * 0.10 - screw * 0.3
    return write("Deck", bc, h, rough, tile, ao_amt=0.45, ao_px=3.0, ao_ref=0.003)


def wall():
    n = 1024
    tile = (2.0, 2.0)
    stip = fbm(n, 1.0, 51, lo=25, hi=220)
    low = fbm(n, 2.4, 52, hi=5)
    h = stip * 0.00011 + low * 0.00030
    bc = rgb(0.87, 0.84, 0.78) * (1.0 + low * 0.009 + stip * 0.006)[..., None]
    rough = 0.84 + stip * 0.025
    return write("Wall", bc, h, rough, tile, ao_amt=0.1)


def paint(name, color, seed, brush_amt=1.0, rough0=0.48, grain_amt=0.0, age=0.0, wood=(0.40, 0.35, 0.29), chip_at=2.1):
    """Painted wood. age > 0 adds dinginess, grain telegraphing and small chips down to grey wood."""
    n = 512
    tile = (1.0, 1.0)
    brush = fbm(n, 1.2, seed, sx=40.0, lo=5)
    low = fbm(n, 2.4, seed + 1, hi=5)
    line, _ = wood_grain(n, seed + 2, stretch=16.0, rings=9.0)
    dingy = n01(fbm(n, 2.0, seed + 3, hi=9))
    chip = blur(np.clip((fbm(n, 0.9, seed + 4, sx=5.0, lo=6, hi=60) - chip_at) * 3.0, 0, 1), 0.7) * age
    h = brush * 0.00008 * brush_amt - line * 0.00012 * (grain_amt + age * 0.5) - chip * 0.00035
    lum = 1.0 + brush * 0.012 * brush_amt + low * 0.011 - line * 0.05 * (grain_amt + age * 0.5) - dingy ** 2 * 0.10 * age
    bc = rgb(*color) * lum[..., None]
    bc = mix(bc, rgb(*wood) * (1.0 - line * 0.15)[..., None], chip[..., None])
    rough = rough0 + brush * 0.03 + low * 0.05 + age * 0.10 + chip * 0.2
    return write(name, bc, h, rough, tile, ao_amt=0.1)


def concrete():
    n = 1024
    tile = (2.0, 2.0)
    big = fbm(n, 2.4, 61, hi=8)
    mid = fbm(n, 1.6, 62, lo=4, hi=60)
    fine = fbm(n, 0.4, 63, lo=60)
    pit = blur(np.clip((fbm(n, 0.2, 64, lo=30, hi=140) - 2.1) * 3.0, 0, 1), 0.8)
    stain = n01(fbm(n, 2.2, 65, sy=12.0))
    h = mid * 0.0006 + fine * 0.00015 - pit * 0.002
    lum = 1.0 + big * 0.07 + mid * 0.04 + fine * 0.02 - pit * 0.35 - stain ** 2 * 0.14
    bc = rgb(0.355, 0.340, 0.315) * lum[..., None]                       # old foundation: darker, soil splash and algae
    soil = n01(fbm(n, 2.1, 66, hi=14))
    bc = mix(bc, rgb(0.30, 0.245, 0.19) * lum[..., None], (soil ** 2 * 0.45)[..., None])
    algae = np.clip((fbm(n, 2.3, 67, hi=9) - 0.5) * 0.8, 0, 1)
    bc = mix(bc, rgb(0.27, 0.30, 0.20) * lum[..., None], (algae * 0.40)[..., None])
    rough = 0.90 + mid * 0.03
    return write("Concrete", bc, h, rough, tile, ao_amt=0.4, ao_px=3.0, ao_ref=0.001)


def tile_floor():
    n, cells = 512, 4
    tile = (0.8, 0.8)                                    # 200 mm ceramic tiles
    w = n // cells
    rng = np.random.default_rng(71)
    vv, uu = np.mgrid[0:n, 0:n]
    d = np.minimum(np.minimum(uu % w, w - 1 - uu % w), np.minimum(vv % w, w - 1 - vv % w)) + 0.5
    grout = np.clip(1.0 - (d - 1.2) / 0.8, 0, 1)
    edge = np.clip(1.0 - (d - 2.0) / 3.5, 0, 1) * (1.0 - grout)
    tid = (vv // w) * cells + uu // w
    tone = rng.normal(1.0, 0.022, cells * cells)[tid]
    cloud = fbm(n, 2.2, 72, hi=12)
    gnoise = fbm(n, 0.5, 73, lo=40)
    h = blur(-0.0014 * grout - 0.0007 * edge ** 2 + gnoise * 0.00006 * grout, 0.5)
    tcol = rgb(0.80, 0.79, 0.75) * (tone * (1.0 + cloud * 0.02))[..., None]
    gcol = rgb(0.52, 0.51, 0.48) * (1.0 + gnoise * 0.06)[..., None]
    bc = mix(tcol, gcol, grout[..., None])
    smudge = n01(fbm(n, 2.0, 74, hi=10))
    rough = mix(0.22 + smudge * 0.10, 0.85, grout)
    return write("Tile", bc, h, rough, tile, ao_amt=0.4, ao_px=2.0, ao_ref=0.001)


def metal():
    n = 512
    tile = (1.0, 1.0)
    low = fbm(n, 2.2, 81, hi=8)
    fine = fbm(n, 0.5, 82, lo=40)
    dust = n01(fbm(n, 1.8, 83, sy=6.0)) ** 2
    h = fine * 0.00003 + low * 0.00010
    bc = mix(rgb(0.085, 0.085, 0.09) * (1.0 + low * 0.10 + fine * 0.05)[..., None], rgb(0.30, 0.29, 0.27), (dust * 0.12)[..., None])
    rough = 0.50 + low * 0.06 + dust * 0.15
    return write("Metal", bc, h, rough, tile, ao_amt=0.1)


def contact_sheet(tiles, path, cell=256):
    cols = 5
    rows = (len(tiles) + cols - 1) // cols
    sheet = np.zeros((rows * cell, cols * cell, 3))
    for i, t in enumerate(tiles):
        s = t.shape[0] // cell
        small = t.reshape(cell, s, cell, s, 3).mean(axis=(1, 3))
        r, c = divmod(i, cols)
        r = rows - 1 - r
        sheet[r * cell:(r + 1) * cell, c * cell:(c + 1) * cell] = small
    save_png(path, sheet)


def main():
    import sys
    tiles = [
        siding(), roof(), floor(), deck(), wall(),
        # trim is shared with interior baseboards and doors, so the aging stays mild (aged cream instead of fresh white)
        paint("Trim", (0.575, 0.545, 0.470), 91, rough0=0.52, age=0.6, chip_at=2.75),
        paint("Door", (0.365, 0.155, 0.125), 95, brush_amt=1.6, rough0=0.46, grain_amt=1.0, age=1.0, wood=(0.33, 0.21, 0.17), chip_at=2.6),
        concrete(), tile_floor(), metal(),
    ]
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if argv:
        contact_sheet(tiles, argv[0])


if __name__ == "__main__":
    main()
