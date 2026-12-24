"""마당 통나무 울타리 키트 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/yard_props.py -- [--nobake]

풍화된 통나무 기둥 3종, 가로대 3종, 대문을 한 오브젝트(YardPole)로 묶어 텍스처 한 벌을 굽고 조각별 FBX로 나눠 내보낸다.
- 기둥 SM_YardPost_A/B/C: 피벗은 지면 높이의 기둥 중심. 지면 아래 0.3 m까지 이어져 기울이거나 깊이 박아도 틈이 없다
- 가로대 SM_YardRail_A/B/C: 길이 방향 X, 피벗은 길이 중앙의 축 위. 길이 2.86 m (기둥 간격 2.4 m + 양끝 0.23 m). 못 머리가 -Y 면에 있다
- 대문 SM_YardGate: 폭 2.4 m 구간. 피벗은 구간 중앙의 지면. 양쪽 높은 기둥과 닫힌 문짝 2장. 바깥 면이 -Y
기둥 기울기와 가로대 양 끝 높이 같은 배치는 yard_terrain.py가 계산한다.
조각 크기와 콜리전 박스(피벗 기준 m)는 ArtSource/Export/YardPole/kit.json에 남긴다.
"""
import json, math, os, random, sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_living as fl
import furniture_mats as fm
from furniture_living import k, T, box, cyl, tube

mk = fm.mk

ASSET = "YardPole"
GAP = 2.0                                                #키트 안에서 조각 사이 간격 (Y). AO가 서로 번지지 않는 거리
SPAN = 2.4
RAIL_LEN = SPAN + 0.46
BURY = 0.3
PREVIEW_DIR = "D:/unreal/Streaming24/WorkData/Environment/yard"
ROT_Z = Matrix.Rotation(math.radians(-90), 4, "Y")       #X 방향 통나무를 세움


# ------------------------------------------------------------------ 재질
def pole_material(name, axis):
    """풍화된 통나무. 껍질 벗긴 나무 스캔(Wood061)을 둘레에 한 바퀴 감고(fm.scan_layers의 pole 좌표), 갈라짐·옹이,
    윗면 바램, 밑동 습기·이끼, 절단면 나이테(cap 색 속성)를 얹음"""
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    m["layout"] = "pole"
    nt = m.node_tree
    nt.nodes.clear()
    N = k._NT(m)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    out.location = (900, 0)
    b = nt.nodes.new("ShaderNodeBsdfPrincipled")
    b.location = (600, 0)
    N.l(b.outputs[0], out.inputs["Surface"])
    vec = N.n("ShaderNodeTexCoord").outputs["Object"]

    def mapping(scale):
        mp = N.n("ShaderNodeMapping")
        mp.inputs["Scale"].default_value = scale
        N.l(vec, mp.inputs["Vector"])
        return mp.outputs["Vector"]

    along = {"X": lambda a, c: (a, c, c), "Z": lambda a, c: (c, c, a)}[axis]
    streak = N.noise(14.0, 8, mapping(along(0.06, 5.0)), 0.65).outputs["Fac"]
    band = N.noise(4.0, 3, mapping(along(0.07, 2.6))).outputs["Fac"]
    big = N.noise(1.7, 3, vec).outputs["Fac"]

    #풍화된 회갈색 바탕. 결을 따라 덜 바랜 갈색 띠가 남음
    #둘레 0.314(반지름 0.05 기준)가 무늬 한 장이라 이음매가 맞음
    uv = fm.scan_uv(N, 0.75, math.tau * 0.05)
    grain = mk.tex(N, mk.load_scan("Wood061", "color"), uv)
    #스캔의 주황·파랑 섞임은 멀리서 녹처럼 보여 대부분 뺌
    grain, mean = fm.desaturate(N, grain, mk.scan_mean("Wood061"), 0.3)
    raw = mk.channels(N, mk.tex(N, mk.load_scan("Wood061", "height"), uv))[0]
    rnd, _, _ = mk.attr(N, "part")
    col = mk.tint_scan(N, grain, mean, (0.150, 0.133, 0.113), 1.0)
    col = N.mix(N.maprange(band, 0.4, 0.72, 0.0, 0.6), col, mk.tint_scan(N, grain, mean, (0.150, 0.112, 0.076), 1.0))
    col = N.mix(1.0, col, N.ramp(streak, (0.70,) * 3, (1.18,) * 3, 0.32, 0.70), "MULTIPLY")
    col = N.mix(1.0, col, N.ramp(rnd, (0.82, 0.82, 0.84), (1.10, 1.08, 1.04)), "MULTIPLY")
    col = N.mix(1.0, col, N.ramp(big, (0.8, 0.8, 0.8), (1.0, 1.0, 1.0), 0.3, 0.7), "MULTIPLY")

    #세로 갈라짐: 축 방향으로 길게 늘인 보로노이 경계를 일부 구간에만
    vor = N.n("ShaderNodeTexVoronoi", Scale=1.0)
    vor.feature = "DISTANCE_TO_EDGE"
    N.l(mapping(along(0.4, 19.0)), vor.inputs["Vector"])
    crack = N.maprange(vor.outputs["Distance"], 0.0, 0.085, 1.0, 0.0)
    crack = N.math("MULTIPLY", crack, N.maprange(N.noise(2.4, 2, mapping(along(0.8, 6.0))).outputs["Fac"], 0.4, 0.56, 0.0, 1.0))
    #결을 따라 짧게 터진 잔금
    fine = N.maprange(N.noise(1.0, 4, mapping(along(3.0, 95.0)), 0.55).outputs["Fac"], 0.63, 0.70, 0.0, 1.0)
    crack = N.math("MAXIMUM", crack, N.math("MULTIPLY", fine, 0.55))
    col = N.mix(N.math("MULTIPLY", crack, 0.92), col, (0.02, 0.016, 0.013))

    #옹이
    knot = N.maprange(N.noise(5.0, 2, mapping(along(0.55, 1.6))).outputs["Fac"], 0.76, 0.8, 0.0, 1.0)
    col = N.mix(N.math("MULTIPLY", knot, 0.6), col, (0.05, 0.036, 0.027))

    #윗면은 햇볕에 바래고 지의류가 앉음. 아랫면은 어둡고 축축함
    geo = N.n("ShaderNodeNewGeometry")
    sep = N.n("ShaderNodeSeparateXYZ")
    N.l(geo.outputs["Normal"], sep.inputs["Vector"])
    top = N.maprange(sep.outputs["Z"], 0.1, 0.9, 0.0, 1.0)
    under = N.maprange(sep.outputs["Z"], -0.2, -0.9, 0.0, 1.0)
    col = N.mix(N.math("MULTIPLY", top, 0.3), col, (0.25, 0.235, 0.21))
    lichen = N.maprange(N.noise(9.0, 5, vec, 0.6).outputs["Fac"], 0.68, 0.76, 0.0, 1.0)
    col = N.mix(N.math("MULTIPLY", N.math("MULTIPLY", lichen, N.maprange(sep.outputs["Z"], -0.3, 0.6, 0.15, 1.0)), 0.4), col,
                (0.2, 0.225, 0.16))
    col = N.mix(N.math("MULTIPLY", under, 0.35), col, (0.045, 0.047, 0.035))

    #밑동: 지면에서 0.3 m까지 습기와 이끼
    pos = N.n("ShaderNodeSeparateXYZ")
    N.l(vec, pos.inputs["Vector"])
    low = N.math("MULTIPLY", N.maprange(pos.outputs["Z"], 0.02, 0.32, 1.0, 0.0),
                 N.maprange(N.noise(7.0, 4, vec).outputs["Fac"], 0.3, 0.62, 0.35, 1.0))
    col = N.mix(N.math("MULTIPLY", low, 0.7), col, (0.04, 0.045, 0.028))
    moss = N.math("MULTIPLY", N.maprange(pos.outputs["Z"], 0.0, 0.2, 1.0, 0.0),
                  N.maprange(N.noise(13.0, 5, vec).outputs["Fac"], 0.52, 0.62, 0.0, 1.0))
    col = N.mix(N.math("MULTIPLY", moss, 0.65), col, (0.07, 0.105, 0.035))

    #절단면: 나이테와 중심으로 갈수록 어두워지는 심재
    att = N.n("ShaderNodeVertexColor")
    att.layer_name = "cap"
    cs = N.n("ShaderNodeSeparateColor")
    N.l(att.outputs["Color"], cs.inputs["Color"])
    dist, cap = cs.outputs[0], cs.outputs[1]
    wob = N.noise(9.0, 3, vec).outputs["Fac"]
    rings = N.math("SINE", N.math("ADD", N.math("MULTIPLY", dist, 46.0), N.math("MULTIPLY", wob, 9.0)), 0.0)
    rings = N.maprange(rings, -1.0, 1.0, 0.0, 1.0)
    end = N.ramp(rings, (0.105, 0.08, 0.055), (0.26, 0.215, 0.16), 0.2, 0.8)
    end = N.mix(N.maprange(dist, 0.0, 0.55, 0.45, 0.0), end, (0.07, 0.05, 0.035))
    end = N.mix(N.maprange(wob, 0.35, 0.7, 0.0, 0.6), end, (0.2, 0.19, 0.175))
    end = N.mix(N.math("MULTIPLY", N.maprange(N.noise(30.0, 2, vec).outputs["Fac"], 0.6, 0.66, 0.0, 1.0), 0.7), end,
                (0.03, 0.024, 0.02))
    col = N.mix(cap, col, end)

    #틈새 때
    ao = N.n("ShaderNodeAmbientOcclusion", Distance=0.06)
    ao.only_local = True
    ao.samples = 8
    col = N.mix(1.0, col, N.maprange(ao.outputs["AO"], 0.25, 1.0, 0.35, 1.0), "MULTIPLY")
    #스캔을 섞은 뒤의 평균 색을 예전 값으로 되돌림
    col = N.mix(1.0, col, (0.929, 0.926, 0.938), "MULTIPLY")

    rough = N.math("ADD", N.maprange(streak, 0.0, 1.0, 0.9, 0.78), N.math("MULTIPLY", crack, 0.1))
    rough = N.math("SUBTRACT", rough, N.math("MULTIPLY", low, 0.12))
    height = N.math("SUBTRACT", N.math("ADD", N.math("MULTIPLY", streak, 0.35), N.math("MULTIPLY", raw, 0.65)), N.math("MULTIPLY", crack, 1.3))
    height = N.math("SUBTRACT", height, N.math("MULTIPLY", knot, 0.4))
    height = N.math("ADD", N.math("MULTIPLY", height, N.math("SUBTRACT", 1.0, cap)),
                    N.math("MULTIPLY", N.math("MULTIPLY", rings, 0.35), cap))
    bp = N.n("ShaderNodeBump", Strength=0.75, Distance=0.004)
    N.l(height, bp.inputs["Height"])
    N.l(col, b.inputs["Base Color"])
    N.l(rough, b.inputs["Roughness"])
    N.l(bp.outputs["Normal"], b.inputs["Normal"])
    m.diffuse_color = (0.17, 0.15, 0.13, 1)
    return m


def mats():
    mx = pole_material("P_Pole_X", "X")
    mz = pole_material("P_Pole_Z", "Z")
    met = fm.pbr("P_Pole_Metal", "metal", (0.085, 0.058, 0.042), rough=0.72, wear=0.15, grime=0.6, edge=0.001)
    return mx, mz, met


# ------------------------------------------------------------------ 통나무
def pole(name, length, r0, r1, mat, seed, segs=12, step=0.2, bend=0.015, lump=0.06, caps=(True, True),
         slant=(0.0, 0.0), tip=(1.0, 1.0)):
    """X 방향 통나무 (x 0–length, 반지름 r0→r1). 굽음·찌그러진 단면·비스듬한 절단면.
    slant: 끝 절단면 기울기(z에 비례한 x 밀림), tip: 끝 고리 반지름 배율, caps: 끝을 막을지"""
    rng = random.Random(seed)
    n = max(2, round(length / step))
    ph = [rng.uniform(0.0, math.tau) for _ in range(8)]
    a1, a2 = bend * rng.uniform(0.6, 1.0), bend * rng.uniform(0.2, 0.45)
    oval = rng.uniform(0.02, 0.06)
    bm = bmesh.new()
    layer = bm.loops.layers.float_color.new("cap")

    def centre(t):
        y = a1 * math.sin(math.pi * t + ph[0]) + a2 * math.sin(math.pi * 2.7 * t + ph[1])
        z = 0.7 * a1 * math.sin(math.pi * 1.3 * t + ph[2]) + a2 * math.sin(math.pi * 3.1 * t + ph[3])
        return Vector((0.0, y, z))

    c0, c1 = centre(0.0), centre(1.0)

    def offset(t):
        #양 끝이 축 위에 오도록 끝점을 잇는 직선을 뺌
        return centre(t) - c0.lerp(c1, t)

    def ring(t, x, scale, sl):
        c = offset(t)
        r = (r0 + (r1 - r0) * t) * scale
        vs = []

        for j in range(segs):
            th = math.tau * j / segs
            f = (1.0 + oval * math.cos(2 * th + ph[4] + 1.5 * t) + lump * 0.5 * math.sin(3 * th + ph[5] + 5.0 * t)
                 + lump * 0.5 * math.sin(5 * th + ph[6] - 7.0 * t) * math.sin(9.0 * t + ph[7]))
            y, z = math.cos(th) * r * f, math.sin(th) * r * f
            vs.append(bm.verts.new(Vector((x + sl * z, y, z)) + c))

        return vs

    rings = []

    if caps[0]:
        rings.append(ring(0.0, -0.007, 0.82 * tip[0], slant[0]))

    for i in range(n + 1):
        t = i / n
        end = 0 if i == 0 else 1 if i == n else None
        rings.append(ring(t, t * length, tip[end] if end is not None else 1.0, slant[end] if end is not None else 0.0))

    if caps[1]:
        rings.append(ring(1.0, length + 0.007, 0.82 * tip[1], slant[1]))

    for a, c in zip(rings, rings[1:]):
        for j in range(segs):
            j2 = (j + 1) % segs
            f = bm.faces.new((a[j], a[j2], c[j2], c[j]))

            for lp in f.loops:                           #색 속성 기본값이 흰색이라 옆면은 0으로 명시
                lp[layer] = (0.0, 0.0, 0.0, 1.0)

    def cap(vs, x, t, sl, flip):
        mid = bm.verts.new(Vector((x, 0.0, 0.0)) + offset(t))

        for j in range(segs):
            j2 = (j + 1) % segs
            f = bm.faces.new((mid, vs[j2], vs[j]) if flip else (mid, vs[j], vs[j2]))

            for lp in f.loops:
                lp[layer] = (0.0 if lp.vert is mid else 1.0, 1.0, 0.0, 1.0)

    if caps[0]:
        cap(rings[0], -0.009, 0.0, slant[0], True)

    if caps[1]:
        cap(rings[-1], length + 0.009, 1.0, slant[1], False)

    o = fl.new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 44)
    return o


def place(o, M):
    o.data.transform(M)
    return o


def post(name, height, r0, r1, mz, seed, slant, tip=1.0, at=(0.0, 0.0, 0.0), bend=0.012):
    """지면 아래 BURY부터 height까지 서 있는 기둥. 윗면만 막음"""
    o = pole(name, height + BURY, r0, r1, mz, seed, segs=12, step=0.22, bend=bend, lump=0.07, caps=(False, True),
             slant=(0.0, slant), tip=(1.0, tip))
    return place(o, T(at) @ T((0.0, 0.0, -BURY)) @ ROT_Z)


def nail(name, x, r, met):
    return cyl(name, 0.007, 0.0075, 0.006, (x, -r - 0.001, 0.004), met, axis="Y", segs=8)


def rail(tag, r0, r1, mx, met, seed, bend):
    """중앙이 원점인 가로대와 양 끝 못 머리 2개씩"""
    o = pole(f"rail{tag}", RAIL_LEN, r0, r1, mx, seed, segs=10, step=0.2, bend=bend, lump=0.06,
             slant=(random.Random(seed).uniform(-0.25, 0.25), random.Random(seed + 1).uniform(-0.25, 0.25)))
    place(o, T((-RAIL_LEN / 2, 0.0, 0.0)))
    P = [o]

    for s, x, r in (("a", -RAIL_LEN / 2 + 0.23, r0), ("b", RAIL_LEN / 2 - 0.23, r1)):
        P.append(nail(f"nail{tag}{s}0", x - 0.012, r, met))
        P.append(place(nail(f"nail{tag}{s}1", x + 0.014, r, met), T((0.0, 0.0, -0.022))))

    return P


# ------------------------------------------------------------------ 대문
def leaf(tag, x0, x1, hinge_x, mx, mz, met, seed):
    """x0–x1 통나무 문짝. hinge_x 쪽 기둥에 달림"""
    P = []
    z0, z1 = 0.13, 1.12
    sign = 1 if hinge_x < (x0 + x1) / 2 else -1

    for i, x in enumerate((x0 + 0.03, x1 - 0.03)):
        o = pole(f"stile{tag}{i}", z1 - z0, 0.031, 0.027, mz, seed + i, segs=8, step=0.25, bend=0.006, lump=0.05,
                 slant=(0.0, 0.2))
        P.append(place(o, T((x, 0.0, z0)) @ ROT_Z))

    w = x1 - x0

    for i, z in enumerate((0.27, 0.64, 1.0)):
        o = pole(f"bar{tag}{i}", w + 0.05, 0.027, 0.023, mx, seed + 10 + i, segs=8, step=0.25, bend=0.006, lump=0.05)
        P.append(place(o, T((x0 - 0.025, -0.05, z))))

    #경첩 쪽 아래에서 반대쪽 위로 올라가는 대각 버팀대
    hgt = 0.73
    ang = math.atan2(hgt, w - 0.1)
    length = math.hypot(w - 0.1, hgt) + 0.08
    o = pole(f"brace{tag}", length, 0.025, 0.021, mx, seed + 20, segs=8, step=0.25, bend=0.005, lump=0.05)
    place(o, T((-length / 2, 0.0, 0.0)))
    P.append(place(o, T(((x0 + x1) / 2, 0.048, 0.635)) @ Matrix.Rotation(-sign * ang, 4, "Y")))

    #기둥을 감은 띠와 문짝으로 뻗은 경첩 2개
    for i, z in enumerate((0.3, 0.97)):
        xa, xb = sorted((hinge_x, hinge_x + sign * 0.2))
        P.append(box(f"strap{tag}{i}", (xa, -0.082, z - 0.018), (xb, -0.076, z + 0.018), met, 0.001))
        P.append(cyl(f"pin{tag}{i}", 0.008, 0.008, 0.06, (hinge_x + sign * 0.105, -0.084, z), met, axis="Z", segs=8))

    return P


def build_gate(mx, mz, met):
    half = SPAN / 2
    P = [post("gpostL", 1.5, 0.092, 0.078, mz, 71, 0.3, at=(-half, 0.0, 0.0)),
         post("gpostR", 1.44, 0.088, 0.076, mz, 72, -0.22, at=(half, 0.0, 0.0))]
    P += leaf("L", -half + 0.105, -0.025, -half, mx, mz, met, 80)
    P += leaf("R", 0.025, half - 0.1, half, mx, mz, met, 90)
    #가운데 두 세로대 머리에 건 철사 고리
    loop = [(-0.075, -0.04, 1.06), (0.075, -0.04, 1.058), (0.082, 0.0, 1.05), (0.075, 0.04, 1.045), (-0.075, 0.04, 1.047),
            (-0.082, 0.0, 1.055), (-0.075, -0.04, 1.06)]
    P.append(tube("latch", loop, 0.004, met, 2))
    return P


# ------------------------------------------------------------------ 키트
def build_all():
    mx, mz, met = mats()
    pieces = []                                          #(이름, 파트, 콜리전 박스 [lo, hi] 목록)
    pieces.append(("YardPost_A", [post("postA", 1.16, 0.078, 0.064, mz, 11, 0.33)],
                   [((-0.08, -0.08, 0.0), (0.08, 0.08, 1.16))]))
    pieces.append(("YardPost_B", [post("postB", 1.07, 0.084, 0.07, mz, 12, 0.06, bend=0.018)],
                   [((-0.085, -0.085, 0.0), (0.085, 0.085, 1.07))]))
    pieces.append(("YardPost_C", [post("postC", 1.24, 0.072, 0.058, mz, 13, -0.2, tip=0.72)],
                   [((-0.075, -0.075, 0.0), (0.075, 0.075, 1.24))]))
    wall = [((-RAIL_LEN / 2, -0.06, -1.0), (RAIL_LEN / 2, 0.06, 0.45))]     #가로대마다 지면부터 허리 위까지 막는 얇은 벽
    pieces.append(("YardRail_A", rail("A", 0.05, 0.041, mx, met, 21, 0.02), wall))
    pieces.append(("YardRail_B", rail("B", 0.046, 0.043, mx, met, 22, 0.011), wall))
    pieces.append(("YardRail_C", rail("C", 0.055, 0.038, mx, met, 23, 0.03), wall))
    pieces.append(("YardGate", build_gate(mx, mz, met), [((-SPAN / 2 - 0.09, -0.09, 0.0), (SPAN / 2 + 0.09, 0.09, 1.3))]))
    return pieces


def split(obj, name, y_mid):
    """키트 오브젝트에서 한 조각만 남긴 사본을 원점으로 옮겨 돌려줌"""
    o = obj.copy()
    o.data = obj.data.copy()
    o.name = o.data.name = "SM_" + name
    k.coll(ASSET).objects.link(o)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    kill = [f for f in bm.faces if abs(f.calc_center_median().y - y_mid) > GAP / 2]
    bmesh.ops.delete(bm, geom=kill, context="FACES")
    bmesh.ops.translate(bm, verts=bm.verts, vec=Vector((0.0, -y_mid, 0.0)))
    bm.to_mesh(o.data)
    bm.free()
    return o


def make(do_bake=True):
    fl.reset()
    k.setup_scene()
    pieces = build_all()
    parts, kit = [], {}

    for i, (name, objs, boxes) in enumerate(pieces):
        lift = 1.0 if "Rail" in name else 0.0            #가로대는 띄워서 밑동 습기 구간을 피함

        for o in objs:
            place(o, T((0.0, i * GAP, lift)))

        parts += objs
        kit[name] = {"boxes": [[list(lo), list(hi)] for lo, hi in boxes]}

    obj = k.join(parts, ASSET)
    k.link(obj, ASSET)
    k.finalize(obj, origin="keep")
    k.stats([ASSET], budget="prop")

    if do_bake:
        fm.scan_layers(obj)
        k.bake(obj, size=2048)
        fm.drop_layers(obj)

    outs = []
    folder = f"{k.EXPORT_DIR}/{ASSET}"
    os.makedirs(folder, exist_ok=True)

    for i, (name, objs, boxes) in enumerate(pieces):
        o = split(obj, name, i * GAP)

        if "Rail" in name:
            o.data.transform(T((0.0, 0.0, -1.0)))

        ws = [Vector(v.co) for v in o.data.vertices]
        kit[name]["min"] = [round(min(v[a] for v in ws), 4) for a in range(3)]
        kit[name]["max"] = [round(max(v[a] for v in ws), 4) for a in range(3)]
        kit[name]["tris"] = sum(len(p.vertices) - 2 for p in o.data.polygons)
        outs.append(o)

        if do_bake:
            k._activate(o)
            k._export_fbx(f"{folder}/SM_{name}.fbx")

    json.dump(kit, open(f"{folder}/kit.json", "w"), indent=1, sort_keys=True)
    print("KIT " + json.dumps({n: [v["tris"], v["min"], v["max"]] for n, v in kit.items()}))

    #미리보기: 조각을 모아 세워 놓고 두 장
    obj.hide_render = True
    obj.hide_set(True)
    spots = {"YardPost_A": (-1.9, -0.9, 0.0), "YardPost_B": (-1.3, -0.9, 0.0), "YardPost_C": (-0.7, -0.9, 0.0),
             "YardRail_A": (0.2, -1.2, 0.5), "YardRail_B": (0.2, -1.0, 0.9), "YardRail_C": (0.2, -0.8, 0.14),
             "YardGate": (0.0, 0.6, 0.0)}

    for o in outs:
        o.location = spots[o.name[3:]]

    k.studio()
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = 1280, 800
    os.makedirs(PREVIEW_DIR, exist_ok=True)

    for tag, objs, view in (("kit", outs, (0.35, -1.0, 0.4)), ("close", outs[:4], (0.5, -1.0, 0.3))):
        k.frame(objs, direction=view, pad=1.35 if tag == "close" else 1.6)
        sc.render.filepath = f"{PREVIEW_DIR}/{ASSET}_{tag}.png"
        bpy.ops.render.render(write_still=True)

    for o in outs:
        o.location = (0.0, 0.0, 0.0)

    if do_bake:
        bpy.ops.wm.save_as_mainfile(filepath=f"{k.BLEND_DIR}/{ASSET}.blend")

    print(f"DONE {ASSET}")


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    make("--nobake" not in argv)
