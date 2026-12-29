"""거실 가구 빌드 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/furniture_living.py -- [에셋 이름...] [--nobake]

에셋: Sofa PCDesk AquariumStand WoodStove KitchenCounter Fridge (생략하면 전부)
치수는 collab/House/House_정리.md 배치 표 기준. 가구 정면은 -Y(주방 카운터만 집 좌표 방향 그대로).
산출물: ArtSource/Export/<Name>/SM_<Name>.fbx + T_<Name>_BC/_N/_ORM.png, ArtSource/Blender/<Name>.blend,
미리보기 WorkData/House/furniture/<Name>.png
"""
import bpy, bmesh, json, math, os, sys
from mathutils import Vector, Matrix

sys.path.insert(0, "D:/unreal/Streaming24/.claude/skills/blender-asset/scripts")
import ue5kit as k

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_mats as fm

PREVIEW_DIR = "D:/unreal/Streaming24/WorkData/House/furniture"
COLLISION_JSON = "D:/unreal/Streaming24/ArtSource/Export/Furniture_collision.json"
NOCOL = set()                                            #콜리전을 만들지 않는 에셋 (전등)
UNWRAP = {}                                              #이름 → 전용 UV 펼치기 (없으면 ue5kit.unwrap)
#텍스처 크기. 작은 소품은 2K가 필요 없음. 여기 없는 것만 2048
SIZE = {n: 1024 for n in ("Nightstand", "Stool", "Monitor", "PCTower", "CeilingLight", "PendantLight", "Toilet", "Vanity",
                          "Fridge", "Bathtub", "PCChair", "WoodStove", "Shelf")}
SIZE.update({"Keyboard": 512, "Mouse": 512})
AX = {"Z": Matrix.Identity(4), "X": Matrix.Rotation(math.radians(90), 4, "Y"),
      "Y": Matrix.Rotation(math.radians(-90), 4, "X")}


def T(v):
    return Matrix.Translation(Vector(v))


def RZ(deg):
    return Matrix.Rotation(math.radians(deg), 4, "Z")


# ------------------------------------------------------------------ primitives
def new_obj(name, bm):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    return o


def box(name, lo, hi, mat=None, bev=0.0, seg=2):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    lo, hi = Vector(lo), Vector(hi)
    c, s = (lo + hi) / 2, hi - lo
    for v in bm.verts:
        v.co = Vector((v.co.x * s.x, v.co.y * s.y, v.co.z * s.z)) + c
    o = new_obj(name, bm)
    if mat:
        k.assign(o, mat)
    if bev:
        k.bevel(o, bev, seg)
    return o


def cyl(name, r1, r2, depth, loc, mat=None, axis="Z", segs=24, bev=0.0):
    """r1 = 축 음수 쪽 반지름, r2 = 양수 쪽 반지름, loc = 중심"""
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segs, radius1=r1, radius2=r2,
                          depth=depth, matrix=T(loc) @ AX[axis])
    o = new_obj(name, bm)
    if mat:
        k.assign(o, mat)
    if bev:
        k.bevel(o, bev, 2)
    else:
        k.shade(o)
    return o


def _axis_coords(lo, hi, r, n, mid):
    out = [lo + r - r * math.tan(math.radians(45.0 * (n - i) / n)) for i in range(n + 1)]
    span = (hi - r) - (lo + r)
    out += [lo + r + span * j / mid for j in range(1, mid)]
    out += [hi - r + r * math.tan(math.radians(45.0 * i / n)) for i in range(n + 1)]
    return out


def rbox(name, lo, hi, r, mat=None, puff=(), n=2, mid=(4, 4, 4)):
    """모서리가 둥근 쿠션형 상자. puff = [(축 인덱스, 부호, 양)] 면 가운데를 부풀림"""
    lo, hi = Vector(lo), Vector(hi)
    c, half = (lo + hi) / 2, (hi - lo) / 2
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * half.x * 2, v.co.y * half.y * 2, v.co.z * half.z * 2)) + c
    for a in range(3):
        no = Vector((0, 0, 0))
        no[a] = 1.0
        for p in _axis_coords(lo[a], hi[a], r, n, mid[a])[1:-1]:
            co = Vector((0, 0, 0))
            co[a] = p
            bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], dist=1e-6,
                                   plane_co=co, plane_no=no)
    for v in bm.verts:
        inner = Vector([min(max(v.co[a], lo[a] + r), hi[a] - r) for a in range(3)])
        d = v.co - inner
        if d.length > 1e-9:
            v.co = inner + d.normalized() * r
    for v in bm.verts:
        nrm = [(v.co[a] - c[a]) / half[a] for a in range(3)]
        add = Vector((0, 0, 0))
        for a, s, amt in puff:
            t = max(0.0, s * nrm[a])
            fall = 1.0
            for b in range(3):
                if b != a:
                    fall *= max(0.0, 1.0 - nrm[b] ** 2)
            add[a] += s * amt * t * fall
        v.co += add
    o = new_obj(name, bm)
    if mat:
        k.assign(o, mat)
    k.shade(o, 80)
    return o


def panel(name, w, h, t, inset, depth, mat, mat_in=None, bev=0.0015):
    """셰이커 문짝. 로컬: x 폭 중심, z 0–h, 앞면 y=0(법선 -Y), 몸체 y 0–t"""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * w, (v.co.y + 0.5) * t, (v.co.z + 0.5) * h))
    bm.normal_update()
    if inset > 0:
        f = min(bm.faces, key=lambda fc: fc.normal.y)
        bmesh.ops.inset_region(bm, faces=[f], thickness=inset, depth=0.0)
        for v in f.verts:
            v.co.y += depth
        if mat_in:
            f.material_index = 1
    o = new_obj(name, bm)
    k.assign(o, *([mat, mat_in] if mat_in else [mat]))

    if mat_in and inset > 0:                             #슬롯을 다시 채우면 면의 재질 번호가 0으로 돌아가므로 여기서 지정
        flat_faces = [p for p in o.data.polygons if p.normal.y < -0.999]
        max(flat_faces, key=lambda p: p.center.y).material_index = 1

    if bev:
        k.bevel(o, bev, 2)
    return o


def pull(name, length, vertical, mat, M, r=0.006, off=0.028):
    """막대 손잡이. 문짝 로컬 좌표(앞면 y=0) 기준으로 만들고 M으로 배치"""
    bm = bmesh.new()
    bar_ax = AX["Z"] if vertical else AX["X"]
    bmesh.ops.create_cone(bm, cap_ends=True, segments=16, radius1=r, radius2=r, depth=length,
                          matrix=T((0, -off, 0)) @ bar_ax)
    for s in (-1, 1):
        d = s * (length / 2 - 0.018)
        p = (0, (0.006 - off) / 2, d) if vertical else (d, (0.006 - off) / 2, 0)
        bmesh.ops.create_cone(bm, cap_ends=True, segments=10, radius1=r * 0.8, radius2=r * 0.8,
                              depth=off + 0.006, matrix=T(p) @ AX["Y"])
    o = new_obj(name, bm)
    o.data.transform(M)
    k.assign(o, mat)
    k.shade(o)
    return o


def tube(name, pts, r, mat, res=3):
    cu = bpy.data.curves.new(name + "_cu", "CURVE")
    cu.dimensions = "3D"
    sp = cu.splines.new("POLY")
    sp.points.add(len(pts) - 1)
    for p, co in zip(sp.points, pts):
        p.co = (*co, 1.0)
    cu.bevel_depth, cu.bevel_resolution, cu.use_fill_caps = r, res, True
    tmp = bpy.data.objects.new(name + "_tmp", cu)
    bpy.context.scene.collection.objects.link(tmp)
    dg = bpy.context.evaluated_depsgraph_get()
    me = bpy.data.meshes.new_from_object(tmp.evaluated_get(dg))
    bpy.data.objects.remove(tmp, do_unlink=True)
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    k.assign(o, mat)
    k.shade(o, 60)
    return o


def cut(o, lo, hi):
    c = box("_cut", lo, hi)
    m = o.modifiers.new("cut", "BOOLEAN")
    m.object, m.operation, m.solver = c, "DIFFERENCE", "EXACT"
    k._activate(o)
    bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.data.objects.remove(c, do_unlink=True)
    return o


def basin(name, lo, hi, mat):
    """위가 열리고 면이 안쪽을 보는 싱크 볼"""
    o = box(name, lo, hi)
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.normal_update()
    top = max(bm.faces, key=lambda fc: fc.normal.z)
    bmesh.ops.delete(bm, geom=[top], context="FACES")
    bmesh.ops.reverse_faces(bm, faces=bm.faces[:])
    bm.to_mesh(o.data)
    bm.free()
    k.assign(o, mat)
    return o


def ucx(asset, idx, lo, hi):
    b = box(f"UCX_SM_{asset}_{idx:02d}", lo, hi)
    b.display_type, b.hide_render = "WIRE", True
    k.link(b, asset)
    return b


# ------------------------------------------------------------------ Sofa 1.80 x 0.85 x 0.82
def build_sofa():
    fab = fm.pbr("P_Sofa_Fabric", "fabric", (0.47, 0.37, 0.25), scale=0.35, grime=0.35, edge=0.004, bump=0.35)
    fab2 = fm.pbr("P_Sofa_Pillow", "fabric", (0.33, 0.085, 0.04), scale=0.45, grime=0.3, edge=0.004, bump=0.4)
    wood = fm.pbr("P_Sofa_Wood", "wood", (0.2, 0.1, 0.05), color2=(0.15, 0.072, 0.036), scale=1.5, wear=0.3, grime=0.4, edge=0.002, axis="Z")
    P = []

    for i, (x, y) in enumerate(((-0.8, -0.33), (0.8, -0.33), (-0.8, 0.33), (0.8, 0.33))):
        P.append(cyl(f"leg{i}", 0.017, 0.028, 0.13, (x, y, 0.065), wood, segs=24))

    P.append(rbox("base", (-0.74, -0.405, 0.13), (0.74, 0.425, 0.3), 0.03, fab, mid=(6, 3, 1)))

    for s in (-1, 1):
        lo, hi = (min(s * 0.72, s * 0.9), -0.425, 0.13), (max(s * 0.72, s * 0.9), 0.425, 0.62)
        P.append(rbox(f"arm{s}", lo, hi, 0.06, fab, puff=[(0, s, 0.0)], mid=(1, 6, 4)))

    P.append(rbox("back", (-0.74, 0.25, 0.28), (0.74, 0.425, 0.8), 0.055, fab, mid=(8, 1, 4)))

    for s in (-1, 1):
        x0, x1 = (-0.718, -0.003) if s < 0 else (0.003, 0.718)
        P.append(rbox(f"seat{s}", (x0, -0.412, 0.29), (x1, 0.27, 0.45), 0.045, fab,
                      puff=[(2, 1, 0.022), (1, -1, 0.01)], mid=(5, 5, 1)))
        bc = rbox(f"backc{s}", (x0, 0.09, 0.445), (x1, 0.255, 0.8), 0.06, fab,
                  puff=[(1, -1, 0.035), (2, 1, 0.012)], mid=(5, 1, 4))
        sh = Matrix.Identity(4)
        sh[1][2] = 0.16                                  #위쪽이 뒤로 기우는 전단
        bc.data.transform(T((0, -0.445 * 0.16, 0)) @ sh)
        P.append(bc)

    pl = rbox("pillow", (-0.2, -0.045, -0.2), (0.2, 0.045, 0.2), 0.04, fab2,
              puff=[(1, -1, 0.045), (1, 1, 0.045)], mid=(5, 1, 5))
    pl.data.transform(T((-0.49, -0.02, 0.655)) @ RZ(14) @ Matrix.Rotation(math.radians(-22), 4, "X"))
    P.append(pl)
    return P, None


# ------------------------------------------------------------------ PCDesk 1.55 x 0.70 x 0.75
def build_pcdesk():
    wood = fm.pbr("P_PCDesk_Wood", "wood", (0.5, 0.31, 0.16), color2=(0.4, 0.24, 0.12), scale=1.2, wear=0.25, grime=0.35, edge=0.002, axis="X")
    steel = fm.pbr("P_PCDesk_Frame", "painted", (0.028, 0.028, 0.032), color2=(0.45, 0.45, 0.46), rough=0.5,
                  wear=0.35, grime=0.3, edge=0.002)
    met = fm.pbr("P_PCDesk_Metal", "metal", (0.55, 0.55, 0.56), rough=0.32, wear=0.2, grime=0.3, edge=0.001)
    pla = fm.pbr("P_PCDesk_Plastic", "plastic", (0.03, 0.03, 0.03), rough=0.45, wear=0.1, grime=0.3, edge=0.001)
    P = [box("top", (-0.775, -0.35, 0.72), (0.775, 0.35, 0.75), wood, 0.004, 3)]

    for s in (-1, 1):
        x0, x1 = sorted((s * 0.695, s * 0.735))
        P.append(box(f"foot{s}", (x0, -0.33, 0.008), (x1, 0.33, 0.048), steel, 0.004))
        P.append(box(f"rail{s}", (x0, -0.33, 0.68), (x1, 0.33, 0.72), steel, 0.004))

        for j, y in enumerate((-0.31, 0.27)):
            P.append(box(f"leg{s}{j}", (x0, y, 0.048), (x1, y + 0.04, 0.68), steel, 0.004))
            P.append(cyl(f"pad{s}{j}", 0.016, 0.018, 0.008, ((x0 + x1) / 2, y + 0.02, 0.004), pla, segs=16))

    P.append(box("stretcher", (-0.695, 0.285, 0.42), (0.695, 0.305, 0.56), steel, 0.003))
    P.append(box("stretcher2", (-0.695, 0.27, 0.69), (0.695, 0.31, 0.72), steel, 0.003))

    #서랍장(오른쪽 상판 밑)
    P.append(box("carcass", (0.25, -0.29, 0.2), (0.68, 0.27, 0.72), wood, 0.002))

    for i, (z0, z1) in enumerate(((0.205, 0.39), (0.39, 0.555), (0.555, 0.715))):
        w, h = 0.426, z1 - z0 - 0.005
        M = T((0.465, -0.31, z0 + 0.0025))
        P.append(panel(f"drawer{i}", w, h, 0.02, 0.0, 0.0, wood, bev=0.002))
        P[-1].data.transform(M)
        P.append(pull(f"dpull{i}", 0.14, False, met, M @ T((0, 0, h / 2))))

    #케이블 구멍 캡
    P.append(cyl("grommet", 0.032, 0.03, 0.005, (-0.55, 0.24, 0.7525), pla, segs=24))
    P.append(cyl("grommet_in", 0.02, 0.02, 0.002, (-0.55, 0.24, 0.756), pla, segs=24))
    return P, None


# ------------------------------------------------------------------ AquariumStand 1.60 x 0.65 x 0.75
def build_aquariumstand():
    wood = fm.pbr("P_AqStand_Wood", "wood", (0.16, 0.085, 0.045), color2=(0.115, 0.058, 0.03), scale=1.2, wear=0.3, grime=0.4, edge=0.002, axis="X")
    woodv = fm.pbr("P_AqStand_WoodV", "wood", (0.17, 0.09, 0.048), color2=(0.12, 0.062, 0.032), scale=1.2, wear=0.3, grime=0.4, edge=0.002, axis="Z")
    met = fm.pbr("P_AqStand_Metal", "metal", (0.5, 0.36, 0.16), rough=0.38, wear=0.3, grime=0.4, edge=0.001)
    d2 = 0.325                                           #깊이의 절반. 폭 150 cm 수조의 실물 깊이(60 cm)를 받침 안에 얹음
    P = [box("plinth", (-0.78, 0.075 - d2, 0.0), (0.78, d2 - 0.01, 0.08), woodv, 0.003, 3),
         box("carcass", (-0.8, 0.045 - d2, 0.08), (0.8, d2, 0.71), woodv, 0.003, 3),
         box("apron", (-0.8, 0.02 - d2, 0.692), (0.8, 0.045 - d2, 0.71), wood, 0.003, 3),
         box("top", (-0.8, -d2, 0.71), (0.8, d2, 0.75), wood, 0.005, 3)]
    n, span = 4, 1.58
    w = span / n

    for i in range(n):
        cx = -span / 2 + w * (i + 0.5)
        M = T((cx, 0.025 - d2, 0.1))
        d = panel(f"door{i}", w - 0.004, 0.588, 0.02, 0.055, 0.006, woodv, bev=0.002)
        d.data.transform(M)
        P.append(d)
        side = 1 if i % 2 == 0 else -1                   #짝을 이룬 문의 맞닿는 쪽
        P.append(cyl(f"knob{i}", 0.015, 0.011, 0.024, (cx + side * (w / 2 - 0.045), 0.013 - d2, 0.56), met,
                     axis="Y", segs=24))
    return P, None


# ------------------------------------------------------------------ WoodStove 0.55 x 0.55, 연통 2.5 m
def build_woodstove():
    iron = fm.pbr("P_Stove_Iron", "painted", (0.022, 0.022, 0.024), color2=(0.2, 0.19, 0.18), rough=0.62,
                 scale=2.0, wear=0.3, grime=0.3, edge=0.003, bump=0.6)
    pipe = fm.pbr("P_Stove_Pipe", "painted", (0.03, 0.03, 0.032), color2=(0.3, 0.3, 0.3), rough=0.5,
                 wear=0.2, grime=0.3, edge=0.002)
    glass = fm.pbr("P_Stove_Glass", "ceramic", (0.012, 0.01, 0.008), rough=0.1, grime=0.6, edge=0.001, bump=0.05)
    met = fm.pbr("P_Stove_Metal", "metal", (0.5, 0.5, 0.5), rough=0.3, wear=0.3, grime=0.4, edge=0.001)
    stone = fm.pbr("P_Stove_Stone", "stone", (0.1, 0.1, 0.105), scale=2.0, grime=0.4, edge=0.003)
    P = [box("pad", (-0.275, -0.275, 0.0), (0.275, 0.275, 0.025), stone, 0.004)]

    for i, (x, y) in enumerate(((-0.17, -0.11), (0.17, -0.11), (-0.17, 0.14), (0.17, 0.14))):
        P.append(cyl(f"leg{i}", 0.016, 0.03, 0.14, (x, y, 0.095), iron, segs=12))

    P += [box("skirt", (-0.235, -0.185, 0.16), (0.235, 0.205, 0.19), iron, 0.006),
          box("body", (-0.22, -0.17, 0.19), (0.22, 0.19, 0.66), iron, 0.012, 3),
          box("topplate", (-0.24, -0.2, 0.66), (0.24, 0.21, 0.69), iron, 0.006, 3),
          box("ashlip", (-0.2, -0.255, 0.19), (0.2, -0.17, 0.204), iron, 0.003)]

    door = panel("door", 0.34, 0.34, 0.028, 0.045, 0.012, iron, glass, bev=0.003)
    door.data.transform(T((0, -0.198, 0.27)))
    P.append(door)
    P.append(pull("handle", 0.13, True, met, T((0.148, -0.198, 0.44)), r=0.008, off=0.035))

    for i, z in enumerate((0.33, 0.55)):
        P.append(cyl(f"hinge{i}", 0.009, 0.009, 0.05, (-0.178, -0.19, z), iron, segs=12))

    P.append(box("vent", (-0.1, -0.182, 0.212), (0.1, -0.17, 0.25), iron, 0.002))
    P.append(cyl("ventknob", 0.012, 0.009, 0.02, (0.04, -0.19, 0.231), met, axis="Y", segs=12))

    for s in (-1, 1):
        for j in range(5):
            y = -0.11 + j * 0.06
            x0, x1 = sorted((s * 0.22, s * 0.233))
            P.append(box(f"rib{s}{j}", (x0, y, 0.24), (x1, y + 0.022, 0.61), iron, 0.003))

    P.append(cyl("cookdisc", 0.075, 0.075, 0.006, (0, -0.105, 0.692), iron, segs=32, bev=0.002))
    P.append(cyl("cookdisc_in", 0.03, 0.03, 0.004, (0, -0.105, 0.696), iron, segs=24))
    #연통
    P.append(cyl("collar", 0.09, 0.082, 0.05, (0, 0.09, 0.715), iron, segs=32))
    P.append(cyl("flue", 0.075, 0.075, 1.77, (0, 0.09, 1.615), pipe, segs=32))

    for i, z in enumerate((1.3, 1.9)):
        P.append(cyl(f"joint{i}", 0.078, 0.078, 0.022, (0, 0.09, z), pipe, segs=32))

    P.append(cyl("ceilplate", 0.14, 0.13, 0.012, (0, 0.09, 2.494), pipe, segs=32))
    return P, [((-0.275, -0.275, 0.0), (0.275, 0.275, 0.72)), ((-0.08, 0.01, 0.72), (0.08, 0.17, 2.5))]


# ------------------------------------------------------------------ KitchenCounter (집 좌표, 원점 = 3.65, 0.25)
def build_kitchencounter():
    paint = fm.pbr("P_Kit_Paint", "painted", (0.25, 0.32, 0.24), rough=0.5, wear=0.0, grime=0.4, edge=0.002)
    kick = fm.pbr("P_Kit_Kick", "painted", (0.04, 0.045, 0.04), rough=0.6, wear=0.0, grime=0.4, edge=0.002)
    topx = fm.pbr("P_Kit_TopX", "wood", (0.5, 0.3, 0.14), color2=(0.39, 0.225, 0.1), scale=1.4, wear=0.25, grime=0.3, edge=0.003, axis="X")
    topy = fm.pbr("P_Kit_TopY", "wood", (0.5, 0.3, 0.14), color2=(0.39, 0.225, 0.1), scale=1.4, wear=0.25, grime=0.3, edge=0.003, axis="Y")
    steel = fm.pbr("P_Kit_Steel", "metal", (0.6, 0.6, 0.61), rough=0.3, wear=0.2, grime=0.35, edge=0.002)
    dark = fm.pbr("P_Kit_Dark", "metal", (0.1, 0.075, 0.05), rough=0.4, wear=0.3, grime=0.3, edge=0.001)
    iron = fm.pbr("P_Kit_Iron", "painted", (0.02, 0.02, 0.022), color2=(0.2, 0.2, 0.2), rough=0.65, scale=2.0,
                 wear=0.3, grime=0.3, edge=0.002)
    P = [box("kickS", (-0.05, -0.05, 0.0), (1.95, 0.52, 0.1), kick),
         box("kickW", (-0.05, 0.52, 0.0), (0.52, 2.15, 0.1), kick)]

    #몸통과 상판, 싱크 자리 뚫기 (볼 0.50 x 0.38, 주방 창 중심 x 1.15)
    cs = box("carcS", (-0.05, -0.05, 0.1), (1.95, 0.57, 0.86), paint)
    cut(cs, (0.89, 0.1, 0.69), (1.41, 0.5, 1.0))
    k.bevel(cs, 0.002, 2)
    ts = box("topS", (-0.05, -0.05, 0.86), (1.95, 0.6, 0.9), topx)
    cut(ts, (0.896, 0.106, 0.8), (1.404, 0.494, 1.0))
    k.bevel(ts, 0.004, 3)
    P += [cs, ts,
          box("carcW", (-0.05, 0.57, 0.1), (0.57, 2.15, 0.86), paint, 0.002),
          box("topW", (-0.05, 0.6, 0.86), (0.6, 2.15, 0.9), topy, 0.004, 3)]

    P.append(basin("basin", (0.9, 0.11, 0.7), (1.4, 0.49, 0.9), steel))
    fl = box("flange", (0.884, 0.094, 0.9), (1.416, 0.506, 0.904), steel)
    cut(fl, (0.9, 0.11, 0.8), (1.4, 0.49, 1.0))
    P.append(fl)
    P.append(cyl("drain", 0.032, 0.032, 0.004, (1.15, 0.3, 0.702), steel, segs=24))
    P.append(cyl("drain_in", 0.02, 0.02, 0.003, (1.15, 0.3, 0.7045), dark, segs=16))

    #수전
    P.append(cyl("faucet_base", 0.025, 0.02, 0.04, (1.15, 0.058, 0.92), steel, segs=24))
    pts = [(1.15, 0.058, 0.93), (1.15, 0.058, 1.16)]
    pts += [(1.15, 0.138 + 0.08 * math.cos(math.radians(a)), 1.16 + 0.08 * math.sin(math.radians(a)))
            for a in range(165, -41, -15)]
    P.append(tube("faucet_neck", pts, 0.011, steel))
    P.append(cyl("faucet_lever", 0.006, 0.005, 0.07, (1.19, 0.058, 0.925), steel, axis="X", segs=12))

    #문짝·서랍: run S = 남쪽 줄(앞면 +Y), W = 서쪽 줄(앞면 +X)
    def front(name, a0, a1, z0, z1, run, handle="v", hside=1):
        w, h = a1 - a0 - 0.004, z1 - z0 - 0.004
        inset = 0.05 if w > 0.2 else 0.0

        if run == "S":
            M = T(((a0 + a1) / 2, 0.59, z0 + 0.002)) @ RZ(180)
            sx = -hside
        else:
            M = T((0.59, (a0 + a1) / 2, z0 + 0.002)) @ RZ(90)
            sx = hside

        d = panel(name, w, h, 0.02, inset, 0.005, paint)
        d.data.transform(M)
        P.append(d)

        if handle == "v":
            P.append(pull(name + "_h", 0.13, True, dark, M @ T((sx * (w / 2 - 0.035), 0, h - 0.11))))
        elif handle == "h":
            P.append(pull(name + "_h", 0.13, False, dark, M @ T((0, 0, h / 2))))

    front("S_fill", 0.6, 0.75, 0.12, 0.85, "S", None)
    front("S_d1", 0.75, 1.15, 0.12, 0.85, "S", "v", 1)
    front("S_d2", 1.15, 1.55, 0.12, 0.85, "S", "v", -1)
    front("S_dr1", 1.55, 1.95, 0.12, 0.4, "S", "h")
    front("S_dr2", 1.55, 1.95, 0.4, 0.64, "S", "h")
    front("S_dr3", 1.55, 1.95, 0.64, 0.85, "S", "h")
    front("W_fill", 0.6, 0.7, 0.12, 0.85, "W", None)
    front("W_d1", 0.7, 1.05, 0.12, 0.85, "W", "v", 1)
    front("W_dr", 1.05, 1.65, 0.69, 0.85, "W", "h")
    front("W_d2", 1.05, 1.35, 0.12, 0.69, "W", "v", 1)
    front("W_d3", 1.35, 1.65, 0.12, 0.69, "W", "v", -1)
    front("W_d4", 1.65, 2.15, 0.12, 0.85, "W", "v", -1)

    #2구 가스 화구 (서쪽 줄, 중심 y 1.35)
    P.append(box("hob", (0.05, 1.07, 0.9), (0.55, 1.63, 0.907), steel, 0.002))

    for i, y in enumerate((1.21, 1.49)):
        x = 0.26
        P.append(cyl(f"burner{i}", 0.058, 0.05, 0.012, (x, y, 0.913), steel, segs=32))
        P.append(cyl(f"cap{i}", 0.04, 0.036, 0.008, (x, y, 0.923), iron, segs=32))
        g0, hw = 0.926, 0.11

        for j, (dx, dy) in enumerate(((1, 0), (0, 1))):
            for s in (-1, 0, 1):                         #바깥 틀 두 개 + 가운데 살
                cx, cy = x + s * hw * dy, y + s * hw * dx
                lo = (cx - (hw if dx else 0.005), cy - (hw if dy else 0.005), g0)
                hi = (cx + (hw if dx else 0.005), cy + (hw if dy else 0.005), 0.938 - 0.0005 * j)
                P.append(box(f"grate{i}{j}{s}", lo, hi, iron))

        for j, (sx, sy) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
            px, py = x + sx * hw, y + sy * hw
            P.append(box(f"post{i}{j}", (px - 0.006, py - 0.006, 0.907), (px + 0.006, py + 0.006, g0), iron))

    for i, y in enumerate((1.28, 1.42)):
        P.append(cyl(f"knob{i}", 0.018, 0.015, 0.022, (0.49, y, 0.918), iron, segs=20))
        P.append(box(f"knobmark{i}", (0.476, y - 0.002, 0.929), (0.504, y + 0.002, 0.932), steel))

    return P, [((-0.05, -0.05, 0.0), (1.95, 0.6, 0.9)), ((-0.05, 0.6, 0.0), (0.6, 2.15, 0.9))]


# ------------------------------------------------------------------ Fridge 0.60 x 0.70 x 1.75
def build_fridge():
    paint = fm.pbr("P_Fridge_Paint", "painted", (0.7, 0.66, 0.55), color2=(0.5, 0.5, 0.5), rough=0.35,
                  wear=0.12, grime=0.35, edge=0.003)
    rub = fm.pbr("P_Fridge_Rubber", "rubber", (0.05, 0.05, 0.05), grime=0.3, edge=0.001)
    met = fm.pbr("P_Fridge_Metal", "metal", (0.62, 0.62, 0.63), rough=0.28, wear=0.2, grime=0.35, edge=0.001)
    P = [box("body", (-0.3, -0.236, 0.03), (0.3, 0.35, 1.75), paint, 0.012, 4),
         box("gasket", (-0.288, -0.246, 0.07), (0.288, -0.236, 1.735), rub),
         box("door_fr", (-0.298, -0.298, 0.06), (0.298, -0.246, 1.262), paint, 0.016, 4),
         box("door_fz", (-0.298, -0.298, 1.27), (0.298, -0.246, 1.745), paint, 0.016, 4),
         box("grille", (-0.28, -0.25, 0.0), (0.28, 0.33, 0.05), rub)]

    P.append(pull("h_fr", 0.38, True, met, T((-0.245, -0.298, 1.0)), r=0.011, off=0.04))
    P.append(pull("h_fz", 0.2, True, met, T((-0.245, -0.298, 1.42)), r=0.011, off=0.04))

    for i, z in enumerate((1.735, 1.262, 0.05)):
        P.append(box(f"hinge{i}", (0.25, -0.293, z), (0.296, -0.223, z + 0.012), met, 0.002))

    P.append(box("badge", (-0.04, -0.301, 1.66), (0.04, -0.297, 1.682), met, 0.001))
    return P, None


BUILDERS = {"Sofa": (build_sofa, (0.75, -1.0, 0.55)), "PCDesk": (build_pcdesk, (0.75, -1.0, 0.55)),
            "AquariumStand": (build_aquariumstand, (0.75, -1.0, 0.55)),
            "WoodStove": (build_woodstove, (0.75, -1.0, 0.3)),
            "KitchenCounter": (build_kitchencounter, (1.0, 0.9, 0.7)), "Fridge": (build_fridge, (0.75, -1.0, 0.3))}


def reset():
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)

    for c in list(bpy.data.collections):
        bpy.data.collections.remove(c)

    for blk in (bpy.data.meshes, bpy.data.materials, bpy.data.images, bpy.data.curves):
        for d in list(blk):
            if d.users == 0:
                blk.remove(d)


def make(name, do_bake=True):
    fn, view = BUILDERS[name]
    reset()
    k.setup_scene()
    res = fn()
    parts, ucx_boxes = res[0], res[1]
    glow = list(res[2]) if len(res) > 2 else []          #굽지 않고 별도 슬롯으로 붙이는 발광 파트

    for g in glow:
        g.hide_render = True

    obj = k.join(parts, name)
    k.link(obj, name)
    ws = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    mn = Vector((min(v[i] for v in ws) for i in range(3)))
    mx = Vector((max(v[i] for v in ws) for i in range(3)))
    off = Vector(((mn.x + mx.x) / 2, (mn.y + mx.y) / 2, mn.z))
    print(f"BOUNDS {name}: min {tuple(round(v, 4) for v in mn)} max {tuple(round(v, 4) for v in mx)} "
          f"pivot {tuple(round(v, 4) for v in off)}")
    k.finalize(obj)
    k.cull(obj, ground=name not in NOCOL)             #매달린 전등은 밑면이 보이므로 바닥면 유지
    k.stats([name], budget="prop")

    if do_bake:
        fm.scan_layers(obj)

        if name in UNWRAP:
            UNWRAP[name](obj)

        k.bake(obj, size=SIZE.get(name, 2048), keep_uv=name in UNWRAP)
        fm.drop_layers(obj)

    if glow:
        for g in glow:
            g.hide_render = False
            g.data.transform(T(-off))

        obj = k.join([obj] + glow, name)

    if name in NOCOL:
        boxes = []
    elif ucx_boxes:
        boxes = [(Vector(lo) - off, Vector(hi) - off) for lo, hi in ucx_boxes]

        for i, (lo, hi) in enumerate(boxes):
            ucx(name, i, lo, hi)
    else:
        k.collision_box(obj)
        boxes = [(mn - off, mx - off)]

    #UE에서 단순 콜리전을 직접 넣을 때 쓰는 값 (피벗 기준 m)
    data = json.load(open(COLLISION_JSON)) if os.path.exists(COLLISION_JSON) else {}
    data[name] = {"size": [round(v, 4) for v in (mx - mn)],
                  "boxes": [[[round(v, 4) for v in lo], [round(v, 4) for v in hi]] for lo, hi in boxes]}
    json.dump(data, open(COLLISION_JSON, "w"), indent=1, sort_keys=True)

    if do_bake:
        k.export(name)

    k.studio()
    k.frame([obj], direction=view)
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = 960, 720
    os.makedirs(PREVIEW_DIR, exist_ok=True)
    sc.render.filepath = f"{PREVIEW_DIR}/{name}.png"
    bpy.ops.render.render(write_still=True)

    if do_bake:
        bpy.ops.wm.save_mainfile()

    print(f"DONE {name}")


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    names = [a for a in argv if not a.startswith("--")] or list(BUILDERS)

    for n in names:
        make(n, "--nobake" not in argv)
