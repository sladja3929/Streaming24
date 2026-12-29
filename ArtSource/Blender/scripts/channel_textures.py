"""어항 바닥재·새 모이 알갱이 타일과 수초 잎 텍스처를 계산해 만든다 (Blender 4.5 헤드리스의 numpy만 사용).

    blender.exe -b --python ArtSource/Blender/scripts/channel_textures.py -- [grains|leaves|moon]

- grains: ArtSource/Blender/textures/grain_<이름>_color|normal|rough.png. 이어지는 타일, 노멀은 GL 방향 (Blender 재질의 재료)
          gravel(강자갈 0.20 m), soil(수초용 흙 0.16 m), seed(해바라기·기장·옥수수 0.16 m)
          seed는 UE에서도 타일로 쓰므로 ArtSource/Export/BirdSeed/T_BirdSeed_BC/_N/_ORM.png(DirectX 노멀)로도 저장
- moon: ArtSource/Export/Aquarium_T3/T_AquaMoon_BC.png. 달 모양 등의 구 전개도 (3단계 어항)
- leaves: ArtSource/Export/AquaPlants/T_AquaPlants_BC/_N/_ORM.png. 가로 8칸, 한 칸이 잎 하나(아래가 잎자루). 칸 번호는 LEAF
"""
import math, os, sys

import bpy
import numpy as np

ROOT = "D:/unreal/Streaming24/ArtSource"
TEX = f"{ROOT}/Blender/textures"
LEAF = ("ribbon", "carpet", "stem", "red", "broad", "sword", "moss", "bonsai")


def save(path, rgb):
    """rgb는 저장할 값 그대로(색은 sRGB)"""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    h, w = rgb.shape[:2]
    im = bpy.data.images.new("tmp", w, h, alpha=False)
    im.colorspace_settings.name = "Non-Color"
    px = np.ones((h, w, 4), np.float32)
    px[..., :3] = np.clip(rgb, 0, 1)
    im.pixels.foreach_set(px.ravel())
    im.filepath_raw, im.file_format = path, "PNG"
    im.save()
    bpy.data.images.remove(im)
    print("saved", path)


def srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c < 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def normal(h, px_m, wrap=True, flip=False):
    """높이(m) → 노멀. px_m: 1 m당 픽셀. 행은 아래에서 위로"""
    if wrap:
        dx, dy = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2, (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2
    else:
        dy, dx = np.gradient(h)

    n = np.stack([-dx * px_m, -dy * px_m, np.ones_like(h)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)

    if flip:
        n[..., 1] *= -1

    return n * 0.5 + 0.5


def tile_noise(size, cells, rng, octaves=4):
    out, amp = np.zeros((size, size), np.float32), 1.0

    for _ in range(octaves):
        g = rng.random((cells, cells))
        t = np.arange(size) * cells / size
        i, f = t.astype(int), t % 1.0
        f = f * f * (3 - 2 * f)
        a, b = g[i][:, i], g[i][:, (i + 1) % cells]
        c, d = g[(i + 1) % cells][:, i], g[(i + 1) % cells][:, (i + 1) % cells]
        out += amp * ((a * (1 - f) + b * f) * (1 - f[:, None]) + (c * (1 - f) + d * f) * f[:, None])
        amp *= 0.5
        cells *= 2

    return (out - out.min()) / (out.max() - out.min())


#새 모이는 햇빛에서 하얗게 뜨지 않게 가장 밝은 색도 sRGB 0.52 안쪽 (ArtGuide "UE5 임포트")
#종류: (비율, 길이 최소·최대 m, 폭/길이, 색 목록, 무늬, 거칠기)
GRAINS = dict(
    gravel=(0.20, 5200, [(1.0, 0.0045, 0.0105, 0.76, [(0.34, 0.27, 0.19), (0.24, 0.20, 0.155), (0.42, 0.35, 0.26), (0.17, 0.15, 0.13), (0.30, 0.20, 0.13), (0.47, 0.43, 0.36)], "speck", 0.55)]),
    soil=(0.16, 9000, [(1.0, 0.0024, 0.0046, 0.88, [(0.045, 0.031, 0.022), (0.034, 0.024, 0.018), (0.060, 0.042, 0.029), (0.026, 0.020, 0.016)], "speck", 0.85)]),
    seed=(0.16, 9000, [(0.10, 0.0090, 0.0120, 0.50, [(0.030, 0.027, 0.025), (0.042, 0.036, 0.032)], "stripe", 0.55),
                       (0.66, 0.0024, 0.0032, 0.92, [(0.190, 0.112, 0.036), (0.205, 0.138, 0.054), (0.160, 0.066, 0.022)], "plain", 0.45),
                       (0.14, 0.0050, 0.0080, 0.72, [(0.215, 0.100, 0.014), (0.225, 0.125, 0.030), (0.190, 0.140, 0.064)], "speck", 0.60),
                       (0.10, 0.0065, 0.0085, 0.48, [(0.205, 0.168, 0.118), (0.175, 0.138, 0.092)], "plain", 0.50)]))


def make_grains(name, size=1024):
    """타원 알갱이를 무작위로 겹쳐 놓고 위에서 본 색·높이"""
    rng = np.random.default_rng(11)
    tile, count, kinds = GRAINS[name]
    px = size / tile
    H = np.full((size, size), -1.0, np.float32)
    C = np.zeros((size, size, 3), np.float32)
    R = np.full((size, size), 0.9, np.float32)
    grime = tile_noise(size, 48, rng, 3)
    top = sum(q[0] * q[2] for q in kinds) / sum(q[0] for q in kinds)      #작은 알갱이도 큰 것 위에 얹히게 쌓이는 높이는 종류와 무관하게 줌

    for i in range(count):
        q, k = rng.random(), 0

        while k < len(kinds) - 1 and q > kinds[k][0]:
            q -= kinds[k][0]
            k += 1

        _, lo, hi, asp, cols, pat, rough = kinds[k]
        a = rng.uniform(lo, hi) / 2 * px
        b = a * asp * rng.uniform(0.85, 1.12)
        cx, cy, t = rng.random() * size, rng.random() * size, rng.random() * math.tau
        m = int(a) + 2
        ix, iy = np.arange(int(cx) - m, int(cx) + m + 1), np.arange(int(cy) - m, int(cy) + m + 1)
        X, Y = np.meshgrid(ix - cx, iy - cy)
        u, v = (X * math.cos(t) + Y * math.sin(t)) / a, (-X * math.sin(t) + Y * math.cos(t)) / b

        if pat == "stripe":                              #해바라기씨: 한쪽 끝이 뾰족함
            v = v / np.clip(1.0 - 0.42 * np.clip(u, -1, 1), 0.4, 1.4)
        elif pat == "speck":                             #모난 알갱이
            w = 1.0 + 0.11 * np.sin(np.arctan2(v, u) * 3 + rng.random() * 6) + 0.06 * np.sin(np.arctan2(v, u) * 5 + rng.random() * 6)
            u, v = u * w, v * w

        d = u * u + v * v
        inside = d < 1.0
        tilt = (u * rng.uniform(-1, 1) + v * rng.uniform(-1, 1)) * 0.16 * b
        z = (rng.random() * 0.9 * top * px + b * np.sqrt(np.clip(1 - d, 0, 1)) * 0.85 + tilt + i / count * top * px * 0.8) / px
        yy, xx = iy % size, ix % size
        sub = H[np.ix_(yy, xx)]
        win = inside & (z > sub)

        if not win.any():
            continue

        col = np.array(cols[rng.integers(len(cols))]) * rng.uniform(0.75, 1.22)
        c = np.broadcast_to(col, (*d.shape, 3)).copy()

        if pat == "stripe":
            s = np.clip((np.cos(np.clip(v, -1, 1) * math.pi * 2.0 + math.pi) - 0.62) * 4.0, 0, 1) * np.clip((0.96 - np.abs(u)) * 5, 0, 1)
            c = c * (1 - s[..., None]) + np.array((0.52, 0.47, 0.39)) * s[..., None]

        g = grime[np.ix_(yy, xx)]
        c *= (0.80 + 0.4 * g[..., None]) if pat == "speck" else (0.92 + 0.16 * g[..., None])
        sub[win] = z[win]
        H[np.ix_(yy, xx)] = sub
        cs, rs = C[np.ix_(yy, xx)], R[np.ix_(yy, xx)]
        cs[win], rs[win] = c[win], rough
        C[np.ix_(yy, xx)], R[np.ix_(yy, xx)] = cs, rs

    H = np.maximum(H, 0.0)
    #틈이 어두워지는 정도: 주변 평균보다 낮은 만큼
    blur = H.copy()

    for r in (2, 4, 8, 12):
        blur = (blur + np.roll(blur, r, 0) + np.roll(blur, -r, 0) + np.roll(blur, r, 1) + np.roll(blur, -r, 1)) / 5

    ao = np.clip(1.0 - np.clip(blur - H, 0, None) / (top * 0.42), 0.12, 1.0)
    C = C * (0.35 + 0.65 * ao[..., None])
    rough = np.clip(R + (grime - 0.5) * 0.12, 0, 1)
    save(f"{TEX}/grain_{name}_color.png", srgb(C))
    save(f"{TEX}/grain_{name}_normal.png", normal(H * 0.75, px))
    save(f"{TEX}/grain_{name}_rough.png", np.repeat(rough[..., None], 3, -1))

    if name == "seed":
        out = f"{ROOT}/Export/BirdSeed/T_BirdSeed"
        save(f"{out}_BC.png", srgb(C))
        save(f"{out}_N.png", normal(H * 0.75, px, flip=True))
        save(f"{out}_ORM.png", np.stack([ao, rough, np.zeros_like(ao)], -1))


#잎 색 (자루 쪽, 끝 쪽), 잎맥 수, 잎맥 밝기, 거칠기
LEAVES = dict(ribbon=((0.060, 0.120, 0.022), (0.115, 0.215, 0.040), 0, 0.10, 0.45), carpet=((0.050, 0.120, 0.020), (0.130, 0.270, 0.045), 0, 0.08, 0.50),
              stem=((0.070, 0.150, 0.028), (0.160, 0.290, 0.055), 6, 0.10, 0.48), red=((0.230, 0.085, 0.040), (0.420, 0.070, 0.055), 6, 0.12, 0.48),
              broad=((0.026, 0.070, 0.018), (0.045, 0.115, 0.028), 8, 0.12, 0.34), sword=((0.052, 0.120, 0.024), (0.085, 0.185, 0.036), 5, 0.14, 0.42),
              moss=((0.030, 0.062, 0.012), (0.095, 0.170, 0.030), 3, 0.05, 0.75), bonsai=((0.030, 0.070, 0.018), (0.070, 0.150, 0.034), 5, 0.08, 0.55))


def make_leaves(w=256, h=1024):
    rng = np.random.default_rng(5)
    BC, NN, ORM = [], [], []
    u = np.linspace(-1, 1, w)[None, :]
    v = np.linspace(0, 1, h)[:, None]
    noise = tile_noise(1024, 6, rng, 6)

    for i, name in enumerate(LEAF):
        base, tip, veins, gain, rough = LEAVES[name]
        n = np.roll(noise, i * 131, 1)[:, :w]
        fine = np.roll(noise, i * 77, 0)[::-1, w:2 * w]
        c = np.array(base) * (1 - v[..., None]) + np.array(tip) * v[..., None]
        mid = np.exp(-(u / 0.055) ** 2) * (1 - 0.6 * v)
        lat = np.zeros((h, w))

        if veins:                                        #가운데에서 비스듬히 뻗는 잎맥
            ph = (v * veins * 1.6 - np.abs(u) * 0.75) % 1.0
            lat = np.exp(-((ph - 0.5) / 0.055) ** 2) * np.clip(1 - np.abs(u) ** 3, 0, 1)
        else:                                            #나란한 잎맥
            lat = np.clip(np.cos(u * math.pi * 7) - 0.75, 0, 1) * 1.6 * np.ones((h, 1))

        c = c * (0.72 + 0.56 * n[..., None]) * (1 + gain * 1.6 * lat[..., None] + gain * 3.0 * mid[..., None])
        spot = np.clip((fine - 0.70) * 5, 0, 1)[..., None] * (0.35 if name in ("broad", "sword", "ribbon") else 0.15)
        c = c * (1 - spot) + np.array((0.075, 0.060, 0.020)) * spot
        c *= (1 - 0.25 * np.abs(u) ** 6)[..., None]
        H = 0.0012 * (-0.55 * np.exp(-(u / 0.09) ** 2) - 0.25 * lat + 0.35 * n)
        BC.append(srgb(c))
        NN.append(normal(H, w / 0.03, wrap=False, flip=True))
        ORM.append(np.stack([np.ones((h, w)), np.clip(rough + (fine - 0.5) * 0.2, 0, 1), np.zeros((h, w))], -1))

    out = f"{ROOT}/Export/AquaPlants/T_AquaPlants"
    save(f"{out}_BC.png", np.concatenate(BC, 1))
    save(f"{out}_N.png", np.concatenate(NN, 1))
    save(f"{out}_ORM.png", np.concatenate(ORM, 1))


def make_moon(w=1024, h=512):
    """달 표면 밝기. 구의 위도·경도 전개도라 구 위의 점에서 계산해 이음매가 없음"""
    rng = np.random.default_rng(17)
    lon, lat = np.meshgrid((np.arange(w) + 0.5) / w * math.tau, ((np.arange(h) + 0.5) / h - 0.5) * math.pi)
    P = np.stack([np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)], -1)
    wob = np.zeros((h, w))

    for i in range(60):                                  #여러 방향의 물결을 겹친 얼룩
        d = rng.normal(size=3)
        f = 2.0 * 1.09 ** i
        wob += np.sin(P @ (d / np.linalg.norm(d)) * f + rng.random() * 6.28) / f ** 0.75

    wob /= np.abs(wob).max()
    v = 0.86 + 0.10 * wob

    for _ in range(9):                                   #어두운 바다
        c = rng.normal(size=3)
        c /= np.linalg.norm(c)
        r = rng.uniform(0.22, 0.55)
        dist = np.arccos(np.clip(P @ c, -1, 1)) + wob * 0.16
        v -= 0.24 * np.clip((r - dist) / 0.10, 0, 1)

    for _ in range(150):                                 #밝은 테를 두른 구덩이
        c = rng.normal(size=3)
        c /= np.linalg.norm(c)
        r = 0.022 + 0.13 * rng.random() ** 4
        q = np.arccos(np.clip(P @ c, -1, 1)) / r
        v += 0.13 * np.exp(-((q - 1.0) / 0.16) ** 2) - 0.10 * np.clip((0.95 - q) * 5, 0, 1)

    v = np.clip(v, 0.30, 1.0)
    save(f"{ROOT}/Export/Aquarium_T3/T_AquaMoon_BC.png", srgb(v[..., None] ** 2.8 * np.array((1.0, 0.93, 0.80))))


if __name__ == "__main__":
    want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []

    if not want or "grains" in want:
        for key in GRAINS:
            make_grains(key)

    if not want or "leaves" in want:
        make_leaves()

    if not want or "moon" in want:
        make_moon()
