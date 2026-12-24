"""House tiling PBR texture generator (numpy only, every map tiles seamlessly).

Run headless:
    blender -b --python ArtSource/Blender/scripts/house_textures.py
Output: ArtSource/Export/House/T_House_<Name>_BC.png / _N.png (DirectX) / _ORM.png

Arrays are indexed [v, u] with v = 0 at the bottom of the image (UV space).
Noise is FFT-filtered, so it is periodic by construction.

나뭇결·회벽·콘크리트의 색 무늬와 요철은 CC0 스캔(ArtSource/Scans, docs/AssetLicenses.md)에서 가져온다.
판 배치와 평균색은 여기서 정하고, 판마다 스캔의 다른 자리를 뒤집거나 밀어서 넣어 반복이 보이지 않게 한다.
평균색(MEAN)은 숲의 빛에 맞춘 값이라 무늬를 바꿔도 write가 이 값으로 되돌린다.
"""
import os
import struct
import sys
import zlib

import numpy as np

sys.path.insert(0, "D:/unreal/Streaming24/.claude/skills/blender-asset/scripts")
sys.path.insert(0, "D:/unreal/Streaming24/.claude/skills/texture-material/scripts")

#텍스처별 평균 BaseColor (sRGB 값)
MEAN = dict(Siding=(0.259, 0.268, 0.202), Roof=(0.176, 0.160, 0.140), Floor=(0.531, 0.403, 0.274), Beam=(0.400, 0.292, 0.196),
            Deck=(0.281, 0.252, 0.217), Wall=(0.872, 0.836, 0.777), Trim=(0.563, 0.533, 0.459), Door=(0.346, 0.147, 0.119),
            Concrete=(0.328, 0.312, 0.280), Tile=(0.785, 0.775, 0.735), Metal=(0.092, 0.092, 0.096))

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
    bc = np.clip(bc, 0.0, 1.0)
    bc = bc * (np.array(MEAN[name]) / bc.mean(axis=(0, 1)))[None, None, :]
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


# ------------------------------------------------------------------ scans
_scans = {}


def scan(asset, kind, n, reps=(1, 1), rot=False):
    """스캔을 n x n 주기 배열로. reps: 타일 한 장에 가로·세로로 몇 번 들어가는지, rot: 결이 세로인 스캔을 가로로 돌림"""
    key = (asset, kind, n, reps, rot)

    if key in _scans:
        return _scans[key]

    import matkit as mk
    img = mk.load_scan(asset, kind)
    w, h = img.size
    a = np.empty(w * h * 4, np.float32)
    img.pixels.foreach_get(a)
    a = a.reshape(h, w, 4)[..., :3].astype(np.float64)

    if kind != "color":
        a = a[..., :1]

    if rot:
        a = a.transpose(1, 0, 2)

    nu, nv = n // reps[0], n // reps[1]
    out = np.stack([_resize(a[..., c], nv, nu) for c in range(a.shape[2])], -1)
    out = np.tile(out, (reps[1], reps[0], 1))
    _scans[key] = out if kind == "color" else out[..., 0]
    return _scans[key]


def _resize(a, nv, nu):
    """주기 배열의 크기 바꾸기 (줄일 때는 먼저 흐려 계단을 막음)"""
    h, w = a.shape
    a = blur(a, max(0.0, 0.45 * (w / nu - 1.0)), max(0.0, 0.45 * (h / nv - 1.0)))
    y, x = (np.arange(nv) + 0.5) * h / nv - 0.5, (np.arange(nu) + 0.5) * w / nu - 0.5
    y0, x0 = np.floor(y).astype(int), np.floor(x).astype(int)
    fy, fx = (y - y0)[:, None], (x - x0)[None, :]
    y1, x1 = (y0 + 1) % h, (x0 + 1) % w
    y0, x0 = y0 % h, x0 % w
    top = a[y0][:, x0] * (1 - fx) + a[y0][:, x1] * fx
    bot = a[y1][:, x0] * (1 - fx) + a[y1][:, x1] * fx
    return top * (1 - fy) + bot * fy


def scan_tone(asset, n, reps=(1, 1), rot=False, flat=0.0):
    """평균이 1인 색 무늬(곱해서 씀). flat: 이 픽셀 크기보다 큰 얼룩을 지워 반복이 보이지 않게 함"""
    c = scan(asset, "color", n, reps, rot)
    ref = c.mean(axis=(0, 1), keepdims=True)

    if flat:
        ref = np.stack([blur(c[..., i], flat) for i in range(3)], -1)

    return c / np.maximum(ref, 0.02)


def scan_height(asset, n, reps=(1, 1), rot=False, flat=60.0):
    """큰 굴곡을 뺀 높이. 평균 0, 표준편차 1, 튀는 값은 자름"""
    h = scan(asset, "height", n, reps, rot)
    h = h - blur(h, flat)
    return np.clip(h / (h.std() + 1e-9), -5.0, 5.0)


def place_scan(pid, count, seed, *fields):
    """판마다 스캔의 다른 자리를 좌우로도 뒤집어 넣음. 여러 무늬(색·높이)를 같은 자리에서 뽑음"""
    rng = np.random.default_rng(seed)
    n = pid.shape[0]
    vv, uu = np.mgrid[0:n, 0:n]
    dv, du = rng.integers(0, n, count)[pid], rng.integers(0, n, count)[pid]
    sg = np.where(rng.random(count) < 0.5, 1, -1)[pid]
    iv, iu = (vv + dv) % n, (uu * sg + du) % n
    return [f[iv, iu] for f in fields]


def pick(pid, count, seed, share, a, b):
    """판마다 두 무늬 중 하나. share: a를 쓰는 비율"""
    m = (np.random.default_rng(seed).random(count) < share)[pid]
    return np.where(m[..., None] if a.ndim == 3 else m, a, b)


def upscale(a, f):
    return np.repeat(np.repeat(a, f, 0), f, 1)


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
    one = np.ones((1, n))
    h = 0.011 * (1.0 - t)[:, None] * one
    joint = np.zeros((n, n))
    pid = np.repeat(row[:, None], n, 1) * 2
    for r in range(rows):
        if rng.random() < 0.45:
            u0 = int(rng.integers(0, n))
            joint[r * w:(r + 1) * w, [(u0 - 1) % n, u0, (u0 + 1) % n]] = 1.0
    # 한 장에 이음이 하나뿐이라 양 끝이 같은 판임. 번호를 나누면 타일 경계에 이음 없는 색 경계가 생김
    tone, grain = place_scan(pid, rows * 2, 12, scan_tone("Wood061", n, (1, 2), flat=40.0), scan_height("Wood061", n, (1, 2)))
    crack = np.clip(-grain - 1.3, 0, 2.0) * 0.5              # open checks along the grain
    streak = n01(fbm(n, 1.6, 3, sy=9.0, lo=3))
    blotch = n01(fbm(n, 1.9, 4, lo=2, hi=16))
    boardvar = rng.normal(0.0, 0.05, rows * 2)[pid]
    under = np.clip((t - 0.80) / 0.20, 0, 1)[:, None] * one
    butt = np.clip(1.0 - t / 0.10, 0, 1)[:, None] * one
    low = np.clip(1.0 - t / 0.45, 0, 1)[:, None] * one      # exposed lower half of each course
    # semi-transparent stain: it wears off the raised grain first and stays in the checks
    worn = n01(fbm(n, 1.5, 5, sx=6.0, lo=2)) * 0.8 + low * 0.24 + np.clip(grain, -2, 2) * 0.09
    worn = np.clip((worn - 0.58) * 3.2, 0, 1)
    h = blur(h + grain * 0.00016 * (0.8 + 0.5 * worn) - crack * 0.0004 - joint * 0.002, 0.5)
    lum = 1.0 + boardvar + (blotch - 0.5) * 0.04 - streak ** 2 * 0.03 - under * 0.16 + butt * 0.05 - joint * 0.35 - crack * 0.28
    stain = mix(rgb(0.250, 0.268, 0.193), rgb(0.325, 0.332, 0.255), (0.12 + blotch * 0.26)[..., None]) * tone ** 0.55
    bare = rgb(0.375, 0.345, 0.300) * tone ** 1.5
    bc = mix(stain, bare, (worn * 0.38)[..., None]) * lum[..., None]
    bc = mix(bc, rgb(0.24, 0.215, 0.18) * lum[..., None], (streak ** 3 * 0.14)[..., None])           # rain / dirt runs
    rough = 0.66 + (blotch - 0.5) * 0.10 + streak * 0.08 + under * 0.08 + worn * 0.16 + crack * 0.1
    return write("Siding", bc, h, rough, tile, ao_amt=0.25, ao_mul=(1.0 - under * 0.35) * (1.0 - crack * 0.3))


def roof():
    n, courses, tabs = 1024, 16, 8
    tile = (2.4, 2.24)                                   # 300 mm tabs, 140 mm exposure
    w, tw = n // courses, n // tabs
    rng = np.random.default_rng(21)
    vv, uu = np.mgrid[0:n, 0:n]
    # 손으로 자른 듯 아랫변이 고르지 않고 탭 끝이 조금씩 말림
    wave = fbm(n, 1.8, 29, sy=0.4, lo=6, hi=60)
    course = vv // w
    t = ((vv % w) + 0.5) / w
    ul = (uu + (course % 2) * (tw // 2)) % n
    tab, tu = ul // tw, ul % tw
    slot = np.clip(1.0 - np.abs(tu - 1.5) / 2.2, 0, 1) ** 0.5
    tid = course * tabs + tab
    cnt = courses * tabs
    tone = rng.normal(0.0, 0.07, cnt)[tid]
    hue = rng.normal(0.0, 0.022, cnt)[tid]
    curl = rng.random(cnt)[tid] ** 2
    edge_u = np.abs(tu / tw - 0.5) * 2.0
    # 알갱이: 스캔 요철과 색이 다른 돌가루가 섞인 점
    gran = scan_height("rubberized_track", n, (1, 1), flat=12.0)
    grit = fbm(n, 0.0, 22, lo=90)
    mixg = np.random.default_rng(23).random((n, n))
    mixg = blur(mixg, 0.55)
    mixg = (mixg - mixg.mean()) / mixg.std()
    # 알갱이가 떨어져 아스팔트가 드러난 자리 (아랫변과 틈 둘레부터)
    bald = np.clip((fbm(n, 1.5, 30, lo=6, hi=120) + (1.0 - t) * 0.9 + edge_u * 0.4 - 2.35) * 1.6, 0, 1)
    h = 0.0042 * (1.0 - t) ** 0.8 + curl * 0.0016 * (1.0 - t) ** 2 * (0.4 + 0.6 * edge_u) - slot * 0.004
    h = blur(h + (gran * 0.00022 + grit * 0.00015) * (1.0 - bald * 0.8) - bald * 0.0004 + wave * 0.00012, 0.45)
    streak = n01(fbm(n, 1.5, 24, sy=8.0, lo=4))
    under = np.clip((t + wave * 0.012 - 0.84) / 0.16, 0, 1)
    butt = np.clip(1.0 - t / 0.09, 0, 1)
    lum = 1.0 + tone + gran * 0.05 + mixg * 0.13 - streak ** 2 * 0.14 - slot * 0.50 - under * 0.30 + butt * 0.10 - bald * 0.25
    warm = hue + np.clip(mixg, -2, 2) * 0.03
    bc = rgb(0.185, 0.168, 0.150) * lum[..., None] * np.stack([1.0 + warm, np.ones_like(warm), 1.0 - warm * 1.3], -1)
    # needle litter / dirt washed down the slope, then moss in the damp joints
    litter = n01(fbm(n, 1.4, 27, sy=4.0, lo=4, hi=90)) ** 2 * (0.25 + 0.75 * under)
    bc = mix(bc, rgb(0.24, 0.19, 0.13) * lum[..., None], (litter * 0.28)[..., None])
    moss = np.clip((fbm(n, 1.5, 26, lo=3, hi=80) + np.maximum(under, slot) * 0.9 - 1.5) * 1.3, 0, 1)
    bc = mix(bc, rgb(0.19, 0.225, 0.125) * (1.0 + grit * 0.12)[..., None], (moss * 0.35)[..., None])
    rough = 0.93 + gran * 0.015 - bald * 0.14
    return write("Roof", bc, h + blur(moss, 1.0) * 0.0008, rough, tile, ao_amt=0.35, ao_mul=(1.0 - under * 0.30) * (1.0 - slot * 0.3))


def floor():
    n, rows = 2048, 16
    tile = (2.0, 2.0)                                    # 125 mm oak boards
    mm = tile[0] * 1000.0 / n
    rng = np.random.default_rng(31)
    pid, du, dv, cnt = plank_layout(n // 2, rows, rng, 1, 2)
    pid, d = upscale(pid, 2), blur(upscale(np.minimum(np.minimum(du, dv), 50.0), 2), 0.8) * 2.0 * mm
    # 곧은결과 산 모양 무늬가 판마다 섞이도록 두 베니어를 나눠 씀 (결 방향으로 두 배 늘려 판 안에서 반복되지 않음)
    oak = place_scan(pid, cnt, 32, scan_tone("oak_veneer_05", n, (1, 2), flat=260.0), scan_height("oak_veneer_05", n, (1, 2)))
    cath = place_scan(pid, cnt, 33, scan_tone("walnut_veneer_02", n, (1, 2), flat=260.0), scan_height("walnut_veneer_02", n, (1, 2)))
    tone, grain = pick(pid, cnt, 34, 0.55, oak[0] ** 1.9, cath[0] ** 0.85), pick(pid, cnt, 34, 0.55, oak[1], cath[1])
    dark = np.clip(1.0 - tone.mean(axis=2), 0, 1)
    pore = np.clip((fbm(n, 0.35, 36, sx=22.0, lo=60) - 1.15) * 1.1, 0, 1)            # open oak pores, short dashes along the grain
    pore = pore * np.clip(0.35 + dark * 5.0, 0, 1)
    var = rng.normal(1.0, 0.075, cnt)[pid]
    warm = np.abs(rng.normal(0.0, 0.020, cnt))[pid]
    tilt = rng.normal(0.0, 0.0022, cnt)[pid]
    vm = (np.arange(n) % (n // rows) / (n // rows) - 0.5)[:, None] * 0.125
    gap = np.clip(1.0 - (d - 0.4) / 1.2, 0, 1)
    bevel = np.clip(1.0 - d / 3.4, 0, 1)
    h = -0.0009 * bevel ** 2 - 0.0008 * gap - dark * 0.00016 + grain * 0.000012 - pore * 0.00006
    h = blur(h, 0.5) + vm * tilt * (1.0 - bevel)
    lum = var * (1.0 - pore * 0.20) * (1.0 - gap * 0.72) * (1.0 - bevel * 0.14)
    bc = rgb(0.57, 0.43, 0.29) * tone * lum[..., None] * np.stack([1.0 + warm, np.ones_like(warm), 1.0 - warm * 1.4], -1)
    # 오래 쓴 바닥: 윤이 죽은 자리, 가는 긁힘, 틈의 때
    wear = n01(fbm(n, 1.7, 37, lo=2, hi=40))
    scuff = np.clip((fbm(n, 0.6, 38, sx=3.0, sy=0.8, lo=30, hi=400) - 2.3) * 1.2, 0, 1)
    bc = bc * (1.0 - n01(fbm(n, 1.8, 39, lo=2, hi=30)) ** 3 * 0.05)[..., None]
    # 넓은 얼룩의 폭을 키우면 등 아래에서 물 흘린 자국처럼 보임 (UE에서 확인)
    rough = 0.47 + dark * 0.35 + pore * 0.14 + (wear - 0.5) * 0.05 + scuff * 0.06 + gap * 0.35
    return write("Floor", bc, h, rough, tile, ao_amt=0.3, ao_px=3.0, ao_ref=0.0008)


def beam():
    """천장 보. 이음새 없는 통목이라 바닥 판재와 따로 둠"""
    n = 1024
    tile = (2.0, 2.0)
    base, grain = scan_tone("walnut_veneer_02", n, (1, 2), flat=200.0), scan_height("Wood061", n, (1, 2))
    fine = scan_tone("Wood061", n, (1, 2), flat=40.0)
    crack = np.clip(fbm(n, 1.9, 101, sx=60.0, lo=3) - 2.1, 0, 1)
    saw = np.sin(2 * np.pi * (np.arange(n)[None, :] * 90 / n) + fbm(n, 2.2, 102, hi=8) * 2.0)          # faint band-saw marks
    saw = saw * n01(fbm(n, 2.0, 103, hi=9)) ** 2
    lum = (1.0 - crack * 0.6) * (1.0 + saw * 0.03) * (1.0 + fbm(n, 1.8, 104, lo=2, hi=20) * 0.05)
    bc = rgb(0.41, 0.30, 0.20) * base ** 1.0 * fine ** 0.7 * lum[..., None]
    h = blur(grain * 0.00012 + saw * 0.00006 - crack * 0.0015, 0.5)
    rough = 0.68 + np.clip(-grain, 0, 3) * 0.03 + crack * 0.2
    return write("Beam", bc, h, rough, tile, ao_amt=0.4, ao_px=3.0, ao_ref=0.0008)


def deck():
    n, rows = 2048, 16
    tile = (2.24, 2.24)                                  # 140 mm deck boards, joists at 560 mm
    mm = tile[0] * 1000.0 / n
    w = n // rows
    rng = np.random.default_rng(41)
    pid, du, dv, cnt = plank_layout(n // 2, rows, rng, 0, 1)
    pid, d = upscale(pid, 2), blur(upscale(np.minimum(np.minimum(du, dv), 50.0), 2), 0.8) * 2.0 * mm
    tone, grain = place_scan(pid, cnt, 42, scan_tone("Wood061", n, (1, 2), flat=120.0), scan_height("Wood061", n, (1, 2)))
    tone = mix(tone, tone.mean(axis=2, keepdims=True), 0.65)                 # the scan's orange / blue mix reads as paint on a deck
    cath, = place_scan(pid, cnt, 46, scan_tone("walnut_veneer_02", n, (1, 2), flat=200.0))
    # 마른 갈라짐: 결의 깊은 골이 이어진 곳과 판 끝에서 시작한 긴 틈
    check, = place_scan(pid, cnt, 43, blur(np.clip((fbm(n, 0.9, 43, sx=60.0, lo=8) - 2.0) * 2.0, 0, 1), 0.6))
    groove = np.clip(-grain - 0.9, 0, 2.5) / 2.5
    var = rng.normal(1.0, 0.085, cnt)[pid]
    warm = rng.normal(0.0, 0.025, cnt)[pid]
    tilt = rng.normal(0.0, 0.006, cnt)[pid]
    vm = (np.arange(n) % w / w - 0.5)[:, None] * 0.14
    gap = np.clip(1.0 - (d - 1.6) / 1.8, 0, 1)
    edge = np.clip(1.0 - d / 9.0, 0, 1)
    vv, uu = np.mgrid[0:n, 0:n]
    su = (uu - 128) % 512
    su = np.minimum(su, 512 - su)
    sv = np.minimum(np.abs((vv % w) - 0.22 * w), np.abs((vv % w) - 0.78 * w))
    sd = np.sqrt(su ** 2 + sv ** 2) * mm
    screw = np.clip(1.0 - (sd - 3.8) / 1.0, 0, 1)
    bleed = np.exp(-((su * mm / 45.0) ** 2 + (sv * mm / 7.0) ** 2)) * (1.0 - screw)                  # iron stain along the grain
    h = -0.006 * gap - 0.0022 * edge ** 2 + grain * 0.00022 - groove * 0.0004 - check * 0.0018 - screw * 0.0010
    h = blur(h, 0.6) + (vm * tilt - (vm / 0.07) ** 2 * 0.0007) * (1.0 - gap)
    bleach = n01(fbm(n, 1.7, 44, lo=2, hi=30))
    lum = var * (1.0 - 0.38 * groove - 0.55 * check) * (1.0 - gap * 0.85) * (1.0 - bleed * 0.18)
    # silvered outdoor boards (close to the yard fence poles) with a little brown left in the grain and dirt in the gaps
    bc = mix(rgb(0.285, 0.230, 0.180), rgb(0.350, 0.330, 0.295), np.clip(0.35 + bleach * 0.5 + np.clip(grain, -2, 2) * 0.10, 0, 1)[..., None])
    bc = bc * tone ** 1.25 * cath ** 0.45 * lum[..., None] * np.stack([1.0 + warm, np.ones_like(warm), 1.0 - warm], -1)
    dirt = np.clip(edge * 0.6 + n01(fbm(n, 1.6, 45, lo=2, hi=60)) ** 2 * 0.5, 0, 1)
    bc = mix(bc, rgb(0.23, 0.20, 0.16) * lum[..., None], (dirt * 0.30)[..., None])
    bc = mix(bc, rgb(0.17, 0.155, 0.145), (screw * 0.85)[..., None])
    rough = 0.80 + groove * 0.12 + (bleach - 0.5) * 0.12 - screw * 0.3
    return write("Deck", bc, h, rough, tile, ao_amt=0.45, ao_px=5.0, ao_ref=0.003)


def wall():
    n = 1024
    tile = (2.0, 2.0)
    skin = scan_height("white_stucco", n, (1, 1), flat=30.0)
    # 스캔의 낱알이 흩어진 거친 회벽은 실내에 과하므로 눌러 쓰고, 롤러 자국(오톨도톨한 결)을 더함
    skin = np.tanh(skin * 0.7)
    roller = fbm(n, 0.6, 51, sy=1.5, lo=60, hi=260)
    trowel = fbm(n, 2.0, 52, sx=2.0, lo=2, hi=24)
    # 넓은 굴곡(trowel)을 키우면 빛이 비스듬히 드는 낮음 단계에서 모래언덕처럼 보임 (UE에서 확인)
    h = skin * 0.00020 + roller * 0.00011 + trowel * 0.00008
    bc = rgb(0.87, 0.84, 0.78) * (1.0 + trowel * 0.006 + skin * 0.010 + fbm(n, 1.8, 53, lo=2, hi=12) * 0.006)[..., None]
    rough = 0.83 + skin * 0.03 + trowel * 0.008
    return write("Wall", bc, h, rough, tile, ao_amt=0.1)


def paint(name, color, seed, brush_amt=1.0, rough0=0.48, grain_amt=0.0, age=0.0, wood=(0.40, 0.35, 0.29), chip_at=2.1):
    """Painted wood. age > 0 adds dinginess, grain telegraphing and small chips down to grey wood."""
    n = 512
    tile = (1.0, 1.0)
    brush = fbm(n, 1.0, seed, sx=30.0, lo=5)
    ridge = fbm(n, 0.8, seed + 6, sx=60.0, lo=30)              # 붓털 자국
    low = fbm(n, 2.0, seed + 1, lo=2, hi=9)
    grain = scan_height("Wood061", n, (1, 2))
    tone = scan_tone("Wood061", n, (1, 2), flat=20.0)
    tele = grain_amt + age * 0.5
    groove = np.clip(-grain - 0.8, 0, 2.5) / 2.5
    dingy = n01(fbm(n, 1.9, seed + 3, sx=3.0, lo=2, hi=40))
    # 결의 솟은 자리부터 벗겨진 작은 칠 (타원 얼룩으로 보이지 않게 결 높이로 모양을 냄)
    chip = fbm(n, 1.2, seed + 4, sx=3.0, lo=3, hi=90) + grain * 0.28 + ridge * 0.15
    chip = blur(np.clip((chip - chip_at) * 4.0, 0, 1), 0.5) * age
    h = brush * 0.00005 * brush_amt + ridge * 0.00003 * brush_amt + grain * 0.00007 * tele - groove * 0.00012 * tele - chip * 0.00030
    lum = 1.0 + brush * 0.012 * brush_amt + low * 0.010 - groove * 0.12 * tele - dingy ** 2 * 0.07 * age
    bc = rgb(*color) * lum[..., None]
    bc = mix(bc, rgb(*wood) * tone ** 1.3, chip[..., None])
    rough = rough0 + ridge * 0.03 * brush_amt + low * 0.05 + age * 0.10 + groove * 0.08 * tele + chip * 0.2
    return write(name, bc, h, rough, tile, ao_amt=0.1)


def concrete():
    n = 1024
    tile = (2.0, 2.0)
    skin = scan_height("concrete_floor_worn_001", n, (1, 1), flat=40.0)
    tone = scan_tone("concrete_floor_worn_001", n, (1, 1), flat=80.0)
    big = fbm(n, 1.9, 61, lo=2, hi=12)
    fine = fbm(n, 0.4, 63, lo=60)
    pit = blur(np.clip((fbm(n, 0.4, 64, lo=20, hi=160) - 2.0) * 2.5, 0, 1), 0.8)            # 공기 구멍
    lift = np.abs((np.arange(n) / n * 4.0) % 1.0 - 0.5)[:, None]                                 # 0.5 m마다 거푸집 이음 자국
    seam = np.clip(1.0 - (0.5 - lift) * 512 / 2.5, 0, 1) * (0.5 + 0.5 * n01(fbm(n, 1.5, 68, sx=6.0, lo=3)))
    stain = n01(fbm(n, 1.7, 65, sy=9.0, lo=2))
    h = skin * 0.00035 + fine * 0.00010 - pit * 0.0022 + seam * 0.0008
    lum = 1.0 + big * 0.05 + fine * 0.02 - pit * 0.40 - stain ** 2 * 0.16 - np.clip(-skin - 1.2, 0, 2) * 0.10 + seam * 0.05
    bc = rgb(0.355, 0.340, 0.315) * tone ** 1.6 * lum[..., None]         # old foundation: darker, soil splash and algae
    soil = n01(fbm(n, 1.5, 66, lo=2, hi=70))
    bc = mix(bc, rgb(0.30, 0.245, 0.19) * lum[..., None], (soil ** 2 * 0.45)[..., None])
    algae = np.clip((fbm(n, 1.6, 67, lo=2, hi=70) + stain * 0.8 - 1.2) * 0.9, 0, 1)
    bc = mix(bc, rgb(0.27, 0.30, 0.20) * lum[..., None], (algae * 0.40)[..., None])
    rough = 0.90 + np.clip(skin, -2, 2) * 0.02
    return write("Concrete", bc, h, rough, tile, ao_amt=0.4, ao_px=3.0, ao_ref=0.001)


def tile_floor():
    n, cells = 512, 4
    tile = (0.8, 0.8)                                    # 200 mm ceramic tiles
    w = n // cells
    rng = np.random.default_rng(71)
    vv, uu = np.mgrid[0:n, 0:n]
    d = np.minimum(np.minimum(uu % w, w - 1 - uu % w), np.minimum(vv % w, w - 1 - vv % w)) + 0.5
    grout = np.clip(1.0 - (d - 1.0) / 0.7, 0, 1)
    edge = np.clip(1.0 - (d - 1.7) / 3.0, 0, 1) * (1.0 - grout)
    tid = (vv // w) * cells + uu // w
    cnt = cells * cells
    tone, warm = rng.normal(1.0, 0.020, cnt)[tid], rng.normal(0.0, 0.004, cnt)[tid]
    su, sv = rng.normal(0.0, 0.004, cnt)[tid], rng.normal(0.0, 0.004, cnt)[tid]                 # 타일마다 조금씩 다른 기울기
    cloud, = place_scan(tid, cnt, 72, fbm(n, 1.8, 72, lo=3, hi=60))
    glaze, = place_scan(tid, cnt, 75, fbm(n, 2.0, 75, lo=8, hi=60))                             # 유약의 잔물결
    sand = scan_height("white_stucco", n, (1, 1), flat=12.0)
    h = -0.0014 * grout - 0.0007 * edge ** 2 + sand * 0.00009 * grout + glaze * 0.00006 * (1.0 - grout)
    h = blur(h, 0.5) + ((uu % w / w - 0.5) * su + (vv % w / w - 0.5) * sv) * 0.2 * (1.0 - grout) * (1.0 - edge)
    tcol = rgb(0.80, 0.79, 0.75) * (tone * (1.0 + cloud * 0.012))[..., None] * np.stack([1.0 + warm, np.ones_like(warm), 1.0 - warm], -1)
    dirt = n01(fbm(n, 1.5, 76, lo=2, hi=40))
    gcol = rgb(0.50, 0.485, 0.45) * (1.0 + sand * 0.05 - dirt ** 2 * 0.35)[..., None]
    bc = mix(tcol * (1.0 - edge * 0.05)[..., None], gcol, grout[..., None])
    smudge = n01(fbm(n, 1.6, 74, lo=2, hi=60))
    rough = mix(0.17 + smudge * 0.20, 0.88, grout)
    return write("Tile", bc, h, rough, tile, ao_amt=0.4, ao_px=2.0, ao_ref=0.001)


def metal():
    n = 512
    tile = (1.0, 1.0)
    low = fbm(n, 1.8, 81, lo=2, hi=14)
    fine = fbm(n, 0.5, 82, lo=40)
    peel = fbm(n, 0.9, 84, lo=60, hi=200)                      # 분체 도장의 오렌지 껍질 결
    dust = n01(fbm(n, 1.5, 83, sy=6.0, lo=3)) ** 2
    scr = np.clip((fbm(n, 0.5, 85, sx=16.0, lo=20) - 2.6) * 2.0, 0, 1)
    h = fine * 0.00001 + peel * 0.00003 + low * 0.00008 - scr * 0.00004
    bc = mix(rgb(0.085, 0.085, 0.09) * (1.0 + low * 0.07 + fine * 0.04)[..., None], rgb(0.30, 0.29, 0.27), (dust * 0.12 + scr * 0.18)[..., None])
    rough = 0.48 + low * 0.05 + dust * 0.20 + scr * 0.1
    return write("Metal", bc, h, rough, tile, ao_amt=0.1)


def main():
    """-- 뒤에 이름을 적으면 그 텍스처만 (예: -- Floor Deck)"""
    jobs = dict(
        Siding=siding, Roof=roof, Floor=floor, Deck=deck, Wall=wall, Beam=beam,
        # trim is shared with interior baseboards and doors, so the aging stays mild (aged cream instead of fresh white)
        Trim=lambda: paint("Trim", (0.575, 0.545, 0.470), 91, rough0=0.52, age=0.6, chip_at=3.2),
        Door=lambda: paint("Door", (0.365, 0.155, 0.125), 95, brush_amt=1.6, rough0=0.46, grain_amt=1.0, age=1.0,
                           wood=(0.33, 0.21, 0.17), chip_at=3.0),
        Concrete=concrete, Tile=tile_floor, Metal=metal)
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []

    for name in argv or jobs:
        jobs[name]()


if __name__ == "__main__":
    main()
