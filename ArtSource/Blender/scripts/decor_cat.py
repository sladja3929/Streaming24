"""고양이 도자기 장식품: 어미와 새끼 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/decor_cat.py -- [mother|kitten ...] [--nobake]

- mother: SM_CatMother. 앉아서 새끼 쪽을 내려다보는 삼색이
- kitten: SM_CatKitten. 고개를 들어 올려다보는 치즈 새끼

몸은 부위(타원체·굵기가 변하는 막대)의 거리 함수를 부드럽게 이어 붙인 곡면이다. 길이 단위는 cm이고 마지막에 m로 바꾼다.
원점은 바닥 가운데, 정면은 -Y. 어미는 화면 오른쪽(+X)을 내려다보므로 새끼는 어미의 +X 쪽에 둔다.
"""
import math, os, sys

import bmesh, bpy
import numpy as np
import openvdb
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_living as fl
import prop_common as pc
import record_props as rp
from furniture_living import k, new_obj

sys.path.insert(0, "D:/unreal/Streaming24/.claude/skills/texture-material/scripts")
import matkit as mk

SHOTS = "D:/unreal/Streaming24/WorkData/Record/shots"
FACE = 9.0                                               #얼굴 그림 한 장이 덮는 폭 (머리 크기 1 기준 cm)


# ------------------------------------------------------------------ 거리 함수
def ellipsoid(p, c, r):
    q = (p - np.array(c)) / np.array(r)
    n = np.linalg.norm(q, axis=-1)
    g = np.linalg.norm(q / np.array(r), axis=-1)
    return n * (n - 1.0) / np.maximum(g, 1e-6)


def rod(p, a, b, ra, rb, squash=None):
    """끝마다 굵기가 다른 막대. squash: (축, 배율) 한 방향으로 납작하게"""
    a, b = np.array(a, float), np.array(b, float)
    d = b - a
    t = np.clip(((p - a) @ d) / (d @ d), 0, 1)
    v = p - (a + t[..., None] * d)

    if squash:
        ax, f = np.array(squash[0], float), squash[1]
        v = v + (v @ ax)[..., None] * ax * (1 / f - 1)

    return np.linalg.norm(v, axis=-1) - (ra + (rb - ra) * t)


def smin(a, b, w):
    h = np.maximum(w - np.abs(a - b), 0) / w
    return np.minimum(a, b) - h * h * h * w / 6


def smax(a, b, w):
    return -smin(-a, -b, w)


def head_frame(c):
    """머리 기준 좌표 → 몸 좌표. yaw: +이면 화면 오른쪽을 봄, pitch: +이면 내려다봄, roll: 갸웃"""
    yaw, pitch, roll = c["look"]
    return (Matrix.Translation(c["head"]) @ Matrix.Rotation(math.radians(yaw), 4, "Z") @ Matrix.Rotation(math.radians(pitch), 4, "X")
            @ Matrix.Rotation(math.radians(roll), 4, "Y") @ Matrix.Scale(c["head_size"], 4))


CATS = {
    #어미: 길게 뻗은 등과 목
    "mother": dict(
        name="CatMother", head=(0.0, -2.6, 16.6), head_size=1.0, look=(24, 13, 7), step=0.11, tris=9000,
        body=[("e", (0, 2.3, 4.7), (4.5, 5.0, 4.9), 0), ("r", (0, 1.4, 6.5), (0, -1.5, 12.3), 4.0, 2.6, 2.2), ("e", (0, -2.5, 9.8), (2.5, 2.0, 3.4), 1.6),
              ("r", (0, -1.4, 12.0), (0, -2.0, 15.4), 2.45, 2.15, 1.4),
              ("e", (3.35, 1.0, 3.5), (2.0, 3.9, 3.4), 1.0), ("e", (-3.35, 1.0, 3.5), (2.0, 3.9, 3.4), 1.0),
              ("r", (1.45, -3.0, 8.6), (1.25, -4.3, 1.3), 1.5, 0.95, 0.9), ("r", (-1.45, -3.0, 8.6), (-1.25, -4.3, 1.3), 1.5, 0.95, 0.9),
              ("e", (1.25, -5.1, 0.75), (1.12, 1.6, 0.95), 0.5), ("e", (-1.25, -5.1, 0.75), (1.12, 1.6, 0.95), 0.5),
              ("e", (3.9, -2.9, 0.75), (1.05, 1.9, 0.9), 0.6), ("e", (-3.9, -2.9, 0.75), (1.05, 1.9, 0.9), 0.6)],
        tail=[(1.0, 6.8, 1.5), (-3.2, 6.5, 1.2), (-6.2, 3.2, 1.05), (-6.9, -0.8, 1.0), (-5.6, -4.6, 0.95), (-2.6, -7.1, 0.95), (0.6, -7.6, 1.0), (2.4, -7.2, 1.25)],
        tail_r=(1.25, 0.85), ear=(1.95, 2.45, 4.6, 1.60)),
    #새끼: 머리가 크고 몸이 짧고 귀가 큼
    "kitten": dict(
        name="CatKitten", head=(0.0, -1.0, 8.05), head_size=0.86, look=(-26, -13, -9), step=0.075, tris=6500,
        body=[("e", (0, 1.0, 2.5), (2.75, 2.9, 2.6), 0), ("r", (0, 0.7, 3.6), (0, -0.5, 6.0), 2.2, 1.65, 1.2), ("e", (0, -1.2, 4.6), (1.5, 1.25, 1.8), 0.9),
              ("e", (2.0, 0.4, 1.8), (1.2, 2.1, 1.8), 0.6), ("e", (-2.0, 0.4, 1.8), (1.2, 2.1, 1.8), 0.6),
              ("r", (0.95, -1.6, 3.9), (0.9, -2.2, 0.7), 0.95, 0.68, 0.55), ("r", (-0.95, -1.6, 3.9), (-0.9, -2.2, 0.7), 0.95, 0.68, 0.55),
              ("e", (0.92, -2.65, 0.45), (0.78, 1.0, 0.62), 0.3), ("e", (-0.92, -2.65, 0.45), (0.78, 1.0, 0.62), 0.3),
              ("e", (2.35, -1.5, 0.45), (0.7, 1.15, 0.6), 0.35), ("e", (-2.35, -1.5, 0.45), (0.7, 1.15, 0.6), 0.35)],
        tail=[(0.3, 3.4, 0.9), (2.4, 3.9, 0.8), (4.3, 2.8, 0.75), (5.2, 0.8, 0.8), (5.3, -1.0, 1.15), (4.9, -2.0, 1.75)],
        tail_r=(0.78, 0.55), ear=(1.90, 2.60, 4.45, 1.70)),
}


def spline(pts, n=40):
    """통과점을 지나는 부드러운 곡선"""
    P = [Vector(p) for p in pts]
    P = [2 * P[0] - P[1]] + P + [2 * P[-1] - P[-2]]
    out = []

    for i in range(1, len(P) - 2):
        a, b, c, d = P[i - 1:i + 3]

        for j in range(n // (len(pts) - 1)):
            t = j / (n // (len(pts) - 1))
            out.append(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))

    return out + [Vector(pts[-1])]


def field(c, p):
    d = None

    for part in c["body"]:
        q = ellipsoid(p, part[1], part[2]) if part[0] == "e" else rod(p, part[1], part[2], part[3], part[4])
        d = q if d is None else smin(d, q, part[-1])

    #머리: 두개골, 볼, 주둥이, 턱
    H = np.array(head_frame(c).inverted())
    h = p @ H[:3, :3].T + H[:3, 3]
    s = c["head_size"]
    skull = ellipsoid(h, (0, 0.1, 0.25), (3.0, 2.75, 2.6))
    skull = smin(skull, ellipsoid(h, (1.35, -1.0, -0.75), (1.75, 1.6, 1.45)), 1.2)
    skull = smin(skull, ellipsoid(h, (-1.35, -1.0, -0.75), (1.75, 1.6, 1.45)), 1.2)
    skull = smin(skull, ellipsoid(h, (0.52, -2.45, -0.85), (0.85, 0.85, 0.70)), 0.75)
    skull = smin(skull, ellipsoid(h, (-0.52, -2.45, -0.85), (0.85, 0.85, 0.70)), 0.75)
    skull = smin(skull, ellipsoid(h, (0, -2.75, -0.35), (0.42, 0.55, 0.36)), 0.5)
    skull = smin(skull, ellipsoid(h, (0, -2.0, -1.5), (0.85, 0.9, 0.55)), 0.6)

    #귀: 앞뒤로 납작한 원뿔에서 안쪽을 파냄
    x0, x1, top, r = c["ear"]

    for sx in (-1, 1):
        ear = rod(h, (sx * x0 * 0.86, 0.35, 1.7), (sx * x1, 0.45, top - 0.45), r, 0.46, ((0, 1, 0), 0.62))
        dig = rod(h, (sx * x0 * 0.92, -0.74, 1.9), (sx * x1 * 0.985, -0.30, top - 1.30), r * 0.68, 0.12, ((0, 1, 0), 0.55))
        skull = smin(skull, smax(ear, -dig, 0.18), 0.55)

    d = smin(d, skull * s, 1.1 * s)

    #꼬리는 몸에 얕게만 붙음
    t = spline(c["tail"])
    tail = None

    for i in range(len(t) - 1):
        f0, f1 = i / (len(t) - 1), (i + 1) / (len(t) - 1)
        lerp = lambda f: c["tail_r"][0] + (c["tail_r"][1] - c["tail_r"][0]) * f
        q = rod(p, t[i], t[i + 1], lerp(f0), lerp(f1))
        tail = q if tail is None else np.minimum(tail, q)

    d = smin(d, tail, 0.45)
    #바닥에 닿는 면. 가장자리가 살짝 말림
    return smax(d, -p[..., 2], 0.25)


def build(c):
    st = c["step"]
    lo, hi = np.array((-9.5, -10.0, -0.6)), np.array((9.5, 9.5, 23.0))

    if c["name"] == "CatKitten":
        lo, hi = np.array((-5.0, -5.5, -0.5)), np.array((7.0, 5.5, 13.5))

    n = np.ceil((hi - lo) / st).astype(int)
    ax = [lo[i] + st * np.arange(n[i]) for i in range(3)]
    vol = np.empty(n, np.float32)

    #덩어리 가운데가 표면에서 먼 곳은 부호만 채우고, 표면을 품은 덩어리만 촘촘히 계산
    B = 12
    cells = [np.arange(0, n[i], B) for i in range(3)]
    mid = np.stack(np.meshgrid(*[lo[i] + st * (cells[i] + B / 2) for i in range(3)], indexing="ij"), axis=-1)
    far = field(c, mid)

    for idx in np.ndindex(far.shape):
        sl = tuple(slice(cells[i][idx[i]], cells[i][idx[i]] + B) for i in range(3))

        if abs(far[idx]) > st * B * 1.6 + 0.6:
            vol[sl] = np.sign(far[idx]) * 4.0
        else:
            vol[sl] = field(c, np.stack(np.meshgrid(*[ax[i][sl[i]] for i in range(3)], indexing="ij"), axis=-1))

    grid = openvdb.FloatGrid(background=5.0)
    grid.copyFromArray(np.clip(vol, -4.9, 4.9))
    pts, quads = grid.convertToQuads(isovalue=0.0)
    bm = bmesh.new()
    vs = [bm.verts.new(lo + st * p) for p in pts.astype(float)]

    for q in quads:
        bm.faces.new([vs[i] for i in q[::-1]])

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj(c["name"], bm)
    md = o.modifiers.new("smooth", "SMOOTH")
    md.factor, md.iterations = 0.5, 4
    md = o.modifiers.new("dec", "DECIMATE")
    md.ratio = c["tris"] / (2 * len(quads))
    k._activate(o)

    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)

    print(f"{c['name']} 원본 {2 * len(quads)} → {len(o.data.polygons)}")
    return o


# ------------------------------------------------------------------ 칠
def face_image(kind, size=1024):
    """머리 정면에 비추는 붓 그림. R: 검은 선(눈·입·수염), G: 분홍(코·볼), B: 눈의 반짝임"""
    a = (np.arange(size) + 0.5) / size * FACE - FACE / 2
    X, Z = np.meshgrid(a, a)
    line, pink, spark = np.zeros_like(X), np.zeros_like(X), np.zeros_like(X)

    def stroke(pts, w0, w1, amount=1.0):
        nonlocal line
        q = spline([(*p, 0) for p in pts], 48)

        for i in range(len(q) - 1):
            f = (i + 0.5) / (len(q) - 1)
            w = w0 + (w1 - w0) * abs(2 * f - 1)
            d = np.hypot(X - (q[i].x + q[i + 1].x) / 2, Z - (q[i].y + q[i + 1].y) / 2)
            line = np.maximum(line, amount * np.clip((w - d) / 0.035 + 0.5, 0, 1))

    for s in (-1, 1):
        if kind == "mother":
            #지그시 감은 눈: 아래로 볼록한 호와 바깥 속눈썹
            stroke([(s * 0.72, 0.42), (s * 1.02, 0.10), (s * 1.45, 0.02), (s * 1.88, 0.22), (s * 2.12, 0.60)], 0.105, 0.05)
            stroke([(s * 1.92, 0.24), (s * 2.10, 0.20), (s * 2.28, 0.26)], 0.055, 0.03)
        else:
            #동그랗게 뜬 눈
            d = np.hypot((X - s * 1.32) / 0.50, (Z - 0.28) / 0.60)
            line = np.maximum(line, np.clip((1 - d) / 0.07 + 0.5, 0, 1))
            spark = np.maximum(spark, np.clip((0.15 - np.hypot(X - s * 1.32 + 0.16, Z - 0.50)) / 0.035 + 0.5, 0, 1))

        stroke([(0, -0.62), (0, -0.88), (s * 0.18, -1.10), (s * 0.48, -1.14), (s * 0.72, -0.98)], 0.05, 0.035)

        for j, (z0, z1) in enumerate(((-0.62, -0.32), (-0.80, -0.82), (-0.98, -1.30))):
            stroke([(s * 1.45, z0), (s * 2.0, (z0 + z1) / 2 + 0.05), (s * 2.65, z1)], 0.022, 0.014, 0.75)

        pink = np.maximum(pink, 0.30 * np.exp(-(((X - s * 1.95) / 0.52) ** 2 + ((Z + 0.52) / 0.36) ** 2)))

    nose = np.clip((0.34 - np.abs(X) - np.maximum(0, -(Z + 0.30)) * 0.95 - np.maximum(0, Z + 0.26) * 3.0) / 0.05 + 0.5, 0, 1)
    pink = np.maximum(pink, nose * (Z > -0.70))
    px = np.dstack((line, pink, spark, np.ones_like(line))).astype(np.float32)
    im = bpy.data.images.new(f"CatFace_{kind}", size, size, alpha=False)
    im.colorspace_settings.name = "Non-Color"
    im.pixels.foreach_set(px.ravel())
    im.update()
    im.pack()
    return im


def paint_layers(o, c):
    """얼굴 그림 좌표(face)와 부위 값(zone: R 얼굴 앞면, G 귀 안쪽, B 꼬리 뿌리 0 ~ 끝 1)"""
    me = o.data
    co, no = np.empty(len(me.vertices) * 3, np.float32), np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", co)
    me.vertices.foreach_get("normal", no)
    co, no = co.reshape(-1, 3), no.reshape(-1, 3)
    H = np.array(head_frame(c).inverted())
    R = np.array(head_frame(c).to_3x3().normalized().transposed())
    h, n = co @ H[:3, :3].T + H[:3, 3], no @ R.T
    front = np.clip((0.05 - n[:, 1]) / 0.3, 0, 1) * (h[:, 1] < 0.6) * (h[:, 2] > -2.4)
    #귀 안쪽: 파인 원뿔의 축에 가까운 앞면
    x0, x1, top, r = c["ear"]
    t = np.clip((h[:, 2] - 1.9) / (top - 2.65), 0, 1)
    cx = x0 * 0.92 + (x1 * 0.985 - x0 * 0.92) * t
    inner = np.clip(1.6 - np.abs(np.abs(h[:, 0]) - cx) / np.maximum(0.15, r * 0.52 * (1 - t) + 0.05), 0, 1)
    inner *= np.clip((h[:, 2] - 2.1) / 0.5, 0, 1) * (n[:, 1] < 0.1) * (h[:, 1] < 0.35)
    curve = np.array(spline(c["tail"], 60))
    d = np.linalg.norm(co[:, None] - curve[None], axis=-1)
    i = d.argmin(1)
    f = i / (len(curve) - 1)
    near = d.min(1) < (c["tail_r"][0] + (c["tail_r"][1] - c["tail_r"][0]) * f) * 1.12
    #꼬리에 닿은 앞발까지 꼬리색이 번지지 않게 꼬리 쪽을 향한 면만
    out = np.einsum("ij,ij->i", co - curve[i], no) > 0
    tail = np.where(near & out, f, 0.0)
    vi = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", vi)
    me.uv_layers.new(name="face")
    me.color_attributes.new("zone", "FLOAT_COLOR", "CORNER")
    #층을 추가하면 먼저 잡은 참조가 무효가 되므로 다 만든 뒤에 채움
    uv = np.stack((h[:, 0], h[:, 2]), 1)[vi] / FACE + 0.5
    me.uv_layers["face"].data.foreach_set("uv", uv.astype(np.float32).ravel())
    zone = np.stack((front, inner, tail, np.ones(len(co))), 1)[vi]
    me.color_attributes["zone"].data.foreach_set("color", zone.astype(np.float32).ravel())


#색 얼룩: 중심(cm), 반지름, 색 번호(0 주황, 1 먹색). 가장자리는 노이즈로 흐트러짐
PATCHES = {
    "mother": [((2.8, -1.9, 20.6), 2.7, 1), ((-2.6, -2.2, 19.9), 2.9, 0), ((-3.6, -0.4, 7.6), 2.6, 0), ((3.9, -1.6, 4.6), 2.3, 1), ((0.6, 4.5, 11.0), 4.0, 0), ((-3.4, 4.4, 5.8), 3.9, 1), ((4.6, 3.0, 4.3), 3.3, 0),
               ((2.4, 0.6, 12.8), 1.9, 1)],
    "kitten": [((1.9, -0.8, 10.6), 2.2, 0), ((-1.4, -1.6, 10.6), 2.2, 0), ((0, 2.4, 5.0), 2.4, 0), ((-2.5, 1.6, 2.2), 1.7, 0), ((2.4, 1.6, 2.6), 1.5, 0)],
}
ORANGE, INK, CREAM = (0.560, 0.205, 0.052), (0.034, 0.027, 0.025), (0.735, 0.690, 0.610)


def glaze(kind, c, unit):
    """유약을 바른 도자기. 붓으로 칠한 얼룩의 가장자리는 유약 속에서 살짝 번짐. unit: 재질 좌표 1이 몇 cm인지"""
    m, N, b, vec = mk.new_mat("P_Cat_" + kind)
    S = unit
    body = N.ramp(N.noise(0.45 * S, 3, vec).outputs["Fac"], mk.scale_col(CREAM, 0.94), mk.scale_col(CREAM, 1.05), 0.3, 0.7)
    wob = N.noise(0.62 * S, 3, vec, 0.55).outputs["Fac"]
    streak = N.noise(3.0 * S, 4, vec, 0.6).outputs["Fac"]
    masks = [None, None]

    #귀는 끝까지 한 색으로 덮음 (오른쪽 귀는 얼룩 색을 따름)
    H, (x0, x1, top, _) = head_frame(c), c["ear"]
    ears = [(H @ Vector((sx * (x0 + (x1 - x0) * t), 0.4, 2.2 + (top - 2.4) * t)), 1.9 * c["head_size"], 1 if kind == "mother" and sx > 0 else 0)
            for sx in (-1, 1) for t in (0.25, 1.0)]

    for (pos, r, idx) in PATCHES[kind] + ears:
        d = N.n("ShaderNodeVectorMath")
        d.operation = "DISTANCE"
        N.l(vec, d.inputs[0])
        d.inputs[1].default_value = Vector(pos) / S
        e = N.math("ADD", N.math("DIVIDE", d.outputs["Value"], r / S), N.math("MULTIPLY", N.math("SUBTRACT", wob, 0.5), 1.5))
        v = N.maprange(e, 0.93, 1.05, 1.0, 0.0)
        masks[idx] = v if masks[idx] is None else N.math("MAXIMUM", masks[idx], v)

    front, inner, tail = mk.attr(N, "zone")
    tip = N.maprange(N.math("ADD", tail, N.math("MULTIPLY", N.math("SUBTRACT", wob, 0.5), 0.25)), 0.66, 0.72, 0.0, 1.0)

    if kind == "mother":
        masks[1] = N.math("MAXIMUM", masks[1], tip)
    else:
        #등과 꼬리의 고등어 줄무늬
        w = N.n("ShaderNodeTexWave", Scale=0.36 * S, Distortion=2.2, Detail=1.0)
        w.bands_direction = "Z"
        N.l(vec, w.inputs["Vector"])
        rings = N.math("MULTIPLY", N.maprange(N.math("SINE", N.math("MULTIPLY", tail, 44.0), 0.0), 0.1, 0.4, 0.0, 1.0), N.maprange(tail, 0.05, 0.1, 0.0, 1.0))
        masks[0] = N.math("MAXIMUM", N.math("MAXIMUM", masks[0], rings), tip)
        masks[1] = N.math("MULTIPLY", N.math("MULTIPLY", masks[0], N.maprange(w.outputs["Fac"], 0.62, 0.78, 0.0, 1.0)), 0.0)

    orange = N.ramp(streak, mk.scale_col(ORANGE, 0.80), mk.scale_col(ORANGE, 1.18), 0.3, 0.7)

    if kind == "kitten":
        orange = N.mix(N.math("MULTIPLY", N.maprange(w.outputs["Fac"], 0.58, 0.74, 0.0, 1.0), 0.75), orange, (0.330, 0.092, 0.022, 1))

    col = N.mix(masks[0], body, orange)
    col = N.mix(masks[1], col, N.ramp(streak, mk.scale_col(INK, 0.8), mk.scale_col(INK, 1.7), 0.3, 0.7))
    uv = N.n("ShaderNodeUVMap")
    uv.uv_map = "face"
    t = N.n("ShaderNodeTexImage")
    t.image, t.extension = face_image(kind), "CLIP"
    N.l(uv.outputs["UV"], t.inputs["Vector"])
    line, pink, spark = mk.channels(N, t.outputs["Color"])
    col = N.mix(N.math("MULTIPLY", inner, 0.62), col, (0.610, 0.285, 0.225, 1))
    col = N.mix(N.math("MULTIPLY", pink, front), col, (0.560, 0.200, 0.160, 1))
    col = N.mix(N.math("MULTIPLY", N.math("MULTIPLY", line, front), 0.95), col, (0.020, 0.013, 0.011, 1))
    col = N.mix(N.math("MULTIPLY", spark, front), col, (*CREAM, 1))
    rough = N.maprange(N.noise(1.6 * S, 4, vec).outputs["Fac"], 0.3, 0.7, 0.15, 0.24)
    wave = N.noise(0.9 * S, 2, vec).outputs["Fac"]
    mk.finish(N, b, mk.ao_mul(N, col, 0.012, 0.50), rough, wave, 0.25, 0.0008)
    return m


def make(kind, do_bake):
    c = CATS[kind]
    o = build(c)
    paint_layers(o, c)
    o.data.transform(Matrix.Scale(0.01, 4))
    k.assign(o, glaze(kind, c, 100.0))
    k.shade(o, 180)
    k.link(o, c["name"])
    k.finalize(o, origin="keep")
    #책상에 닿아 보이지 않는 밑면
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.normal.z < -0.98 and f.calc_center_median().z < 0.0004], context="FACES")
    bm.to_mesh(o.data)
    bm.free()

    if do_bake:
        rp.fine_unwrap(o)
        k.bake(o, size=1024, samples=32, keep_uv=True)
        o.data.uv_layers.remove(o.data.uv_layers["face"])
        o.data.color_attributes.remove(o.data.color_attributes["zone"])
        k.export(c["name"])

    k.stats([c["name"]], budget="prop")
    pc.shot([o], f"{SHOTS}/{kind}_front.png", direction=(0.0, -1.0, 0.21), pad=0.8, size=(700, 800))
    pc.shot([o], f"{SHOTS}/{kind}_side.png", direction=(1.0, -0.55, 0.35), pad=0.8, size=(700, 800))


if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []

    for name in [a for a in args if not a.startswith("--")] or list(CATS):
        fl.reset()
        k.setup_scene()
        make(name, "--nobake" not in args)
        print("DONE", name)
