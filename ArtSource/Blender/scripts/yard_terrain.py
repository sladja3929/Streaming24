"""Main 레벨 지형 데이터 생성 (높이맵, 레이어 웨이트맵, 폴리지·울타리 배치 JSON)

실행: "C:/Program Files/Blender Foundation/Blender 4.5/blender.exe" -b --python ArtSource/Blender/scripts/yard_terrain.py
(numpy가 필요해서 Blender 내장 Python으로 돌린다. bpy는 미리보기 PNG 저장에만 쓴다)

배치 개념: 숲 가장자리에 붙은 집. 북·서쪽은 숲(모닥불 방송 카메라 배경), 남·동쪽은 초지가 열리고
멀리 수목선이 있다. 대문 앞으로 시골길이 지나가 서쪽은 숲으로, 동쪽은 초지 너머로 이어진다.

좌표: 집 좌표(m, +X 동, +Y 북) → UE (x*100, -y*100) cm
산출물: ArtSource/Export/Landscape/
  Main_height.r16            16비트 LE, 1009x1009, 32768 = Z 0, 1단위 = 100/128 cm (scale_z 100)
  Main_Grass.r8, Main_Ground.r8   8비트 웨이트, 합 255
  foliage_<키>.json          [x, y, z, pitch, yaw, roll, scale] (UE cm, 도)
  fence_<메시>.json          통나무 울타리 기둥·가로대 인스턴스 (형식은 foliage와 같음)
  fence.json                 대문 위치, 기둥 좌표, 조각 수 요약
  layout.json                모닥불·대문·길 위치 (UE 반영 스크립트가 읽음)
  preview.png                높이·레이어·나무 위치 확인용
UE 반영은 WorkData/Environment/tools/apply_terrain.py (ap_toolset LevelEditTools 사용).
"""
import json
import math
import os

import numpy as np

OUT = "D:/unreal/Streaming24/ArtSource/Export/Landscape"
N = 1009                      # 8 컴포넌트 x 2 섹션 x 63 쿼드 + 1
ORIGIN = (-50000.0, -51000.0)  # 정점 (0, 0)의 UE 좌표(cm)
STEP = 100.0                  # 정점 간격(cm)
SEED = 24

SPAN = 2.4                    # 울타리 한 구간 길이(m)
YARD_C = (6.0, 6.5)

# 울타리 윤곽 조절점(집 좌표 m). 남쪽 대문에서 시작해 서 → 북 → 동으로 돈다.
# 닫힌 곡선으로 이은 뒤 2.4 m 현으로 나눈다 (구간 수가 딱 떨어지도록 전체를 1~2% 늘이거나 줄임)
FENCE_CTRL = [
    (6.0, -13.8), (3.0, -13.7), (-3.8, -12.2), (-8.6, -6.0), (-10.8, 3.5), (-8.2, 13.0),
    (-3.4, 22.4), (5.5, 28.4), (15.5, 26.6), (22.6, 18.5), (24.4, 7.0), (21.4, -3.6),
    (15.2, -10.6), (9.0, -13.7),
]
GATE_X = 6.0                  # 대문 구간 중심(현관 정면)

CAMPFIRE = (8.9, 18.0)
# 모닥불 옆 장작 작업장의 밟힌 흙 (폭 m, 지나가는 점). 데크 길에서 갈라지는 샛길, 장작 보관함 앞, 절단목 더미 앞, 그루터기 쪽
WOODYARD_DIRT = [
    (1.5, [(9.0, 13.8), (10.8, 15.4), (13.0, 17.4)]),
    (1.9, [(11.3, 18.6), (11.3, 20.1)]),
    (1.7, [(12.9, 19.6), (14.5, 19.6)]),
    (1.9, [(13.1, 17.5), (12.2, 18.6), (11.3, 19.0)]),
    (2.0, [(13.1, 17.6), (13.7, 19.3)]),
]
# 장작 보관함, 절단목 받침 셋, 그루터기와 서는 곳, 그 사이의 바닥. 풀이 소품을 뚫고 나오지 않게 흙만 남긴다
PROP_FLOOR = [
    [(11.3, 18.7), (11.3, 20.5)],
    [(12.6, 20.1), (14.8, 20.1)],
    [(13.1, 17.5), (14.1, 17.5)],
    [(13.1, 17.5), (12.2, 19.2), (11.3, 19.2)],
    [(13.1, 17.5), (13.7, 20.1)],
    [(12.6, 19.4), (14.8, 19.4)],
    [(11.0, 16.6), (13.1, 17.0)],
]
STUMP = (13.1, 17.5)          # 장작 패는 그루터기. 둘레 흙 반경 약 1.5 m
DECK_STEP = (8.9, 10.9)       # 뒷데크 계단 아래
PORCH = (6.48, -2.6)
FEEDER = (12.5, -4.5)         # 새 모이대 제안 위치
TELESCOPE = (13.5, 8.9)       # 망원경 제안 위치
# 울타리 안의 나무는 FT_<종류>_Yard로 뿌린다. 플레이어가 닿는 곳이라 줄기 충돌이 켜진 폴리지 타입이다(숲의 _Near·_Far는 충돌 없음)
YARD_TREES = [(-5.6, -8.2, "Hemlock_E", 0.95)]      # 울타리 안 앞마당 구석의 나무
# 자리·방향을 손으로 정한 나무 (x, y, 종류, 크기, 방향(도), 묻힌 깊이(cm)). 난수를 쓰지 않아 넣고 빼도 다른 배치가 바뀌지 않는다
# 모닥불 옆 나무: 방송 카메라(모닥불 남동쪽 낮은 자리에서 올려다봄) 화면 오른쪽에 줄기와 수관이 걸린다. 모닥불에서 4.5 m, 숲 쪽 울타리에서 약 4.5 m 안쪽
FIXED_TREES = [(8.2, 22.4, "Hemlock_A", 0.9, 130.0, 10.0)]
# 어항 창(8.6, 3.45, 동향) 배경의 나무 (형식은 FIXED_TREES와 같음, FT_<종류>_Near로 뿌림). 울타리 밖이라 충돌이 없다
# 50~70 m의 두 무리는 창 가운데를 비워 두고, 망원경에서 본 꼭대기 높이각이 12도를 넘지 않게 키를 낮췄다
# 25 m쯤의 어린 나무 두 그루는 어항 창 오른쪽의 가까운 층이다. 망원경 화면 안이라 역시 12도 아래로 둔다
MID_TREES = [
    (62.6, 21.6, "Hemlock_D", 1.20, 40.0, 8.0), (69.0, 21.2, "Hemlock_C", 0.78, 200.0, 8.0),
    (62.3, 15.4, "Hemlock_D", 1.05, 310.0, 8.0), (73.5, 15.6, "Hemlock_C", 0.74, 95.0, 8.0),
    (64.8, -3.6, "Hemlock_C", 0.72, 20.0, 8.0), (71.0, -4.9, "Hemlock_D", 1.20, 150.0, 8.0),
    (60.7, -8.4, "Hemlock_D", 1.15, 265.0, 8.0), (72.5, -11.2, "Hemlock_C", 0.80, 330.0, 8.0),
    (65.8, -13.4, "Hemlock_D", 1.25, 75.0, 8.0), (57.6, -13.0, "Hemlock_C", 0.70, 180.0, 8.0),
    (32.2, -5.2, "Hemlock_D", 0.68, 120.0, 60.0), (35.4, -6.4, "Hemlock_D", 0.52, 230.0, 50.0),
]
# 모닥불 불꽃 뒤의 울타리는 쓰러진 나무에 무너져 있다 (구간 20~22). 난수는 그대로 뽑고 결과만 바꿔 다른 배치가 움직이지 않는다
# 기둥: None이면 없앰, 값이면 (pitch, yaw, roll). 가로대: None이면 없앰, 값이면 양 끝이 땅에 닿은 자리의 울타리 바깥 거리(m), 끝이 None이면 기둥에 달린 채
BROKEN_SPANS = (20, 21, 22)
BROKEN_POSTS = {21: None, 22: (24.0, 60.0, 14.0)}
BROKEN_RAILS = {(20, 0): None, (20, 1): (None, 0.35), (21, 0): None, (21, 1): (-0.55, 0.30), (22, 0): (0.45, None), (22, 1): None}
# 무너진 자리를 채우는 것 (종류, x, y, 크기, pitch, yaw, roll, 묻힌 깊이(cm)). 충돌이 없는 종류라 울타리 선 바깥에 둔다
# 덤불·고사리는 _Gap 종류를 쓴다. 숲의 종류는 낮은 그래픽 단계에서 솎여 손으로 놓은 것이 빠진다
GAP_PROPS = [
    ("DeadTree", -2.1, 25.3, 1.25, 3.0, -50.0, 0.0, -6.0),
    ("Rock_F", -3.9, 25.7, 1.0, 0.0, 270.0, 0.0, -20.0), ("Rock_E", -0.6, 27.2, 1.0, 0.0, 200.0, 0.0, 0.0),
    ("Bush_B_Gap", -4.3, 24.4, 1.05, 0.0, 70.0, 0.0, 6.0), ("Bush_D_Gap", -1.4, 27.9, 0.95, 0.0, 250.0, 0.0, 6.0),
    ("Bush_A_Gap", -3.6, 26.3, 1.15, 0.0, 140.0, 0.0, 6.0),
    #어린 나무는 밑동의 가지 없는 줄기를 묻어 땅에서부터 잎이 나게 한다
    ("Hemlock_D_Near", -3.7, 24.0, 0.42, 0.0, 15.0, 0.0, 65.0), ("Hemlock_D_Near", -5.6, 26.6, 0.52, 0.0, 80.0, 0.0, 80.0),
    ("Hemlock_D_Near", -2.7, 27.4, 0.34, 0.0, 190.0, 0.0, 55.0), ("Hemlock_D_Near", -4.8, 23.1, 0.30, 0.0, 300.0, 0.0, 48.0),
    ("Fern_A_Gap", -2.9, 23.5, 1.15, 0.0, 20.0, 0.0, 2.0), ("Fern_C_Gap", -2.2, 24.3, 1.05, 0.0, 110.0, 0.0, 2.0),
    ("Fern_A_Gap", -1.6, 25.2, 1.20, 0.0, 290.0, 0.0, 2.0), ("Fern_C_Gap", -0.9, 26.3, 1.05, 0.0, 160.0, 0.0, 2.0),
    ("Fern_A_Gap", -0.1, 27.5, 1.05, 0.0, 330.0, 0.0, 2.0), ("Fern_C_Gap", -3.5, 22.5, 0.95, 0.0, 240.0, 0.0, 2.0),
]

FOREST_DIR = 140.0            # 숲이 있는 방향(도, 0 동 · 90 북). 모닥불 카메라가 보는 쪽
FOREST_LINE = -8.0            # 숲 가장자리 선이 마당 중심에서 숲 방향으로 떨어진 거리(m). 음수면 마당이 숲에 반쯤 묻힌다
FOREST_NEAR = 9.0             # 숲 쪽: 울타리에서 숲 가장자리까지(m). 그 사이가 사슴 통로
TREELINE_FAR = 205.0          # 열린 쪽: 울타리에서 먼 수목선까지(m)

rng = np.random.default_rng(SEED)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def vnoise(wavelength, seed):
    """파장(m) 단위 값 노이즈, [-1, 1]"""
    r = np.random.default_rng(seed)
    n = int(N / wavelength) + 3
    g = r.uniform(-1.0, 1.0, (n, n))
    u = np.arange(N) / wavelength
    i0 = np.floor(u).astype(int)
    f = u - i0
    f = f * f * f * (f * (f * 6.0 - 15.0) + 10.0)
    fx = f[None, :]
    fy = f[:, None]
    a = g[np.ix_(i0, i0)]
    b = g[np.ix_(i0, i0 + 1)]
    c = g[np.ix_(i0 + 1, i0)]
    d = g[np.ix_(i0 + 1, i0 + 1)]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(wavelength, seed, octaves=3):
    total = np.zeros((N, N))
    amp = 1.0
    norm = 0.0

    for k in range(octaves):
        total += amp * vnoise(wavelength / (2 ** k), seed + 17 * k)
        norm += amp
        amp *= 0.5

    return total / norm


def sd_rect(x, y, x0, x1, y0, y1, radius=0.0):
    """사각형까지의 부호 거리(밖이 양수). radius만큼 모서리를 둥글린다"""
    dx = np.maximum(x0 + radius - x, x - (x1 - radius))
    dy = np.maximum(y0 + radius - y, y - (y1 - radius))
    outside = np.hypot(np.maximum(dx, 0.0), np.maximum(dy, 0.0))
    inside = np.minimum(np.maximum(dx, dy), 0.0)
    return outside + inside - radius


def seg_dist(x, y, ax, ay, bx, by):
    px, py = x - ax, y - ay
    vx, vy = bx - ax, by - ay
    t = np.clip((px * vx + py * vy) / (vx * vx + vy * vy), 0.0, 1.0)
    return np.hypot(px - t * vx, py - t * vy)


def path_dist(x, y, points):
    """꺾은선까지의 거리"""
    best = np.full(np.shape(x), 1e9)

    for k in range(len(points) - 1):
        best = np.minimum(best, seg_dist(x, y, points[k][0], points[k][1], points[k + 1][0], points[k + 1][1]))

    return best


def sd_polygon(x, y, poly):
    """닫힌 다각형까지의 부호 거리(밖이 양수)"""
    dist = np.full(x.shape, 1e9)
    inside = np.zeros(x.shape, dtype=bool)
    count = len(poly)

    for k in range(count):
        ax, ay = poly[k]
        bx, by = poly[(k + 1) % count]
        dist = np.minimum(dist, seg_dist(x, y, ax, ay, bx, by))
        cross = ((ay > y) != (by > y)) & (x < (bx - ax) * (y - ay) / (by - ay + 1e-12) + ax)
        inside ^= cross

    return np.where(inside, -dist, dist)


def box_blur(field, half):
    """(2*half+1) 정점 상자 평균"""
    size = 2 * half + 1
    pad = np.pad(field, half, mode="edge")
    c = np.cumsum(np.cumsum(pad, 0), 1)
    c = np.pad(c, ((1, 0), (1, 0)))
    return (c[size:, size:] - c[:-size, size:] - c[size:, :-size] + c[:-size, :-size]) / (size * size)


# ---------------------------------------------------------------- 울타리 윤곽
def closed_spline(ctrl, per=400):
    """조절점을 지나는 닫힌 Catmull-Rom 곡선의 조밀한 점열"""
    p = np.array(ctrl, dtype=float)
    count = len(p)
    t = np.linspace(0.0, 1.0, per, endpoint=False)[:, None]
    out = []

    for k in range(count):
        p0, p1, p2, p3 = p[(k - 1) % count], p[k], p[(k + 1) % count], p[(k + 2) % count]
        out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t
                          + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))

    return np.concatenate(out)


def chord_walk(curve, chord, count):
    """곡선 시작점부터 현 길이 chord 간격의 점을 count개까지. 곡선이 먼저 끝나면 거기까지만 반환"""
    points = [curve[0]]
    j = 1
    total = len(curve)

    while len(points) < count:
        cur = points[-1]

        while j < total and math.hypot(curve[j][0] - cur[0], curve[j][1] - cur[1]) < chord:
            j += 1

        if j >= total:
            break

        a, b = curve[j - 1], curve[j]
        da = math.hypot(a[0] - cur[0], a[1] - cur[1])
        db = math.hypot(b[0] - cur[0], b[1] - cur[1])
        points.append(a + (b - a) * ((chord - da) / (db - da)))

    return np.array(points)


def fence_curve(scale):
    """YARD_C 기준으로 scale배 한 윤곽을 대문 동쪽 끝에서 시작하도록 돌려 반환"""
    dense = closed_spline(FENCE_CTRL)
    center = np.array([GATE_X, YARD_C[1]])
    dense = center + (dense - center) * scale
    tail = len(dense) - 400                      #마지막 구간(대문 동쪽 조절점 → 대문 중심)
    start = tail + int(np.argmin(np.abs(dense[tail:, 0] - (GATE_X + SPAN * 0.5))))
    return np.concatenate([dense[start:], dense[:start]])


def fence_polygon():
    base = chord_walk(fence_curve(1.0), SPAN, 10000)
    gap = math.hypot(base[-1][0] - base[0][0], base[-1][1] - base[0][1])
    count = len(base) if gap >= SPAN * 0.5 else len(base) - 1

    def residual(scale):
        pts = chord_walk(fence_curve(scale), SPAN, count)

        if len(pts) < count:
            return -1.0

        return math.hypot(pts[-1][0] - pts[0][0], pts[-1][1] - pts[0][1]) - SPAN

    lo, hi = 0.93, 1.07

    for _ in range(50):
        mid = 0.5 * (lo + hi)

        if residual(mid) < 0.0:
            lo = mid
        else:
            hi = mid

    return chord_walk(fence_curve(hi), SPAN, count), hi


FENCE_PTS, FENCE_SCALE = fence_polygon()
GATE_C = tuple((FENCE_PTS[0] + FENCE_PTS[1]) * 0.5)        #대문 구간 중심

# ---------------------------------------------------------------- 통나무 울타리 선
# 지형·숲 배치는 위의 옛 윤곽(FENCE_PTS)을 기준으로 두고, 실제 울타리는 이 선을 따라 세운다.
# 곧게 뻗은 변과 둥근 모서리로 된 마당 경계. 옛 윤곽에서 3 m 이내라 평탄 구역(윤곽 + 4 m) 안에 있다.
# 대문 서쪽 기둥에서 시작해 서 → 북 → 동으로 돌아 대문 동쪽 기둥에서 끝난다
frng = np.random.default_rng(SEED + 100)      #울타리 전용 난수 (지형·식생 난수 순서를 건드리지 않음)
RAIL_CORNERS = [                              #(x, y, 모서리 반경)
    (float(FENCE_PTS[1][0]), float(FENCE_PTS[1][1]), 0.0),
    (-7.5, GATE_C[1] + 0.9, 4.5), (-11.2, 4.5, 6.0), (1.0, 30.0, 7.0), (19.5, 27.0, 7.0), (25.0, 6.0, 6.0),
    (18.5, GATE_C[1] + 0.8, 6.0),
    (float(FENCE_PTS[0][0]), float(FENCE_PTS[0][1]), 0.0),
]


def rounded_path(corners, step=0.05):
    """모서리를 원호로 굴린 꺾은선을 step 간격 점열로"""
    pts = [np.array(corners[0][:2], dtype=float)]

    for k in range(1, len(corners) - 1):
        p, radius = np.array(corners[k][:2], dtype=float), corners[k][2]
        d1 = p - np.array(corners[k - 1][:2], dtype=float)
        d2 = np.array(corners[k + 1][:2], dtype=float) - p
        d1, d2 = d1 / np.hypot(*d1), d2 / np.hypot(*d2)
        turn = math.atan2(d1[0] * d2[1] - d1[1] * d2[0], float(np.dot(d1, d2)))
        start = p - d1 * radius * math.tan(abs(turn) * 0.5)
        center = start + math.copysign(radius, turn) * np.array([-d1[1], d1[0]])
        a0 = math.atan2(start[1] - center[1], start[0] - center[0])
        steps = max(2, int(abs(turn) * radius / step))

        for i in range(steps + 1):
            ang = a0 + turn * i / steps
            pts.append(center + radius * np.array([math.cos(ang), math.sin(ang)]))

    pts.append(np.array(corners[-1][:2], dtype=float))
    pts = np.array(pts)
    s = np.concatenate([[0.0], np.cumsum(np.hypot(*np.diff(pts, axis=0).T))])
    u = np.arange(0.0, s[-1], step)
    return np.vstack([np.stack([np.interp(u, s, pts[:, 0]), np.interp(u, s, pts[:, 1])], 1), pts[-1]])


def rail_line():
    """울타리 선과 기둥 위치. 변이 자로 그은 듯 곧지 않게 옆으로 조금 흔들고, 기둥 간격은 처음과 끝이 맞도록 SPAN 근처에서 정한다"""
    curve = rounded_path(RAIL_CORNERS)
    s = np.arange(len(curve)) * 0.05
    fade = smooth(0.0, 7.0, s) * smooth(0.0, 7.0, s[-1] - s)          #대문 양옆은 곧게
    p1, p2 = frng.uniform(0.0, math.tau, 2)
    sway = (0.22 * np.sin(math.tau * s / 19.0 + p1) + 0.12 * np.sin(math.tau * s / 8.3 + p2)) * fade
    tangent = np.gradient(curve, axis=0)
    tangent /= np.hypot(tangent[:, 0], tangent[:, 1])[:, None]
    curve = curve + np.stack([-tangent[:, 1], tangent[:, 0]], 1) * sway[:, None]
    total = float(np.hypot(*np.diff(curve, axis=0).T).sum())
    spans = int(round(total / SPAN))

    def residual(chord):
        pts = chord_walk(curve, chord, spans)

        if len(pts) < spans:
            return -1.0

        return math.hypot(curve[-1][0] - pts[-1][0], curve[-1][1] - pts[-1][1]) - chord

    lo, hi = SPAN - 0.25, SPAN + 0.25

    for _ in range(50):
        mid = 0.5 * (lo + hi)

        if residual(mid) > 0.0:
            lo = mid
        else:
            hi = mid

    return np.vstack([chord_walk(curve, lo, spans), curve[-1]]), lo


POSTS, POST_GAP = rail_line()                 #POSTS[0] 대문 서쪽 기둥 .. POSTS[-1] 대문 동쪽 기둥

# ---------------------------------------------------------------- 격자
hx = (ORIGIN[0] + np.arange(N) * STEP) / 100.0
hy = -(ORIGIN[1] + np.arange(N) * STEP) / 100.0
HX, HY = np.meshgrid(hx, hy)          # [j, i]: j는 UE Y, i는 UE X

d_fence = sd_polygon(HX, HY, FENCE_PTS)
theta = np.arctan2(HY - YARD_C[1], HX - YARD_C[0])
cos_t, sin_t = np.cos(theta), np.sin(theta)

# 숲 가장자리 선: 마당 옆을 남서-북동으로 지나는 구불구불한 선. line_s가 양수면 숲 쪽
fdx, fdy = math.cos(math.radians(FOREST_DIR)), math.sin(math.radians(FOREST_DIR))
line_s = ((HX - YARD_C[0]) * fdx + (HY - YARD_C[1]) * fdy - FOREST_LINE
          + 24.0 * vnoise(110.0, SEED + 19) + 9.0 * vnoise(41.0, SEED + 20))
open_w = 1.0 - smooth(-18.0, 18.0, line_s)          #0 숲 쪽 .. 1 열린 초지 쪽
east_cone = np.degrees(np.abs(theta)) < 42.0        #망원경이 보는 동쪽 하늘

# ---------------------------------------------------------------- 높이(m)
# 방향 계수: 북 1.0, 서 0.9, 남 0.5, 동 0.25 (숲 쪽이 높고 초지 쪽이 낮다)
f_dir = 0.6625 - 0.325 * cos_t + 0.25 * sin_t - 0.0875 * np.cos(2 * theta)
east = np.maximum(cos_t, 0.0) ** 2

flat = smooth(4.0, 34.0, d_fence)             # 울타리 + 4 m까지는 정확히 0
rise = smooth(12.0, 260.0, d_fence)
far = smooth(180.0, 470.0, d_fence)

hill = 38.0 * f_dir * rise ** 1.15 + 22.0 * f_dir * far
valley = -6.5 * east * smooth(8.0, 75.0, d_fence) * (1.0 - 0.6 * smooth(170.0, 330.0, d_fence))
ridge = (1.0 - np.abs(vnoise(130.0, SEED + 1))) ** 2 * 9.0 * rise * (1.0 - 0.55 * open_w)
rolling = (7.0 * fbm(170.0, SEED + 2, 2) * smooth(30.0, 200.0, d_fence)
           + 2.6 * vnoise(64.0, SEED + 3) * smooth(18.0, 110.0, d_fence)
           + 0.85 * vnoise(26.0, SEED + 4) * (1.0 - 0.4 * open_w)
           + 0.22 * vnoise(9.0, SEED + 5))

height = flat * (hill + valley + ridge + rolling)

# ---------------------------------------------------------------- 길
# 대문 앞 13 m를 동서로 지나는 시골길. 서쪽은 북서로 휘어 숲으로, 동쪽은 남동으로 초지를 건넌다
LANE_Y0 = GATE_C[1] - 13.2


def lane_y(x):
    return LANE_Y0 + 5.0 * np.sin((x - GATE_X) / 48.0) - 0.045 * (x - GATE_X)


def lane_slope(x):
    return 5.0 / 48.0 * np.cos((x - GATE_X) / 48.0) - 0.045


d_lane = np.abs(HY - lane_y(HX)) / np.sqrt(1.0 + lane_slope(HX) ** 2)

# 대문 → 길 진입로
DRIVE = [GATE_C, (GATE_C[0] + 0.3, GATE_C[1] - 6.0), (GATE_C[0] + 1.6, float(lane_y(GATE_C[0] + 1.6)))]
d_drive = path_dist(HX, HY, DRIVE)
d_road = np.minimum(d_lane, d_drive)

# 길 주변은 가로 경사를 눌러 평탄하게
lane_mask = 1.0 - smooth(2.0, 7.0, d_lane)
height = height * (1.0 - lane_mask) + box_blur(height, 5) * lane_mask

# ---------------------------------------------------------------- 숲 마스크
# 숲 = (가장자리 선의 숲 쪽 ∩ 울타리에서 FOREST_NEAR 밖) ∪ 열린 쪽의 먼 수목선
edge_noise = 2.6 * vnoise(18.0, SEED + 6) + 1.1 * vnoise(7.0, SEED + 7)
near_forest = np.minimum(line_s + edge_noise, d_fence - FOREST_NEAR + edge_noise)
far_ring = d_fence - TREELINE_FAR + 30.0 * vnoise(75.0, SEED + 14) + 3.0 * edge_noise
d_clear = np.maximum(near_forest, far_ring)      # 양수면 숲

#숲속 작은 빈터. 값 노이즈의 격자 모양이 드러나지 않게 좌표를 흩뜨려 읽는다
jj, ii = np.meshgrid(np.arange(N, dtype=float), np.arange(N, dtype=float), indexing="ij")
wi = np.clip(ii + 22.0 * fbm(38.0, SEED + 12, 2), 0, N - 1).astype(int)
wj = np.clip(jj + 22.0 * fbm(38.0, SEED + 13, 2), 0, N - 1).astype(int)
glade = smooth(0.30, 0.48, fbm(52.0, SEED + 8, 3)[wj, wi]) * smooth(25.0, 60.0, d_clear)

#초지에 떨어져 있는 작은 숲. 망원경이 보는 동쪽은 멀리만 둔다
copse_min = np.where(east_cone, 80.0, 34.0)
copse = (smooth(0.36, 0.50, fbm(44.0, SEED + 15, 2)[wj, wi]) * (1.0 - smooth(-30.0, -16.0, d_clear))
         * smooth(copse_min, copse_min + 14.0, d_fence) * smooth(5.0, 11.0, d_road))

stand = smooth(-0.35, 0.45, fbm(70.0, SEED + 16, 2))        #숲 안 밀도 차이(0 성긴 곳 .. 1 빽빽한 곳)
forest = np.maximum(smooth(0.0, 6.0, d_clear) * (1.0 - glade), copse)

# ---------------------------------------------------------------- 레이어 웨이트
ground = np.zeros((N, N))

# 숲 바닥은 흙 위주
ground = np.maximum(ground, np.maximum(smooth(-1.0, 6.0, d_clear) * (1.0 - glade), 0.7 * copse)
                    * (0.62 + 0.30 * vnoise(14.0, SEED + 9)))

# 집·포치·데크 아래(풀이 바닥을 뚫지 않게)
house = np.minimum.reduce([
    sd_rect(HX, HY, -0.4, 11.4, -2.9, 7.0),      # 본채 + 포치
    sd_rect(HX, HY, 0.4, 7.2, 6.8, 11.4),        # 북쪽 윙
    sd_rect(HX, HY, 6.8, 12.2, 6.8, 11.2),       # 뒷데크 + 계단
])
ground = np.maximum(ground, 1.0 - smooth(0.0, 1.2, house))

# 모닥불 자리, 데크 계단 → 모닥불 (살짝 휜 밟힌 길)
d_fire = np.hypot(HX - CAMPFIRE[0], HY - CAMPFIRE[1])
ground = np.maximum(ground, 1.0 - smooth(2.4, 3.8, d_fire))
FIRE_PATH = [DECK_STEP, (DECK_STEP[0] - 0.7, (DECK_STEP[1] + CAMPFIRE[1]) * 0.5), CAMPFIRE]
ground = np.maximum(ground, 0.85 * (1.0 - smooth(0.5, 1.5, path_dist(HX, HY, FIRE_PATH))))

# 장작 작업장: 밟힌 흙이라 모닥불 자리보다 옅고 가장자리가 들쭉날쭉하다
wear = 0.22 * vnoise(1.7, SEED + 21) + 0.12 * vnoise(3.3, SEED + 22)
yard_dirt = smooth(-0.95, 0.75, 1.5 - np.hypot(HX - STUMP[0], HY - STUMP[1]) + wear)

for width, points in WOODYARD_DIRT:
    yard_dirt = np.maximum(yard_dirt, smooth(-0.9, 0.65, 0.5 * width - path_dist(HX, HY, points) + wear))

ground = np.maximum(ground, 0.88 * yard_dirt)

for points in PROP_FLOOR:
    ground = np.maximum(ground, 1.0 - smooth(0.9, 1.8, path_dist(HX, HY, points)))

# 포치 → 대문, 대문 → 길, 시골길
ground = np.maximum(ground, 0.9 * (1.0 - smooth(0.6, 1.7, seg_dist(HX, HY, PORCH[0], PORCH[1], GATE_C[0], GATE_C[1]))))
ground = np.maximum(ground, 0.92 * (1.0 - smooth(0.9, 2.0, d_drive)))
ground = np.maximum(ground, 0.95 * (1.0 - smooth(1.3, 2.7, d_lane)))

# 마당·초지의 맨땅 얼룩 (초지는 풀이 더 고르게 덮인다)
ground = np.maximum(ground, (0.45 - 0.2 * open_w) * smooth(0.55, 0.85, vnoise(11.0, SEED + 10)))

ground = np.clip(ground, 0.0, 1.0)

# ---------------------------------------------------------------- 저장
os.makedirs(OUT, exist_ok=True)
h16 = np.clip(np.round(32768.0 + height * 128.0), 0, 65535).astype("<u2")
h16.tofile(f"{OUT}/Main_height.r16")
g8 = np.round(ground * 255.0).astype(np.uint8)
g8.tofile(f"{OUT}/Main_Ground.r8")
(255 - g8).tofile(f"{OUT}/Main_Grass.r8")


# ---------------------------------------------------------------- 배치 보조
def to_idx(x, y):
    return x + 500.0, 510.0 - y           # (fi, fj): ORIGIN 기준 정점 좌표


def sample(field, x, y):
    fi, fj = to_idx(np.asarray(x, dtype=float), np.asarray(y, dtype=float))
    fi = np.clip(fi, 0.0, N - 1.001)
    fj = np.clip(fj, 0.0, N - 1.001)
    i0 = np.floor(fi).astype(int)
    j0 = np.floor(fj).astype(int)
    u, v = fi - i0, fj - j0
    return ((field[j0, i0] * (1 - u) + field[j0, i0 + 1] * u) * (1 - v)
            + (field[j0 + 1, i0] * (1 - u) + field[j0 + 1, i0 + 1] * u) * v)


def poisson(count_try, radius_fn, accept_fn, bounds, cell=2.0, existing=None):
    """다트 던지기. radius_fn·accept_fn은 (x, y) 배열을 받는다. existing과도 간격을 지킨다"""
    x0, x1, y0, y1 = bounds
    cx = rng.uniform(x0, x1, count_try)
    cy = rng.uniform(y0, y1, count_try)
    keep = rng.uniform(0.0, 1.0, count_try) < accept_fn(cx, cy)
    cx, cy = cx[keep], cy[keep]
    rad = radius_fn(cx, cy)
    grid = {}
    out = []

    def near(px, py, pr):
        gx, gy = int(px // cell), int(py // cell)
        reach = int(pr // cell) + 1

        for a in range(gx - reach, gx + reach + 1):
            for b in range(gy - reach, gy + reach + 1):
                for (qx, qy, qr) in grid.get((a, b), ()):
                    if (qx - px) ** 2 + (qy - py) ** 2 < max(pr, qr) ** 2:
                        return True

        return False

    if existing:
        for (qx, qy, qr) in existing:
            grid.setdefault((int(qx // cell), int(qy // cell)), []).append((qx, qy, qr))

    for px, py, pr in zip(cx, cy, rad):
        if near(px, py, pr):
            continue

        grid.setdefault((int(px // cell), int(py // cell)), []).append((px, py, pr))
        out.append((px, py, pr))

    return out


def entry(x, y, sink, scale, tilt=0.0):
    z = float(sample(height, x, y)) * 100.0 - sink
    pitch = float(rng.uniform(-tilt, tilt))
    roll = float(rng.uniform(-tilt, tilt))
    return [round(x * 100.0, 1), round(-y * 100.0, 1), round(z, 1), round(pitch, 2),
            round(float(rng.uniform(0.0, 360.0)), 1), round(roll, 2), round(float(scale), 3)]


def dist_yard(x, y):
    return np.hypot(x - YARD_C[0], y - YARD_C[1])


FULL = (-497.0, 505.0, -495.0, 507.0)
foliage = {}


# ---------------------------------------------------------------- 나무
def tree_accept(x, y):
    f = sample(forest, x, y) * (0.5 + 0.5 * sample(stand, x, y))
    #초지에 홀로 선 나무 조금. 동쪽 하늘 방향과 울타리 근처는 뺀다
    df = sample(d_fence, x, y)
    lone = 0.0016 * (sample(d_clear, x, y) < -14.0) * (df > np.where(sample(east_cone, x, y) > 0.5, 90.0, 22.0))
    return np.maximum(f, lone) * (sample(d_road, x, y) > 3.4) * (df > 3.0)


def tree_radius(x, y):
    d = dist_yard(x, y)
    base = np.where(d < 120.0, 4.3, np.where(d < 300.0, 6.2, 9.0))
    return base * (1.45 - 0.45 * sample(stand, x, y))        #성긴 곳은 간격을 벌린다


trees = poisson(420000, tree_radius, tree_accept, FULL, cell=4.3)
TALL = ["Hemlock_A", "Hemlock_B", "Hemlock_C", "Hemlock_E", "Hemlock_F"]
TALL_W = [0.22, 0.20, 0.20, 0.18, 0.20]
age = fbm(55.0, SEED + 17, 2)          #같은 무리의 나무는 키가 비슷하다
tree_points = []
lone_count = 0

for (x, y, r) in trees:
    d = float(dist_yard(x, y))
    dc = float(sample(d_clear, x, y))
    grown = 1.0 + 0.22 * float(sample(age, x, y))
    in_copse = dc < 0.0 and float(sample(copse, x, y)) > 0.3

    if dc < -14.0 and not in_copse:
        key = str(rng.choice(["Hemlock_A", "Hemlock_E", "Hemlock_F"]))      #홀로 선 나무는 크게 자란 것
        scale = rng.uniform(1.05, 1.3)
        lone_count += 1
    elif rng.uniform() < (0.38 if dc < 7.0 else 0.10):
        key = "Hemlock_D"                      # 숲 가장자리에 어린 나무를 더 둔다
        scale = grown * rng.uniform(0.85, 1.25)
    else:
        key = str(rng.choice(TALL, p=TALL_W))
        edge_small = 0.86 + 0.14 * min(max(dc, 0.0) / 14.0, 1.0)             #가장자리로 갈수록 조금 낮게
        scale = grown * edge_small * rng.uniform(0.9, 1.12)

    band = "Near" if d < 150.0 else "Far"
    foliage.setdefault(f"{key}_{band}", []).append(entry(x, y, rng.uniform(8.0, 22.0), scale, tilt=2.0))
    tree_points.append((x, y, 1.2))

for (x, y, key, scale) in YARD_TREES:
    foliage.setdefault(f"{key}_Yard", []).append(entry(x, y, 12.0, scale, tilt=1.0))
    tree_points.append((x, y, 1.2))


# ---------------------------------------------------------------- 사슴 통로·길 비우기
def keep_out(x, y):
    """덤불·바위를 두지 않는 곳: 숲 쪽 울타리 밖 풀밭 띠(사슴 통로), 길, 울타리 바로 옆"""
    df = sample(d_fence, x, y)
    deer_band = (df > 0.5) & (df < FOREST_NEAR - 1.5) & (sample(open_w, x, y) < 0.5)
    return deer_band | (sample(d_road, x, y) < 2.8) | (np.abs(df) < 1.2)


# ---------------------------------------------------------------- 덤불
bush_clump = smooth(0.42, 0.68, vnoise(23.0, SEED + 18))


def bush_accept(x, y):
    dc = sample(d_clear, x, y)
    edge = smooth(-5.0, -1.0, dc) * (1.0 - 0.75 * smooth(4.0, 16.0, dc))      # 숲 가장자리 띠
    inner = 0.07 * smooth(4.0, 16.0, dc)
    meadow = 0.22 * sample(bush_clump, x, y) * (dc < -5.0) * (sample(d_fence, x, y) > 3.0)    #초지에는 무리 지어
    return (np.maximum(edge * 0.8, inner) + meadow) * (dist_yard(x, y) < 130.0) * ~keep_out(x, y)


bushes = poisson(60000, lambda x, y: np.full(x.shape, 2.6), bush_accept, (-125.0, 140.0, -125.0, 135.0),
                 cell=2.6, existing=tree_points)

for (x, y, r) in bushes:
    key = str(rng.choice(["Bush_A", "Bush_B", "Bush_C", "Bush_D"]))
    foliage.setdefault(key, []).append(entry(x, y, rng.uniform(4.0, 10.0), rng.uniform(0.75, 1.25), tilt=3.0))


# ---------------------------------------------------------------- 고사리
vnoise_fern = vnoise(9.0, SEED + 11)


def fern_accept(x, y):
    dc = sample(d_clear, x, y)
    return 0.55 * smooth(-2.5, 2.0, dc) * (0.25 + 0.75 * smooth(-0.2, 0.5, sample(vnoise_fern, x, y))) \
        * (dist_yard(x, y) < 85.0) * (sample(d_road, x, y) > 1.8)


ferns = poisson(90000, lambda x, y: np.full(x.shape, 1.0), fern_accept, (-80.0, 95.0, -80.0, 92.0), cell=1.0)

for (x, y, r) in ferns:
    key = str(rng.choice(["Fern_A", "Fern_B", "Fern_C", "Fern_D"]))
    foliage.setdefault(key, []).append(entry(x, y, rng.uniform(1.0, 4.0), rng.uniform(0.8, 1.5), tilt=6.0))


# ---------------------------------------------------------------- 바위
def rock_accept(x, y):
    dc = sample(d_clear, x, y)
    df = sample(d_fence, x, y)
    edge = 0.5 * smooth(-6.0, 0.0, dc) * (1.0 - smooth(10.0, 30.0, dc))
    meadow = 0.06 * (dc < -4.0) * (df > 3.0)
    woods = 0.10 * (dc > 10.0)
    return (edge + meadow + woods) * (dist_yard(x, y) < 140.0) * ~keep_out(x, y)


rocks = poisson(9000, lambda x, y: np.full(x.shape, 4.5), rock_accept, (-135.0, 150.0, -135.0, 145.0),
                cell=4.5, existing=tree_points)

for (x, y, r) in rocks:
    key = str(rng.choice(["Rock_A", "Rock_B", "Rock_C", "Rock_D", "Rock_E", "Rock_F"]))
    big = rng.uniform() < 0.22
    scale = rng.uniform(1.7, 2.8) if big else rng.uniform(0.7, 1.4)
    foliage.setdefault(key, []).append(entry(x, y, rng.uniform(6.0, 16.0) * scale, scale, tilt=10.0))

# 울타리 안쪽에 붙여 둔 작은 돌(걸음을 막지 않는 크기). 대문에서 먼 구간 몇 곳
yard_center = np.array(YARD_C)

for k in range(5, len(FENCE_PTS) - 3, 8):
    j = min(int(round(k * (len(POSTS) - 1) / len(FENCE_PTS))), len(POSTS) - 2)
    span_mid = (POSTS[j] + POSTS[j + 1]) * 0.5
    along = POSTS[j + 1] - POSTS[j]
    inward = np.array([-along[1], along[0]]) / np.hypot(*along)

    # 구간에 수직으로 띄운다 (마당 중심 방향으로 띄우면 선까지 거리가 정리 기준 0.5 m보다 줄어 지워짐)
    if np.dot(inward, yard_center - span_mid) < 0.0:
        inward = -inward

    px, py = span_mid + inward * 0.6
    key = str(rng.choice(["Rock_A", "Rock_B"]))
    foliage.setdefault(key, []).append(entry(float(px), float(py), 6.0, rng.uniform(0.6, 0.85), tilt=8.0))


# ---------------------------------------------------------------- 쓰러진 나무·가지
def log_accept(x, y):
    dc = sample(d_clear, x, y)
    return 0.6 * smooth(1.0, 6.0, dc) * (dist_yard(x, y) < 110.0) * (sample(d_road, x, y) > 5.0)


logs = poisson(1500, lambda x, y: np.full(x.shape, 16.0), log_accept, (-105.0, 120.0, -105.0, 115.0), cell=16.0)

for (x, y, r) in logs:
    foliage.setdefault("DeadTree", []).append(entry(x, y, rng.uniform(4.0, 10.0), rng.uniform(0.85, 1.15), tilt=3.0))


def branch_accept(x, y):
    dc = sample(d_clear, x, y)
    return 0.7 * smooth(-1.0, 4.0, dc) * (dist_yard(x, y) < 75.0) * (sample(d_road, x, y) > 2.0)


branches = poisson(9000, lambda x, y: np.full(x.shape, 3.0), branch_accept, (-70.0, 85.0, -70.0, 82.0), cell=3.0)

for (x, y, r) in branches:
    key = str(rng.choice(["Branch_A", "Branch_B", "Branch_C", "Branch_D", "Branch_E"]))
    foliage.setdefault(key, []).append(entry(x, y, 0.0, rng.uniform(0.9, 1.4), tilt=4.0))

# ---------------------------------------------------------------- 통나무 울타리 배치
# 기둥·가로대는 UE 폴리지 인스턴스로 뿌린다 ([x, y, z, pitch, yaw, roll, scale], cm·도). 메시 규격은 yard_props.py 참조
POST_KIT = {      #지상 높이, 밑동·윗동 반지름(m), 스케일 범위
    "YardPost_A": (1.16, 0.078, 0.064, (0.96, 1.05)),
    "YardPost_B": (1.07, 0.084, 0.070, (1.00, 1.06)),
    "YardPost_C": (1.24, 0.072, 0.058, (0.94, 1.02)),
}
RAIL_KIT = ["YardRail_A", "YardRail_B", "YardRail_C"]
RAIL_H = (84.0, 38.0)             #가로대 높이(cm). 이웃 구간끼리는 위아래로 엇갈려 기둥에서 포개진다
LOOSE_SPAN = int(0.36 * (len(POSTS) - 1))      #숲 쪽 한 구간은 윗가로대 한쪽 끝이 빠져 땅에 닿아 있다


def rot_z(pitch, yaw, roll):
    """UE FRotator(도)로 돌린 로컬 Z축"""
    sp, cp = math.sin(math.radians(pitch)), math.cos(math.radians(pitch))
    sy, cy = math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
    sr, cr = math.sin(math.radians(roll)), math.cos(math.radians(roll))
    return np.array([-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp])


def fence_entry(x, y, sink, scale, tilt):
    return [round(x * 100.0, 1), round(-y * 100.0, 1), round(float(sample(height, x, y)) * 100.0 - sink, 1),
            round(float(frng.uniform(-tilt, tilt)), 2), round(float(frng.uniform(0.0, 360.0)), 1),
            round(float(frng.uniform(-tilt, tilt)), 2), round(float(scale), 3)]


#새 울타리 선에 걸리는 기존 식생 정리 (줄기·덩어리가 가로대를 뚫지 않게)
fence_loop = [tuple(q) for q in POSTS] + [tuple(POSTS[0])]
CLEAR = {"Hemlock": 1.6, "DeadTree": 2.5, "Bush": 0.9, "Rock": 0.5}
fence_removed = {}

for key in list(foliage):
    need = next((v for name, v in CLEAR.items() if key.startswith(name)), 0.0)

    if need <= 0.0:
        continue

    arr = np.array(foliage[key])
    near = path_dist(arr[:, 0] / 100.0, -arr[:, 1] / 100.0, fence_loop) < need

    if near.any():
        fence_removed[key] = int(near.sum())
        foliage[key] = [item for item, drop in zip(foliage[key], near) if not drop]

post_count = len(POSTS)
fence_posts, fence_rails = {}, {}
post_base, post_axis, post_size, post_ground = [], [], [], []

for k in range(post_count):
    x, y = POSTS[k]
    ground_z = float(sample(height, x, y)) * 100.0
    post_ground.append(ground_z)

    if k in (0, post_count - 1):          #대문 메시에 들어 있는 기둥 (수직)
        post_base.append(np.array([x * 100.0, -y * 100.0, ground_z]))
        post_axis.append(np.array([0.0, 0.0, 1.0]))
        post_size.append((0.09, 0.078, 1.45))
        continue

    key = str(frng.choice(list(POST_KIT), p=[0.4, 0.35, 0.25]))
    top, r0, r1, (s0, s1) = POST_KIT[key]
    scale = float(frng.uniform(s0, s1))
    lean = 6.5 if frng.uniform() < 0.1 else 3.0            #열에 하나는 눈에 띄게 기울었다
    pitch, roll = float(frng.uniform(-lean, lean)), float(frng.uniform(-lean, lean))
    yaw = float(frng.uniform(0.0, 360.0))
    base = np.array([x * 100.0 + frng.uniform(-2.5, 2.5), -y * 100.0 + frng.uniform(-2.5, 2.5),
                     ground_z - frng.uniform(0.0, 4.0)])

    if k in BROKEN_POSTS:
        pitch, yaw, roll = BROKEN_POSTS[k] or (pitch, yaw, roll)

    if BROKEN_POSTS.get(k, True):
        fence_posts.setdefault(key, []).append([round(float(base[0]), 1), round(float(base[1]), 1), round(float(base[2]), 1),
                                                round(pitch, 2), round(yaw, 1), round(roll, 2), round(scale, 3)])

    post_base.append(base)
    post_axis.append(rot_z(pitch, yaw, roll))
    post_size.append((r0 * scale, r1 * scale, top * scale))

for k in range(post_count - 1):
    travel = np.array([POSTS[k + 1][0] - POSTS[k][0], -(POSTS[k + 1][1] - POSTS[k][1])])       #UE 평면
    travel /= np.hypot(*travel)
    outward = np.array([travel[1], -travel[0]])
    stagger = 5.0 if k % 2 == 0 else -5.0

    for level, rail_h in enumerate(RAIL_H):
        key = str(frng.choice(RAIL_KIT))
        ends = []

        for j in (k, k + 1):
            up = rail_h + stagger + float(frng.uniform(-1.0, 1.0))                  #지면 위 높이
            r0, r1, top = post_size[j]
            radius = r0 + (r1 - r0) * min(max((up / 100.0 + 0.3) / (top + 0.3), 0.0), 1.0)
            point = post_base[j] + post_axis[j] * ((up + post_ground[j] - post_base[j][2]) / post_axis[j][2])
            point[:2] += outward * (radius * 90.0 + 4.0)                            #기둥 바깥 면에 살짝 묻힘
            ends.append(point)

        if k == LOOSE_SPAN and level == 0:
            ends[1] = np.array([post_base[k + 1][0] + outward[0] * 17.0, post_base[k + 1][1] + outward[1] * 17.0,
                                post_ground[k + 1] + 4.0])

        spin = round(float(frng.uniform(-7.0, 7.0)), 2)

        if k in BROKEN_SPANS:
            fallen = BROKEN_RAILS[(k, level)]

            if fallen is None:
                continue

            for i, away in enumerate(fallen):
                if away is not None:
                    ends[i] = np.array([post_base[k + i][0] + outward[0] * away * 100.0, post_base[k + i][1] + outward[1] * away * 100.0,
                                        post_ground[k + i] + 5.0])

            key += "_Fallen"                      #땅에 눕힌 가로대는 충돌 없는 종류. 막는 것은 투명 벽이다

        axis = ends[0] - ends[1]                  #가로대 로컬 +X는 앞 기둥 쪽, +Y(못 머리)가 바깥쪽
        length = float(np.linalg.norm(axis))
        axis /= length
        mid = (ends[0] + ends[1]) * 0.5
        fence_rails.setdefault(key, []).append([
            round(float(mid[0]), 1), round(float(mid[1]), 1), round(float(mid[2]), 1),
            round(math.degrees(math.asin(float(axis[2]))), 2), round(math.degrees(math.atan2(axis[1], axis[0])), 2),
            spin, round(min(max(length / (SPAN * 100.0), 0.92), 1.08), 3)])

#울타리 밑동의 식생: 예초기가 닿지 않는 기둥 옆에 고사리, 숲 쪽 바깥에 덤불 몇 포기
fence_extra = {}

for k in range(2, post_count - 2):
    x, y = POSTS[k]
    wild = 1.0 - float(sample(open_w, x, y))              #숲 쪽일수록 덜 손질된 마당

    if frng.uniform() < 0.22 + 0.4 * wild:
        ang, reach = frng.uniform(0.0, math.tau), frng.uniform(0.22, 0.5)
        key = str(frng.choice(["Fern_A", "Fern_B", "Fern_C", "Fern_D"]))
        foliage.setdefault(key, []).append(fence_entry(x + math.cos(ang) * reach, y + math.sin(ang) * reach,
                                                       frng.uniform(1.0, 3.0), frng.uniform(0.65, 1.1), 6.0))
        fence_extra[key] = fence_extra.get(key, 0) + 1

    if wild > 0.5 and frng.uniform() < 0.16:
        nxt = POSTS[k + 1]
        out_h = np.array([-(nxt[1] - y), nxt[0] - x]) / math.hypot(nxt[0] - x, nxt[1] - y)       #집 좌표 바깥쪽
        px, py = (POSTS[k] + nxt) * 0.5 + out_h * frng.uniform(0.75, 1.2)
        key = str(frng.choice(["Bush_A", "Bush_B", "Bush_C", "Bush_D"]))
        foliage.setdefault(key, []).append(fence_entry(float(px), float(py), frng.uniform(4.0, 8.0),
                                                       frng.uniform(0.5, 0.75), 3.0))
        fence_extra[key] = fence_extra.get(key, 0) + 1

#손으로 정한 나무. 다른 배치가 끝난 뒤에 넣어 난수 순서와 덤불·바위 배치에 영향을 주지 않는다
for (x, y, key, scale, yaw, sink) in FIXED_TREES:
    foliage.setdefault(f"{key}_Yard", []).append([round(x * 100.0, 1), round(-y * 100.0, 1),
                                                  round(float(sample(height, x, y)) * 100.0 - sink, 1), 0.0, yaw, 0.0, scale])

for (x, y, key, scale, yaw, sink) in MID_TREES:
    foliage.setdefault(f"{key}_Near", []).append([round(x * 100.0, 1), round(-y * 100.0, 1),
                                                  round(float(sample(height, x, y)) * 100.0 - sink, 1), 0.0, yaw, 0.0, scale])

for (key, x, y, scale, pitch, yaw, roll, sink) in GAP_PROPS:
    foliage.setdefault(key, []).append([round(x * 100.0, 1), round(-y * 100.0, 1),
                                        round(float(sample(height, x, y)) * 100.0 - sink, 1), pitch, yaw, roll, scale])

summary = {}

# 이전 실행의 배치 파일 정리 (종류가 빠졌을 때 옛 배치가 다시 뿌려지지 않게)
for name in os.listdir(OUT):
    if (name.startswith("foliage_") or name.startswith("fence_")) and name.endswith(".json"):
        os.remove(os.path.join(OUT, name))

for key, items in sorted(foliage.items()):
    with open(f"{OUT}/foliage_{key}.json", "w", encoding="utf-8") as file:
        json.dump(items, file)

    summary[key] = len(items)

fence_summary = {}

for key, items in sorted({**fence_posts, **fence_rails}.items()):
    with open(f"{OUT}/fence_{key}.json", "w", encoding="utf-8") as file:
        json.dump(items, file)

    fence_summary[key] = len(items)

#대문: 구간 중심이 원점, 로컬 +X가 동쪽 기둥 방향, 바깥 면이 UE 로컬 +Y
gate_dir = POSTS[-1] - POSTS[0]
fence = {
    "gate": {"center_ue": [round(GATE_C[0] * 100.0, 1), round(-GATE_C[1] * 100.0, 1),
                           round(float(sample(height, GATE_C[0], GATE_C[1])) * 100.0, 1)],
             "yaw": round(math.degrees(math.atan2(-gate_dir[1], gate_dir[0])), 2),
             "width": round(float(np.hypot(*gate_dir)), 4)},
    "post_gap": round(POST_GAP, 4), "spans": post_count - 1, "loose_span": LOOSE_SPAN,
    "posts_xy": [[round(float(q[0]), 3), round(float(q[1]), 3)] for q in POSTS],
    "counts": fence_summary, "removed": fence_removed, "extra": fence_extra,
    #가로대가 없는 구간을 막는 투명 벽 (yard_fence.py가 구간마다 하나씩 놓는다)
    "broken_spans": list(BROKEN_SPANS),
    "walls_ue": [[[round(float(POSTS[j][0]) * 100.0, 1), round(-float(POSTS[j][1]) * 100.0, 1), round(post_ground[j], 1)]
                  for j in (k, k + 1)] for k in BROKEN_SPANS],
}

with open(f"{OUT}/fence.json", "w", encoding="utf-8") as file:
    json.dump(fence, file, indent=1)

layout = {
    "campfire_ue": [CAMPFIRE[0] * 100.0, -CAMPFIRE[1] * 100.0],
    "gate_ue": [round(GATE_C[0] * 100.0, 1), round(-GATE_C[1] * 100.0, 1)],
    "lane_ue_at_gate": [round((GATE_C[0] + 1.6) * 100.0, 1), round(-float(lane_y(GATE_C[0] + 1.6)) * 100.0, 1)],
    "fence_bounds_ue": [round(float(POSTS[:, 0].min()) * 100.0), round(float(POSTS[:, 0].max()) * 100.0),
                        round(-float(POSTS[:, 1].max()) * 100.0), round(-float(POSTS[:, 1].min()) * 100.0)],
    "fence_count": post_count - 1, "terrain_outline_scale": round(FENCE_SCALE, 5),
    "feeder_ue": [FEEDER[0] * 100.0, -FEEDER[1] * 100.0], "telescope_ue": [TELESCOPE[0] * 100.0, -TELESCOPE[1] * 100.0],
    "fixed_trees_ue": [[round(x * 100.0, 1), round(-y * 100.0, 1), key] for (x, y, key, scale, yaw, sink) in FIXED_TREES],
    "mid_trees_ue": [[round(x * 100.0, 1), round(-y * 100.0, 1), key] for (x, y, key, scale, yaw, sink) in MID_TREES],
}

with open(f"{OUT}/layout.json", "w", encoding="utf-8") as file:
    json.dump(layout, file, indent=1)

# ---------------------------------------------------------------- 미리보기
#위쪽이 북쪽. preview.png는 주변 480 m, preview_yard.png는 마당 96 m
def preview(name, half, zoom):
    import bpy

    i_a, i_b = int(-half + 500 + YARD_C[0]), int(half + 500 + YARD_C[0])
    j_a, j_b = int(510 - half - YARD_C[1]), int(510 + half - YARD_C[1])
    x_left, y_top = i_a - 500.0, 510.0 - j_a
    gg = np.repeat(np.repeat(ground[j_a:j_b, i_a:i_b], zoom, 0), zoom, 1)
    hh = np.repeat(np.repeat(height[j_a:j_b, i_a:i_b], zoom, 0), zoom, 1)
    size = gg.shape[0]
    shade = 0.85 + 0.15 * np.clip(hh / 20.0, -1.0, 1.0)
    rgb = np.zeros((size, size, 4), dtype=np.float32)
    rgb[..., 0] = (0.30 + 0.25 * gg) * shade
    rgb[..., 1] = (0.50 - 0.18 * gg) * shade
    rgb[..., 2] = (0.22 - 0.05 * gg) * shade
    rgb[..., 3] = 1.0
    big = 1 if zoom >= 6 else 0

    def mark(points, color, half_px=0):
        for (x, y) in points:
            a = int((x - x_left) * zoom)
            b = int((y_top - y) * zoom)

            if half_px <= a < size - half_px and half_px <= b < size - half_px:
                rgb[b - half_px:b + half_px + 1, a - half_px:a + half_px + 1, :3] = color

    mark([(p[0], p[1]) for p in tree_points], (0.02, 0.18, 0.06), 1 + 3 * big)
    mark([(t[0], t[1]) for t in FIXED_TREES + MID_TREES], (0.02, 0.18, 0.06), 1 + 3 * big)
    mark([(p[0], p[1]) for p in bushes], (0.35, 0.85, 0.2), 2 * big)
    mark([(p[0], p[1]) for p in ferns], (0.1, 0.4, 0.3), 0) if big else None
    mark([(p[0], p[1]) for p in rocks], (0.75, 0.75, 0.8), 2 * big)
    mark([(p[0], p[1]) for p in logs], (0.5, 0.3, 0.1), 1 + big)
    mark([(p[1], p[2]) for p in GAP_PROPS], (0.5, 0.3, 0.1), big)
    line = []

    for k in range(post_count):
        a, b = POSTS[k], POSTS[(k + 1) % post_count]
        line += [tuple(a + (b - a) * t) for t in np.linspace(0.0, 1.0, 8 + 16 * big)]

    mark([tuple(q) for q in FENCE_PTS], (0.55, 0.45, 0.2), 0)          #지형·숲 기준 윤곽(옛 울타리 자리)
    mark(line, (0.9, 0.1, 0.1), 0)
    mark([tuple(q) for q in POSTS], (0.5, 0.0, 0.0), big)
    mark([GATE_C], (1.0, 1.0, 1.0), 1 + big)
    mark([CAMPFIRE], (1.0, 0.6, 0.0), 1 + 2 * big)
    mark([FEEDER, TELESCOPE], (0.2, 0.5, 1.0), 1 + 2 * big)

    image = bpy.data.images.new(name, size, size, alpha=False)
    image.pixels = np.clip(rgb[::-1], 0.0, 1.0).ravel()      #Blender 이미지는 아래 줄부터 저장
    image.filepath_raw = f"{OUT}/{name}.png"
    image.file_format = "PNG"
    image.save()


try:
    preview("preview", 240, 2)
    preview("preview_yard", 48, 10)
except Exception as error:      #미리보기는 실패해도 산출물에는 영향 없음
    print("preview skipped:", error)

flat_ok = float(np.abs(height[d_fence <= 4.0]).max())
print("TERRAIN height range m: %.1f .. %.1f / flat zone max |z|: %.4f" % (height.min(), height.max(), flat_ok))
print("TERRAIN fence: %d spans, post gap %.4f, gate width %.4f yaw %.2f, pieces %s, removed %s, extra %s"
      % (post_count - 1, POST_GAP, fence["gate"]["width"], fence["gate"]["yaw"], json.dumps(fence_summary),
         json.dumps(fence_removed), json.dumps(fence_extra)))
print("TERRAIN trees:", len(tree_points), "lone:", lone_count, "bushes:", len(bushes), "ferns:", len(ferns),
      "rocks:", len(rocks), "logs:", len(logs), "branches:", len(branches))
print("TERRAIN foliage:", json.dumps(summary))
print("TERRAIN layout:", json.dumps(layout))
