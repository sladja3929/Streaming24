"""은하수 띠 텍스처를 직접 계산해 굽는다(외부 사진 없음).
가로 = 은하 경도 360도(가운데가 은하 중심), 세로 = 은하 위도 ±45도. 별빛(원반+팽대부+별구름)을 먼지가 가리는 양으로 어두운 띠를 만든다.
Blender에 들어 있는 python으로 실행(약 1분 40초). 인자는 출력 경로: python sky_milkyway_bake.py ArtSource/Export/MilkyWay/T_Sky_MilkyWay_BC.png
UE에서는 재질 M_GoodSky_StarField의 S24_StarField 노드(코드: sky_starfield.hlsl)가 읽는다"""
import sys, zlib, struct
import numpy as np
W, H = 4096, 1024
L = ((np.arange(W) + 0.5) / W - 0.5) * 2 * np.pi
B = (0.5 - (np.arange(H) + 0.5) / H) * np.pi / 2
l, b = np.meshgrid(L.astype(np.float32), B.astype(np.float32))
P = np.stack([np.cos(b) * np.cos(l), np.cos(b) * np.sin(l), np.sin(b)], -1).astype(np.float32)


def noise(p, seed):
    #3차원 기울기 노이즈, 대략 -1~1
    i = np.floor(p).astype(np.int32); f = p - i
    u = f * f * f * (f * (f * 6 - 15) + 10)
    r = np.random.default_rng(seed)
    perm = r.permutation(256).astype(np.int32); perm = np.concatenate([perm, perm, perm])
    g = r.normal(size=(256, 3)).astype(np.float32); g /= np.linalg.norm(g, axis=1, keepdims=True)
    out = 0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                k = perm[perm[perm[(i[..., 0] + dx) & 255] + ((i[..., 1] + dy) & 255)] + ((i[..., 2] + dz) & 255)]
                G = g[k]
                d = G[..., 0] * (f[..., 0] - dx) + G[..., 1] * (f[..., 1] - dy) + G[..., 2] * (f[..., 2] - dz)
                out = out + d * (u[..., 0] if dx else 1 - u[..., 0]) * (u[..., 1] if dy else 1 - u[..., 1]) * (u[..., 2] if dz else 1 - u[..., 2])
    return out * 1.6


def fbm(p, f, n, seed, gain=0.55, ridge=False):
    s = 0; a = 1; t = 0
    for o in range(n):
        v = noise(p * f + 13.7 * o, seed + o)
        s = s + a * ((1 - 2.2 * np.abs(v)) if ridge else v); t += a; a *= gain; f *= 2.03
    return s / t


deg = np.pi / 180
c = np.exp(-(l / (55 * deg)) ** 2)            #중심 쪽일수록 밝고 두꺼움
warp = np.stack([fbm(P, 5, 3, 100 + 10 * k) for k in range(3)], -1)
Q = P + 0.035 * warp
b0 = b + 0.030 * fbm(P, 2.2, 3, 200)          #띠가 자로 그은 듯 곧지 않게
clouds = fbm(Q, 6, 7, 300, 0.60)
thin = np.exp(-np.abs(b0) / (5.5 * deg)) * (0.30 + 0.75 * c)
halo = np.exp(-(b0 / (17 * deg)) ** 2) * (0.05 + 0.13 * c)
bulge = np.exp(-(l / (13 * deg)) ** 2 - (b0 / (8.5 * deg)) ** 2) * 0.85
light = (thin * np.exp(1.1 * clouds) + halo * np.exp(0.7 * clouds) + bulge * np.exp(0.7 * clouds))
#먼지: 얇은 층에 가는 줄기가 얽힘. 중심에서 한쪽(경도 +)으로 갈라진 큰 골
ridge = fbm(Q, 7, 7, 400, 0.62, True)
lump = fbm(Q, 4, 6, 500, 0.6)
rift = np.exp(-((b0 - 1.8 * deg - 0.05 * np.sin(l * 2.3)) / (3.6 * deg)) ** 2) * np.exp(-((l - 28 * deg) / (50 * deg)) ** 2)
layer = np.exp(-(b0 / (6.5 * deg)) ** 2) * (0.35 + 0.65 * c)
wisps = np.exp(-(b0 / (13 * deg)) ** 2) * c
tau = 2.6 * rift * np.clip(0.55 + 1.5 * lump + 0.5 * ridge, 0, None) + 2.4 * layer * np.clip(ridge * 1.3 + lump * 0.9 - 0.12, 0, None) + 1.1 * wisps * np.clip(ridge * 1.4 + lump - 0.35, 0, None)
warm = np.clip(np.exp(-(l / (38 * deg)) ** 2) * np.exp(-(b0 / (14 * deg)) ** 2), 0, 1)[..., None]
col = np.array([0.72, 0.84, 1.0]) * (1 - warm) + np.array([1.0, 0.86, 0.68]) * warm
img = light[..., None] * col * np.exp(-tau[..., None] * np.array([0.80, 1.0, 1.28]))
#가려지지 않은 별빛의 잔 알갱이(눈에 하나하나 보이지 않는 별)
r = np.random.default_rng(9)
grain = r.gamma(2.2, 1 / 2.2, size=(H, W)).astype(np.float32)
img *= (0.80 + 0.20 * grain)[..., None]
#위아래 가장자리는 완전한 0으로
img *= np.clip((np.pi / 4 - np.abs(b)) / (14 * deg), 0, 1)[..., None] ** 1.5
#밝은 별구름이 하얗게 날아가지 않게 눌러 줌
img = 1 - np.exp(-1.6 * img / np.percentile(img, 99.5))
img = np.clip(img, 0, 1)
srgb = np.where(img <= 0.0031308, img * 12.92, 1.055 * img ** (1 / 2.4) - 0.055)
out = (srgb * 255 + r.random(srgb.shape)).clip(0, 255).astype(np.uint8)


def png(path, a):
    raw = b''.join(b'\0' + row.tobytes() for row in a)
    ch = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + ch(b'IHDR', struct.pack('>IIBBBBB', a.shape[1], a.shape[0], 8, 2, 0, 0, 0)) + ch(b'IDAT', zlib.compress(raw, 6)) + ch(b'IEND', b''))


png(sys.argv[1], out)
