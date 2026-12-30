"""모닥불에 불을 붙이는 가스 토치 (Blender 4.5 헤드리스): 본체 SM_GasTorch(텍스처 GasTorch), 불줄기 SM_TorchJet(UE 재질 M_TorchJet).

    blender.exe -b --python ArtSource/Blender/scripts/torch_props.py -- [--nobake]

- 원점은 화구 끝, +X가 불이 나가는 쪽, 통은 아래(-Z)로 매달림. C++ UFireStarterComponent가 이 기준으로 자세를 잡음
- 부탄가스 통: 지름 6.6 cm, 높이 18.5 cm. 화구 관: 지름 2.2 cm
- 불줄기: 길이 1 m로 만들지 않고 실제 크기(18 cm). UV의 U가 길이 방향(화구 0, 끝 1), V는 바깥 불꽃 0, 속불꽃 1
"""
import math, os, sys

import bmesh
import bpy
from mathutils import Matrix, Vector

for skill in ("blender-asset", "texture-material"):
    sys.path.insert(0, f"D:/unreal/Streaming24/.claude/skills/{skill}/scripts")

import ue5kit as k

PREVIEW_DIR = "D:/unreal/Streaming24/WorkData/Campfire/torch/preview"
TUBE_L, TUBE_R = 0.072, 0.011
CAN_X, CAN_TOP, CAN_R, CAN_H = -0.142, -0.050, 0.033, 0.185
JET_L, JET_R = 0.18, 0.0135


def along_x(obj, x=0.0, z=0.0):
    """Z축으로 만든 회전체를 +X로 눕혀 옮김"""
    obj.data.transform(Matrix.Translation((x, 0, z)) @ Matrix.Rotation(math.radians(90), 4, "Y"))
    return obj


def box(name, size, at, mat, bevel, tilt=0.0):
    bpy.ops.mesh.primitive_cube_add(size=1)
    o = bpy.context.object
    o.name = name
    o.data.transform(Matrix.Translation(at) @ Matrix.Rotation(math.radians(tilt), 4, "Y") @ Matrix.Diagonal((*size, 1)))
    k.bevel(o, bevel, 3)
    k.assign(o, mat)
    return o


def drill(obj, x, count, radius):
    """화구 관 둘레의 공기 구멍"""
    cutters = []

    for i in range(count):
        bpy.ops.mesh.primitive_cylinder_add(radius=radius, depth=0.05, vertices=14)
        c = bpy.context.object
        c.data.transform(Matrix.Translation((x, 0, 0)) @ Matrix.Rotation(math.pi * i / count, 4, "X"))
        cutters.append(c)

    for c in cutters:
        m = obj.modifiers.new("hole", "BOOLEAN")
        m.object, m.operation, m.solver = c, "DIFFERENCE", "EXACT"
        bpy.context.view_layer.objects.active = obj
        bpy.ops.object.modifier_apply(modifier=m.name)
        bpy.data.objects.remove(c)


def build():
    steel = k.pbr("P_Torch_steel", "metal", (0.50, 0.49, 0.47), rough=0.34, wear=0.3, grime=0.35, edge=0.0004)
    burnt = k.pbr("P_Torch_burnt", "metal", (0.20, 0.15, 0.13), rough=0.45, wear=0.2, grime=0.6, edge=0.0004)
    brass = k.pbr("P_Torch_brass", "metal", (0.60, 0.40, 0.15), rough=0.32, wear=0.3, grime=0.4, edge=0.0004)
    black = k.pbr("P_Torch_black", "plastic", (0.022, 0.022, 0.024), rough=0.55, wear=0.25, grime=0.3, edge=0.0008)
    red = k.pbr("P_Torch_red", "plastic", (0.42, 0.045, 0.018), rough=0.45, wear=0.2, grime=0.3, edge=0.0006)
    green = k.pbr("P_Torch_green", "painted", (0.035, 0.085, 0.058), color2=(0.45, 0.45, 0.44), rough=0.36, wear=0.22, grime=0.25, edge=0.0006)
    cream = k.pbr("P_Torch_cream", "painted", (0.58, 0.50, 0.36), color2=(0.45, 0.45, 0.44), rough=0.36, wear=0.22, grime=0.25, edge=0.0006)
    orange = k.pbr("P_Torch_orange", "painted", (0.52, 0.15, 0.030), color2=(0.45, 0.45, 0.44), rough=0.36, wear=0.22, grime=0.25, edge=0.0006)
    parts = []

    #화구 관: 끝이 열려 안쪽이 보이고, 앞쪽은 열에 그을림. 회전축 z가 +X
    r = TUBE_R
    front = k.lathe("front", [(r - 0.0010, -0.030), (r, -0.030), (r, -0.004), (r + 0.0011, -0.0032), (r + 0.0011, -0.0004), (r + 0.0006, 0.0), (r - 0.0006, 0.0), (r - 0.0010, -0.0006)], burnt, 40)
    parts.append(along_x(front))
    back = along_x(k.lathe("back", [(0.00001, -TUBE_L), (0.0070, -TUBE_L), (r, -TUBE_L + 0.007), (r, -0.030), (r - 0.0010, -0.030), (r - 0.0010, -TUBE_L + 0.010), (0.00001, -TUBE_L + 0.010)], steel, 40))
    drill(back, -TUBE_L + 0.017, 4, 0.0032)
    parts.append(back)
    #관 안의 분사구
    parts.append(along_x(k.lathe("jet_core", [(0.00001, -0.064), (0.0042, -0.064), (0.0042, -0.024), (0.0028, -0.021), (0.0016, -0.021), (0.00001, -0.026)], brass, 20)))
    #목: 놋쇠 관과 육각 너트
    parts.append(along_x(k.lathe("neck", [(0.00001, -0.112), (0.0048, -0.112), (0.0048, -TUBE_L), (0.00001, -TUBE_L)], brass, 24)))
    nut = along_x(k.lathe("nut", [(0.00001, -0.0835), (0.0070, -0.0835), (0.0082, -0.0825), (0.0082, -0.0755), (0.0070, -0.0745), (0.00001, -0.0745)], brass, 6, 20))
    parts.append(nut)

    #플라스틱 몸통: 위 몸통, 아래로 좁아지는 목, 통을 무는 고리
    parts.append(box("body", (0.066, 0.034, 0.034), (-0.138, 0, 0.001), black, 0.0075))
    parts.append(box("grip", (0.044, 0.030, 0.034), (-0.141, 0, -0.026), black, 0.0060))
    collar = k.lathe("collar", [(0.00001, 0.012), (0.017, 0.012), (0.0245, 0.007), (0.0265, 0.001), (0.0265, -0.0075), (0.0250, -0.0090), (0.00001, -0.0090)], black, 48)
    collar.data.transform(Matrix.Translation((CAN_X, 0, CAN_TOP + 0.004)))
    parts.append(collar)

    #고리 둘레의 미끄럼 방지 골
    for i in range(18):
        a = math.tau * i / 18
        rib = box("rib", (0.0014, 0.0030, 0.0068), (0.0268, 0, 0), black, 0.0005)
        rib.data.transform(Matrix.Translation((CAN_X, 0, CAN_TOP + 0.0006)) @ Matrix.Rotation(a, 4, "Z"))
        parts.append(rib)

    #뒤쪽 불 조절 손잡이와 앞쪽 점화 단추
    knob = [(0.00001, -0.0205), (0.0105, -0.0205), (0.0118, -0.0192), (0.0118, -0.0050), (0.0105, -0.0038), (0.0060, -0.0038), (0.0060, 0.0), (0.00001, 0.0)]
    parts.append(along_x(k.lathe("knob", knob, red, 36), -0.169, 0.002))

    for i in range(12):
        a = math.tau * i / 12
        rib = box("krib", (0.0120, 0.0020, 0.0012), (0, 0, 0.0121), red, 0.0004)
        rib.data.transform(Matrix.Translation((-0.1811, 0, 0.002)) @ Matrix.Rotation(a, 4, "X"))
        parts.append(rib)

    parts.append(box("button", (0.0110, 0.0145, 0.0200), (-0.1165, 0, -0.0275), red, 0.0028, 8))

    #부탄가스 통: 몸통 띠마다 색을 나눔
    R, top, bottom = CAN_R, CAN_TOP, CAN_TOP - CAN_H
    shoulder = [(0.00001, top - 0.004), (0.0160, top - 0.004), (0.0160, top - 0.0085), (0.0235, top - 0.0125), (R - 0.0022, top - 0.0215), (R + 0.0006, top - 0.0230), (R + 0.0008, top - 0.0250), (R, top - 0.0268)]
    foot = [(R, bottom + 0.0046), (R + 0.0008, bottom + 0.0030), (R + 0.0006, bottom + 0.0010), (R - 0.0010, bottom), (R - 0.0040, bottom + 0.0030), (0.020, bottom + 0.0090), (0.00001, bottom + 0.0115)]
    bands = [(top - 0.0268, top - 0.052, green), (top - 0.052, top - 0.056, cream), (top - 0.056, top - 0.092, orange), (top - 0.092, top - 0.096, cream), (top - 0.096, bottom + 0.0046, green)]
    can = [k.lathe("shoulder", shoulder, steel, 64), k.lathe("foot", foot, steel, 64)]
    can += [k.lathe("band%d" % i, [(R - 0.002, b), (R, b), (R, a), (R - 0.002, a)], m, 64) for i, (a, b, m) in enumerate(bands)]

    for o in can:
        o.data.transform(Matrix.Translation((CAN_X, 0, 0)))

    return parts + can


def open_lathe_uv(name, rings, segs, v):
    """길이 방향이 +X인 열린 회전면. rings: (x, r)"""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    grid = [[bm.verts.new((x, r * math.cos(math.tau * i / segs), r * math.sin(math.tau * i / segs))) for i in range(segs)] for x, r in rings]
    length = rings[-1][0]

    for a in range(len(rings) - 1):
        for i in range(segs):
            j = (i + 1) % segs
            f = bm.faces.new((grid[a][i], grid[a][j], grid[a + 1][j], grid[a + 1][i]))
            f.smooth = True

            for loop in f.loops:
                loop[uv].uv = (loop.vert.co.x / length, v)

    bm.normal_update()

    if sum(f.normal.dot(Vector((0, f.calc_center_median().y, f.calc_center_median().z))) for f in bm.faces) < 0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces)

    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def build_jet():
    def rings(length, radius, n):
        out = []

        for i in range(n + 1):
            t = i / n
            #화구에서 조금 부풀었다가 끝으로 가며 가늘어짐
            out.append((t * length, max(radius * (0.72 + 0.9 * t) * (1 - t ** 2.2) ** 0.9, 0.0002)))

        return out

    mat = k.flat("P_Torch_jet", (0.15, 0.35, 1.0), emit=(0.15, 0.35, 1.0), emit_strength=2.0)
    parts = [open_lathe_uv("outer", rings(JET_L, JET_R, 20), 20, 0.0), open_lathe_uv("inner", rings(0.055, 0.0075, 10), 16, 1.0)]

    for o in parts:
        k.assign(o, mat)

    return k.join(parts, "SM_TorchJet")


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    k.setup_scene(clear=True)
    jet = build_jet()
    k.link(jet, "TorchJet")
    torch = k.join(build(), "GasTorch")
    k.link(torch, "GasTorch")
    k.finalize(torch, origin="keep")
    k.shade(torch, 40)
    k.cull(torch, ground=False)

    if "--nobake" not in argv:
        k.unwrap(torch, margin=0.004)
        bpy.context.view_layer.objects.active = torch
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.pack_islands(margin_method="FRACTION", margin=0.006, rotate=True)
        bpy.ops.object.mode_set(mode="OBJECT")
        jet.hide_render = True
        k.bake(torch, size=1024, samples=48, keep_uv=True)
        out = f"{k.EXPORT_DIR}/GasTorch"
        torch.name = "SM_GasTorch"
        k.export_objs([torch], f"{out}/SM_GasTorch.fbx")
        k.export_objs([jet], f"{out}/SM_TorchJet.fbx")
        bpy.ops.wm.save_as_mainfile(filepath="D:/unreal/Streaming24/ArtSource/Blender/GasTorch.blend", compress=True)

    k.stats([torch.name, jet.name], budget="prop")
    jet.hide_render = True
    #통이 바닥 아래로 내려가 있어 찍을 때만 들어 올림
    torch.location.z = CAN_H - CAN_TOP
    bpy.context.view_layer.update()
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    k.shot([torch], f"{PREVIEW_DIR}/side.png", direction=(0.15, -1.0, 0.25), pad=1.15, size=(900, 900))
    k.shot([torch], f"{PREVIEW_DIR}/behind.png", direction=(-1.0, -0.45, 0.8), pad=1.15, size=(900, 900))
    k.shot([torch], f"{PREVIEW_DIR}/front.png", direction=(1.0, -0.6, 0.3), pad=1.15, size=(900, 900))
