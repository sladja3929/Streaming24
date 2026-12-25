"""방송 화면에 놓는 꾸미기 소품 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/decor_props.py -- [대상...] [--nobake]

대상 (생략하면 전부):
- snakeplant: SM_SnakePlant. 노란 테두리 산세베리아('Laurentii')와 도자기 화분. 잎이 두꺼워 마스크 없이 불투명 메시로 만든다

잎 무늬는 잎마다 실제 길이·폭(m) 좌표로 계산해 한 장(잎 번호 순서로 가로로 나눔)에 담고, 재질이 "leaf" UV로 읽어 굽는다.
원점은 받침 바닥 가운데, 정면은 -Y.
"""
import math, os, sys

import bmesh, bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_living as fl
from furniture_living import k, new_obj

sys.path.insert(0, "D:/unreal/Streaming24/.claude/skills/texture-material/scripts")
import matkit as mk

SHOTS = "D:/unreal/Streaming24/WorkData/Record/shots"

# ------------------------------------------------------------------ 산세베리아 치수 (m)
SAUCER_H = 0.007                                         #받침 접시 바닥 두께
POT_H, POT_R, FOOT_R, WALL = 0.112, 0.066, 0.050, 0.0055 #화분 높이, 윗반지름, 아래 반지름, 두께
RIM_Z = SAUCER_H + POT_H
SOIL_Z = RIM_Z - 0.013
SOIL_R = POT_R - WALL - 0.0005

#잎: 길이, 최대 폭, 뻗는 방향(도), 밑동 거리, 밑동 기울기, 끝 기울기, 비틀림(도), 옆으로 흐름(도), 끝이 마른 길이, 밝기
LEAVES = [
    (0.285, 0.044, 100, 0.008, 2, 9, 38, 5, 0.000, 1.00),
    (0.252, 0.047, 215, 0.011, 4, 16, -30, -4, 0.003, 0.95),
    (0.238, 0.045, 330, 0.012, 5, 18, 34, 6, 0.000, 1.00),
    (0.214, 0.046, 32, 0.016, 8, 24, -26, 4, 0.000, 0.95),
    (0.196, 0.043, 160, 0.018, 10, 27, 30, -6, 0.004, 1.00),
    (0.176, 0.044, 272, 0.020, 11, 25, -20, 5, 0.000, 1.05),
    (0.150, 0.038, 65, 0.026, 15, 33, 22, 0, 0.000, 1.05),
    (0.134, 0.036, 195, 0.028, 17, 36, -18, 4, 0.002, 1.05),
    (0.112, 0.031, 305, 0.032, 14, 30, 16, -5, 0.000, 1.30),
    (0.226, 0.042, 125, 0.020, 6, 20, 24, 7, 0.000, 0.95),
    (0.188, 0.041, 355, 0.024, 12, 30, -28, -4, 0.000, 1.00),
]
BURY = 0.012                                             #흙에 묻힌 길이
ACROSS, ALONG = 8, 24                                    #잎 하나의 가로·세로 칸
CELL_W, CELL_H = 256, 1536                               #무늬 한 장에서 잎 하나가 쓰는 픽셀


def width_at(t):
    """밑동이 좁고 가운데 위가 가장 넓으며 끝이 뾰족한 폭 (최대 폭에 대한 비율)"""
    t = np.asarray(t, dtype=np.float64)
    grow = 0.46 + 0.54 * np.clip(t / 0.56, 0, 1) ** 1.25 * (1.9 - 0.9 * np.clip(t / 0.56, 0, 1))
    tip = 1.0 - np.clip((t - 0.56) / 0.44, 0, 1) ** 2.1
    return np.clip(grow, 0, 1) * np.clip(tip, 0.004, 1)


# ------------------------------------------------------------------ 잎 무늬
def smooth(a, b, x):
    u = np.clip((x - a) / (b - a), 0, 1)
    return u * u * (3 - 2 * u)


def noise1(x, period, seed):
    """값이 -1~1인 부드러운 1차원 노이즈. period: 한 칸의 길이(m)"""
    table = np.random.default_rng(seed).uniform(-1, 1, 4096)
    p = np.asarray(x) / period + 1000.0
    i = np.floor(p).astype(np.int64)
    f = p - i
    f = f * f * (3 - 2 * f)
    return table[i % 4096] * (1 - f) + table[(i + 1) % 4096] * f


def noise2(x, y, px, py, seed):
    """가로·세로 칸 크기가 다른 2차원 노이즈"""
    table = np.random.default_rng(seed).uniform(-1, 1, (512, 512))
    a, b = np.asarray(x) / px + 200.0, np.asarray(y) / py + 200.0
    i, j = np.floor(a).astype(np.int64), np.floor(b).astype(np.int64)
    f, g = a - i, b - j
    f, g = f * f * (3 - 2 * f), g * g * (3 - 2 * g)
    i, j, i1, j1 = i % 512, j % 512, (i + 1) % 512, (j + 1) % 512
    return (table[i, j] * (1 - f) + table[i1, j] * f) * (1 - g) + (table[i, j1] * (1 - f) + table[i1, j1] * f) * g


def leaf_pattern(n):
    """RGB: 선형 색, A: 세로 섬유의 높이"""
    length, width, _, _, _, _, _, _, dry, bright = LEAVES[n]
    seed = 100 * (n + 1)
    v = (np.arange(CELL_H) + 0.5) / CELL_H
    s = ((np.arange(CELL_W) + 0.5) / CELL_W) * 2 - 1
    S, V = np.meshgrid(s, v)
    half = width_at(V) * width / 2
    X, Y = S * half, V * length

    #가로 줄무늬: 세로 섬유마다 위아래로 밀려 톱니처럼 끊김
    shift = 0.0016 * noise2(X, Y, 0.0005, 0.018, seed + 1) + 0.0024 * noise2(X, Y, 0.0016, 0.030, seed + 2) + 0.0030 * noise2(X, Y, 0.0060, 0.045, seed + 3)
    yb = Y + shift + 0.0035 * (X / 0.022) ** 2
    band = 0.85 * noise1(yb, 0.0044, seed + 4) + 0.60 * noise1(yb, 0.0021, seed + 5)
    band += 0.35 * noise1(Y, 0.040, seed + 6) + 0.30 * noise2(X, Y, 0.0004, 0.006, seed + 7) + 0.10
    dark = smooth(-0.50, 0.50, band)
    pale = np.array((0.150, 0.225, 0.105))
    deep = np.array((0.012, 0.040, 0.016))
    col = pale * (1 - dark[..., None]) + deep * dark[..., None]
    col *= (1 + 0.16 * noise2(X, Y, 0.0004, 0.030, seed + 8) + 0.14 * noise2(X, Y, 0.012, 0.050, seed + 9))[..., None]

    #노란 테두리: 좌우 폭이 따로 변하고, 안쪽으로 가는 줄이 드물게 들어감
    edge = half - np.abs(X)
    wide = np.where(S < 0, noise1(Y, 0.050, seed + 10), noise1(Y, 0.050, seed + 11))
    fine = np.where(S < 0, noise1(Y, 0.009, seed + 12), noise1(Y, 0.009, seed + 13))
    band_w = (0.0047 + 0.0016 * wide + 0.0004 * fine) * np.clip(half / (width * 0.42), 0.25, 1.0)
    yellow = 1 - smooth(-0.00018, 0.00018, edge - band_w)
    vein = np.where(S < 0, noise2(X, Y, 0.0005, 0.11, seed + 14), noise2(X, Y, 0.0005, 0.11, seed + 54))
    streak = smooth(0.80, 0.92, vein) * (1 - smooth(0.0, 0.0032, edge - band_w))
    yellow = np.maximum(yellow, 0.8 * streak)
    gold = np.array((0.560, 0.470, 0.105)) * (1 + 0.10 * noise2(X, Y, 0.0006, 0.040, seed + 15) + 0.10 * noise1(Y, 0.06, seed + 16))[..., None]
    gold = gold * (1 - 0.35 * smooth(0.0007, 0.0, edge))[..., None]
    col = col * (1 - yellow[..., None]) + gold * yellow[..., None]

    #밑동은 옅고 끝은 가늘게 마름
    root = 1 - smooth(0.0, 0.05, Y - BURY)
    col = col * (1 - 0.45 * root[..., None]) + np.array((0.26, 0.27, 0.13)) * 0.45 * root[..., None]
    col *= bright

    if dry:
        d = smooth(length - dry * 1.4, length - dry * 0.7, Y + 0.0008 * noise2(X, Y, 0.0008, 0.002, seed + 17))[..., None]
        col = col * (1 - d) + np.array((0.115, 0.060, 0.026)) * d

    fiber = 0.5 + 0.30 * noise2(X, Y, 0.0005, 0.050, seed + 18) + 0.15 * noise2(X, Y, 0.0013, 0.080, seed + 19) - 0.06 * dark
    return np.dstack((np.clip(col, 0.002, 0.9), np.clip(fiber, 0, 1))).astype(np.float32)


def leaf_atlas():
    n = len(LEAVES)
    im = bpy.data.images.get("LeafPattern") or bpy.data.images.new("LeafPattern", CELL_W * n, CELL_H, alpha=True)
    im.colorspace_settings.name = "sRGB"
    im.alpha_mode = "CHANNEL_PACKED"
    px = np.concatenate([leaf_pattern(i) for i in range(n)], axis=1)
    #8비트로 담아 .blend 용량을 줄임. 어두운 녹색이 뭉개지지 않게 색만 sRGB로 바꿔 넣음
    px[..., :3] = np.where(px[..., :3] <= 0.0031308, px[..., :3] * 12.92, 1.055 * px[..., :3] ** (1 / 2.4) - 0.055)
    im.pixels.foreach_set(px.ravel())
    im.update()
    im.pack()
    return im


# ------------------------------------------------------------------ 재질
def leaf_material():
    m, N, b, vec = mk.new_mat("P_Snake_Leaf")
    uv = N.n("ShaderNodeUVMap")
    uv.uv_map = "leaf"
    t = N.n("ShaderNodeTexImage")
    t.image = leaf_atlas()
    t.extension = "EXTEND"
    N.l(uv.outputs["UV"], t.inputs["Vector"])
    rough = N.maprange(N.noise(38.0, 4, vec).outputs["Fac"], 0.3, 0.7, 0.36, 0.50)
    mk.finish(N, b, mk.ao_mul(N, t.outputs["Color"], 0.03, 0.45), rough, t.outputs["Alpha"], 0.5, 0.00035)
    return m


def pot_material():
    """무광에 가까운 상아색 유약. 철 성분 점이 드문드문 있고 물레 자국이 약하게 남음"""
    m, N, b, vec = mk.new_mat("P_Snake_Pot")
    base = N.ramp(N.noise(9.0, 4, vec).outputs["Fac"], (0.560, 0.505, 0.405), (0.660, 0.610, 0.510), 0.3, 0.7)
    dist, rnd = mk.voronoi_cell(N, mk.mapping(N, vec, (230.0,) * 3))
    pick = N.maprange(rnd, 0.80, 0.82, 0.0, 1.0)
    speck = N.math("MULTIPLY", N.maprange(dist, 0.16, 0.26, 1.0, 0.0), pick)
    col = N.mix(N.math("MULTIPLY", speck, 0.75), base, (0.120, 0.070, 0.036, 1))
    rings = N.noise(1.0, 3, mk.mapping(N, vec, (3.0, 3.0, 330.0))).outputs["Fac"]
    rough = N.maprange(N.noise(24.0, 4, vec).outputs["Fac"], 0.3, 0.7, 0.34, 0.46)
    mk.finish(N, b, mk.ao_mul(N, col, 0.03, 0.42), rough, rings, 0.35, 0.0006)
    return m


def soil_material():
    m, N, b, vec = mk.new_mat("P_Snake_Soil")
    dist, rnd = mk.voronoi_cell(N, mk.mapping(N, vec, (330.0,) * 3))
    col = N.ramp(rnd, (0.016, 0.010, 0.007), (0.068, 0.042, 0.026))
    col = N.mix(N.maprange(rnd, 0.955, 0.965, 0.0, 0.85), col, (0.46, 0.44, 0.40, 1))
    h = N.math("ADD", N.maprange(dist, 0.0, 0.7, 1.0, 0.0), N.noise(900.0, 3, vec).outputs["Fac"])
    mk.finish(N, b, mk.ao_mul(N, col, 0.012, 0.35), 0.92, h, 0.7, 0.0011)
    return m


# ------------------------------------------------------------------ 형태
def build_leaf(n, mat):
    length, width, phi, r0, lean0, lean1, twist, sway, _, _ = LEAVES[n]
    phi = math.radians(phi)
    out = Vector((math.cos(phi), math.sin(phi), 0))
    side = Vector((-math.sin(phi), math.cos(phi), 0))
    p = out * r0 + Vector((0, 0, SOIL_Z)) - Vector((0, 0, BURY))
    ts = [1 - (1 - i / ALONG) ** 1.15 for i in range(ALONG + 1)]
    rings, last = [], 0.0

    for t in ts:
        a = math.radians(lean0 + (lean1 - lean0) * t ** 1.4)
        c = math.radians(sway * math.sin(math.pi * t * 0.9))
        T = (Vector((0, 0, math.cos(a))) + out * math.sin(a) + side * math.sin(c)).normalized()
        p = p + T * (t - last) * length
        last = t
        A = (side - T * side.dot(T)).normalized()
        A = Matrix.Rotation(math.radians(twist) * t ** 1.3, 3, T) @ A
        inner = T.cross(A)                               #오목한 쪽 (무리 안쪽)
        w = float(width_at(t)) * width / 2
        arc = 1.25 * (1 - t) ** 2.2 + 0.30               #밑동은 깊은 골, 위로 갈수록 평평
        R = w / arc
        thick = 0.0034 * min(1.0, w / 0.009) * (1 - 0.35 * t)
        row = []

        for j in range(ACROSS + 1):
            s = -1 + 2 * j / ACROSS
            q = p + A * (R * math.sin(s * arc)) + inner * (R * (1 - math.cos(s * arc)))
            q = q + inner * (0.0016 * s * abs(s) * math.sin(t * 13.0 + n * 1.7) * min(1.0, 3 * t))
            nrm = (inner * math.cos(s * arc) - A * math.sin(s * arc)).normalized()
            h = (thick * (1 - s * s) ** 0.6 + 0.0007 * min(1.0, w / 0.004)) / 2
            row.append((q + nrm * h, q - nrm * h, s, w))

        rings.append(row)

    bm = bmesh.new()
    lay, src = bm.loops.layers.uv.new("UVMap"), bm.loops.layers.uv.new("leaf")
    V = [[(bm.verts.new(f), bm.verts.new(b)) for f, b, _, _ in row] for row in rings]

    def face(corners, back, rim=0.0):
        """corners: (세로 칸, 가로 칸, 앞뒤). rim: 옆면이 앞면 조각 바깥으로 붙는 폭"""
        f = bm.faces.new([V[i][j][q] for i, j, q in corners])
        f.smooth = True

        for loop, (i, j, q) in zip(f.loops, corners):
            _, _, s, w = rings[i][j]
            x = s * w + (rim * (1 if s > 0 else -1) if q and not back else 0.0)
            loop[lay].uv = ((x if back else -x) + 0.08 * (2 * n + back), ts[i] * length)
            loop[src].uv = ((n + 0.5 + 0.4985 * s) / len(LEAVES), ts[i])

    for i in range(ALONG):
        for j in range(ACROSS):
            face([(i, j, 0), (i + 1, j, 0), (i + 1, j + 1, 0), (i, j + 1, 0)], False)
            face([(i, j, 1), (i, j + 1, 1), (i + 1, j + 1, 1), (i + 1, j, 1)], True)

        face([(i, 0, 0), (i, 0, 1), (i + 1, 0, 1), (i + 1, 0, 0)], False, 0.0009)
        face([(i, ACROSS, 0), (i + 1, ACROSS, 0), (i + 1, ACROSS, 1), (i, ACROSS, 1)], False, 0.0009)

    o = new_obj(f"leaf{n}", bm)
    k.assign(o, mat)
    return o


def drop_center(o):
    """흙·화분·책상에 가려 보이지 않는 가운데 원판을 지움"""
    bm = bmesh.new()
    bm.from_mesh(o.data)
    hidden = [f for f in bm.faces if any(math.hypot(v.co.x, v.co.y) < 1e-6 for v in f.verts)]
    bmesh.ops.delete(bm, geom=hidden, context="FACES")
    bm.to_mesh(o.data)
    bm.free()


def build_pot(mat):
    z0 = SAUCER_H
    r = lambda z: FOOT_R + (POT_R - FOOT_R) * ((z - z0) / POT_H) ** 0.8
    outer = [(FOOT_R - 0.004, z0 + 0.0002), (FOOT_R - 0.0012, z0 + 0.0010), (FOOT_R + 0.0004, z0 + 0.0032)]
    outer += [(r(z0 + h), z0 + h) for h in (0.012, 0.030, 0.052, 0.076, 0.098)]
    rim = [(POT_R + 0.0002, RIM_Z - 0.0030), (POT_R - 0.0006, RIM_Z - 0.0009), (POT_R - WALL / 2, RIM_Z), (POT_R - WALL + 0.0006, RIM_Z - 0.0009),
           (POT_R - WALL, RIM_Z - 0.0030)]
    pot = k.lathe("pot", outer + rim + [(SOIL_R - 0.0008, SOIL_Z - 0.006), (0.0, SOIL_Z - 0.006), (0.0, z0 + 0.0002)], mat, 64, 50)
    drop_center(pot)
    a = FOOT_R + 0.0045
    dish = k.lathe("saucer", [(0.0, 0.0), (a - 0.006, 0.0), (a, 0.0014), (a + 0.0100, 0.0125), (a + 0.0106, 0.0140), (a + 0.0096, 0.0149),
                              (a + 0.0080, 0.0146), (a - 0.0006, SAUCER_H), (FOOT_R - 0.008, SAUCER_H), (0.0, SAUCER_H)], mat, 64, 50)
    drop_center(dish)
    return [pot, dish]


def build_soil(mat):
    rng = np.random.default_rng(7)
    seg, rows = 40, 9
    bm = bmesh.new()
    feet = [Vector((math.cos(math.radians(l[2])) * l[3], math.sin(math.radians(l[2])) * l[3])) for l in LEAVES]

    def height(x, y):
        d = min((Vector((x, y)) - f).length for f in feet)
        bump = float(noise2(x, y, 0.011, 0.011, 31)) * 0.0016 + float(noise2(x, y, 0.004, 0.004, 32)) * 0.0010
        return SOIL_Z + bump + 0.0035 * max(0.0, 1 - d / 0.018)

    top = bm.verts.new((0, 0, height(0, 0)))
    rings = []

    for i in range(1, rows + 1):
        rad = SOIL_R * i / rows
        pts = [(rad * math.cos(math.tau * j / seg), rad * math.sin(math.tau * j / seg)) for j in range(seg)]
        rings.append([bm.verts.new((x, y, height(x, y))) for x, y in pts])

    for j in range(seg):
        bm.faces.new((top, rings[0][j], rings[0][(j + 1) % seg]))

        for i in range(rows - 1):
            bm.faces.new((rings[i][j], rings[i + 1][j], rings[i + 1][(j + 1) % seg], rings[i][(j + 1) % seg]))

    #나무껍질 조각과 흙덩이
    for _ in range(46):
        rad, ang = (SOIL_R - 0.006) * math.sqrt(rng.uniform(0.02, 1)), rng.uniform(0, math.tau)
        x, y = rad * math.cos(ang), rad * math.sin(ang)
        size = rng.uniform(0.0014, 0.0034)
        M = Matrix.Translation((x, y, height(x, y) + size * 0.15)) @ Matrix.Rotation(rng.uniform(0, 6.28), 4, "Z") @ Matrix.Rotation(rng.uniform(-0.6, 0.6), 4, "X")
        bmesh.ops.create_icosphere(bm, subdivisions=1, radius=size, matrix=M @ Matrix.Diagonal((1.6, 1.0, 0.55, 1)))

    for f in bm.faces:
        f.smooth = True

    o = new_obj("soil", bm)
    k.assign(o, mat)
    return o


def stretched(me, uv):
    """가로세로 밀도 비가 1.5를 넘는 넓이의 비율"""
    me.calc_loop_triangles()
    bad = total = 0.0

    for t in me.loop_triangles:
        a, b, c = (me.vertices[i].co for i in t.vertices)
        e1, e2 = b - a, c - a

        if t.area < 1e-10:
            continue

        x = e1.normalized()
        y = t.normal.cross(x)
        P = np.array(((e1.dot(x), e2.dot(x)), (e1.dot(y), e2.dot(y))))
        u = uv[list(t.loops)]
        s = np.linalg.svd(np.column_stack((u[1] - u[0], u[2] - u[0])) @ np.linalg.inv(P), compute_uv=False)
        total += t.area
        bad += t.area * (s[0] > 1.5 * s[1])

    return bad / total


def lay_uv(obj, leaf_mat):
    """잎은 만들 때 넣은 실제 길이 좌표를 그대로 쓰고, 나머지만 펼친 뒤 함께 배치 (조각 간격은 장 크기의 0.4%)"""
    me = obj.data
    #UV 연산은 재질에 든 이미지의 가로세로 비를 UV에 곱하므로, 정사각이 아닌 무늬 이미지는 배치하는 동안 뗌
    held = [(n, n.image) for n in leaf_mat.node_tree.nodes if n.type == "TEX_IMAGE"]

    for node, _ in held:
        node.image = None

    me.uv_layers.active = me.uv_layers["UVMap"]
    me.uv_layers["UVMap"].active_render = True
    slot = [m.name for m in me.materials].index(leaf_mat.name)
    k._activate(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="DESELECT")
    bpy.ops.object.mode_set(mode="OBJECT")

    for f in me.polygons:
        f.select = f.material_index != slot

    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(50), island_margin=0.0, scale_to_bounds=False)
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=0.004, shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")

    for node, im in held:
        node.image = im

    n = len(me.loops)
    uv = np.empty(n * 2)
    me.uv_layers["UVMap"].data.foreach_get("uv", uv)
    uv = uv.reshape(-1, 2)
    a2 = 0.0

    for f in me.polygons:
        q = uv[list(f.loop_indices)]
        a2 += abs(np.sum(q[:, 0] * np.roll(q[:, 1], -1) - np.roll(q[:, 0], -1) * q[:, 1])) / 2

    print(f"UV {obj.name}: 채움 {a2:.2f}, 1K당 {1024 * math.sqrt(a2 / sum(f.area for f in me.polygons)):.0f} px/m, 범위 {uv.min():.3f}~{uv.max():.3f}, 1.5배 넘게 늘어난 넓이 {stretched(me, uv):.0%}")


def make_snakeplant(do_bake):
    leaf, pot, soil = leaf_material(), pot_material(), soil_material()
    parts = [build_leaf(i, leaf) for i in range(len(LEAVES))] + build_pot(pot) + [build_soil(soil)]
    obj = k.join(parts, "SnakePlant")
    k.link(obj, "SnakePlant")
    k.finalize(obj, origin="keep")
    k.shade(obj, 50)

    if do_bake:
        lay_uv(obj, leaf)
        k.bake(obj, size=1024, samples=32, keep_uv=True)
        obj.data.uv_layers.remove(obj.data.uv_layers["leaf"])
        k.export("SnakePlant")

    k.stats(["SnakePlant"], budget="prop")
    k.shot([obj], f"{SHOTS}/snake_cam.png", direction=(0.25, -1.0, 0.21), pad=1.15, size=(900, 1000))
    k.shot([obj], f"{SHOTS}/snake_top.png", direction=(-0.6, -1.0, 1.1), pad=1.15, size=(900, 900))


MAKE = {"snakeplant": make_snakeplant}

if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    bake = "--nobake" not in args
    names = [a for a in args if not a.startswith("--")] or list(MAKE)

    for name in names:
        fl.reset()
        k.setup_scene()
        MAKE[name](bake)
        print("DONE", name)
