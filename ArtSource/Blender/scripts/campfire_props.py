"""모닥불 채널 소품 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/campfire_props.py -- [pit1 pit2 pit3 wood ember assembly] [--nobake]

대상을 생략하면 전부 만든다. 좌표 원점은 모닥불 중심의 지면.
- 화로 SM_FirePit_T1/T2/T3: 돌멩이 테두리 → 쌓은 돌 화로 → 가공석 조적 + 갓돌 + 강철 라이너 + 둘레 판석. 단계마다 텍스처 한 벌(2K)
- 장작 SM_Firewood_A/B/C: 쪼갠 장작 3형태(X 방향, 피벗은 무게중심). UV를 공유하고 수종별 텍스처(Pine/Birch/Oak)와
  숯 상태 텍스처(Firewood_Char + Mask)를 같은 UV에 굽는다. Mask: R 타는 순서, G 균열 불빛, B 재
- 장작 더미 SM_FirewoodStack: 장작 9개를 쌓은 보관용 메시 (장작과 같은 텍스처)
- 숯불 더미 SM_EmberBed: 재 둔덕과 숯 조각. Mask: R 열기 깊이, G 깜박임 위상, B 재 껍질
- assembly: 단계별로 화로 + 숯불 + 장작 슬롯 배치를 방송 카메라 시점으로 미리 본다
껍질·속결·절단면·돌은 CC0 스캔(ArtSource/Scans, 목록은 docs/AssetLicenses.md)의 색과 노멀을 쓰고, 숯 무늬는 campfire_char.py가 계산한다.
단계별 불 위치·크기와 장작 슬롯(UE 좌표 cm)은 ArtSource/Export/Campfire_kit.json에 남긴다.
"""
import json, math, os, random, sys

import bmesh
import bpy
from mathutils import Matrix, Vector, noise as mnoise

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import campfire_char
import furniture_living as fl
from furniture_living import k, T, cyl, tube

PREVIEW_DIR = "D:/unreal/Streaming24/WorkData/Campfire/preview"
SCAN_DIR = "D:/unreal/Streaming24/ArtSource/Scans"
CHAR_SCALE = 1.1                                         #장작에 입히는 숯 무늬 배율 (방송 카메라 거리에서 조각이 읽히는 크기)
KIT_JSON = f"{k.EXPORT_DIR}/Campfire_kit.json"
TAU = math.tau
GAP = 0.6                                                #장작 키트 안에서 조각 사이 간격 (Y)
LOGS = (("A", 0.34, 0.070, 90.0, 11), ("B", 0.36, 0.052, 180.0, 12), ("C", 0.31, 0.062, 120.0, 13))
#방송 카메라 (화로 기준 m, Blender 좌표). UE 상대 위치 (170, 110, 32) cm, pitch +18, yaw -143
CAM_POS = Vector((1.7, -1.1, 0.32))
CAM_YAW, CAM_PITCH = -143.0, 18.0


def R(axis, deg):
    return Matrix.Rotation(math.radians(deg), 4, axis)


def place(o, M):
    o.data.transform(M)
    return o


def tint_all(bm, col):
    layer = bm.loops.layers.float_color.get("tint") or bm.loops.layers.float_color.new("tint")

    for f in bm.faces:
        for lp in f.loops:
            lp[layer] = col


def save_kit(key, value):
    data = json.load(open(KIT_JSON)) if os.path.exists(KIT_JSON) else {}
    data[key] = value
    json.dump(data, open(KIT_JSON, "w"), indent=1, sort_keys=True)


# ------------------------------------------------------------------ 재질 공통
def new_mat(name):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    N = k._NT(m)
    out = nt.nodes.new("ShaderNodeOutputMaterial")
    out.location = (900, 0)
    b = nt.nodes.new("ShaderNodeBsdfPrincipled")
    b.location = (600, 0)
    N.l(b.outputs[0], out.inputs["Surface"])
    vec = N.n("ShaderNodeTexCoord").outputs["Object"]
    return m, N, b, vec


def mapping(N, vec, scale):
    mp = N.n("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = scale
    N.l(vec, mp.inputs["Vector"])
    return mp.outputs["Vector"]


def attr(N, name):
    att = N.n("ShaderNodeVertexColor")
    att.layer_name = name
    cs = N.n("ShaderNodeSeparateColor")
    N.l(att.outputs["Color"], cs.inputs["Color"])
    return cs.outputs[0], cs.outputs[1], cs.outputs[2]


def voronoi_edge(N, vec):
    v = N.n("ShaderNodeTexVoronoi", Scale=1.0)
    v.feature = "DISTANCE_TO_EDGE"
    N.l(vec, v.inputs["Vector"])
    return v.outputs["Distance"]


def voronoi_cell(N, vec):
    """(중심까지 거리, 칸마다 다른 무작위 값)"""
    v = N.n("ShaderNodeTexVoronoi", Scale=1.0)
    N.l(vec, v.inputs["Vector"])
    cs = N.n("ShaderNodeSeparateColor")
    N.l(v.outputs["Color"], cs.inputs["Color"])
    return v.outputs["Distance"], cs.outputs[0]


def radial(N, vec):
    """(중심축까지 수평 거리, 높이)"""
    sep = N.n("ShaderNodeSeparateXYZ")
    N.l(vec, sep.inputs["Vector"])
    cmb = N.n("ShaderNodeCombineXYZ")
    N.l(sep.outputs["X"], cmb.inputs["X"])
    N.l(sep.outputs["Y"], cmb.inputs["Y"])
    ln = N.n("ShaderNodeVectorMath")
    ln.operation = "LENGTH"
    N.l(cmb.outputs["Vector"], ln.inputs[0])
    return ln.outputs["Value"], sep.outputs["Z"]


def normal_z(N):
    geo = N.n("ShaderNodeNewGeometry")
    sep = N.n("ShaderNodeSeparateXYZ")
    N.l(geo.outputs["Normal"], sep.inputs["Vector"])
    return sep.outputs["Z"]


def ao_mul(N, col, dist=0.05, lo=0.35):
    ao = N.n("ShaderNodeAmbientOcclusion", Distance=dist)
    ao.only_local = True
    ao.samples = 8
    return N.mix(1.0, col, N.maprange(ao.outputs["AO"], 0.25, 1.0, lo, 1.0), "MULTIPLY")


def mul(N, a, b):
    return N.math("MULTIPLY", a, b)


# ------------------------------------------------------------------ 스캔 재질
def scan_file(asset, kind):
    """스캔 원본 경로. kind: color normal rough height ao"""
    folder = f"{SCAN_DIR}/{asset}"

    if os.path.exists(f"{folder}/diff.jpg"):                                    #Poly Haven 재질
        return f"{folder}/" + dict(color="diff.jpg", normal="nor.jpg", rough="rough.jpg", height="disp.png", ao="ao.jpg")[kind]

    if os.path.isdir(f"{folder}/textures"):                                     #Poly Haven 모델
        return f"{folder}/textures/{asset}_" + dict(color="diff", normal="nor_gl", rough="rough")[kind] + "_2k.jpg"

    return f"{folder}/{asset}_2K-JPG_" + dict(color="Color", normal="NormalGL", rough="Roughness", height="Displacement")[kind] + ".jpg"


def load_scan(asset, kind):
    img = bpy.data.images.load(scan_file(asset, kind), check_existing=True)

    if kind != "color":
        img.colorspace_settings.name = "Non-Color"

    return img


def scan_mean(asset):
    """스캔 색의 선형 평균 (수종 색에 맞춰 밝기를 옮길 때 나누는 값)"""
    import numpy as np
    img = load_scan(asset, "color")
    a = np.empty(img.size[0] * img.size[1] * 4, np.float32)
    img.pixels.foreach_get(a)
    a = a.reshape(-1, 4)[::97, :3]
    a = a[a.max(axis=1) > 0.05]                                                 #절단면 스캔의 검은 배경 제외
    return tuple(float(v) for v in (a ** 2.2).mean(axis=0))


def combine(N, x, y):
    c = N.n("ShaderNodeCombineXYZ")
    N.l(x, c.inputs["X"])
    N.l(y, c.inputs["Y"])
    return c.outputs["Vector"]


def tex(N, img, vec, box=0.0):
    t = N.n("ShaderNodeTexImage")
    t.image = img

    if box:
        t.projection, t.projection_blend = "BOX", box

    N.l(vec, t.inputs["Vector"])
    return t.outputs["Color"]


def channels(N, col):
    cs = N.n("ShaderNodeSeparateColor")
    N.l(col, cs.inputs["Color"])
    return cs.outputs[0], cs.outputs[1], cs.outputs[2]


def slopes(N, col, strength):
    """노멀 맵 색 → 텍스처 가로·세로 방향 기울기 (서로 다른 노멀을 더할 수 있는 형태)"""
    x, y, z = channels(N, col)
    z = N.math("MAXIMUM", N.math("SUBTRACT", mul(N, z, 2.0), 1.0), 0.25)
    return tuple(mul(N, N.math("DIVIDE", N.math("SUBTRACT", mul(N, c, 2.0), 1.0), z), strength) for c in (x, y))


def mix1(N, fac, a, b):
    """숫자 섞기"""
    return N.math("ADD", mul(N, a, N.math("SUBTRACT", 1.0, fac)), mul(N, b, fac))


def tint_scan(N, col, mean, target, contrast=1.0):
    """스캔의 무늬는 두고 평균색을 target으로 옮김"""
    col = N.mix(1.0, col, tuple(1.0 / max(m, 0.01) * 0.25 for m in mean), "MULTIPLY")

    if contrast != 1.0:
        g = N.n("ShaderNodeGamma", Gamma=contrast)
        N.l(col, g.inputs["Color"])
        col = g.outputs["Color"]

    return N.mix(1.0, col, tuple(t / 0.25 ** contrast for t in target), "MULTIPLY")


def perturb(N, tx, ty, axis_x, axis_y):
    """면의 노멀에 두 축 방향 기울기를 더한 노멀"""
    out = N.n("ShaderNodeNewGeometry").outputs["Normal"]

    for t, axis in ((tx, axis_x), (ty, axis_y)):
        sc = N.n("ShaderNodeVectorMath")
        sc.operation = "SCALE"

        if isinstance(axis, tuple):
            sc.inputs[0].default_value = axis
        else:
            N.l(axis, sc.inputs[0])

        N.l(t, sc.inputs["Scale"])
        add = N.n("ShaderNodeVectorMath")
        add.operation = "ADD"
        N.l(out, add.inputs[0])
        N.l(sc.outputs["Vector"], add.inputs[1])
        out = add.outputs["Vector"]

    nrm = N.n("ShaderNodeVectorMath")
    nrm.operation = "NORMALIZE"
    N.l(out, nrm.inputs[0])
    return nrm.outputs["Vector"]


def around_axis(N):
    """장작의 결(X축)에 수직인 표면 방향. split_log의 scan 좌표 v가 커지는 쪽"""
    cr = N.n("ShaderNodeVectorMath")
    cr.operation = "CROSS_PRODUCT"
    cr.inputs[0].default_value = (1.0, 0.0, 0.0)
    N.l(N.n("ShaderNodeNewGeometry").outputs["Normal"], cr.inputs[1])
    return cr.outputs["Vector"]


def log_normal(N, endf, side_t, end_t):
    """옆면(결 방향·둘레 방향)과 절단면(Y·Z)의 기울기를 한 노멀로"""
    lateral = perturb(N, side_t[0], side_t[1], (1.0, 0.0, 0.0), around_axis(N))
    cut = perturb(N, end_t[0], end_t[1], (0.0, 1.0, 0.0), (0.0, 0.0, 1.0))
    return N.mix(endf, lateral, cut)


_char = {}


def char_images():
    """campfire_char.py의 무늬를 Blender 이미지로. (옆면, 절단면) 각각 color/detail/mask"""
    if not _char:
        _char["side"], _char["end"] = campfire_char.side(), campfire_char.end()

    out = []

    for part in ("side", "end"):
        imgs = {}

        for key, a in _char[part].items():
            name = f"_char_{part}_{key}"
            img = bpy.data.images.get(name)

            if img is None:
                h, w = a.shape[:2]
                img = bpy.data.images.new(name, w, h, alpha=False, float_buffer=True)
                img.colorspace_settings.name = "Non-Color"
                px = campfire_char.np.ones((h, w, 4), campfire_char.np.float32)
                px[..., :3] = a
                img.pixels.foreach_set(px.ravel())
                img.update()

            imgs[key] = img

        out.append(imgs)

    return out


def finish(N, b, col, rough, height, strength=0.6, dist=0.004, metal=None, normal=None):
    bp = N.n("ShaderNodeBump", Strength=strength, Distance=dist)

    if normal is not None:
        N.l(normal, bp.inputs["Normal"])

    N.l(height, bp.inputs["Height"])
    N.l(col, b.inputs["Base Color"])
    N.l(bp.outputs["Normal"], b.inputs["Normal"])

    for sock, v in (("Roughness", rough), ("Metallic", metal)):
        if v is None:
            continue

        if isinstance(v, (int, float)):
            b.inputs[sock].default_value = v
        else:
            N.l(v, b.inputs[sock])


def scale_col(c, f):
    return tuple(min(1.0, v * f) for v in c[:3])


# ------------------------------------------------------------------ 재질
def stone_material(name, dark, light, soot_r, speck=0.5, lichen=0.35, moss=0.3, scale=1.0, scan=None, box=None):
    """화로 돌. scan: 스캔 바위의 이름(그 모델의 UV인 scan 층을 씀), box: (스캔 재질, 무늬 크기 m)을 상자 투영으로 입힘.
    그 위에 돌마다 다른 색조(tint 속성), 광물 알갱이, 가는 균열, 윗면 지의류, 바깥 밑동 이끼, 불 쪽 그을음.
    soot_r: 이 반지름 안쪽 면이 그을음으로 검어진다"""
    m, N, b, vec = new_mat(name)
    t0, t1, _ = attr(N, "tint")
    big = N.noise(2.4 * scale, 3, vec).outputs["Fac"]
    mid = N.noise(11.0 * scale, 6, vec, 0.62).outputs["Fac"]
    fine = N.noise(70.0 * scale, 5, vec, 0.7).outputs["Fac"]
    target = tuple(0.45 * a + 0.55 * c for a, c in zip(dark, light))
    normal, scan_h, scan_r = None, None, None

    if scan:
        uv = N.n("ShaderNodeUVMap")
        uv.uv_map = "scan"
        col = tint_scan(N, tex(N, load_scan(scan, "color"), uv.outputs["UV"]), scan_mean(scan), target, 1.15)
        nm = N.n("ShaderNodeNormalMap", Strength=1.2)
        nm.uv_map = "scan"
        N.l(tex(N, load_scan(scan, "normal"), uv.outputs["UV"]), nm.inputs["Color"])
        normal = nm.outputs["Normal"]
        scan_r = channels(N, tex(N, load_scan(scan, "rough"), uv.outputs["UV"]))[0]
    else:
        at = mapping(N, vec, (1.0 / box[1],) * 3)
        col = tint_scan(N, tex(N, load_scan(box[0], "color"), at, 0.25), scan_mean(box[0]), target, 1.7)
        scan_h = channels(N, tex(N, load_scan(box[0], "height"), at, 0.25))[0]
        scan_r = channels(N, tex(N, load_scan(box[0], "rough"), at, 0.25))[0]
    col = N.mix(1.0, col, N.ramp(t0, (0.58, 0.56, 0.55), (1.0, 0.96, 0.9)), "MULTIPLY")
    col = N.mix(N.maprange(t1, 0.55, 1.0, 0.0, 0.35), col, (0.115, 0.085, 0.06))
    col = N.mix(1.0, col, N.ramp(big, (0.78, 0.78, 0.78), (1.0, 1.0, 1.0), 0.3, 0.7), "MULTIPLY")
    col = N.mix(mul(N, N.maprange(fine, 0.62, 0.7, 0.0, 1.0), speck * 0.25), col, scale_col(light, 1.7))
    col = N.mix(mul(N, N.maprange(fine, 0.38, 0.3, 0.0, 1.0), speck * 0.3), col, scale_col(dark, 0.5))

    nz = normal_z(N)
    rr, pz = radial(N, vec)
    col = N.mix(mul(N, N.maprange(nz, 0.3, 0.95, 0.0, 1.0), 0.22), col, scale_col(light, 1.25))
    lich = mul(N, N.maprange(N.noise(7.5, 5, vec, 0.65).outputs["Fac"], 0.62, 0.7, 0.0, 1.0), N.maprange(nz, -0.2, 0.7, 0.1, 1.0))
    col = N.mix(mul(N, lich, lichen), col, (0.17, 0.185, 0.13))
    low = mul(N, N.maprange(pz, 0.0, 0.07, 1.0, 0.0), N.maprange(N.noise(9.0, 4, vec).outputs["Fac"], 0.35, 0.65, 0.3, 1.0))
    col = N.mix(mul(N, low, 0.6), col, (0.035, 0.03, 0.022))
    green = mul(N, N.maprange(pz, 0.0, 0.09, 1.0, 0.0), N.maprange(N.noise(15.0, 5, vec).outputs["Fac"], 0.55, 0.65, 0.0, 1.0))
    green = mul(N, green, N.maprange(rr, soot_r + 0.08, soot_r + 0.16, 0.0, 1.0))
    col = N.mix(mul(N, green, moss), col, (0.055, 0.085, 0.03))

    soot = mul(N, N.maprange(rr, soot_r + 0.13, soot_r - 0.01, 0.0, 1.0),
               N.maprange(N.noise(6.0, 4, vec, 0.6).outputs["Fac"], 0.25, 0.7, 0.45, 1.0))
    col = N.mix(mul(N, soot, 0.93), col, (0.011, 0.01, 0.009))
    col = ao_mul(N, col, 0.06, 0.3)

    rough = N.math("ADD", N.maprange(scan_r, 0.2, 1.0, 0.72, 0.95), mul(N, soot, 0.04))

    if scan:                                             #스캔 노멀 위에 잔 알갱이만
        finish(N, b, col, rough, fine, 0.25, 0.0015, normal=normal)
    else:
        finish(N, b, col, rough, N.math("ADD", scan_h, mul(N, fine, 0.06)), 1.0, 0.018)

    m.diffuse_color = (*light, 1)
    return m


def speckle(N, vec):
    """재에 섞인 숯 부스러기: 크기가 고르지 않은 점을 군데군데 모아서"""
    grains = N.maprange(N.noise(150.0, 3, vec, 0.6).outputs["Fac"], 0.66, 0.72, 0.0, 1.0)
    lumps = N.maprange(N.noise(55.0, 3, vec, 0.6).outputs["Fac"], 0.7, 0.74, 0.0, 1.0)
    patch = N.maprange(N.noise(7.0, 3, vec).outputs["Fac"], 0.4, 0.6, 0.15, 1.0)
    return mul(N, N.math("MAXIMUM", grains, lumps), patch)


SOOT = (0.022, 0.02, 0.019)                               #숯불 더미 가장자리와 화로 바닥이 만나는 곳의 숯가루색


def ash_material(name, radius, fire_scale, soil=True):
    """화로 바닥. 회색 재, 검은 숯 부스러기, 가장자리의 그을린 흙, 숯불 더미 둘레에 흩어진 숯가루(더미와 같은 색이라 경계가 묻힘)"""
    m, N, b, vec = new_mat(name)
    rr, _ = radial(N, vec)
    n1 = N.noise(13.0, 5, vec, 0.6).outputs["Fac"]
    n2 = N.noise(48.0, 5, vec, 0.7).outputs["Fac"]
    n3 = N.noise(4.0, 3, vec).outputs["Fac"]
    ash = N.ramp(n1, (0.07, 0.068, 0.066), (0.2, 0.195, 0.19), 0.3, 0.75)
    char = N.ramp(n2, (0.008, 0.008, 0.008), (0.03, 0.028, 0.026), 0.3, 0.7)
    col = N.mix(N.maprange(n3, 0.35, 0.65, 0.25, 0.9), char, ash)
    bits = speckle(N, vec)
    col = N.mix(mul(N, bits, 0.9), col, (0.01, 0.01, 0.01))
    meet = EMBER_MEET * fire_scale
    fade = N.math("ADD", rr, mul(N, N.math("SUBTRACT", N.noise(7.0, 4, vec, 0.6).outputs["Fac"], 0.5), 0.22))
    col = N.mix(N.maprange(fade, meet * 1.1, meet * 1.75, 0.92, 0.0), col, SOOT)

    if soil:
        edge = N.maprange(rr, radius * 0.55, radius * 0.95, 0.0, 1.0)
        col = N.mix(edge, col, N.ramp(n1, (0.02, 0.016, 0.012), (0.06, 0.048, 0.035), 0.3, 0.7))

    col = ao_mul(N, col, 0.05, 0.4)
    height = N.math("ADD", N.math("ADD", mul(N, n1, 0.5), mul(N, n2, 0.3)), mul(N, bits, 0.8))
    finish(N, b, col, 0.95, height, 0.7, 0.005)
    m.diffuse_color = (0.12, 0.12, 0.12, 1)
    return m


def steel_material(name):
    """열에 그을리고 녹슨 강판"""
    m, N, b, vec = new_mat(name)
    n1 = N.noise(9.0, 5, vec, 0.65).outputs["Fac"]
    n2 = N.noise(60.0, 4, vec, 0.7).outputs["Fac"]
    rust = N.maprange(n1, 0.38, 0.62, 0.0, 1.0)
    col = N.ramp(n2, (0.022, 0.02, 0.019), (0.05, 0.046, 0.043), 0.3, 0.7)
    col = N.mix(mul(N, rust, 0.85), col, N.ramp(n2, (0.05, 0.022, 0.012), (0.14, 0.062, 0.028), 0.3, 0.7))
    col = ao_mul(N, col, 0.04, 0.45)
    height = N.math("ADD", mul(N, n2, 0.4), mul(N, rust, 0.3))
    finish(N, b, col, N.maprange(rust, 0.0, 1.0, 0.5, 0.88), height, 0.4, 0.002, metal=N.maprange(rust, 0.0, 1.0, 0.9, 0.15))
    m.diffuse_color = (0.06, 0.045, 0.04, 1)
    return m


#수종별 값. bark: (스캔, 무늬 크기 m, 목표색, 대비, 노멀 세기), thick: 껍질 두께 m, inner: 쪼갠 면에 드러난 속껍질 색
#wood: (스캔, 결 방향 m, 결 가로 m, 목표색, 대비), heart: 심재 색, end: (스캔, 심 위치 x·y, 반지름 → 그림 비율, 목표색)
SPECIES = {
    "Pine": dict(bark=("pine_bark", 0.3, (0.12, 0.074, 0.05), 1.08, 1.5), thick=0.0055, inner=(0.12, 0.055, 0.028),
                 wood=("Wood061", 0.36, 0.2, (0.42, 0.29, 0.15), 1.9), heart=(0.3, 0.155, 0.07),
                 end=("TreeEnd004", 0.49, 0.56, 0.37, (0.36, 0.25, 0.13)), lent=False),
    "Birch": dict(bark=("Bark010", 0.3, (0.36, 0.34, 0.3), 1.1, 1.1), thick=0.0028, inner=(0.2, 0.115, 0.055),
                  wood=("Wood061", 0.4, 0.17, (0.45, 0.355, 0.23), 1.5), heart=(0.36, 0.25, 0.145),
                  end=("TreeEnd001", 0.46, 0.48, 0.42, (0.4, 0.31, 0.2)), lent=True),
    "Oak": dict(bark=("bark_willow_02", 0.24, (0.105, 0.09, 0.074), 1.3, 1.7), thick=0.0075, inner=(0.085, 0.045, 0.026),
                wood=("Wood059", 0.32, 0.2, (0.29, 0.195, 0.11), 1.8), heart=(0.165, 0.09, 0.045),
                end=("TreeEnd002", 0.4, 0.5, 0.34, (0.24, 0.165, 0.09)), lent=False),
}


def wood_material(name, sp):
    """쪼갠 장작. cap 속성: G 절단면, B 쪼갠 면 (나머지는 껍질). pith 속성: 심 기준 단면 위치 (나이테·방사 균열의 중심).
    scan 속성: R 결 방향 거리, G 둘레 방향 거리, B 껍질까지 남은 거리 (모두 m)"""
    m, N, b, vec = new_mat(name)
    _, endf, splitf = attr(N, "cap")
    py, pz, _ = attr(N, "pith")
    u, v, to_bark = attr(N, "scan")
    qy = mul(N, N.math("SUBTRACT", py, 0.5), 2.5)
    qz = mul(N, N.math("SUBTRACT", pz, 0.5), 2.5)
    dist = N.math("SQRT", N.math("ADD", mul(N, qy, qy), mul(N, qz, qz)), 0.0)
    big = N.noise(3.0, 3, vec).outputs["Fac"]
    wob = N.noise(8.0, 3, vec).outputs["Fac"]

    def along(a, c):
        return (a, c, c)

    #껍질: 그림의 세로가 줄기 방향
    asset, size, target, contrast, power = sp["bark"]
    at = combine(N, mul(N, v, -1.0 / size), mul(N, u, 1.0 / size))
    raw = tex(N, load_scan(asset, "color"), at)
    bx, by = slopes(N, tex(N, load_scan(asset, "normal"), at), power)
    bark_t = (by, mul(N, bx, -1.0))
    bark_h = N.noise(150.0, 4, mapping(N, vec, along(0.35, 1.0)), 0.7).outputs["Fac"]

    if sp["lent"]:
        #자작: 스캔은 매끈한 껍질의 요철과 벗겨진 자국만 쓰고 색은 흰 껍질로. 줄기를 가로지르는 피목과 검은 흉터
        g = N.n("ShaderNodeRGBToBW")
        N.l(raw, g.inputs["Color"])
        bark = N.ramp(g.outputs["Val"], scale_col(target, 0.62), scale_col(target, 1.25), 0.16, 0.5)
        dash, pick = voronoi_cell(N, combine(N, mul(N, u, 150.0), mul(N, v, 34.0)))
        lent = mul(N, N.maprange(dash, 0.2, 0.32, 1.0, 0.0), N.maprange(pick, 0.4, 0.5, 0.0, 1.0))
        scar = N.maprange(N.noise(1.0, 4, mapping(N, vec, (26.0, 9.0, 9.0)), 0.65).outputs["Fac"], 0.68, 0.73, 0.0, 1.0)
        peel = N.maprange(N.noise(1.0, 3, mapping(N, vec, (34.0, 7.0, 7.0)), 0.6).outputs["Fac"], 0.62, 0.66, 0.0, 0.7)
        bark = N.mix(peel, bark, (0.24, 0.15, 0.085))
        bark = N.mix(mul(N, lent, 0.85), bark, (0.04, 0.033, 0.028))
        bark = N.mix(scar, bark, (0.022, 0.019, 0.017))
        bark_h = N.math("ADD", mul(N, bark_h, 0.15), N.math("SUBTRACT", mul(N, lent, 0.3), N.math("ADD", mul(N, scar, 0.5), mul(N, peel, 0.45))))
    else:
        bark = tint_scan(N, raw, scan_mean(asset), target, contrast)
        cavity = channels(N, tex(N, load_scan(asset, "ao"), at))[0]
        bark = N.mix(1.0, bark, N.maprange(cavity, 0.35, 1.0, 0.25, 1.0), "MULTIPLY")
        bark_h = N.math("ADD", mul(N, bark_h, 0.15), mul(N, channels(N, tex(N, load_scan(asset, "height"), at))[0], 0.6))

    bark = N.mix(1.0, bark, N.ramp(big, (0.7, 0.7, 0.7), (1.0, 1.0, 1.0), 0.3, 0.7), "MULTIPLY")

    #쪼갠 면: 그림의 가로가 결 방향. 스캔의 잔 결 위에 결을 따라 찢긴 단차와 가시, 나이테 띠, 심재, 껍질 단면
    asset, su, sv, target, contrast = sp["wood"]
    flow = N.math("ADD", v, mul(N, N.noise(1.0, 2, mapping(N, vec, along(7.0, 12.0))).outputs["Fac"], 0.012))   #결이 곧지 않고 완만히 흐름
    at = combine(N, mul(N, u, 1.0 / su), mul(N, flow, 1.0 / sv))
    wood = tint_scan(N, tex(N, load_scan(asset, "color"), at), scan_mean(asset), target, contrast)
    wx, wy = slopes(N, tex(N, load_scan(asset, "normal"), at), 1.5)
    grain = combine(N, mul(N, u, 1.0), flow)

    def stretched(a, c, detail=3, rough=0.6):
        return N.noise(1.0, detail, mapping(N, grain, (a, c, 1.0)), rough).outputs["Fac"]

    band = stretched(1.5, 190.0, 2)
    wood = N.mix(N.maprange(band, 0.48, 0.66, 0.0, 0.5), wood, scale_col(sp["heart"], 0.9))
    fibre = stretched(16.0, 1100.0, 4, 0.65)
    wood = N.mix(1.0, wood, N.ramp(fibre, (0.72, 0.69, 0.66), (1.0, 1.0, 1.0), 0.32, 0.62), "MULTIPLY")
    tear = stretched(9.0, 130.0, 3, 0.5)
    #단차가 더 가파르면 한두 픽셀짜리 검은 점으로 보임
    ledge = N.math("ADD", mul(N, N.maprange(tear, 0.41, 0.5, 0.0, 1.0), 0.5), mul(N, N.maprange(tear, 0.53, 0.615, 0.0, 1.0), 0.5))
    rift = N.maprange(N.math("ABSOLUTE", N.math("SUBTRACT", stretched(4.0, 75.0, 2), 0.5), 0.0), 0.0, 0.012, 1.0, 0.0)
    rift = mul(N, rift, N.maprange(N.noise(9.0, 2, vec).outputs["Fac"], 0.52, 0.6, 0.0, 1.0))
    wood = N.mix(mul(N, N.maprange(to_bark, 0.02, 0.055, 0.0, 0.55), N.maprange(wob, 0.3, 0.6, 0.5, 1.0)), wood, sp["heart"])
    wood = N.mix(mul(N, rift, 0.85), wood, scale_col(sp["heart"], 0.18))
    wood = N.mix(1.0, wood, N.ramp(big, (0.74, 0.72, 0.7), (1.0, 1.0, 1.0), 0.32, 0.66), "MULTIPLY")
    rind = N.math("ADD", to_bark, mul(N, N.math("SUBTRACT", N.noise(60.0, 3, vec).outputs["Fac"], 0.5), 0.004))
    rind = N.maprange(rind, sp["thick"] * 0.85, sp["thick"], 1.0, 0.0)
    wood = N.mix(rind, wood, N.ramp(fibre, scale_col(sp["inner"], 0.5), scale_col(sp["inner"], 1.3), 0.3, 0.7))
    wood_h = N.math("ADD", mul(N, ledge, 0.45), mul(N, fibre, 0.22))
    wood_h = N.math("SUBTRACT", wood_h, N.math("ADD", mul(N, rift, 0.8), mul(N, rind, 0.25)))

    #절단면: 스캔의 톱 자국·나이테 위에 심재와 껍질 띠, 마르면서 심에서 바깥으로 벌어진 방사 균열
    asset, cx, cy, ratio, target = sp["end"]
    at = combine(N, N.math("ADD", mul(N, qy, ratio), cx), N.math("ADD", mul(N, qz, ratio), cy))
    cut = tint_scan(N, tex(N, load_scan(asset, "color"), at), scan_mean(asset), target, 1.6)
    ex, ey = slopes(N, tex(N, load_scan(asset, "normal"), at), 1.2)
    ring = N.math("SINE", N.math("ADD", mul(N, dist, 80.0), mul(N, wob, 7.0)), 0.0)
    ring = N.maprange(ring, 0.0, 1.0, 0.0, 1.0)
    cut = N.mix(mul(N, ring, 0.3), cut, scale_col(sp["heart"], 0.8))
    cut = N.mix(N.maprange(dist, 0.15, 0.6, 0.55, 0.0), cut, sp["heart"])
    edge = N.math("ADD", dist, mul(N, N.math("SUBTRACT", N.noise(45.0, 3, vec).outputs["Fac"], 0.5), 0.05))
    rim = N.maprange(edge, 0.985 - sp["thick"] / 0.06, 1.0 - sp["thick"] / 0.06, 0.0, 1.0)
    cut = N.mix(rim, cut, N.ramp(N.noise(170.0, 3, vec).outputs["Fac"], scale_col(sp["inner"], 0.35), sp["inner"], 0.35, 0.65))
    polar = N.n("ShaderNodeCombineXYZ")
    N.l(mul(N, N.math("ARCTAN2", qz, qy), 7.0), polar.inputs["X"])
    N.l(mul(N, dist, 1.5), polar.inputs["Y"])
    N.l(mul(N, v, 9.0), polar.inputs["Z"])                                       #조각마다 다른 무늬
    line = N.math("ABSOLUTE", N.math("SUBTRACT", N.noise(1.0, 2, polar.outputs["Vector"]).outputs["Fac"], 0.5), 0.0)
    check = mul(N, N.maprange(line, 0.0, 0.022, 1.0, 0.0), N.maprange(dist, 0.1, 0.85, 1.0, 0.0))
    check = mul(N, check, N.maprange(N.noise(6.0, 2, vec).outputs["Fac"], 0.4, 0.55, 0.0, 1.0))
    cut = N.mix(mul(N, check, 0.9), cut, scale_col(sp["heart"], 0.12))
    cut = N.mix(1.0, cut, N.ramp(big, (0.8, 0.78, 0.76), (1.0, 1.0, 1.0), 0.32, 0.66), "MULTIPLY")
    end_h = N.math("SUBTRACT", mul(N, ring, 0.06), N.math("ADD", mul(N, check, 0.9), mul(N, rim, 0.12)))

    col = N.mix(endf, N.mix(splitf, bark, wood), cut)
    col = ao_mul(N, col, 0.03, 0.45)
    side_t = (mix1(N, splitf, bark_t[0], wx), mix1(N, splitf, bark_t[1], wy))
    height = N.mix(endf, N.mix(splitf, bark_h, wood_h), end_h)
    rough = N.math("SUBTRACT", 0.92, mul(N, N.math("MAXIMUM", endf, splitf), N.maprange(fibre, 0.3, 0.7, 0.14, 0.24)))
    finish(N, b, col, rough, height, 1.0, 0.0026, normal=log_normal(N, endf, side_t, (ex, ey)))
    m.diffuse_color = (*sp["bark"][2], 1)
    return m


def char_sample(N, key):
    """숯 무늬의 옆면(scan 속성)과 절단면(pith 속성) 표본"""
    side, end = char_images()
    u, v, _ = attr(N, "scan")
    py, pz, _ = attr(N, "pith")
    cc = campfire_char
    a = tex(N, side[key], combine(N, mul(N, u, 1.0 / cc.SIZE_U / CHAR_SCALE), mul(N, v, 1.0 / cc.SIZE_V / CHAR_SCALE)))
    f = 2.5 / (2.0 * cc.EXTENT)
    c = tex(N, end[key], combine(N, N.math("ADD", mul(N, N.math("SUBTRACT", py, 0.5), f), 0.5),
                                 N.math("ADD", mul(N, N.math("SUBTRACT", pz, 0.5), f), 0.5)))
    return a, c


def char_material(name):
    """다 탄 장작(숯). 장작과 같은 UV에 굽는다. 결 방향으로 정렬된 조각, 절단면은 방사 틈 (campfire_char.py)"""
    m, N, b, vec = new_mat(name)
    _, endf, _ = attr(N, "cap")
    col = N.mix(endf, *char_sample(N, "color"))
    a, c = char_sample(N, "detail")
    ax, ay, ar = channels(N, a)
    cx, cy, cr = channels(N, c)
    big = N.noise(7.0, 3, vec).outputs["Fac"]
    col = N.mix(1.0, col, N.ramp(big, (0.6, 0.6, 0.62), (1.1, 1.08, 1.05), 0.35, 0.65), "MULTIPLY")
    fine = N.noise(260.0, 3, vec, 0.6).outputs["Fac"]
    finish(N, b, col, mix1(N, endf, ar, cr), fine, 0.3, 0.0006, normal=log_normal(N, endf, (mul(N, ax, 1.8), mul(N, ay, 1.8)), (mul(N, cx, 1.8), mul(N, cy, 1.8))))
    m.diffuse_color = (0.02, 0.02, 0.02, 1)
    return m


def char_mask_material(name):
    """R 타는 순서의 얼룩(작을수록 먼저 탐), G 균열 불빛, B 재가 앉는 정도(조각의 면에 많이, 틈에는 적게)"""
    m, N, b, vec = new_mat(name)
    _, endf, _ = attr(N, "cap")
    crack, ash, _ = channels(N, N.mix(endf, *char_sample(N, "mask")))
    order = N.maprange(N.noise(4.5, 3, vec, 0.5).outputs["Fac"], 0.28, 0.72, 0.0, 1.0)
    order = N.math("ADD", mul(N, order, 0.8), mul(N, N.noise(40.0, 3, vec).outputs["Fac"], 0.2))
    glow = mul(N, crack, N.maprange(N.noise(7.0, 3, vec).outputs["Fac"], 0.3, 0.6, 0.45, 1.0))
    cmb = N.n("ShaderNodeCombineColor")

    for i, v in enumerate((order, glow, ash)):
        N.l(v, cmb.inputs[i])

    N.l(cmb.outputs["Color"], b.inputs["Base Color"])
    return m


def coal_sample(N, key):
    """숯불 더미의 숯 조각: 조각마다 다른 자리의 숯 무늬를 촘촘하게"""
    u, v, _ = attr(N, "scan")
    cc = campfire_char
    return channels(N, tex(N, char_images()[0][key], combine(N, mul(N, u, 1.0 / cc.SIZE_U), mul(N, v, 1.0 / cc.SIZE_V))))


def ember_material(name):
    """숯불 더미. tint 속성 B가 1이면 숯 조각, 0이면 재 둔덕"""
    m, N, b, vec = new_mat(name)
    _, _, chunk = attr(N, "tint")
    n1 = N.noise(16.0, 5, vec, 0.6).outputs["Fac"]
    n2 = N.noise(60.0, 5, vec, 0.7).outputs["Fac"]
    ash = N.ramp(n1, (0.06, 0.058, 0.056), (0.19, 0.185, 0.18), 0.3, 0.75)
    bits = speckle(N, vec)
    ash = N.mix(mul(N, bits, 0.9), ash, (0.01, 0.01, 0.01))
    crack, settle, high = coal_sample(N, "mask")
    coal = N.ramp(high, (0.008, 0.0075, 0.007), (0.035, 0.03, 0.027), 0.1, 0.9)
    coal = N.mix(mul(N, N.maprange(n1, 0.42, 0.66, 0.0, 0.85), N.maprange(settle, 0.3, 0.8, 0.0, 1.0)), coal, (0.15, 0.138, 0.128))    #숯 위에 앉은 흰 재
    coal = N.mix(crack, coal, (0.003, 0.003, 0.003))
    #둔덕 가장자리는 반듯한 원판으로 보이지 않게 얼룩진 검은 숯가루로 풀어 줌
    rr, _ = radial(N, vec)
    rim = N.maprange(N.math("ADD", rr, mul(N, N.noise(7.0, 4, vec, 0.6).outputs["Fac"], 0.1)), EMBER_MEET * 0.45 + 0.05, EMBER_MEET * 0.88 + 0.05, 0.0, 0.92)
    ash = N.mix(rim, ash, SOOT)
    col = ao_mul(N, N.mix(chunk, ash, coal), 0.03, 0.4)
    h_ash = N.math("ADD", mul(N, n1, 0.5), N.math("ADD", mul(N, n2, 0.3), mul(N, bits, 0.8)))
    rough = N.math("SUBTRACT", 0.95, mul(N, chunk, N.maprange(settle, 0.0, 1.0, 0.3, 0.05)))
    finish(N, b, col, rough, N.mix(chunk, h_ash, mul(N, high, 0.7)), 0.9, 0.004)
    m.diffuse_color = (0.1, 0.1, 0.1, 1)
    return m


def ember_mask_material(name, radius):
    """R 열기 깊이(클수록 불이 약해도 끝까지 빛남), G 깜박임 위상, B 재 껍질"""
    m, N, b, vec = new_mat(name)
    _, _, chunk = attr(N, "tint")
    rr, _ = radial(N, vec)
    crack, _, _ = coal_sample(N, "mask")
    fall = N.maprange(rr, radius * 0.95, radius * 0.15, 0.0, 1.0)
    #재 밑의 속불은 그물 선이 아니라 얼룩으로 비침 (선으로 그리면 용암 균열처럼 보임)
    blot = N.maprange(N.noise(9.0, 4, vec, 0.6).outputs["Fac"], 0.5, 0.68, 0.0, 1.0)
    grain = N.maprange(N.noise(45.0, 3, vec, 0.6).outputs["Fac"], 0.35, 0.65, 0.45, 1.0)
    hot_ash = mul(N, mul(N, blot, grain), 0.75)
    #숯 조각은 면마다 얼룩지게 달아오르고 갈라진 틈이 조금 더 밝음
    patch = N.maprange(N.noise(13.0, 4, vec, 0.6).outputs["Fac"], 0.38, 0.66, 0.0, 1.0)
    hot_coal = N.math("ADD", 0.3, N.math("ADD", mul(N, patch, 0.5), mul(N, crack, 0.2)))
    heat = mul(N, fall, N.mix(chunk, hot_ash, hot_coal))
    phase = N.noise(10.0, 3, vec).outputs["Fac"]
    crust = N.maprange(N.noise(22.0, 5, vec, 0.65).outputs["Fac"], 0.3, 0.7, 0.0, 1.0)
    cmb = N.n("ShaderNodeCombineColor")

    for i, v in enumerate((heat, phase, crust)):
        N.l(v, cmb.inputs[i])

    N.l(cmb.outputs["Color"], b.inputs["Base Color"])
    return m


# ------------------------------------------------------------------ 형태
def rock(name, size, seed, mat, sub=4, cuts=7, blocky=0.0, rough=0.16, top=None, bottom=0.72, chunk=0.0):
    """size (x, y, z) 크기의 돌. 밑면 z=0, xy 중앙이 원점. 구를 눌러 무작위 평면으로 깎는다.
    blocky: 0 둥근 돌 → 1 상자에 가까운 돌, top/bottom: 위·아래를 평평하게 깎는 위치(작을수록 많이 깎임)"""
    rng = random.Random(seed)
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=sub, radius=1.0)
    off = Vector((rng.uniform(0.0, 60.0), rng.uniform(0.0, 60.0), rng.uniform(0.0, 60.0)))
    p = 1.0 - 0.62 * blocky

    for v in bm.verts:
        d = v.co.normalized()
        d = Vector([math.copysign(abs(c) ** p, c) for c in d])
        v.co = d * (1.0 + rough * mnoise.noise(d * 1.5 + off) + rough * 0.45 * mnoise.noise(d * 4.0 + off)
                    + rough * 0.12 * mnoise.noise(d * 11.0 + off))

    planes = [(Vector((rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1))).normalized(), rng.uniform(0.66, 0.93))
              for _ in range(cuts)]
    planes.append((Vector((0.0, 0.0, -1.0)), bottom))

    if top is not None:
        planes.append((Vector((0.0, 0.0, 1.0)), top))

    for n, c in planes:
        for v in bm.verts:
            s = v.co.dot(n) - c

            if s > 0.0:
                v.co -= n * s

    lo = Vector([min(v.co[a] for v in bm.verts) for a in range(3)])
    hi = Vector([max(v.co[a] for v in bm.verts) for a in range(3)])

    for v in bm.verts:
        v.co = Vector((((v.co.x - lo.x) / (hi.x - lo.x) - 0.5) * size[0], ((v.co.y - lo.y) / (hi.y - lo.y) - 0.5) * size[1],
                       (v.co.z - lo.z) / (hi.z - lo.z) * size[2]))

    tint_all(bm, (rng.random(), rng.random(), chunk, 1.0))

    if chunk:                                            #숯 무늬 좌표: 긴 축(X)이 결 방향, 둘레를 한 바퀴 펼침
        scan = bm.loops.layers.float_color.new("scan")
        u0, v0, girth = rng.uniform(0.0, 0.3), rng.uniform(0.0, 0.9), (size[1] + size[2]) / 4.0

        for f in bm.faces:
            angles = [math.atan2(lp.vert.co.z - size[2] / 2.0, lp.vert.co.y) for lp in f.loops]

            for lp, a in zip(f.loops, angles):
                a += TAU if angles[0] - a > math.pi else (-TAU if a - angles[0] > math.pi else 0.0)
                lp[scan] = (u0 + lp.vert.co.x * 1.3, v0 + a * girth * 1.3, 0.0, 1.0)

    o = fl.new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 42)
    return o


def mound_z(r, radius, height, plateau=0.0, rim_z=-0.02, power=0.8):
    t = min(1.0, r / radius)
    s = 0.0 if t <= plateau else (t - plateau) / (1.0 - plateau)
    return rim_z + (height - rim_z) * (1.0 - s * s) ** power


def mound(name, radius, height, mat, seed, segs=44, rings=9, plateau=0.0, lump=0.01, rim_z=-0.02, power=0.8):
    """가운데가 솟은 둥근 둔덕. 가장자리 높이 rim_z"""
    rng = random.Random(seed)
    off = rng.uniform(0.0, 40.0)
    bm = bmesh.new()

    def vert(x, y, t):
        z = mound_z(math.hypot(x, y), radius, height, plateau, rim_z, power)
        return bm.verts.new((x, y, z + lump * mnoise.noise(Vector((x * 11.0, y * 11.0, off))) * (1.0 - t ** 3)))

    centre = vert(0.0, 0.0, 0.0)
    loops = []

    for i in range(1, rings + 1):
        t = i / rings
        ring = []

        for j in range(segs):
            a = TAU * j / segs
            r = radius * t * (1.0 + 0.05 * t * mnoise.noise(Vector((math.cos(a) * 1.7, math.sin(a) * 1.7, off + 3.0))))
            ring.append(vert(r * math.cos(a), r * math.sin(a), t))

        loops.append(ring)

    for j in range(segs):
        bm.faces.new((centre, loops[0][j], loops[0][(j + 1) % segs]))

    for a, c in zip(loops, loops[1:]):
        for j in range(segs):
            j2 = (j + 1) % segs
            bm.faces.new((a[j], c[j], c[j2], a[j2]))

    tint_all(bm, (rng.random(), rng.random(), 0.0, 1.0))
    o = fl.new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 60)
    return o


def wedge_block(name, r0, r1, a0, a1, z0, z1, mat, seed, cuts=4, bev=0.006, rough=0.0025):
    """고리의 한 토막인 가공석. 반지름 r0–r1, 각 a0–a1(rad), 높이 z0–z1"""
    rng = random.Random(seed)
    off = Vector((rng.uniform(0.0, 50.0), rng.uniform(0.0, 50.0), 0.0))
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=cuts, use_grid_fill=True)

    for v in bm.verts:
        r = r0 + (r1 - r0) * (v.co.x + 0.5)
        a = a0 + (a1 - a0) * (v.co.y + 0.5)
        p = Vector((r * math.cos(a), r * math.sin(a), z0 + (z1 - z0) * (v.co.z + 0.5)))
        n = mnoise.noise(p * 14.0 + off)
        out = max(0.0, v.co.x * 2.0) ** 3                 #바깥 면만 정으로 쪼갠 듯 우툴두툴하게
        n = n * (1.0 + 2.5 * out) + 1.2 * out * mnoise.noise(p * 32.0 - off)
        v.co = p + Vector((math.cos(a), math.sin(a), 0.0)) * rough * n + Vector((0.0, 0.0, rough * mnoise.noise(p * 11.0 - off)))

    tint_all(bm, (rng.random(), rng.random(), 0.0, 1.0))
    o = fl.new_obj(name, bm)
    k.assign(o, mat)
    k.bevel(o, bev, 2)
    return o


def lathe(name, profile, mat, segs=48):
    """닫힌 단면 (r, z) 목록을 Z축으로 돌린 회전체"""
    bm = bmesh.new()
    rings = [[bm.verts.new((r * math.cos(TAU * i / segs), r * math.sin(TAU * i / segs), z)) for r, z in profile]
             for i in range(segs)]
    n = len(profile)

    for i in range(segs):
        a, c = rings[i], rings[(i + 1) % segs]

        for j in range(n):
            j2 = (j + 1) % n
            bm.faces.new((a[j], c[j], c[j2], a[j2]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = fl.new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 40)
    return o


def split_log(name, length, radius, sweep, seed, mat, v0, arc=20, rings=40, flat=7):
    """X 방향 쪼갠 장작. 단면은 중심각 sweep(도)의 부채꼴: 호가 껍질, 두 평면이 쪼갠 면. 피벗은 무게중심 축의 길이 중앙.
    굵기 변화·휨·비틀림·옹이·껍질 골·결을 따라 뜯긴 단차를 형태에 넣어 윤곽이 반듯하지 않게 한다 (잔 요철은 노멀 맵).
    속성 cap: R 심에서 거리, G 절단면, B 쪼갠 면 / pith: R·G 심 기준 단면 위치 (0.5 + 0.4 × 반지름 대비)
    scan: 스캔·숯 무늬를 입히는 펼친 좌표(m). R 결 방향, G 심에서 시작해 면–껍질–면으로 한 바퀴 도는 거리(v0부터), B 껍질까지 남은 거리"""
    rng = random.Random(seed)
    ph = [rng.uniform(0.0, TAU) for _ in range(6)]
    off = Vector((rng.uniform(0.0, 50.0), rng.uniform(0.0, 50.0), rng.uniform(0.0, 50.0)))
    half0 = math.radians(sweep) / 2.0
    cz = 2.0 * radius * math.sin(half0) / (3.0 * half0)      #부채꼴 꼭지에서 무게중심까지
    twist = math.radians(rng.uniform(8.0, 15.0) * rng.choice((-1.0, 1.0)))
    bend = rng.uniform(0.007, 0.012)
    taper = rng.uniform(-0.1, 0.1)
    slant = [(rng.uniform(-0.18, 0.18), rng.uniform(-0.18, 0.18)) for _ in range(2)]
    #옹이: (길이 위치 0–1, 호 위의 위치 -1–1, 높이, 반경)
    knots = [(rng.uniform(0.2, 0.8), rng.uniform(-0.6, 0.6), rng.uniform(0.008, 0.013), rng.uniform(0.02, 0.032))
             for _ in range(rng.randint(1, 2))]
    bm = bmesh.new()
    layer = bm.loops.layers.float_color.new("cap")
    pith = bm.loops.layers.float_color.new("pith")
    scan = bm.loops.layers.float_color.new("scan")
    count = arc + 2 * flat
    arc_len = 2.0 * half0 * radius

    def around(j):
        """단면의 j번째 점(0과 count가 심)까지 한 바퀴 도는 거리와 껍질까지 남은 거리"""
        if j <= flat:
            return radius * j / flat, radius * (1.0 - j / flat)

        if j <= flat + arc:
            return radius + arc_len * (j - flat) / arc, 0.0

        f = (j - flat - arc) / flat
        return radius + arc_len + radius * f, radius * f

    apex_of, pith_of = {}, {}

    def n3(a, b, c):
        return mnoise.noise(Vector((a, b, c)) + off)

    def bow(t):
        return Vector((0.0, bend * (math.sin(math.pi * t + ph[1]) + 0.35 * math.sin(TAU * t + ph[3])),
                       0.7 * bend * (math.sin(math.pi * t + ph[2]) + 0.35 * math.sin(TAU * t + ph[4]))))

    mean = sum((bow(i / rings) for i in range(rings + 1)), Vector()) / (rings + 1)

    def section(t):
        x = t * length
        tw = twist * (t - 0.5)
        half = half0 * (1.0 + 0.08 * n3(x * 4.0, 3.1, 0.0))
        lean = 0.1 * n3(x * 3.0, 9.4, 0.0)                   #부채꼴이 한쪽으로 기움
        rt = radius * (1.0 + taper * (t - 0.5)) * (1.0 + 0.06 * n3(x * 5.0, 5.5, 0.0))
        apex = Vector((0.0, 0.006 * n3(x * 7.0, 1.3, 0.0), -cz + 0.006 * n3(x * 7.0, 7.7, 0.0)))

        def arc_pt(j):
            u = 2.0 * j / arc - 1.0
            th = math.pi / 2.0 + lean + half * u + tw
            c, s = math.cos(th), math.sin(th)
            lump = 1.0 + 0.06 * n3(x * 6.0, c * 2.2, s * 2.2) + 0.03 * n3(x * 16.0, c * 5.0, s * 5.0)
            lump -= 0.035 * abs(n3(x * 4.0, c * 13.0, s * 13.0))             #껍질의 골: 길이 방향으로 긴 능선
            r = rt * lump

            for kt, ku, kh, kr in knots:
                r += kh * math.exp(-((x - kt * length) / kr) ** 2 - ((u - ku) * half0 * radius / kr) ** 2)

            return Vector((0.0, c * r, s * r - cz))

        def face_pts(end, side):
            d = end - apex
            nrm = Vector((0.0, -d.z, d.y)).normalized() * side
            out = []

            for i in range(1, flat):
                f = i / flat
                w = f * d.length
                h = (0.006 * n3(x * 3.5, side * 3.0, 2.0) * math.sin(math.pi * f)       #면 전체의 배부름
                     + 0.0022 * n3(x * 2.5, w * 45.0, side * 5.0)                       #결을 따라 선 섬유 능선
                     + 0.0035 * round(1.4 * n3(x * 1.3, w * 16.0, side * 9.0)))         #결을 따라 뜯겨 나간 단차
                out.append(apex.lerp(end, f) + nrm * h)

            return out

        pts = [apex] + face_pts(arc_pt(0), 1.0) + [arc_pt(j) for j in range(arc + 1)] + face_pts(arc_pt(arc), -1.0)[::-1]
        centre = bow(t) - mean
        #톱질한 양 끝은 비스듬함. 고리끼리 겹치지 않게 끝에서 길이의 35%에 걸쳐 풀어 줌
        e0 = (1.0 - min(t / 0.35, 1.0)) ** 2
        e1 = (1.0 - min((1.0 - t) / 0.35, 1.0)) ** 2
        vs = []

        for p in pts:
            q = p - apex
            sx = e0 * (slant[0][0] * q.y + slant[0][1] * q.z) + e1 * (slant[1][0] * q.y + slant[1][1] * q.z)
            v = bm.verts.new(Vector((x - length / 2.0 + sx, p.y, p.z)) + centre)
            apex_of[v] = min(1.0, q.length / radius)
            pith_of[v] = (0.5 + 0.4 * q.y / radius, 0.5 + 0.4 * q.z / radius)
            vs.append(v)

        return vs

    secs = [section(i / rings) for i in range(rings + 1)]

    def paint(f, cap, coords):
        for lp, (u, v, d) in zip(f.loops, coords):
            lp[layer] = cap(lp.vert)
            lp[pith] = (*pith_of[lp.vert], 0.0, 1.0)
            lp[scan] = (0.02 + u * length, v0 + v, d, 1.0)

    for i, (a, c) in enumerate(zip(secs, secs[1:])):
        for j in range(count):
            j2 = (j + 1) % count
            bark = flat <= j and j2 <= flat + arc and j2 != 0
            t0, t1, p, q = i / rings, (i + 1) / rings, around(j), around(j + 1)
            paint(bm.faces.new((a[j], a[j2], c[j2], c[j])), lambda v, b=bark: (0.0, 0.0, 0.0 if b else 1.0, 1.0),
                  ((t0, *p), (t0, *q), (t1, *q), (t1, *p)))

    for end, vs in enumerate((secs[0], secs[-1])):
        mid = bm.verts.new(sum((v.co for v in vs), Vector()) / count)
        apex_of[mid] = sum(apex_of[v] for v in vs) / count
        pith_of[mid] = (sum(pith_of[v][0] for v in vs) / count, sum(pith_of[v][1] for v in vs) / count)

        for j in range(count):
            paint(bm.faces.new((mid, vs[j], vs[(j + 1) % count])), lambda v: (apex_of[v], 1.0, 0.0, 1.0), ((end, 0.1 * end, 0.0),) * 3)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = fl.new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 50)
    return o


# ------------------------------------------------------------------ 화로
ROCKS = "rock_moss_set_02"


def load_rocks():
    """스캔 바위 원본 (숨겨 두고 scan_rock이 복제해 씀)"""
    before = set(bpy.data.objects)
    folder = f"{SCAN_DIR}/{ROCKS}"
    bpy.ops.import_scene.gltf(filepath=next(f"{folder}/{f}" for f in sorted(os.listdir(folder)) if f.endswith(".gltf")))
    out = []

    for o in sorted(set(bpy.data.objects) - before, key=lambda o: o.name):
        if o.type != "MESH":
            continue

        o.data.transform(o.matrix_world)
        o.matrix_world = Matrix()
        o.data.uv_layers[0].name = "scan"
        #glTF는 UV 이음매마다 정점이 갈라져 있음. 붙이지 않고 면을 줄이면 이음매가 벌어져 검은 실금이 보임
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
        bm.to_mesh(o.data)
        bm.free()
        out.append(o)

    return out


def scan_rock(name, size, seed, mat, sources, tris, stretch=1.3, top=None, avoid=None):
    """size (x, y, z)에 맞춘 스캔 바위. 밑면 z=0, xy 중앙이 원점. 비율이 비슷한 원본을 골라 옆이나 위로 돌려 쓰고
    축별 배율 차이는 stretch까지만 허용한다. top: 이 높이(비율) 위와 그만큼의 밑을 눌러 위아래로 쌓을 수 있게 함.
    반환: (오브젝트, 고른 원본 번호). avoid: 바로 옆 돌이 쓴 원본 번호"""
    rng = random.Random(seed)
    poses = [R("Z", 0.0), R("Z", 90.0), R("X", 90.0), R("Z", 90.0) @ R("X", 90.0)]
    found = []

    for i, src in enumerate(sources):
        for pose in poses:
            d = pose.to_3x3() @ Vector(src.dimensions)
            ratio = [t / abs(c) for t, c in zip(size, d)]
            found.append((max(ratio) / min(ratio) + (0.6 if i == avoid else 0.0) + rng.uniform(0.0, 0.45), i, pose))

    _, pick, pose = min(found, key=lambda f: f[0])
    o = sources[pick].copy()
    o.data = sources[pick].data.copy()
    o.name = o.data.name = name
    bpy.context.scene.collection.objects.link(o)
    o.hide_render = False
    o.hide_set(False)
    k._activate(o)
    dec = o.modifiers.new("dec", "DECIMATE")
    dec.ratio = min(1.0, tris / len(o.data.polygons))
    bpy.ops.object.modifier_apply(modifier=dec.name)
    o.data.transform(R("Z", rng.choice((0.0, 180.0))) @ R("X", rng.choice((0.0, 180.0))) @ pose)
    lo = Vector([min(v.co[a] for v in o.data.vertices) for a in range(3)])
    hi = Vector([max(v.co[a] for v in o.data.vertices) for a in range(3)])
    ratio = [size[a] / (hi[a] - lo[a]) for a in range(3)]
    mean = (ratio[0] * ratio[1] * ratio[2]) ** (1.0 / 3.0)
    ratio = [mean * min(max(c / mean, 1.0 / stretch), stretch) for c in ratio]

    if top is not None:
        ratio[2] = size[2] / (hi.z - lo.z) / (1.0 - 1.6 * (1.0 - top))    #쌓는 돌은 윗단이 뜨지 않게 높이를 그대로 맞춤

    height = ratio[2] * (hi.z - lo.z)

    for v in o.data.vertices:
        v.co = Vector(((v.co.x - (lo.x + hi.x) / 2.0) * ratio[0], (v.co.y - (lo.y + hi.y) / 2.0) * ratio[1], (v.co.z - lo.z) * ratio[2]))

        if top is not None:
            low = (1.0 - top) * height
            z = min(v.co.z, top * height) + 0.2 * max(0.0, v.co.z - top * height)
            v.co.z = max(z, low) - 0.2 * max(0.0, low - z) - 0.8 * low

    bm = bmesh.new()
    bm.from_mesh(o.data)
    tint_all(bm, (rng.random(), rng.random(), 0.0, 1.0))
    bm.to_mesh(o.data)
    bm.free()
    k.assign(o, mat)
    k.shade(o, 55)
    return o, pick


def ring_stones(tag, mat, rng, n, r_in, z, w_rng, h_rng, seed, sources, tris, phase=0.0, **kw):
    """안쪽 반지름 r_in에 맞춰 둥글게 놓은 돌 n개"""
    P, last = [], None

    for i in range(n):
        a = TAU * (i + phase) / n + rng.uniform(-0.05, 0.05)
        w, h = rng.uniform(*w_rng), rng.uniform(*h_rng)
        r = r_in + w / 2.0 + rng.uniform(0.0, 0.015)
        length = TAU * r / n * rng.uniform(1.0, 1.12)    #스캔 바위는 귀퉁이가 비어 조금 길게 맞물림
        o, last = scan_rock(f"{tag}{i}", (w, length, h), seed + i, mat, sources, tris, avoid=last, **kw)
        P.append(place(o, R("Z", math.degrees(a)) @ T((r, 0.0, z)) @ R("Z", rng.uniform(-12.0, 12.0))
                       @ R("X", rng.uniform(-4.0, 4.0)) @ R("Y", rng.uniform(-4.0, 4.0))))

    return P


def build_pit_t1(rocks):
    """1단계: 맨땅에 주운 돌멩이를 둘러 놓은 테두리. 바깥 지름 약 1.0 m"""
    stone = stone_material("P_T1_Stone", (0.04, 0.038, 0.035), (0.165, 0.155, 0.14), 0.34, scan=ROCKS)
    rng = random.Random(101)
    P = [mound("t1bed", 0.44, 0.03, ash_material("P_T1_Bed", 0.44, 1.0), 5, lump=0.006)]
    P += ring_stones("t1s", stone, rng, 13, 0.34, -0.042, (0.14, 0.19), (0.125, 0.175), 200, rocks, 1400)

    for i in range(7):                                   #틈에 낀 자갈
        a, s = rng.uniform(0.0, TAU), rng.uniform(0.05, 0.085)
        o, _ = scan_rock(f"t1p{i}", (s, s * rng.uniform(1.0, 1.4), s * 0.7), 260 + i, stone, rocks, 220)
        P.append(place(o, R("Z", math.degrees(a)) @ T((rng.uniform(0.5, 0.56), 0.0, -0.024)) @ R("Z", rng.uniform(0.0, 180.0))))

    return P, dict(rim_r=0.54, rim_h=0.13, fire_z=0.03, fire_scale=1.0, cam_dz=0.0)


def build_pit_t2(rocks):
    """2단계: 납작한 돌을 두 단으로 쌓은 화로. 바깥 지름 약 1.25 m, 높이 0.2 m, 바닥을 0.13 m 돋움"""
    stone = stone_material("P_T2_Stone", (0.045, 0.04, 0.035), (0.18, 0.165, 0.145), 0.42, lichen=0.25, scan=ROCKS)
    rng = random.Random(202)
    P = [mound("t2bed", 0.46, 0.13, ash_material("P_T2_Bed", 0.46, 1.2), 7, plateau=0.55, lump=0.008)]
    P += ring_stones("t2a", stone, rng, 13, 0.42, -0.02, (0.18, 0.215), (0.13, 0.15), 300, rocks, 1200, stretch=1.5, top=0.85)
    P += ring_stones("t2b", stone, rng, 12, 0.425, 0.088, (0.17, 0.2), (0.12, 0.14), 340, rocks, 1200, phase=0.5, stretch=1.5, top=0.85)

    for i in range(26):                                  #돌 사이 빈틈을 메운 작은 돌 (아랫단 이음매 안팎)
        a = TAU * (i // 2 + 0.5) / 13 + rng.uniform(-0.04, 0.04)
        s = rng.uniform(0.075, 0.105)
        o, _ = scan_rock(f"t2p{i}", (s, s * rng.uniform(1.1, 1.5), s * 0.95), 380 + i, stone, rocks, 150)
        P.append(place(o, R("Z", math.degrees(a)) @ T((0.47 if i % 2 else 0.555, 0.0, rng.uniform(-0.01, 0.03))) @ R("Z", rng.uniform(-40.0, 40.0))))

    return P, dict(rim_r=0.64, rim_h=0.21, fire_z=0.13, fire_scale=1.2, cam_dz=0.0)


def build_pit_t3(rocks):
    """3단계: 가공석 2단 조적 + 갓돌, 강철 라이너, 둘레 판석. 화로 바깥 지름 약 1.57 m, 높이 0.3 m, 바닥을 0.22 m 돋움"""
    stone = stone_material("P_T3_Stone", (0.05, 0.048, 0.045), (0.19, 0.18, 0.165), 0.5, speck=0.7, lichen=0.15, moss=0.15,
                           scale=1.3, box=("rock_boulder_dry", 0.36))
    paver = stone_material("P_T3_Paver", (0.04, 0.037, 0.033), (0.15, 0.14, 0.125), 0.5, lichen=0.3, moss=0.45, scan=ROCKS)
    steel = steel_material("P_T3_Steel")
    rng = random.Random(303)
    P = [mound("t3bed", 0.505, 0.22, ash_material("P_T3_Bed", 0.5, 1.45, soil=False), 9, plateau=0.6, lump=0.008, rim_z=0.15)]
    gap = 0.0095                                         #줄눈 반 폭 (rad)

    for ci, (z0, z1, phase) in enumerate(((-0.02, 0.125, 0.0), (0.129, 0.25, 0.5))):
        for i in range(12):
            a0, a1 = TAU * (i + phase) / 12 + gap, TAU * (i + 1 + phase) / 12 - gap
            P.append(wedge_block(f"t3c{ci}_{i}", 0.535 + rng.uniform(0.0, 0.006), 0.75 + rng.uniform(-0.008, 0.008), a0, a1,
                                 z0, z1 + rng.uniform(-0.002, 0.002), stone, 400 + ci * 20 + i))

    for i in range(10):                                  #갓돌: 아래 단보다 안팎으로 조금 내밂
        a0, a1 = TAU * (i + 0.25) / 10 + gap * 0.7, TAU * (i + 1.25) / 10 - gap * 0.7
        P.append(wedge_block(f"t3cap{i}", 0.515, 0.785 + rng.uniform(-0.005, 0.005), a0, a1, 0.252, 0.302 + rng.uniform(-0.002, 0.002),
                             stone, 450 + i, bev=0.009))

    #강철 라이너: 갓돌 안쪽 위로 살짝 올라온 테와 바깥으로 접힌 턱
    P.append(lathe("t3liner", [(0.503, 0.1), (0.513, -0.02), (0.513, 0.304), (0.535, 0.304), (0.535, 0.314), (0.503, 0.314)],
                   steel, 64))
    P += ring_stones("t3pav", paver, rng, 13, 0.79, -0.03, (0.27, 0.31), (0.075, 0.09), 480, rocks, 900, stretch=2.2, top=0.8)
    return P, dict(rim_r=0.79, rim_h=0.31, fire_z=0.22, fire_scale=1.45, cam_dz=0.08)


PITS = {"T1": build_pit_t1, "T2": build_pit_t2, "T3": build_pit_t3}


def shot(objs, path, direction=(0.75, -1.0, 0.55), pad=1.6):
    k.studio()
    k.frame(objs, direction=direction, pad=pad)
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = 1280, 800
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


def drop_hidden(obj, tag):
    """어디서도 보이지 않는 면을 지워 텍스처 자리를 아낌: 땅속, 3단계 가공석의 맞닿은 밑면과 라이너에 가린 안쪽 면"""
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    kill = []

    for f in bm.faces:
        c, n = f.calc_center_median(), f.normal
        rs = [math.hypot(v.co.x, v.co.y) for v in f.verts]
        out = (c.x * n.x + c.y * n.y) / max(math.hypot(c.x, c.y), 1e-6)       #바깥쪽을 볼수록 1
        hidden = max(v.co.z for v in f.verts) < -0.018

        if tag == "T3" and min(rs) > 0.505 and max(rs) < 0.745:
            hidden |= n.z < -0.85 and 0.115 < c.z < 0.262                     #아랫단·갓돌이 얹힌 밑면
            hidden |= out < -0.7 and max(rs) < 0.55 and c.z < 0.298           #라이너에 가린 안쪽 면

        if tag == "T3" and min(rs) < 0.504 and max(rs) > 0.512 and c.z < 0.1:
            hidden = True                                                     #라이너 밑면. 바깥 면은 돌 틈으로 보이므로 남김

        if hidden:
            kill.append(f)

    bmesh.ops.delete(bm, geom=kill, context="FACES")
    bm.to_mesh(obj.data)
    bm.free()
    print(f"hidden {obj.name}: removed {len(kill)} faces")


def pit_unwrap(obj):
    """굽기용 UV. 스캔 바위는 원본의 UV 조각을 그대로 쓰고 나머지만 새로 펼친 뒤 한 장에 다시 채움.
    전부 새로 펼치면(k.unwrap) 바위가 수천 조각으로 갈라져 여백이 자리를 다 차지하고 텍스처가 뭉개진다"""
    me = obj.data
    k._activate(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="DESELECT")
    bpy.ops.object.mode_set(mode="OBJECT")
    scan, out = me.uv_layers["scan"].data, me.uv_layers["UVMap"].data

    for f in me.polygons:
        uv = [scan[i].uv.copy() for i in f.loop_indices]
        f.select = all(c.length < 1e-6 for c in uv)

        if not f.select:
            for i, c in zip(f.loop_indices, uv):
                out[i].uv = c

    #강철 테는 부채꼴 12개로 나눠 펼침. 통째로 펼치면 고리 모양 조각의 가운데가 빈 자리로 남음
    kinds = [m.name.rsplit("_", 1)[-1] for m in me.materials]
    fresh = [f.index for f in me.polygons if f.select]
    groups = {}

    for i in fresh:
        f = me.polygons[i]
        steel = kinds[f.material_index] == "Steel"
        groups.setdefault(int((math.atan2(f.center.y, f.center.x) / TAU + 0.5) * 12.0) % 12 if steel else -1, set()).add(i)

    for group in groups.values():
        for f in me.polygons:
            f.select = f.index in group

        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=0.0, scale_to_bounds=False)
        bpy.ops.object.mode_set(mode="OBJECT")

    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")
    out = me.uv_layers["UVMap"].data

    #재 바닥은 무늬가 완만하고 라이너 바깥 면은 돌 틈으로만 보여 자리를 덜 줌
    for f in me.polygons:
        kind = kinds[f.material_index]
        behind = kind == "Steel" and f.center.z < 0.2 and all(math.hypot(*me.vertices[i].co.xy) > 0.512 for i in f.vertices)

        if kind == "Bed" or behind:
            for i in f.loop_indices:
                out[i].uv = out[i].uv * (0.3 if behind else 0.6)

    #조각 사이를 8 px 띄움. 3 px이면 밉이 내려갈 때 옆 조각의 어두운 밑면이 번져 이음매에 검은 점이 생김
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(shape_method="CONCAVE", margin_method="FRACTION", margin=0.004, rotate=True)
    bpy.ops.object.mode_set(mode="OBJECT")
    out = me.uv_layers["UVMap"].data
    used = sum(abs((out[a].uv - out[c].uv).cross(out[b].uv - out[c].uv)) / 2.0
               for f in me.polygons for a, b, c in [(f.loop_indices[i], f.loop_indices[i + 1], f.loop_indices[0]) for i in range(1, len(f.loop_indices) - 1)])
    stone = [(f.area, sum(abs((out[a].uv - out[c].uv).cross(out[b].uv - out[c].uv)) / 2.0
                          for a, b, c in [(f.loop_indices[i], f.loop_indices[i + 1], f.loop_indices[0]) for i in range(1, len(f.loop_indices) - 1)]))
             for f in me.polygons if kinds[f.material_index] not in ("Bed", "Steel")]
    print(f"UV {obj.name}: fill {used:.2f}, stone {2048 * math.sqrt(sum(s[1] for s in stone) / sum(s[0] for s in stone)):.0f} px/m")


def make_pit(tag, do_bake):
    name = f"FirePit_{tag}"
    fl.reset()
    k.setup_scene()
    rocks = load_rocks()
    parts, info = PITS[tag](rocks)

    for o in rocks:
        bpy.data.objects.remove(o, do_unlink=True)

    obj = k.join(parts, name)
    uvs = obj.data.uv_layers
    uvs.active = uvs.get("UVMap") or uvs.new(name="UVMap")        #굽기용 UV. 스캔 원본의 UV(scan)는 굽고 나면 지움
    uvs["UVMap"].active_render = True
    k.link(obj, name)
    k.finalize(obj, origin="keep")
    drop_hidden(obj, tag)
    pit_unwrap(obj)
    info["tris"] = k.stats([name], budget="hero")

    if do_bake:
        k.bake(obj, cat="hero", keep_uv=True)
        obj.data.uv_layers.remove(obj.data.uv_layers["scan"])
        #불 속으로 걸어 들어가지 못하게 막는 낮은 기둥
        c = cyl(f"UCX_SM_{name}_00", info["rim_r"] - 0.03, info["rim_r"] - 0.03, 0.45, (0.0, 0.0, 0.225), None, segs=12)
        c.display_type, c.hide_render = "WIRE", True
        k.link(c, name)
        k.export(name)

    save_kit(name, info)
    shot([obj], f"{PREVIEW_DIR}/{name}.png")
    shot([obj], f"{PREVIEW_DIR}/{name}_low.png", direction=(1.0, -0.65, 0.16), pad=1.25)
    print(f"DONE {name} {json.dumps(info)}")


# ------------------------------------------------------------------ 장작
def dup(obj, name, collection):
    c = obj.copy()
    c.data = obj.data.copy()
    c.name = c.data.name = name
    k.coll(collection).objects.link(c)
    return c


def bake_mask(obj, mat, path, size):
    """UV가 이미 있는 오브젝트에 mat의 Base Color를 선형 값 그대로 굽고, 원래 재질로 되돌림"""
    old = list(obj.data.materials)
    k.assign(obj, mat)
    k._cycles(8)
    sc = bpy.context.scene
    others = [o for o in sc.objects if o != obj and not o.hide_render]

    for o in others:
        o.hide_render = True

    k._activate(obj)
    sc.render.bake.use_selected_to_active = False
    img = bpy.data.images.new(os.path.basename(path)[:-4], size, size, alpha=False)
    img.colorspace_settings.name = "Non-Color"
    k._emit_bake(obj, [mat], "Base Color", img, 16)
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    node = mat.node_tree.nodes.get("_bake")

    if node:
        mat.node_tree.nodes.remove(node)

    k.assign(obj, *old)

    for o in others:
        o.hide_render = False

    print(f"mask {path}")


def split(obj, name, y_mid, collection):
    """키트 오브젝트에서 한 조각만 남긴 사본을 원점으로 옮겨 돌려줌"""
    o = dup(obj, "SM_" + name, collection)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    kill = [f for f in bm.faces if abs(f.calc_center_median().y - y_mid) > GAP / 2]
    bmesh.ops.delete(bm, geom=kill, context="FACES")
    bmesh.ops.translate(bm, verts=bm.verts, vec=Vector((0.0, -y_mid, 0.0)))
    bm.to_mesh(o.data)
    bm.free()
    return o


def export_objs(objs, path):
    k._objmode()
    bpy.ops.object.select_all(action="DESELECT")

    for o in objs:
        o.hide_set(False)
        o.select_set(True)

    bpy.context.view_layer.objects.active = objs[0]
    k._export_fbx(path)


def build_stack(pieces):
    """장작 9개를 4·3·2로 쌓은 더미. 피벗은 밑면 중앙"""
    rng = random.Random(55)
    parts = []

    for row, (n, z) in enumerate(((4, 0.05), (3, 0.135), (2, 0.215))):
        for j in range(n):
            src = pieces[rng.randrange(len(pieces))]
            c = dup(src, f"stack{row}{j}", "Firewood")
            M = (T((rng.uniform(-0.015, 0.015), (j - (n - 1) / 2.0) * 0.118 + rng.uniform(-0.006, 0.006), z))
                 @ R("Z", rng.uniform(-4.0, 4.0) + (180.0 if rng.random() < 0.5 else 0.0)) @ R("X", rng.uniform(-50.0, 50.0)))
            parts.append(place(c, M))

    o = k.join(parts, "SM_FirewoodStack")
    lo = min(v.co.z for v in o.data.vertices)
    o.data.transform(T((0.0, 0.0, -lo)))
    return o


def make_wood(do_bake):
    fl.reset()
    k.setup_scene()
    tmp = wood_material("P_Pine", SPECIES["Pine"])
    parts = [place(split_log(f"log{tag}", length, radius, sweep, seed, tmp, 0.02 + 0.29 * i), T((0.0, i * GAP, 0.0)))
             for i, (tag, length, radius, sweep, seed) in enumerate(LOGS)]
    obj = k.join(parts, "Firewood")
    k.link(obj, "Firewood")
    k.finalize(obj, origin="keep")
    k._activate(obj)
    tm = obj.modifiers.new("UE_Tri", "TRIANGULATE")
    tm.keep_custom_normals = True
    bpy.ops.object.modifier_apply(modifier=tm.name)
    k.unwrap(obj, margin=0.012)
    k.stats(["Firewood"], budget="interact")
    folder = f"{k.EXPORT_DIR}/Firewood"
    os.makedirs(folder, exist_ok=True)
    kits = {}

    for sp_name, sp in SPECIES.items():
        c = kits[sp_name] = dup(obj, f"Firewood_{sp_name}", "Firewood")
        k.assign(c, wood_material(f"P_{sp_name}", sp))

    c = kits["Char"] = dup(obj, "Firewood_Char", "Firewood")
    k.assign(c, char_material("P_Char"))

    if do_bake:
        for c in kits.values():
            k.bake(c, size=2048, keep_uv=True)

        bake_mask(kits["Char"], char_mask_material("P_CharMask"), f"{k.EXPORT_DIR}/Firewood_Char/T_Firewood_Char_Mask.png", 2048)

    obj.hide_render = True
    obj.hide_set(True)
    base = kits["Pine"]

    pieces, info = [], {}

    for i, (tag, length, radius, sweep, seed) in enumerate(LOGS):
        o = split(base, f"Firewood_{tag}", i * GAP, "Firewood")
        info[f"Firewood_{tag}"] = dict(length=length, radius=radius, tris=len(o.data.polygons))
        pieces.append(o)

        if do_bake:
            export_objs([o], f"{folder}/SM_Firewood_{tag}.fbx")

    stack = build_stack(pieces)
    info["FirewoodStack"] = dict(size=[round(v, 4) for v in stack.dimensions], tris=len(stack.data.polygons))

    if do_bake:
        box = k.collision_box(stack, "UCX_SM_FirewoodStack_00")
        export_objs([stack, box], f"{folder}/SM_FirewoodStack.fbx")

    save_kit("Firewood", info)

    #미리보기: 수종(열)별로 세 형태를 껍질 쪽·쪼갠 쪽 한 번씩, 맨 오른쪽 열은 숯, 더미는 앞쪽에
    show = []

    for ci, c in enumerate(kits.values()):
        for i in range(len(LOGS)):
            for flip in (0, 1):
                o = split(c, f"pv{ci}{i}{flip}", i * GAP, "Firewood")
                o.matrix_world = T((ci * 0.42, (i * 2 + flip) * 0.15, 0.06)) @ R("X", 180.0 * flip)
                show.append(o)

    hidden = pieces + list(kits.values()) + [obj]

    for o in hidden:
        o.hide_render = True

    stack.location = (0.6, -0.55, 0.0)
    shot(show + [stack], f"{PREVIEW_DIR}/Firewood.png", direction=(0.3, -1.0, 0.8), pad=1.15)
    #근접: 수종별·숯, 더미
    per = len(LOGS) * 2

    for ci, kind in enumerate(kits):
        shot(show[ci * per:(ci + 1) * per], f"{PREVIEW_DIR}/Firewood_{kind}.png", direction=(0.9, -0.35, 0.7), pad=0.8)

    shot([stack], f"{PREVIEW_DIR}/Firewood_stack.png", direction=(0.8, -0.8, 0.5), pad=1.1)
    stack.location = (0.0, 0.0, 0.0)

    for o in show:
        bpy.data.objects.remove(o, do_unlink=True)

    for o in hidden:
        o.hide_render = False

    if do_bake:
        bpy.ops.wm.save_as_mainfile(filepath=f"{k.BLEND_DIR}/Firewood.blend")

    print(f"DONE Firewood {json.dumps(info)}")


# ------------------------------------------------------------------ 숯불 더미
EMBER_R, EMBER_H = 0.27, 0.065
EMBER_RIM = -0.035                                       #가장자리를 화로 바닥 밑으로 묻음. 바닥보다 높으면 원판이 떠 보임
EMBER_MEET = 0.19                                        #더미가 화로 바닥과 만나는 반지름 (불 배율 1 기준)


def make_ember(do_bake):
    name = "EmberBed"
    fl.reset()
    k.setup_scene()
    mat = ember_material("P_Ember")
    rng = random.Random(77)
    P = [mound("bed", EMBER_R, EMBER_H, mat, 21, segs=40, lump=0.012, rim_z=EMBER_RIM, power=1.6)]

    for i in range(44):                                  #가운데로 갈수록 촘촘하고 큰 숯 조각
        r, a = 0.2 * rng.random() ** 0.8, rng.uniform(0.0, TAU)
        s = rng.uniform(0.03, 0.062) * (1.15 - 1.8 * r)
        o = rock(f"coal{i}", (s * rng.uniform(1.1, 2.0), s, s * rng.uniform(0.6, 0.9)), 500 + i, mat, sub=3, cuts=6, blocky=0.5,
                 rough=0.22, bottom=0.8, chunk=1.0)
        z = mound_z(r, EMBER_R, EMBER_H, rim_z=EMBER_RIM, power=1.6) - s * 0.3
        P.append(place(o, T((r * math.cos(a), r * math.sin(a), z)) @ R("Z", rng.uniform(0.0, 360.0)) @ R("X", rng.uniform(-25.0, 25.0))))

    obj = k.join(P, name)
    k.link(obj, name)
    k.finalize(obj, origin="keep")
    info = dict(radius=EMBER_R, height=EMBER_H, tris=k.stats([name], budget="prop"))

    if do_bake:
        k.bake(obj, size=1024)
        bake_mask(obj, ember_mask_material("P_EmberMask", EMBER_R), f"{k.EXPORT_DIR}/{name}/T_{name}_Mask.png", 1024)
        k.export(name)

    save_kit(name, info)
    shot([obj], f"{PREVIEW_DIR}/{name}.png", direction=(0.5, -1.0, 0.8), pad=1.3)
    print(f"DONE {name} {json.dumps(info)}")


# ------------------------------------------------------------------ 장작 슬롯과 조립 미리보기
def slot_matrices():
    """불 중심(숯불 더미 밑면) 기준 장작 8자리. 0–5: 안쪽 끝을 숯불 더미에 걸친 방사형, 6–7: 그 위에 가로로 얹은 것.
    어느 자리만 남아도 떠 보이지 않게 방사형 장작은 각자 더미에 기대 놓는다"""
    rng = random.Random(4242)
    S = []

    for i in range(6):
        a = TAU * i / 6 + rng.uniform(-0.2, 0.2)
        tilt = rng.uniform(8.0, 17.0)
        zc = 0.035 + 0.17 * math.sin(math.radians(tilt))
        S.append(R("Z", math.degrees(a)) @ T((rng.uniform(0.115, 0.145), 0.0, zc)) @ R("Z", rng.uniform(-14.0, 14.0))
                 @ R("Y", tilt) @ R("X", rng.uniform(0.0, 360.0)))

    for i in range(2):
        S.append(T((rng.uniform(-0.03, 0.03), rng.uniform(-0.03, 0.03), 0.145 + 0.035 * i)) @ R("Z", rng.uniform(0.0, 180.0))
                 @ R("Y", rng.uniform(-8.0, 8.0)) @ R("X", rng.uniform(0.0, 360.0)))

    return S


def ue_transform(M):
    """Blender 행렬(m) → UE 위치(cm)와 회전 쿼터니언(x, y, z, w). FBX 임포트가 Y를 뒤집으므로 양쪽에서 Y 반전"""
    flip = Matrix.Diagonal((1.0, -1.0, 1.0, 1.0))
    U = flip @ M @ flip
    q = U.to_quaternion()
    return dict(loc=[round(v * 100.0, 2) for v in U.to_translation()], quat=[round(v, 5) for v in (q.x, q.y, q.z, q.w)])


def save_slots():
    S = slot_matrices()
    save_kit("Slots", [dict(mesh="ABCABCAB"[i], **ue_transform(M)) for i, M in enumerate(S)])
    return S


def load_objs(blend, names):
    with bpy.data.libraries.load(blend, link=False) as (src, dst):
        dst.objects = [n for n in src.objects if n in names]

    for o in dst.objects:
        bpy.context.scene.collection.objects.link(o)

    return {o.name: o for o in dst.objects}


def make_assembly():
    """단계별 화로 + 숯불 + 장작을 방송 카메라와 위쪽 시점으로 렌더"""
    S = save_slots()
    kit = json.load(open(KIT_JSON))
    bpy.ops.wm.read_homefile(use_empty=True)             #방금 저장한 .blend가 열려 있으면 그 파일에서 불러올 수 없음

    for tag in PITS:
        fl.reset()
        k.setup_scene()
        info = kit[f"FirePit_{tag}"]
        objs = list(load_objs(f"{k.BLEND_DIR}/FirePit_{tag}.blend", [f"FirePit_{tag}"]).values())
        ember = load_objs(f"{k.BLEND_DIR}/EmberBed.blend", ["EmberBed"])["EmberBed"]
        logs = load_objs(f"{k.BLEND_DIR}/Firewood.blend", [f"SM_Firewood_{t}" for t in "ABC"])
        fs = info["fire_scale"]
        base = T((0.0, 0.0, info["fire_z"])) @ Matrix.Scale(fs, 4)
        ember.matrix_world = base
        objs.append(ember)

        for i, M in enumerate(S):
            o = logs[f"SM_Firewood_{'ABCABCAB'[i]}"].copy()
            bpy.context.scene.collection.objects.link(o)
            o.matrix_world = base @ M                    #장작도 배치와 같은 배율 (큰 화로에는 굵고 긴 장작)
            objs.append(o)

        for o in logs.values():
            o.hide_render = True

        shot(objs, f"{PREVIEW_DIR}/Assembly_{tag}_top.png", direction=(0.6, -1.0, 0.7), pad=1.3)
        sc = bpy.context.scene
        cam = sc.camera
        cam.data.lens = 20.0
        yaw, pitch = math.radians(-CAM_YAW), math.radians(CAM_PITCH)     #Y 반전이라 yaw 부호가 바뀜
        look = Vector((math.cos(yaw) * math.cos(pitch), math.sin(yaw) * math.cos(pitch), math.sin(pitch)))
        cam.location = CAM_POS + Vector((0.0, 0.0, info["cam_dz"]))
        cam.rotation_euler = look.to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = f"{PREVIEW_DIR}/Assembly_{tag}_cam.png"
        bpy.ops.render.render(write_still=True)
        print(f"DONE Assembly_{tag}")


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    bake_on = "--nobake" not in argv
    want = [a for a in argv if not a.startswith("--")] or ["pit1", "pit2", "pit3", "wood", "ember", "assembly"]

    for key, tag in (("pit1", "T1"), ("pit2", "T2"), ("pit3", "T3")):
        if key in want:
            make_pit(tag, bake_on)

    if "wood" in want:
        make_wood(bake_on)

    if "ember" in want:
        make_ember(bake_on)

    if "assembly" in want and bake_on:
        make_assembly()
