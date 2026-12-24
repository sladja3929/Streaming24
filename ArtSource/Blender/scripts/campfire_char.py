"""숯이 된 장작의 표면 무늬를 계산한다 (numpy만 사용, campfire_props.py가 불러 씀).

실제 숯은 결 방향으로 길고 깊은 틈이 먼저 나고, 그 사이를 짧은 가로 틈이 벽돌처럼 어긋나게 끊어 네모꼴 조각이 된다.
- side(): 옆면. 가로 u = 결 방향(m), 세로 v = 결에 수직인 표면 거리(m)
- end(): 절단면. 심 기준 단면 좌표(반지름 대비 -EXTENT ~ EXTENT). 심에서 뻗는 방사 틈과 나이테 방향으로 끊긴 틈
반환: color(선형 RGB), detail(노멀 기울기 u·v, 거칠기), mask(틈 0–1, 재가 앉는 정도, 높이 0–1)

혼자 실행하면 확인용 PNG를 남긴다: <Blender>/4.5/python/bin/python.exe campfire_char.py <출력 폴더>
"""
import numpy as np

SIZE_U, SIZE_V, PX = 0.40, 1.05, 4000                    #옆면 크기(m)와 해상도(px/m)
EXTENT, END_PX, END_RADIUS = 1.2, 1024, 0.06             #절단면 범위(반지름 대비), 해상도, 기준 반지름(m)


def _noise(rng, shape, cells):
    """격자 난수를 부드럽게 보간한 -1~1 잡음. cells: 축별 칸 수"""
    grid = rng.uniform(-1.0, 1.0, (int(cells[0]) + 2, int(cells[1]) + 2)).astype(np.float32)

    for axis in (0, 1):
        p = (np.arange(shape[axis]) + 0.5) / shape[axis] * int(cells[axis])
        i = p.astype(np.int64)
        f = (p - i).astype(np.float32)
        f = f * f * (3.0 - 2.0 * f)
        f = f[:, None] if axis == 0 else f[None, :]
        grid = np.take(grid, i, axis) * (1.0 - f) + np.take(grid, i + 1, axis) * f

    return grid


def _step(x, a, b):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def _cuts(rng, total, lo, hi):
    """간격이 lo–hi에서 고르지 않은 경계 위치"""
    out = [-hi]

    while out[-1] < total + hi:
        out.append(out[-1] + lo * (hi / lo) ** rng.random())

    return np.array(out)


def _blocks(along, across, cols, col_width, cuts, cut_width):
    """세로 틈(cols)과 열마다 다른 가로 틈(cuts)에서 떨어진 거리. 음수는 틈 안쪽.
    반환: (세로 틈까지, 가로 틈까지, 열 번호, 조각 번호, 열 안의 위치 0–1)"""
    c = np.clip(np.searchsorted(cols, across), 1, len(cols) - 1)
    lo, hi = cols[c - 1], cols[c]
    d_col = np.minimum(across - lo - col_width(c - 1), hi - across - col_width(c))
    offset = 10.0 * np.arange(len(cols))
    table = np.concatenate([offset[i] + cuts[i] for i in range(len(cols))])
    q = offset[c] + np.clip(along, cuts[0][0] + 0.02, 5.0)
    b = np.clip(np.searchsorted(table, q), 1, len(table) - 1)
    d_cut = np.minimum(q - table[b - 1] - cut_width[b - 1], table[b] - q - cut_width[b])
    return d_col, d_cut, c, b, (across - lo) / (hi - lo)


def _pack(height, crack, tone, fibre, ash, step, seed_rng):
    """높이(m)에서 노멀 기울기를 구하고 색·재를 정리"""
    gv, gu = np.gradient(height, step)
    dark, light = np.array((0.011, 0.0095, 0.0085)), np.array((0.105, 0.083, 0.066))
    mixv = np.clip(0.4 * tone + 0.6 * (fibre * 0.6 + 0.5), 0.0, 1.0)[..., None]
    color = (dark + (light - dark) * mixv ** 1.6) * (1.0 - 0.93 * crack[..., None])
    rough = np.clip(0.62 + 0.2 * tone - 0.1 * fibre + 0.2 * crack, 0.0, 1.0)
    lo, hi = np.percentile(height, (0.5, 99.5))
    detail = np.stack((-gu, -gv, rough), -1)
    mask = np.stack((crack, np.clip(ash, 0.0, 1.0), np.clip((height - lo) / (hi - lo), 0.0, 1.0)), -1)
    return dict(color=color.astype(np.float32), detail=detail.astype(np.float32), mask=mask.astype(np.float32))


def side(seed=7):
    rng = np.random.default_rng(seed)
    shape = (int(SIZE_V * PX), int(SIZE_U * PX))
    u = ((np.arange(shape[1]) + 0.5) / PX)[None, :]
    v = ((np.arange(shape[0]) + 0.5) / PX)[:, None]

    def n(cu, cv):
        return _noise(rng, shape, (SIZE_V / cv, SIZE_U / cu))

    #결이 완만하게 흐르고 옹이 둘레에서 휘어짐
    across = v + 0.0045 * n(0.13, 0.05) + 0.0016 * n(0.035, 0.018) + 0.0004 * n(0.007, 0.006)
    knot = np.zeros(shape, np.float32)

    for _ in range(9):
        ku, kv, kr = rng.uniform(0.05, 0.35), rng.uniform(0.03, SIZE_V - 0.03), rng.uniform(0.008, 0.013)
        g = np.exp(-((u - ku) / (2.0 * kr)) ** 2 - ((v - kv) / (1.4 * kr)) ** 2)
        across = across - 0.8 * (v - kv) * g
        knot = np.maximum(knot, np.exp(-(((u - ku) / kr) ** 2 + ((v - kv) / (0.8 * kr)) ** 2) ** 2))

    along = u + 0.0022 * n(0.02, 0.012) + 0.0007 * n(0.004, 0.004)
    cols = _cuts(rng, SIZE_V, 0.007, 0.019)
    slope = rng.uniform(-0.42, 0.42, len(cols))
    #세로 틈의 폭은 길이를 따라 벌어졌다 닫힘
    main = (rng.random((len(cols), 1)) < 0.34) * 1.0                              #깊은 틈 몇 줄과, 끊겼다 이어지는 가는 틈
    width = _noise(rng, (len(cols), shape[1]), (len(cols), 11))
    width = main * (0.0016 + 0.0011 * width) + (1.0 - main) * (-0.0001 + 0.0007 * width)
    ui = np.broadcast_to(np.arange(shape[1])[None, :], shape)
    #가로 틈은 이웃한 몇 열을 함께 가로지르고, 열마다 조금씩 어긋나거나 한둘 빠짐
    cuts, cut_width, left = [], [], 0

    for _ in cols:
        if left == 0:
            left = rng.integers(3, 8)
            base = _cuts(rng, SIZE_U, 0.011, 0.034)
            base_width = 0.0001 + 0.0018 * rng.random(len(base)) ** 1.7

        left -= 1
        keep = rng.random(len(base)) < 0.78
        keep[[0, 1, -1]] = True
        cuts.append(np.sort(base + rng.normal(0.0, 0.0014, len(base)))[keep])
        cut_width.append(np.clip(base_width * rng.uniform(0.6, 1.3, len(base)), 0.00005, None)[keep])

    cut_width = np.concatenate(cut_width)
    c0 = np.clip(np.searchsorted(cols, across), 1, len(cols) - 1)
    along = along + slope[c0] * (across - cols[c0 - 1]) + 0.0016 * n(0.008, 0.005)
    d_col, d_cut, c, b, frac = _blocks(along, across, cols, lambda i: width[i, ui], cuts, cut_width)
    #조각의 귀퉁이를 둥글게 깎고 가장자리를 조금 뜯긴 듯하게
    corner = 0.0021
    edge = corner - np.hypot(np.clip(corner - d_col, 0, None), np.clip(corner - d_cut, 0, None)) + 0.00035 * n(0.003, 0.002)

    rnd = rng.random((4, len(cut_width) + 1))
    tone = rnd[0][b]
    #조각 안의 얕은 실금: 결 방향 하나
    split = np.abs(frac - (0.3 + 0.4 * rnd[1][b])) * (cols[c] - cols[c - 1])
    hair = (rnd[2][b] > 0.45) * (1.0 - _step(split, 0.0, 0.00045)) * _step(n(0.02, 0.01), -0.3, 0.3)

    #섬유 결: 굵은 골과 가는 줄
    fibre = np.clip(0.75 * n(0.03, 0.0013) + 0.6 * n(0.014, 0.0006), -1.0, 1.0)
    groove = _step(n(0.02, 0.0011), 0.35, 0.8)
    grit = n(0.0016, 0.001)
    face = 1.0 - np.exp(-np.clip(edge, 0, None) / 0.0010)
    crack = 1.0 - _step(edge, -0.0002, 0.0005)
    #면은 가운데가 완만하게 볼록
    dome = 1.0 - np.exp(-np.clip(np.minimum(d_col, d_cut), 0, None) / 0.004)
    height = (0.0034 * face + 0.0019 * dome + 0.0008 * (rnd[3][b] - 0.5) * face + 0.0004 * fibre * face - 0.0005 * groove * face
              + 0.00007 * grit - 0.0005 * hair - 0.0009 * knot * (0.5 + 0.5 * np.sin(12.0 * knot)))
    #재는 면에 얇게, 모서리에 조금 더 두껍게 앉음
    rim = np.exp(-((edge - 0.0012) / 0.0009) ** 2)
    ash = 0.52 + 0.24 * n(0.03, 0.02) + 0.12 * n(0.006, 0.003) + 0.24 * fibre + 0.14 * (tone - 0.5) + 0.14 * rim
    ash = ash * (1.0 - crack) * (1.0 - 0.5 * hair) * (1.0 - 0.6 * groove)
    return _pack(height, np.maximum(crack, np.maximum(0.45 * hair, 0.3 * groove)), tone, fibre, ash, 1.0 / PX, rng)


def end(seed=17):
    rng = np.random.default_rng(seed)
    shape = (END_PX, END_PX)
    axis = ((np.arange(END_PX) + 0.5) / END_PX * 2.0 - 1.0) * EXTENT
    y, z = axis[None, :], axis[:, None]
    r = np.sqrt(y * y + z * z) + 1e-5
    lobe = _noise(rng, shape, (5, 5))
    #±π 이음매가 보이지 않게 흔들림은 그 둘레에서 0으로 줄임
    theta = np.arctan2(z, y)
    theta = theta + (0.12 * lobe + 0.035 * _noise(rng, shape, (26, 26)) + 0.012 * _noise(rng, shape, (90, 90))) * _step(np.pi - np.abs(theta), 0.0, 0.3)
    ring_r = r * (1.0 + 0.05 * _noise(rng, shape, (4, 4)))

    #방사 틈: 바깥으로 갈수록 벌어지고 일부는 중간에서 시작
    cols = np.cumsum(rng.uniform(0.13, 0.42, 24))
    cols = np.concatenate(((-np.pi,), cols / cols[-1] * 2.0 * np.pi - np.pi))
    start = np.where(rng.random(len(cols)) < 0.35, 0.02, rng.uniform(0.25, 0.75, len(cols)))
    wide = rng.uniform(0.15, 1.0, len(cols)) ** 1.5
    start[-1], wide[-1] = start[0], wide[0]
    theta = np.clip(theta, -np.pi + 1e-6, np.pi - 1e-6)
    i = np.clip(np.searchsorted(cols, theta), 1, len(cols) - 1)

    def to_crack(k):
        opened = _step(ring_r, start[k], start[k] + 0.18)
        return np.abs(theta - cols[k]) * r - (0.003 + 0.025 * wide[k] * r) * opened + 0.3 * (1.0 - opened)

    d_col = np.minimum(to_crack(i - 1), to_crack(i)) * END_RADIUS
    cuts = [_cuts(rng, 1.4, 0.2, 0.7) for _ in cols]
    cut_width = 0.002 + 0.008 * rng.random(sum(len(c) for c in cuts)) ** 2.0
    _, d_cut, _, b, _ = _blocks(ring_r + 0.03 * _noise(rng, shape, (14, 14)), theta, cols, lambda k: 0.0 * theta, cuts, cut_width)
    d_cut = d_cut * END_RADIUS
    rnd = rng.random((2, len(cut_width) + 1))
    tone = 0.5 + (rnd[0][b] - 0.5) * _step(ring_r, 0.4, 0.8) * 0.5
    rings = np.sin(ring_r * 95.0 + 2.0 * lobe + 1.5 * _noise(rng, shape, (9, 9)))
    fibre = 0.35 * rings + 0.5 * _noise(rng, shape, (150, 150))
    face = (1.0 - np.exp(-np.clip(d_col, 0, None) / 0.0013)) * (1.0 - 0.6 * np.exp(-np.clip(d_cut, 0, None) / 0.0008))
    crack = np.maximum(1.0 - _step(d_col, -0.0001, 0.0006), 0.75 * (1.0 - _step(d_cut, -0.0001, 0.0004)))
    height = 0.0032 * face + 0.0005 * (rnd[1][b] - 0.5) * face * _step(ring_r, 0.4, 0.8) + 0.00012 * fibre
    ash = (0.62 + 0.25 * _noise(rng, shape, (7, 7)) + 0.12 * _noise(rng, shape, (40, 40)) + 0.07 * rings + 0.2 * (tone - 0.5)) * (1.0 - crack)
    return _pack(height, crack, tone, fibre, ash, 2.0 * EXTENT * END_RADIUS / END_PX, rng)


def write_png(path, rgb):
    """0–1 RGB 배열을 8비트 PNG로 저장. 배열의 첫 줄이 그림 아래쪽"""
    import struct
    import zlib

    a = (np.clip(rgb[::-1], 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8)
    h, w = a.shape[:2]
    raw = np.concatenate((np.zeros((h, 1), np.uint8), a.reshape(h, -1)), 1).tobytes()

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 3))
                + chunk(b"IEND", b""))


def preview(maps):
    """비스듬한 빛 하나로 본 모습. 오른쪽은 재가 앉은 상태"""
    d = maps["detail"]
    n = np.stack((d[..., 0], d[..., 1], np.ones(d.shape[:2])), -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    light = np.array((-0.45, 0.55, 0.7))
    shade = np.clip(n @ (light / np.linalg.norm(light)), 0.0, 1.0)[..., None] * 1.5 + 0.12
    b = maps["mask"][..., 1:2]
    ash = np.clip((b - 0.3) / 0.5, 0.0, 1.0) * (1.0 - 0.85 * maps["mask"][..., :1])
    ashed = maps["color"] * (1.0 - ash) + (np.array((0.07, 0.055, 0.045)) + np.array((0.24, 0.23, 0.22)) * b) * ash
    return [np.clip(c * shade, 0.0, 1.0) ** (1.0 / 2.2) for c in (maps["color"] * 1.6, ashed)]


if __name__ == "__main__":
    import sys

    s, e = side(), end()
    a, b = preview(s)
    write_png(f"{sys.argv[1]}/char_side.png", np.concatenate((a[:1000, :1200], b[:1000, :1200]), 1))
    a, b = preview(e)
    write_png(f"{sys.argv[1]}/char_end.png", np.concatenate((a, b), 1))
