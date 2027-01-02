"""matkit - 스캔과 절차 무늬를 섞어 굽는 재질을 만드는 Blender 노드 도구. ue5kit 위에서 동작한다.

    import sys
    for p in ("blender-asset", "texture-material"):
        sys.path.insert(0, f"D:/unreal/Streaming24/.claude/skills/{p}/scripts")
    import ue5kit as k, matkit as mk

    m, N, b, vec = mk.new_mat("P_Rock")                     N: 노드 도구, b: Principled, vec: 오브젝트 좌표(m)
    at = mk.mapping(N, vec, (1 / 0.36,) * 3)                무늬 한 장이 0.36 m
    col = mk.tint_scan(N, mk.tex(N, mk.load_scan("rock_boulder_dry", "color"), at, 0.25),
                       mk.scan_mean("rock_boulder_dry"), (0.12, 0.11, 0.1), 1.5)
    mk.finish(N, b, col, 0.85, N.noise(70.0, 5, vec).outputs["Fac"], 0.3, 0.0015)
    k.assign(obj, m)                                        이어서 k.bake(obj)

N(ue5kit._NT)의 기본 노드: n(종류), l(출력, 입력), ramp, maprange, math, mix, noise.
색은 모두 선형 값(0~1), 길이는 m. 쓰는 예: ArtSource/Blender/scripts/campfire_props.py의 stone_material, wood_material.
"""
import os

import bpy

import ue5kit as k

SCAN_DIR = k.ROOT + "/Scans"


# ------------------------------------------------------------------ 노드
def new_mat(name):
    """빈 재질. 반환: (재질, 노드 도구, Principled, 오브젝트 좌표)"""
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
    """색 속성(면 모서리마다 넣은 값)의 R, G, B"""
    att = N.n("ShaderNodeVertexColor")
    att.layer_name = name
    cs = N.n("ShaderNodeSeparateColor")
    N.l(att.outputs["Color"], cs.inputs["Color"])
    return cs.outputs[0], cs.outputs[1], cs.outputs[2]


def channels(N, col):
    cs = N.n("ShaderNodeSeparateColor")
    N.l(col, cs.inputs["Color"])
    return cs.outputs[0], cs.outputs[1], cs.outputs[2]


def combine(N, x, y):
    c = N.n("ShaderNodeCombineXYZ")
    N.l(x, c.inputs["X"])
    N.l(y, c.inputs["Y"])
    return c.outputs["Vector"]


def mul(N, a, b):
    return N.math("MULTIPLY", a, b)


def mix1(N, fac, a, b):
    """숫자 섞기"""
    return N.math("ADD", mul(N, a, N.math("SUBTRACT", 1.0, fac)), mul(N, b, fac))


def scale_col(c, f):
    return tuple(min(1.0, v * f) for v in c[:3])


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
    """면이 위를 보는 정도 (먼지·이끼·재처럼 윗면에 앉는 것)"""
    geo = N.n("ShaderNodeNewGeometry")
    sep = N.n("ShaderNodeSeparateXYZ")
    N.l(geo.outputs["Normal"], sep.inputs["Vector"])
    return sep.outputs["Z"]


def ao_mul(N, col, dist=0.05, lo=0.35):
    """틈과 구석을 어둡게. Cycles에서만 보임"""
    ao = N.n("ShaderNodeAmbientOcclusion", Distance=dist)
    ao.only_local = True
    ao.samples = 8
    return N.mix(1.0, col, N.maprange(ao.outputs["AO"], 0.25, 1.0, lo, 1.0), "MULTIPLY")


# ------------------------------------------------------------------ 스캔
def scan_file(asset, kind):
    """스캔 원본 경로. kind: color normal rough height ao opacity (받은 곳에 따라 없는 것도 있음)"""
    folder = f"{SCAN_DIR}/{asset}"

    if os.path.exists(f"{folder}/diff.jpg"):                                    #Poly Haven 재질
        return f"{folder}/" + dict(color="diff.jpg", normal="nor.jpg", rough="rough.jpg", height="disp.png", ao="ao.jpg")[kind]

    if os.path.isdir(f"{folder}/textures"):                                     #Poly Haven 모델 (높이·AO 파일 없음)
        if kind not in ("color", "normal", "rough"):
            raise ValueError(f"{asset}: 모델 스캔에는 {kind} 파일이 없음")

        return f"{folder}/textures/{asset}_" + dict(color="diff", normal="nor_gl", rough="rough")[kind] + "_2k.jpg"

    return f"{folder}/{asset}_2K-JPG_" + dict(color="Color", normal="NormalGL", rough="Roughness", height="Displacement",
                                                  ao="AmbientOcclusion", opacity="Opacity")[kind] + ".jpg"


def load_scan(asset, kind):
    img = bpy.data.images.load(scan_file(asset, kind), check_existing=True)

    if kind != "color":
        img.colorspace_settings.name = "Non-Color"

    return img


def scan_mean(asset):
    """스캔 색의 선형 평균 (tint_scan이 목표색으로 옮길 때 나누는 값)"""
    import numpy as np
    img = load_scan(asset, "color")
    a = np.empty(img.size[0] * img.size[1] * 4, np.float32)
    img.pixels.foreach_get(a)
    a = a.reshape(-1, 4)[::97, :3]
    a = a[a.max(axis=1) > 0.05]                                                 #절단면 스캔의 검은 배경 제외
    return tuple(float(v) for v in (a ** 2.2).mean(axis=0))


def tex(N, img, vec, box=0.0):
    """이미지 표본. box: 0보다 크면 상자 투영과 그 경계의 섞임 폭 (UV 없이 입힐 때)"""
    t = N.n("ShaderNodeTexImage")
    t.image = img

    if box:
        t.projection, t.projection_blend = "BOX", box

    N.l(vec, t.inputs["Vector"])
    return t.outputs["Color"]


def tint_scan(N, col, mean, target, contrast=1.0):
    """스캔의 무늬는 두고 평균색을 target으로 옮김. contrast: 1보다 크면 무늬의 명암이 세짐"""
    col = N.mix(1.0, col, tuple(1.0 / max(m, 0.01) * 0.25 for m in mean), "MULTIPLY")

    if contrast != 1.0:
        g = N.n("ShaderNodeGamma", Gamma=contrast)
        N.l(col, g.inputs["Color"])
        col = g.outputs["Color"]

    return N.mix(1.0, col, tuple(t / 0.25 ** contrast for t in target), "MULTIPLY")


# ------------------------------------------------------------------ 노멀
def slopes(N, col, strength):
    """노멀 맵 색 → 텍스처 가로·세로 방향 기울기 (서로 다른 노멀을 더하고 섞을 수 있는 형태)"""
    x, y, z = channels(N, col)
    z = N.math("MAXIMUM", N.math("SUBTRACT", mul(N, z, 2.0), 1.0), 0.25)
    return tuple(mul(N, N.math("DIVIDE", N.math("SUBTRACT", mul(N, c, 2.0), 1.0), z), strength) for c in (x, y))


def perturb(N, tx, ty, axis_x, axis_y):
    """면의 노멀에 두 축 방향 기울기를 더한 노멀. 축은 고정 방향(튜플)이나 around_axis 같은 노드 출력.
    스캔을 메시의 UV가 아닌 좌표로 입힐 때 Normal Map 노드 대신 쓴다 (그 노드는 UV 방향을 기준으로 해석해 빛 방향이 틀어짐)"""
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


def around_axis(N, axis=(1.0, 0.0, 0.0)):
    """axis 둘레를 도는 표면 방향 (통나무·기둥처럼 결이 한 축을 따르는 것의 둘레 방향)"""
    cr = N.n("ShaderNodeVectorMath")
    cr.operation = "CROSS_PRODUCT"
    cr.inputs[0].default_value = axis
    N.l(N.n("ShaderNodeNewGeometry").outputs["Normal"], cr.inputs[1])
    return cr.outputs["Vector"]


def finish(N, b, col, rough, height, strength=0.6, dist=0.004, metal=None, normal=None):
    """색·거칠기·금속·요철을 Principled에 연결. height는 색과 같은 무늬에서 뽑은 높이(0~1), dist는 그 높이 1의 실제 깊이(m).
    normal: 스캔 노멀이나 perturb 결과. 주면 그 위에 height의 잔 요철을 얹음"""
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


# ------------------------------------------------------------------ 마스크 베이크
def bake_mask(obj, mat, path, size):
    """UV가 이미 있는 오브젝트에 mat의 Base Color를 선형 값 그대로 굽고, 원래 재질로 되돌림.
    R·G·B에 서로 다른 0~1 값을 담아 UE 재질이 읽는 마스크(T_<Name>_Mask)를 만든다. k.bake 뒤에 부른다"""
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
