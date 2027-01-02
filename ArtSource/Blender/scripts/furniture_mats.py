"""가구 재질 (Blender 4.5). furniture_living.py·furniture_rest.py의 빌더가 pbr()로 부른다.

ue5kit.pbr과 인자가 같고, 나무·천·돌은 CC0 스캔(ArtSource/Scans)을 섞어 만든다. 굽기 전에 scan_layers(obj)로
스캔을 입힐 좌표(UV 층 scan, m 단위)와 색 속성 두 개를 메시에 넣어야 한다. 기존 메시와 UV를 두고 다시 굽는 것은 furniture_retex.py.
- scan: 부품마다 결 방향을 U로 맞추고 무작위로 민 좌표
- part: R 부품마다 다른 무작위 값, G 나무의 끝결 면(1), B 천의 봉제선까지 거리(0.5가 봉제선)
- local: 부품 바운드 안의 위치(0~1)
"""
import math, os, random, sys

import bpy
from mathutils import Matrix, Vector

for _p in ("blender-asset", "texture-material"):
    sys.path.insert(0, f"D:/unreal/Streaming24/.claude/skills/{_p}/scripts")

import ue5kit as k
import matkit as mk

#집성판·판재 이음 폭(m). 0.08 이하는 짧은 토막을 이은 집성목
STAVES = {"P_Kit_TopX": 0.044, "P_Kit_TopY": 0.044, "P_Isl_Top": 0.044, "P_Bench_Wood": 0.07, "P_Stool_Wood": 0.06,
          "P_PCDesk_Wood": 0.115, "P_RDesk_Wood": 0.14, "P_GBench_Wood": 0.0}
#천마다 스캔, 무늬 크기(m), 주름 깊이(m), 봉제선, 짜임의 색 대비 (실내에서 밋밋한 침구는 낮춤)
CLOTH = {"P_Sofa_Fabric": ("Fabric030", 0.3, 0.0022, 1.0, 1.25), "P_Sofa_Pillow": ("rough_linen", 0.27, 0.0035, 1.0, 1.0),
         "P_Arm_Fabric": ("Fabric030", 0.3, 0.0020, 1.0, 1.25), "P_Chair_Fabric": ("Fabric030", 0.3, 0.0006, 1.0, 1.25),
         "P_Bed_Sheet": ("rough_linen", 0.27, 0.0045, 0.35, 0.45), "P_Bed_Duvet": ("rough_linen", 0.27, 0.0080, 0.6, 0.7)}
#기울여 놓은 천 부품의 회전 (봉제선을 부품 기준 축에서 찾을 때)
TILT = {"P_Sofa_Pillow": Matrix.Rotation(math.radians(14), 3, "Z") @ Matrix.Rotation(math.radians(-22), 3, "X")}
WEAVE_H = 0.0005                                                               #짜임 높이 (m). 0.0009는 낮음 단계의 그늘 쪽이 얼룩져 보임
OUTDOOR = ("P_GBench_",)
OUTDOOR_GAIN = (0.216, 0.209, 0.209)                                           #옥외 나무의 전체 밝기. 처음 색 그대로는(1.124, 1.087, 1.083) 햇빛에서 하얗게 뜸. 0.55배도 희게 보여 약 0.19배로 낮춤
TITLES = "D:/unreal/Streaming24/ArtSource/Blender/textures/book_titles.png"    #book_titles.py가 만드는 책등 제목
TITLE_COLS, TITLE_ROWS, TITLE_CELL = 18, 3, (0.022, 0.134)
#둥근 모서리 노멀을 굽지 않는 재질 이름의 앞부분. 주크박스는 나무까지 전부. 모서리 반경이 텍셀(2K 기계에서 약 1 mm)과 비슷하거나 작으면 좁은 테두리를 따라 톱니가 생김. 모서리는 형태의 베벨로 냄
SHARP = ("P_RJ_",)


# ------------------------------------------------------------------ 메시에 넣는 좌표와 속성
def _components(me):
    root = list(range(len(me.vertices)))

    def find(i):
        while root[i] != i:
            root[i] = root[root[i]]
            i = root[i]

        return i

    for e in me.edges:
        a, b = find(e.vertices[0]), find(e.vertices[1])

        if a != b:
            root[a] = b

    return [find(i) for i in range(len(root))]


def _main_axis(pts):
    """점들이 가장 길게 뻗은 방향 (통나무처럼 기울어진 부품의 결 방향)"""
    import numpy as np
    a = np.array(pts)
    a = a - a.mean(axis=0)
    w, v = np.linalg.eigh(a.T @ a)
    d = Vector(v[:, 2])
    return d if d[max(range(3), key=lambda i: abs(d[i]))] > 0 else -d


def scan_layers(obj, seed=7):
    me = obj.data
    comp = _components(me)
    groups = {}

    for v in me.vertices:
        groups.setdefault(comp[v.index], []).append(v.co.copy())

    info = {}

    for n, (key, pts) in enumerate(sorted(groups.items())):
        rng = random.Random(seed * 1000 + n)
        lo = Vector([min(p[a] for p in pts) for a in range(3)])
        hi = Vector([max(p[a] for p in pts) for a in range(3)])
        info[key] = dict(rnd=rng.random(), du=rng.random(), dv=rng.random(), lo=lo, size=hi - lo, mid=(lo + hi) / 2,
                         flip=rng.choice((-1.0, 1.0)), pts=pts, axis=None)

    for old in ("scan", "title"):
        if me.uv_layers.get(old):
            me.uv_layers.remove(me.uv_layers[old])

    for old in ("part", "local", "cell"):
        if me.color_attributes.get(old):
            me.color_attributes.remove(me.color_attributes[old])

    keep = me.uv_layers.active.name if me.uv_layers.active else None

    if keep is None:
        me.uv_layers.new(name="UVMap")
        keep = "UVMap"

    #레이어를 더하면 앞서 얻은 참조가 풀릴 수 있어 모두 만든 뒤 이름으로 다시 찾음
    me.uv_layers.new(name="scan")
    books = any(m and m.name.startswith("P_Book_C") for m in me.materials)

    if books:
        me.uv_layers.new(name="title")
        me.color_attributes.new("cell", "FLOAT_COLOR", "CORNER")
        titles = list(range(TITLE_COLS * TITLE_ROWS))
        random.Random(seed).shuffle(titles)

    me.color_attributes.new("part", "FLOAT_COLOR", "CORNER")
    me.color_attributes.new("local", "FLOAT_COLOR", "CORNER")
    uv, part, local = me.uv_layers["scan"].data, me.color_attributes["part"].data, me.color_attributes["local"].data
    normals = [Vector(c.vector) for c in me.corner_normals]
    X = (Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1)))

    for f in me.polygons:
        m = me.materials[f.material_index] if me.materials else None
        g = info[comp[f.vertices[0]]]
        grain, mode = (m.get("grain", -1), m.get("layout", "plane")) if m else (-1, "plane")
        n = f.normal
        cap = 0.0

        if mode == "pole":
            if g["axis"] is None:
                g["axis"] = _main_axis(g["pts"])

            ax = g["axis"]
            e1 = ax.cross(X[1] if abs(ax.y) < 0.9 else X[0]).normalized()
            e2 = ax.cross(e1)
            c = f.center - g["mid"]
            base = math.atan2(c.dot(e2), c.dot(e1))
            r = 0.05
        else:
            order = sorted(range(3), key=lambda i: -abs(n[i]))

            if grain >= 0:
                cap = 1.0 if order[0] == grain and abs(n[grain]) > 0.75 else 0.0
                rest = [i for i in range(3) if i != (order[0] if order[0] != grain or cap else order[1]) and i != grain]
                iu, iv = (grain, rest[0]) if not cap else rest[:2]
            else:
                iu, iv = sorted(i for i in range(3) if i != order[0])

        pair = sorted(range(3), key=lambda i: -abs((TILT[m.name].transposed() @ n if m and m.name in TILT else n)[i]))[:2]

        for li in f.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co

            if mode == "pole":
                c = co - g["mid"]
                a = math.atan2(c.dot(e2), c.dot(e1))
                a = base + (a - base + math.pi) % math.tau - math.pi            #면 안에서 각도가 끊기지 않게
                uv[li].uv = (c.dot(ax) * g["flip"] + g["du"] * 7.0, a * r + g["dv"] * 7.0)
            else:
                uv[li].uv = (co[iu] * g["flip"] + g["du"] * 7.0, co[iv] + g["dv"] * 7.0)

            ln = normals[li]

            if m and m.name in TILT:
                ln = TILT[m.name].transposed() @ ln

            part[li].color = (g["rnd"], cap, 0.5 + 0.5 * (abs(ln[pair[0]]) - abs(ln[pair[1]])), 1.0)
            local[li].color = tuple((co[i] - g["lo"][i]) / max(g["size"][i], 1e-5) for i in range(3)) + (1.0,)

    if books:
        title_layers(me, info, comp, titles)

    me.uv_layers.active = me.uv_layers[keep]
    me.uv_layers[keep].active_render = True


def title_layers(me, info, comp, titles):
    """책등(-Y 면)에 제목 칸 안의 좌표(title)와 칸 번호(cell)를 넣음. 글자 크기가 책 두께에 따라 늘어나지 않게 실제 길이로 맞춤"""
    title, cell = me.uv_layers["title"].data, me.color_attributes["cell"].data
    keys = sorted({comp[f.vertices[0]] for f in me.polygons if me.materials[f.material_index].name.startswith("P_Book_C")},
                  key=lambda c: (round(info[c]["lo"].z, 3), info[c]["lo"].x))
    index = {c: i for i, c in enumerate(keys)}

    for f in me.polygons:
        c = comp[f.vertices[0]]
        on = c in index and f.normal.y < -0.9 and info[c]["rnd"] > 0.08              #몇 권은 제목 없이 둠

        for li in f.loop_indices:
            if not on:
                title[li].uv = (-1.0, -1.0)
                continue

            g = info[c]
            d = me.vertices[me.loops[li].vertex_index].co - g["mid"]
            s = 1.25 if g["size"].x > 0.034 and g["size"].z > 0.245 else 1.0
            n = titles[index[c] % len(titles)]
            title[li].uv = (d.x / (TITLE_CELL[0] * s) + 0.5, d.z / (TITLE_CELL[1] * s) + 0.5)
            cell[li].color = (n % TITLE_COLS, n // TITLE_COLS, 0.0, 1.0)


def drop_layers(obj):
    """UE로 내보낼 메시에서 굽기용 층을 지움"""
    me = obj.data

    for n in ("scan", "title"):
        if me.uv_layers.get(n):
            me.uv_layers.remove(me.uv_layers[n])

    for n in ("part", "local", "cell"):
        if me.color_attributes.get(n):
            me.color_attributes.remove(me.color_attributes[n])


# ------------------------------------------------------------------ 노드 도우미
def scan_uv(N, su=1.0, sv=1.0):
    """scan 층(m)을 무늬 한 장의 크기로 나눈 좌표"""
    u = N.n("ShaderNodeUVMap")
    u.uv_map = "scan"
    return mk.mapping(N, u.outputs["UV"], (1.0 / su, 1.0 / sv, 1.0))


def desaturate(N, col, mean, keep):
    """스캔의 색 섞임을 keep 비율만 남김. 평균도 같은 식으로 줄여 돌려줌 (tint_scan이 평균으로 나누므로 함께 맞춰야 색이 쏠리지 않음)"""
    node = N.n("ShaderNodeHueSaturation", Saturation=keep)
    N.l(col, node.inputs["Color"])
    top = max(mean[:3])
    return node.outputs["Color"], tuple(top - (top - c) * keep for c in mean[:3])


def clamp01(N, v):
    return N.math("MINIMUM", N.math("MAXIMUM", v, 0.0), 1.0)


def edge_normal(N, radius, name=""):
    """(둥근 모서리 노멀, 모서리 정도 0~1). name이 SHARP에 들면 노멀은 형태 그대로"""
    bev = N.n("ShaderNodeBevel", Radius=max(radius, 0.0005))
    bev.samples = 8
    dot = N.n("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    N.l(bev.outputs["Normal"], dot.inputs[0])
    flat = N.n("ShaderNodeNewGeometry").outputs["Normal"]
    N.l(flat, dot.inputs[1])
    return flat if name.startswith(SHARP) else bev.outputs["Normal"], N.maprange(dot.outputs["Value"], 0.995, 0.8, 0.0, 1.0)


def cavity(N, vec, grime, dist=0.05):
    """구석의 때. 1이면 깨끗함"""
    ao = N.n("ShaderNodeAmbientOcclusion", Distance=dist)
    ao.only_local = True
    ao.samples = 8
    broken = N.maprange(N.noise(35.0, 5, vec, 0.65).outputs["Fac"], 0.3, 0.7, -0.16, 0.16)
    return N.maprange(N.math("ADD", ao.outputs["AO"], broken), 0.2, 0.95, 1.0 - grime, 1.0)


def smudge(N, vec, scale=6.0):
    """손때·닦은 자국처럼 거칠기만 달라지는 얼룩 (0~1)"""
    a = N.noise(scale, 7, vec, 0.62)
    a.inputs["Distortion"].default_value = 0.6
    return N.maprange(a.outputs["Fac"], 0.36, 0.66, 0.0, 1.0)


def dust(N, vec, amount):
    """위를 보는 면에 앉은 먼지"""
    return mk.mul(N, N.maprange(mk.normal_z(N), 0.75, 1.0, 0.0, amount), N.maprange(N.noise(9.0, 6, vec, 0.6).outputs["Fac"], 0.35, 0.7, 0.3, 1.0))


def white(N, *vals):
    """좌표 값(숫자 소켓 1~2개)마다 다른 무작위 값"""
    c = N.n("ShaderNodeCombineXYZ")

    for v, s in zip(vals, "XYZ"):
        N.l(v, c.inputs[s])

    w = N.n("ShaderNodeTexWhiteNoise")
    w.noise_dimensions = "3D"
    N.l(c.outputs["Vector"], w.inputs["Vector"])
    return w.outputs["Value"]


def bump(N, height, dist, normal, strength=1.0):
    b = N.n("ShaderNodeBump", Strength=strength, Distance=dist)
    N.l(height, b.inputs["Height"])
    N.l(normal, b.inputs["Normal"])
    return b.outputs["Normal"]


def set_out(N, b, col, rough, metal, normal):
    for sock, v in (("Base Color", col), ("Roughness", rough), ("Metallic", metal), ("Normal", normal)):
        if isinstance(v, (int, float)):
            b.inputs[sock].default_value = v
        else:
            N.l(v, b.inputs[sock])


def grey(N, v, lo, hi):
    return N.ramp(v, (lo,) * 3, (hi,) * 3)


# ------------------------------------------------------------------ 재질
def wood(name, color, color2, r0, axis, wear, grime, edge):
    m, N, b, vec = mk.new_mat(name)
    m["grain"], m["layout"] = "XYZ".index(axis), "plane"
    target = tuple((c2 + 1.1 * c) / 2 for c, c2 in zip(color, color2))
    outdoor = name.startswith(OUTDOOR)
    dark = sum(color) < 0.55
    asset = "Wood061" if outdoor else "walnut_veneer_02" if dark else "oak_veneer_05"
    rnd, cap, _ = mk.attr(N, "part")
    uv = scan_uv(N, 3.2, 0.8) if outdoor else scan_uv(N, 1.6, 1.0)
    tone_rnd = rnd
    joint = None
    width = STAVES.get(name, 0.0)

    if width:
        #판재를 이어 붙인 상판: 줄마다 스캔의 다른 자리와 다른 밝기
        px, py, _ = mk.channels(N, vec)
        cross, along = (py, px) if axis == "X" else (px, py)
        t = N.math("DIVIDE", N.math("ADD", cross, 3.0), width)
        row = N.math("FLOOR", t, 0.0)
        fr = N.math("FRACT", t, 0.0)
        d = mk.mul(N, N.math("MINIMUM", fr, N.math("SUBTRACT", 1.0, fr)), width)
        seg = N.math("ADD", row, 0.0)

        if width < 0.08:
            t2 = N.math("ADD", N.math("DIVIDE", N.math("ADD", along, 5.0), 0.52), mk.mul(N, white(N, row), 7.0))
            col_i = N.math("FLOOR", t2, 0.0)
            f2 = N.math("FRACT", t2, 0.0)
            d = N.math("MINIMUM", d, mk.mul(N, N.math("MINIMUM", f2, N.math("SUBTRACT", 1.0, f2)), 0.52))
            seg = N.math("ADD", mk.mul(N, row, 17.0), col_i)

        tone_rnd = white(N, seg, rnd)
        shift = N.n("ShaderNodeCombineXYZ")
        N.l(mk.mul(N, white(N, seg), 3.0), shift.inputs["X"])
        N.l(mk.mul(N, white(N, N.math("ADD", seg, 0.37)), 3.0), shift.inputs["Y"])
        add = N.n("ShaderNodeVectorMath")
        add.operation = "ADD"
        N.l(uv, add.inputs[0])
        N.l(shift.outputs["Vector"], add.inputs[1])
        uv = add.outputs["Vector"]
        joint = N.maprange(d, 0.0003, 0.0012, 1.0, 0.0)

    scan = mk.tex(N, mk.load_scan(asset, "color"), uv)

    tone = mk.scan_mean(asset)

    if outdoor:
        #스캔의 주황·파랑 섞임이 옥외 목재에서는 튀어 대부분 뺌
        scan, tone = desaturate(N, scan, tone, 0.35)

    col = mk.tint_scan(N, scan, tone, target, 0.75 if outdoor else 1.15 if dark else 2.0)
    raw = mk.channels(N, mk.tex(N, mk.load_scan(asset, "height"), uv))[0]
    lum = N.n("ShaderNodeRGBToBW")
    N.l(scan, lum.inputs["Color"])
    mean = sum(mk.scan_mean(asset)) / 3
    late = clamp01(N, N.maprange(lum.outputs["Val"], mean * 1.05, mean * 0.62, 0.0, 1.0))      #짙은 추재 줄

    #기공: 결을 따라 짧게 끊긴 가는 홈
    fib = N.noise(1.0, 3, mk.mapping(N, uv, (60.0, 900.0, 1.0)), 0.6).outputs["Fac"]
    pore = mk.mul(N, N.maprange(fib, 0.60, 0.72, 0.0, 1.0), N.maprange(late, 0.0, 0.6, 0.45, 1.0))
    col = N.mix(mk.mul(N, pore, 0.30), col, mk.scale_col(target, 0.38))
    col = N.mix(1.0, col, grey(N, tone_rnd, 0.80 if width else 0.88, 1.0), "MULTIPLY")
    big = N.noise(2.2, 4, vec).outputs["Fac"]
    col = N.mix(1.0, col, N.ramp(big, (0.88,) * 3, (1.0,) * 3, 0.3, 0.7), "MULTIPLY")

    #끝결: 나이테 호와 어두운 도관
    sep = N.n("ShaderNodeVectorMath")
    sep.operation = "DISTANCE"
    u2 = N.n("ShaderNodeUVMap")
    u2.uv_map = "scan"
    N.l(u2.outputs["UV"], sep.inputs[0])
    sep.inputs[1].default_value = (3.5, 3.5, 0.0)
    ring = N.math("SINE", N.math("ADD", mk.mul(N, sep.outputs["Value"], 1500.0), mk.mul(N, N.noise(14.0, 3, vec).outputs["Fac"], 9.0)), 0.0)
    end = N.ramp(N.maprange(ring, -1.0, 1.0, 0.0, 1.0), mk.scale_col(target, 0.52), mk.scale_col(target, 0.86), 0.2, 0.9)
    end = N.mix(N.maprange(N.noise(420.0, 2, vec).outputs["Fac"], 0.55, 0.7, 0.0, 0.5), end, mk.scale_col(target, 0.35))
    col = N.mix(cap, col, end)

    if joint is not None:
        col = N.mix(mk.mul(N, joint, 0.55), col, mk.scale_col(target, 0.3))

    nrm, em = edge_normal(N, edge, name)
    chip = N.maprange(mk.mul(N, em, N.maprange(N.noise(38.0, 7, vec, 0.7).outputs["Fac"], 0.35, 0.62, 0.0, 2.0 * wear)), 0.3, 0.62, 0.0, 1.0)
    bare = mk.scale_col(target, 1.35) if not outdoor else (0.27, 0.245, 0.21)
    col = N.mix(mk.mul(N, chip, 0.5), col, bare)
    sm = smudge(N, vec)
    cav = cavity(N, vec, grime)
    height = N.math("SUBTRACT", mk.mul(N, raw, 0.6), N.math("ADD", mk.mul(N, pore, 0.5), mk.mul(N, late, 0.35)))
    rough = N.math("ADD", r0, mk.mul(N, N.math("SUBTRACT", sm, 0.5), 0.16))
    rough = N.math("ADD", rough, N.math("ADD", mk.mul(N, pore, 0.14), mk.mul(N, cap, 0.12)))
    rough = N.math("ADD", rough, mk.mul(N, chip, 0.12))

    if outdoor:
        #햇볕과 비에 바랜 윗면, 갈라짐, 밑동 습기와 이끼
        up = N.maprange(mk.normal_z(N), 0.3, 0.95, 0.0, 1.0)
        silver = mk.mul(N, up, N.maprange(N.noise(5.0, 6, vec, 0.6).outputs["Fac"], 0.3, 0.7, 0.2, 0.75))
        col = N.mix(silver, col, mk.tint_scan(N, scan, tone, (0.175, 0.160, 0.138), 0.75))
        ck = N.noise(1.0, 4, mk.mapping(N, uv, (4.0, 60.0, 1.0)), 0.55).outputs["Fac"]
        ck = mk.mul(N, N.maprange(ck, 0.66, 0.71, 0.0, 1.0), N.math("SUBTRACT", 1.0, cap))
        col = N.mix(mk.mul(N, ck, 0.85), col, (0.018, 0.014, 0.011))
        height = N.math("SUBTRACT", N.math("ADD", height, mk.mul(N, raw, 0.5)), mk.mul(N, ck, 1.6))
        pz = mk.channels(N, vec)[2]
        low = mk.mul(N, N.maprange(pz, 0.0, 0.13, 1.0, 0.0), N.maprange(N.noise(16.0, 5, vec).outputs["Fac"], 0.35, 0.62, 0.0, 1.0))
        col = N.mix(mk.mul(N, low, 0.55), col, (0.050, 0.055, 0.030))
        rough = N.math("ADD", rough, 0.16)
        dist = 0.0012
    else:
        dist = 0.00035

    if joint is not None:
        height = N.math("SUBTRACT", height, mk.mul(N, joint, 0.7))

    col = N.mix(1.0, col, cav, "MULTIPLY")

    if outdoor:
        col = N.mix(1.0, col, OUTDOOR_GAIN, "MULTIPLY")

    rough = N.math("ADD", rough, mk.mul(N, N.math("SUBTRACT", 1.0, cav), 0.3))
    set_out(N, b, col, rough, 0.0, bump(N, height, dist, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


def fabric(name, color, r0, grime, edge):
    """천. 색 섞임·짜임·주름·봉제선·보풀을 굽는다. 실 한 올은 구운 텍스처보다 작아 굵은 짜임만 노멀에 남는다"""
    m, N, b, vec = mk.new_mat(name)
    m["grain"], m["layout"] = -1, "plane"
    asset, size, wrinkle, seam_amt, weave = CLOTH.get(name, ("Fabric030", 0.3, 0.002, 1.0, 1.25))
    rnd, _, sd = mk.attr(N, "part")
    dist = N.math("ABSOLUTE", N.math("SUBTRACT", mk.mul(N, sd, 2.0), 1.0), 0.0)
    fine = mk.tex(N, mk.load_scan(asset, "color"), scan_uv(N, size, size))
    slub = mk.tex(N, mk.load_scan("Fabric036", "color"), scan_uv(N, 0.55, 0.55))
    col = mk.tint_scan(N, fine, mk.scan_mean(asset), color, weave)
    col = N.mix(1.0, col, mk.tint_scan(N, slub, mk.scan_mean("Fabric036"), (1.0, 1.0, 1.0), weave * 0.8), "MULTIPLY")
    col = N.mix(1.0, col, grey(N, rnd, 0.93, 1.0), "MULTIPLY")

    #주름: 노이즈의 능선을 크기 둘로. 봉제선 둘레는 당겨져 잔주름이 모임
    def ridge(scale, seed, power):
        mp = N.n("ShaderNodeMapping")
        mp.inputs["Location"].default_value = (seed, seed * 1.7, seed * 0.6)
        mp.inputs["Scale"].default_value = (1.0, 1.0, 0.75)
        N.l(vec, mp.inputs["Vector"])
        n = N.noise(scale, 2, mp.outputs["Vector"], 0.45)
        n.inputs["Distortion"].default_value = 0.9
        a = N.math("ABSOLUTE", N.math("SUBTRACT", mk.mul(N, n.outputs["Fac"], 2.0), 1.0), 0.0)
        return N.math("POWER", N.math("SUBTRACT", 1.0, N.math("MINIMUM", mk.mul(N, a, 2.2), 1.0)), power)

    gate = N.maprange(N.noise(2.6, 2, vec).outputs["Fac"], 0.36, 0.64, 0.15, 1.0)
    folds = N.math("ADD", mk.mul(N, mk.mul(N, ridge(4.2, 3.1, 1.6), gate), 0.7), mk.mul(N, mk.mul(N, ridge(11.0, 8.3, 1.5), gate), 0.3))
    soft = N.noise(7.0, 3, vec, 0.5).outputs["Fac"]
    near = N.maprange(dist, 0.06, 0.62, 1.0, 0.0)
    pucker = mk.mul(N, N.noise(48.0, 2, vec).outputs["Fac"], near)
    groove = N.maprange(dist, 0.012, 0.055, 1.0, 0.0)
    welt = mk.mul(N, N.maprange(dist, 0.05, 0.10, 0.0, 1.0), N.maprange(dist, 0.12, 0.24, 1.0, 0.0))

    #앉고 쓸린 자리는 보풀로 옅어지고, 모서리는 닳음
    nrm, em = edge_normal(N, edge, name)
    pill = mk.mul(N, N.maprange(N.noise(5.0, 6, vec, 0.6).outputs["Fac"], 0.45, 0.72, 0.0, 1.0), N.maprange(mk.normal_z(N), 0.2, 0.95, 0.15, 1.0))
    col = N.mix(mk.mul(N, pill, 0.22), col, tuple(min(1.0, c * 1.25 + 0.02) for c in color))
    col = N.mix(1.0, col, N.maprange(folds, 0.0, 1.0, 0.95, 1.04), "MULTIPLY")
    cav = cavity(N, vec, grime, 0.07)
    col = N.mix(1.0, col, cav, "MULTIPLY")
    col = N.mix(mk.mul(N, groove, 0.62 * seam_amt), col, mk.scale_col(color, 0.22))
    height = N.math("ADD", mk.mul(N, folds, wrinkle), mk.mul(N, soft, wrinkle * 0.8))
    height = N.math("ADD", height, mk.mul(N, pucker, 0.0014 * seam_amt))
    height = N.math("ADD", height, mk.mul(N, N.math("SUBTRACT", mk.mul(N, welt, 0.8), mk.mul(N, groove, 1.8)), 0.0011 * seam_amt))
    #짜임의 높낮이: 스캔의 높이 (낱실이 뭉친 굵은 결은 넓은 배율에서)
    fine_h = mk.channels(N, mk.tex(N, mk.load_scan(asset, "height"), scan_uv(N, size, size)))[0]
    slub_h = mk.channels(N, mk.tex(N, mk.load_scan("Fabric036", "height"), scan_uv(N, 0.55, 0.55)))[0]
    height = N.math("ADD", height, N.math("ADD", mk.mul(N, fine_h, WEAVE_H * weave), mk.mul(N, slub_h, WEAVE_H * 0.25 * weave)))
    rough = N.math("MAXIMUM", N.math("ADD", r0, mk.mul(N, N.math("SUBTRACT", pill, 0.4), 0.05)), 0.87)
    set_out(N, b, col, rough, 0.0, bump(N, height, 1.0, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


def painted(name, color, color2, r0, wear, grime, edge, scale, strength):
    m, N, b, vec = mk.new_mat(name)
    under = color2 or (0.55, 0.55, 0.56)
    big = N.noise(3.0, 6, vec, 0.6).outputs["Fac"]
    peel = N.noise(260.0, 2, vec).outputs["Fac"]                                #분무 도장의 오렌지 껍질 결
    cast = N.noise(90.0 * scale, 6, vec, 0.65).outputs["Fac"]
    col = N.ramp(big, mk.scale_col(color, 0.91), mk.scale_col(color, 1.05), 0.3, 0.7)
    nrm, em = edge_normal(N, edge, name)
    sm = smudge(N, vec)
    rough = N.math("ADD", r0 - 0.04, mk.mul(N, sm, 0.13))
    metal = 0.0
    height = N.math("ADD", mk.mul(N, peel, 0.35), mk.mul(N, cast, strength))

    if name.endswith("_Iron"):
        #주물: 모래 거푸집 자국이 오톨도톨하게 남음
        sand = N.noise(170.0, 5, vec, 0.7).outputs["Fac"]
        height = N.math("ADD", height, mk.mul(N, sand, 3.2))
        col = N.mix(1.0, col, grey(N, sand, 0.78, 1.18), "MULTIPLY")
        rough = N.math("ADD", rough, N.maprange(sand, 0.3, 0.7, -0.05, 0.07))

    if wear > 0:
        chip = mk.mul(N, em, N.maprange(N.noise(46.0, 8, vec, 0.7).outputs["Fac"], 0.35, 0.62, 0.0, 2.0 * wear))
        chip = N.maprange(chip, 0.40, 0.52, 0.0, 1.0)
        #가는 긁힘: 여러 방향으로 짧게
        s1 = N.noise(1.0, 2, mk.mapping(N, vec, (6.0, 420.0, 420.0))).outputs["Fac"]
        s2 = N.noise(1.0, 2, mk.mapping(N, vec, (420.0, 420.0, 9.0))).outputs["Fac"]
        scr = mk.mul(N, N.maprange(N.math("MAXIMUM", s1, s2), 0.74, 0.80, 0.0, 1.0), wear)
        col = N.mix(mk.mul(N, scr, 0.35), col, tuple(min(1.0, c * 1.6 + 0.05) for c in color))
        col = N.mix(chip, col, under)
        rough = N.math("ADD", rough, N.math("SUBTRACT", mk.mul(N, scr, 0.12), mk.mul(N, chip, 0.12)))
        height = N.math("SUBTRACT", height, mk.mul(N, chip, 0.8))
        metal = chip

    du = dust(N, vec, 0.10)
    col = N.mix(du, col, (0.30, 0.28, 0.25))
    cav = cavity(N, vec, grime)
    col = N.mix(1.0, col, cav, "MULTIPLY")
    rough = N.math("ADD", N.math("ADD", rough, mk.mul(N, du, 1.2)), mk.mul(N, N.math("SUBTRACT", 1.0, cav), 0.3))
    set_out(N, b, col, rough, metal, bump(N, height, 0.00022, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


def title_mask(N):
    """title·cell 층으로 제목 그림의 한 칸을 읽은 글자 마스크 (0~1)"""
    uv = N.n("ShaderNodeUVMap")
    uv.uv_map = "title"
    u, v, _ = mk.channels(N, uv.outputs["UV"])
    c, r, _ = mk.attr(N, "cell")
    at = N.n("ShaderNodeCombineXYZ")
    N.l(N.math("DIVIDE", N.math("ADD", clamp01(N, u), c), TITLE_COLS), at.inputs["X"])
    N.l(N.math("DIVIDE", N.math("ADD", clamp01(N, v), r), TITLE_ROWS), at.inputs["Y"])
    t = N.n("ShaderNodeTexImage")
    t.image = bpy.data.images.load(TITLES, check_existing=True)
    t.image.colorspace_settings.name = "Non-Color"
    N.l(at.outputs["Vector"], t.inputs["Vector"])
    inside = 1.0

    for x in (u, v):
        d = N.math("ABSOLUTE", N.math("SUBTRACT", x, 0.5), 0.0)
        inside = mk.mul(N, N.maprange(d, 0.497, 0.4999, 1.0, 0.0), inside)

    return mk.mul(N, mk.channels(N, t.outputs["Color"])[0], inside)


def book(name, color, edge):
    """천 표지 책. 윗면은 종이, 책등에 제목(book_titles.py)과 금박 띠. 어두운 표지는 금박, 밝은 표지는 짙은 잉크"""
    m, N, b, vec = mk.new_mat(name)
    rnd, _, _ = mk.attr(N, "part")
    lx, ly, lz = mk.attr(N, "local")
    geo = N.n("ShaderNodeSeparateXYZ")
    N.l(N.n("ShaderNodeNewGeometry").outputs["Normal"], geo.inputs["Vector"])
    weave = mk.tex(N, mk.load_scan("rough_linen", "color"), scan_uv(N, 0.27, 0.27))
    col = mk.tint_scan(N, weave, mk.scan_mean("rough_linen"), color, 0.6)
    col = N.mix(1.0, col, grey(N, rnd, 0.72, 1.12), "MULTIPLY")
    nrm, em = edge_normal(N, edge, name)
    col = N.mix(mk.mul(N, em, N.maprange(N.noise(60.0, 5, vec).outputs["Fac"], 0.4, 0.65, 0.0, 0.55)), col, tuple(min(1.0, c * 1.7 + 0.06) for c in color))

    def band(v, lo, hi, soft=0.004):
        return mk.mul(N, N.maprange(v, lo - soft, lo, 0.0, 1.0), N.maprange(v, hi, hi + soft, 1.0, 0.0))

    #책등(-Y 면): 위아래 띠. 텍셀보다 굵게
    spine = N.maprange(geo.outputs["Y"], -0.9, -0.97, 0.0, 1.0)
    lines = N.math("MAXIMUM", band(lz, 0.855, 0.885), band(lz, 0.115, 0.145))
    has = N.maprange(rnd, 0.72, 0.73, 0.0, 1.0)
    gold = mk.mul(N, mk.mul(N, lines, spine), has)
    gold = mk.mul(N, gold, N.maprange(N.noise(140.0, 4, vec).outputs["Fac"], 0.35, 0.5, 0.35, 1.0))
    col = N.mix(mk.mul(N, gold, 0.55), col, (0.42, 0.32, 0.16))
    ink = title_mask(N)
    light = sum(color[:3]) > 1.0
    col = N.mix(mk.mul(N, ink, 0.9), col, (0.045, 0.03, 0.022) if light else (0.62, 0.50, 0.28))

    #종이: 윗면에서 표지 두께를 뺀 안쪽
    paper = mk.mul(N, N.maprange(geo.outputs["Z"], 0.9, 0.97, 0.0, 1.0), mk.mul(N, band(lx, 0.12, 0.88), N.maprange(ly, 0.05, 0.06, 0.0, 1.0)))
    leafs = N.noise(1.0, 2, mk.mapping(N, vec, (1400.0, 12.0, 1.0))).outputs["Fac"]
    col = N.mix(paper, col, N.ramp(leafs, (0.38, 0.32, 0.22), (0.68, 0.61, 0.47), 0.3, 0.7))
    cav = cavity(N, vec, 0.35)
    col = N.mix(1.0, col, cav, "MULTIPLY")
    height = N.math("SUBTRACT", mk.mul(N, mk.channels(N, weave)[1], 0.6), mk.mul(N, paper, 2.0))
    height = N.math("SUBTRACT", height, mk.mul(N, gold, 0.4))
    rough = N.math("SUBTRACT", N.math("ADD", 0.76, mk.mul(N, smudge(N, vec), 0.06)), mk.mul(N, gold, 0.38))
    #글자는 금속으로 두면 어두운 방에서 검게 죽어 밝은 색 박으로만 냄
    rough = N.math("SUBTRACT", rough, mk.mul(N, ink, 0.1 if light else 0.25))
    set_out(N, b, col, rough, mk.mul(N, gold, 0.85), bump(N, height, 0.0004, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


def card(name, color, grime, edge):
    """골판지 상자. 섬유 결, 위쪽 이음의 테이프, 눌린 모서리"""
    m, N, b, vec = mk.new_mat(name)
    rnd, _, _ = mk.attr(N, "part")
    lx, ly, lz = mk.attr(N, "local")
    fib = N.noise(1.0, 4, mk.mapping(N, vec, (30.0, 30.0, 160.0)), 0.6).outputs["Fac"]
    col = N.ramp(fib, mk.scale_col(color, 0.86), mk.scale_col(color, 1.08), 0.3, 0.7)
    col = N.mix(1.0, col, grey(N, rnd, 0.82, 1.0), "MULTIPLY")
    stain = N.maprange(N.noise(7.0, 6, vec, 0.62).outputs["Fac"], 0.56, 0.68, 0.0, 0.3)
    col = N.mix(stain, col, mk.scale_col(color, 0.6))
    nrm, em = edge_normal(N, max(edge, 0.003))
    col = N.mix(mk.mul(N, em, 0.4), col, mk.scale_col(color, 1.3))
    tape = mk.mul(N, N.maprange(N.math("ABSOLUTE", N.math("SUBTRACT", ly, 0.5), 0.0), 0.085, 0.09, 1.0, 0.0), N.maprange(lz, 0.70, 0.705, 0.0, 1.0))
    col = N.mix(mk.mul(N, tape, 0.75), col, (0.36, 0.22, 0.09))
    col = N.mix(1.0, col, cavity(N, vec, grime), "MULTIPLY")
    rough = N.math("SUBTRACT", 0.82, mk.mul(N, tape, 0.5))
    height = mk.mul(N, N.noise(12.0, 4, vec).outputs["Fac"], 2.0)
    set_out(N, b, col, rough, 0.0, bump(N, height, 0.0004, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


def metal(name, color, r0, wear, grime, edge):
    m, N, b, vec = mk.new_mat(name)
    mirror = r0 < 0.1
    brassy = color[0] > color[2] * 1.6
    nrm, em = edge_normal(N, edge, name)
    #여러 방향의 가는 닦임 자국
    s1 = N.noise(1.0, 3, mk.mapping(N, vec, (8.0, 500.0, 500.0))).outputs["Fac"]
    s2 = N.noise(1.0, 3, mk.mapping(N, vec, (500.0, 500.0, 8.0))).outputs["Fac"]
    brush = mk.mul(N, N.math("ADD", s1, s2), 0.5)
    sm = smudge(N, vec, 11.0)
    cav = cavity(N, vec, grime, 0.03)
    col = N.ramp(N.noise(7.0, 6, vec, 0.6).outputs["Fac"], mk.scale_col(color, 0.86), mk.scale_col(color, 1.06), 0.3, 0.7)

    if brassy:
        #황동: 손이 닿지 않는 구석이 갈색으로 산화하고 모서리는 닦여 밝음
        ox = clamp01(N, N.math("ADD", mk.mul(N, N.math("SUBTRACT", 1.0, cav), 1.4), N.maprange(N.noise(24.0, 7, vec, 0.65).outputs["Fac"], 0.5, 0.75, 0.0, 0.55)))
        col = N.mix(mk.mul(N, ox, 0.75), col, (0.13, 0.075, 0.032))
        col = N.mix(mk.mul(N, em, 0.35 + wear * 0.5), col, mk.scale_col(color, 1.3))
        rough = N.math("ADD", r0 - 0.05, N.math("ADD", mk.mul(N, sm, 0.14), mk.mul(N, ox, 0.18)))
    else:
        col = N.mix(1.0, col, cav, "MULTIPLY")
        rough = N.math("ADD", max(r0 - 0.05, 0.02), mk.mul(N, sm, 0.02 if mirror else 0.14))
        rough = N.math("ADD", rough, mk.mul(N, N.math("SUBTRACT", 1.0, cav), 0.3))

    if not mirror:
        rough = N.math("ADD", rough, N.maprange(brush, 0.35, 0.65, -0.05, 0.05))

    set_out(N, b, col, rough, 1.0, nrm if mirror else bump(N, brush, 0.00006, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


def plastic(name, color, r0, wear, grime, edge, rubber=False):
    m, N, b, vec = mk.new_mat(name)
    nrm, em = edge_normal(N, edge, name)
    grain = N.noise(700.0, 2, vec).outputs["Fac"]                              #사출 표면의 잔 부식 무늬
    col = N.ramp(N.noise(6.0, 5, vec).outputs["Fac"], mk.scale_col(color, 0.92), mk.scale_col(color, 1.06), 0.3, 0.7)
    col = N.mix(mk.mul(N, em, N.maprange(N.noise(40.0, 6, vec).outputs["Fac"], 0.4, 0.65, 0.0, wear)), col, tuple(min(1.0, c * 1.5 + 0.02) for c in color))
    du = dust(N, vec, 0.05 if rubber else 0.09)
    col = N.mix(du, col, (0.28, 0.26, 0.235))
    cav = cavity(N, vec, grime, 0.03)
    col = N.mix(1.0, col, cav, "MULTIPLY")
    #손이 닿아 반들거리는 자리
    rough = N.math("ADD", r0 + 0.03, mk.mul(N, N.math("SUBTRACT", smudge(N, vec, 9.0), 0.6), 0.05 if rubber else 0.16))
    rough = N.math("SUBTRACT", rough, mk.mul(N, em, 0.0 if rubber else 0.08))
    rough = N.math("ADD", rough, N.math("ADD", mk.mul(N, du, 1.4), mk.mul(N, N.math("SUBTRACT", 1.0, cav), 0.25)))
    set_out(N, b, col, rough, 0.0, bump(N, grain, 0.00012, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


def ceramic(name, color, r0, grime, edge):
    m, N, b, vec = mk.new_mat(name)
    nrm, em = edge_normal(N, edge, name)

    if name.endswith("Glass"):
        soot = N.math("SUBTRACT", 1.0, cavity(N, vec, 1.0, 0.06))
        set_out(N, b, N.mix(mk.mul(N, soot, 0.5), color, (0.030, 0.022, 0.016)), N.math("ADD", r0 - 0.03, mk.mul(N, soot, 0.45)), 0.0, nrm)
        m.diffuse_color = (*color[:3], 1)
        return m

    wave = N.noise(9.0, 3, vec, 0.45).outputs["Fac"]                             #유약의 잔물결
    col = N.ramp(N.noise(4.0, 5, vec).outputs["Fac"], mk.scale_col(color, 0.95), mk.scale_col(color, 1.02), 0.3, 0.7)
    cav = cavity(N, vec, grime, 0.04)
    col = N.mix(N.math("SUBTRACT", 1.0, cav), col, mk.scale_col((0.62, 0.55, 0.44), 0.8))
    #물이 흘러 마른 자국: 세로로 길고 거칠기만 다름
    drip = N.noise(1.0, 5, mk.mapping(N, vec, (42.0, 42.0, 3.0)), 0.6).outputs["Fac"]
    lime = mk.mul(N, N.maprange(drip, 0.54, 0.68, 0.0, 1.0), N.maprange(N.noise(5.0, 4, vec).outputs["Fac"], 0.4, 0.62, 0.0, 1.0))
    rough = N.math("ADD", r0 - 0.03, N.math("ADD", mk.mul(N, smudge(N, vec, 7.0), 0.07), mk.mul(N, lime, 0.16)))
    rough = N.math("ADD", rough, mk.mul(N, N.math("SUBTRACT", 1.0, cav), 0.3))
    set_out(N, b, col, rough, 0.0, bump(N, wave, 0.0012, nrm, 0.5))
    m.diffuse_color = (*color[:3], 1)
    return m


def stone(name, color, r0, grime, edge):
    """난로 받침 석판"""
    m, N, b, vec = mk.new_mat(name)
    at = mk.mapping(N, vec, (1.0 / 1.1,) * 3)
    asset = "concrete_floor_worn_001"
    col = mk.tint_scan(N, mk.tex(N, mk.load_scan(asset, "color"), at, 0.2), mk.scan_mean(asset), color, 2.4)
    layer = N.noise(1.0, 6, mk.mapping(N, vec, (7.0, 19.0, 30.0)), 0.62).outputs["Fac"]
    col = N.mix(1.0, col, N.ramp(layer, (0.72,) * 3, (1.12, 1.10, 1.06), 0.32, 0.7), "MULTIPLY")
    vein = N.maprange(N.math("ABSOLUTE", N.math("SUBTRACT", N.noise(5.0, 5, vec, 0.6).outputs["Fac"], 0.5), 0.0), 0.0, 0.012, 1.0, 0.0)
    col = N.mix(mk.mul(N, vein, 0.28), col, (0.30, 0.29, 0.27))
    ash = dust(N, vec, 0.35)
    col = N.mix(ash, col, (0.26, 0.25, 0.235))
    nrm, em = edge_normal(N, edge, name)
    col = N.mix(1.0, col, cavity(N, vec, grime), "MULTIPLY")
    h = mk.channels(N, mk.tex(N, mk.load_scan(asset, "height"), at, 0.2))[0]
    height = N.math("ADD", mk.mul(N, h, 1.5), mk.mul(N, layer, 1.0))
    rough = N.math("ADD", r0 - 0.08, N.math("ADD", mk.mul(N, layer, 0.12), mk.mul(N, ash, 0.25)))
    set_out(N, b, col, rough, 0.0, bump(N, height, 0.0014, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


# ------------------------------------------------------------------ 가까이서 보는 기계의 금속·플라스틱 (스캔 흠집과 손자국)
def scan_mask(N, vec, asset, kind, size, lo, hi):
    """스캔의 한 채널을 0~1로. size: 무늬 한 장의 실제 길이(m)"""
    raw = mk.channels(N, mk.tex(N, mk.load_scan(asset, kind), mk.mapping(N, vec, (1.0 / size,) * 3), 0.2))[0]
    return N.maprange(raw, lo, hi, 0.0, 1.0)


def convex(N, dist=0.0025):
    """볼록한 모서리 0~1. 안쪽으로 쏜 AO라 오목한 구석에는 나오지 않음 (edge_normal의 모서리 정도는 둘을 가리지 못함)"""
    ao = N.n("ShaderNodeAmbientOcclusion", Distance=dist)
    ao.only_local = ao.inside = True
    ao.samples = 8
    return N.maprange(ao.outputs["AO"], 0.92, 0.45, 0.0, 1.0)


def wear_marks(N, vec):
    """(긁힘, 손자국, 잔 알갱이) 0~1. 긁힘은 1 mm 텍셀에서 점선처럼 끊기지 않게 무늬를 크게 씀"""
    scr = mk.mul(N, scan_mask(N, vec, "Scratches003", "opacity", 1.10, 0.02, 0.22), N.maprange(N.noise(8.0, 4, vec).outputs["Fac"], 0.35, 0.6, 0.25, 1.0))
    touch = N.maprange(N.noise(5.0, 4, vec, 0.55).outputs["Fac"], 0.42, 0.60, 0.15, 1.0)
    prints = mk.mul(N, scan_mask(N, vec, "Fingerprints006", "height", 0.22, 0.10, 0.62), touch)
    return scr, prints, scan_mask(N, vec, "SurfaceImperfections013", "opacity", 0.30, 0.14, 0.55)


def add_all(N, *vals):
    out = vals[0]

    for v in vals[1:]:
        out = N.math("ADD", out, v)

    return out


def worn_metal(name, color, rough, grime, edge, brushed=0.0):
    """metal()보다 얼룩이 또렷한 금속. 손자국은 거칠기에, 녹 점은 때가 끼는 구석에만. brushed: 한 방향 닦임 자국의 세기"""
    m, N, b, vec = mk.new_mat(name)
    nrm, _ = edge_normal(N, edge, name)
    scr, prints, speck = wear_marks(N, vec)
    dirt = N.maprange(N.math("SUBTRACT", 1.0, cavity(N, vec, grime, 0.03)), 0.04, 0.30, 0.0, 1.0)
    pit, cvx = mk.mul(N, speck, dirt), convex(N)
    col = N.mix(mk.mul(N, dirt, 0.45), color, tuple(c * t for c, t in zip(color, (0.50, 0.42, 0.33))))
    col = N.mix(mk.mul(N, pit, 0.75), col, (0.115, 0.070, 0.040))
    col = N.mix(mk.mul(N, prints, 0.10), col, mk.scale_col(color, 0.72))
    col = N.mix(mk.mul(N, cvx, 0.30), col, mk.scale_col(color, 1.12))
    r = add_all(N, rough - 0.04, mk.mul(N, prints, 0.17), mk.mul(N, scr, 0.10), mk.mul(N, dirt, 0.16), mk.mul(N, pit, 0.25), mk.mul(N, cvx, -0.04))
    height = mk.mul(N, scr, -0.25)

    if brushed:
        line = scan_mask(N, vec, "Scratches004", "opacity", 0.30, 0.0, 0.30)
        r = N.math("ADD", r, mk.mul(N, line, 0.16 * brushed))
        height = N.math("SUBTRACT", height, mk.mul(N, line, 0.6 * brushed))

    set_out(N, b, col, N.math("MAXIMUM", r, 0.05), 1.0, bump(N, height, 0.00005, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


def worn_plastic(name, color, rough, wear, grime, edge, coat=False):
    """plastic()에 스캔 흠집·손자국·먼지와 볼록한 모서리의 닳음을 더한 것. coat: 사출 결이 없는 도장면"""
    m, N, b, vec = mk.new_mat(name)
    nrm, _ = edge_normal(N, edge, name)
    scr, prints, speck = wear_marks(N, vec)
    cav = cavity(N, vec, grime, 0.03)
    dirt = N.maprange(N.math("SUBTRACT", 1.0, cav), 0.05, 0.35, 0.0, 1.0)
    lint = N.math("MAXIMUM", mk.mul(N, speck, N.math("ADD", mk.mul(N, dirt, 0.5), 0.10)), dust(N, vec, 0.09))
    rub = mk.mul(N, convex(N), N.maprange(N.math("ADD", speck, N.noise(38.0, 6, vec).outputs["Fac"]), 0.38, 0.75, 0.15, 1.0))
    light = tuple(min(1.0, c * 1.45 + 0.022) for c in color)
    col = N.ramp(N.noise(6.0, 5, vec).outputs["Fac"], mk.scale_col(color, 0.93), mk.scale_col(color, 1.05), 0.3, 0.7)
    col = N.mix(mk.mul(N, rub, wear), col, light)
    col = N.mix(mk.mul(N, scr, 0.35), col, light)
    col = N.mix(1.0, col, cav, "MULTIPLY")
    col = N.mix(lint, col, (0.28, 0.26, 0.235))
    r = add_all(N, rough - 0.03, mk.mul(N, prints, 0.17), mk.mul(N, scr, 0.13), mk.mul(N, dirt, 0.18), mk.mul(N, lint, 0.6), mk.mul(N, rub, -0.07))
    grain = N.noise(260.0 if coat else 700.0, 2, vec).outputs["Fac"]
    height = N.math("SUBTRACT", mk.mul(N, grain, 0.7 if coat else 1.0), mk.mul(N, scr, 0.5))
    set_out(N, b, col, N.math("MAXIMUM", r, 0.05), 0.0, bump(N, height, 0.00012, nrm))
    m.diffuse_color = (*color[:3], 1)
    return m


def pbr(name, kind="painted", color=(0.6, 0.6, 0.6), color2=None, rough=None, scale=1.0, wear=0.4, grime=0.4,
        edge=0.003, bump=0.3, axis="X"):
    """ue5kit.pbr과 같은 인자. 재질 이름으로 책·골판지처럼 따로 다루는 것을 가림"""
    r0 = rough if rough is not None else {"wood": 0.6, "metal": 0.35, "painted": 0.45, "plastic": 0.4, "fabric": 0.9,
                                              "ceramic": 0.12, "rubber": 0.8, "stone": 0.75}[kind]

    if kind == "wood":
        #실내 가구는 반광 마감
        return wood(name, color, color2 or mk.scale_col(color, 0.55), rough if rough is not None else 0.50, axis, wear, grime, edge)

    if kind == "fabric":
        return fabric(name, color, r0, grime, edge)

    if name.startswith("P_Book_C"):
        return book(name, color, edge)

    if name == "P_Shelf_Card":
        return card(name, color, grime, edge)

    if kind == "painted":
        return painted(name, color, color2, r0, wear, grime, edge, scale, bump)

    if kind == "metal":
        return metal(name, color, r0, wear, grime, edge)

    if kind == "ceramic":
        return ceramic(name, color, r0, grime, edge)

    if kind == "stone":
        return stone(name, color, r0, grime, edge)

    return plastic(name, color, r0, wear, grime, edge, rubber=kind == "rubber")
