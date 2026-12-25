"""거실 외 가구·식탁·전등·야외 벤치 빌드 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/furniture_rest.py -- [에셋 이름...] [--nobake]

에셋: RecordDesk Armchair Bookshelf Bed Nightstand Wardrobe Workbench Stool Shelf Bathtub Toilet Vanity
      PCChair KitchenIsland CeilingLight PendantLight GardenBench (생략하면 전부)
헬퍼와 make()는 furniture_living.py 것을 쓴다. 가구 정면은 -Y, 피벗은 바운드 바닥 중앙.
전등은 발광 파트를 굽지 않고 `M_Glow` 슬롯으로 따로 붙인다(피벗이 맨 아래라 UE에서는 천장 높이 - 전등 높이에 둔다).
"""
import bpy, bmesh, math, os, random, sys
from mathutils import Vector, Matrix

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_living as fl
import furniture_mats as fm
from furniture_living import k, T, RZ, box, cyl, rbox, panel, pull, tube, cut, basin, new_obj

VIEW = (0.75, -1.0, 0.55)
SIZE_BOOK = fl.SIZE.get("Bookshelf", 2048)


def RX(deg):
    return Matrix.Rotation(math.radians(deg), 4, "X")


def RY(deg):
    return Matrix.Rotation(math.radians(deg), 4, "Y")


def dome(name, r, h, loc, mat):
    """아래로 볼록한 반구. loc = 열린 테두리 중심"""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=24, v_segments=12, radius=r)
    bmesh.ops.bisect_plane(bm, geom=bm.verts[:] + bm.edges[:] + bm.faces[:], dist=1e-6,
                           plane_co=(0, 0, 0), plane_no=(0, 0, 1), clear_outer=True)

    for v in bm.verts:
        v.co = Vector((v.co.x, v.co.y, v.co.z * h / r)) + Vector(loc)

    o = new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 80)
    return o


def walnut(name, axis="X"):
    return fm.pbr(name, "wood", (0.2, 0.105, 0.055), color2=(0.15, 0.075, 0.04), scale=1.2, wear=0.3, grime=0.4,
                 edge=0.002, axis=axis)


def oak(name, axis="X"):
    return fm.pbr(name, "wood", (0.5, 0.31, 0.16), color2=(0.4, 0.24, 0.12), scale=1.2, wear=0.25, grime=0.35,
                 edge=0.002, axis=axis)


def brass(name):
    return fm.pbr(name, "metal", (0.5, 0.36, 0.16), rough=0.38, wear=0.3, grime=0.4, edge=0.001)


def chrome(name):
    return fm.pbr(name, "metal", (0.62, 0.62, 0.63), rough=0.25, wear=0.15, grime=0.3, edge=0.001)


def white(name):
    return fm.pbr(name, "ceramic", (0.82, 0.81, 0.78), rough=0.18, grime=0.3, edge=0.004)


# ------------------------------------------------------------------ RecordDesk 2.20 x 1.13 x 0.75 (깊이 1.5배)
def build_recorddesk():
    wx, wz, met = walnut("P_RDesk_Wood"), walnut("P_RDesk_WoodV", "Z"), brass("P_RDesk_Metal")
    P = [box("top", (-1.1, -0.5625, 0.71), (1.1, 0.5625, 0.75), wx, 0.005, 3),
         box("modesty", (-0.62, 0.4875, 0.34), (0.62, 0.5075, 0.71), wz, 0.002),
         box("rail", (-0.62, -0.4875, 0.66), (0.62, -0.4675, 0.71), wx, 0.002)]

    for s in (-1, 1):
        x0, x1 = sorted((s * 0.62, s * 1.07))
        cx, w = (x0 + x1) / 2, x1 - x0
        P.append(box(f"plinth{s}", (x0 + 0.02, -0.4875, 0.0), (x1 - 0.02, 0.5075, 0.07), wz, 0.002))
        P.append(box(f"ped{s}", (x0, -0.5175, 0.07), (x1, 0.5325, 0.71), wz, 0.003, 3))

        if s < 0:                                        #왼쪽: 문 하나
            M = T((cx, -0.5375, 0.08))
            d = panel("door", w - 0.006, 0.622, 0.02, 0.055, 0.006, wz, bev=0.002)
            d.data.transform(M)
            P += [d, cyl("knob", 0.014, 0.011, 0.022, (cx + w / 2 - 0.05, -0.5485, 0.55), met, axis="Y", segs=24)]
        else:                                            #오른쪽: 서랍 셋
            for i, (z0, z1) in enumerate(((0.08, 0.31), (0.31, 0.52), (0.52, 0.705))):
                h = z1 - z0 - 0.005
                M = T((cx, -0.5375, z0 + 0.0025))
                d = panel(f"drawer{i}", w - 0.006, h, 0.02, 0.0, 0.0, wx, bev=0.002)
                d.data.transform(M)
                P += [d, pull(f"dpull{i}", 0.12, False, met, M @ T((0, 0, h / 2)))]

    return P, None


# ------------------------------------------------------------------ Armchair 0.80 x 0.80 x 0.85
def build_armchair():
    fab = fm.pbr("P_Arm_Fabric", "fabric", (0.2, 0.26, 0.2), scale=0.35, grime=0.35, edge=0.004, bump=0.3)
    wood = walnut("P_Arm_Wood", "Z")
    P = []

    for i, (x, y) in enumerate(((-0.33, -0.31), (0.33, -0.31), (-0.33, 0.33), (0.33, 0.33))):
        P.append(cyl(f"leg{i}", 0.016, 0.027, 0.15, (x, y, 0.075), wood, segs=24))

    P.append(rbox("base", (-0.31, -0.37, 0.15), (0.31, 0.4, 0.3), 0.03, fab, mid=(3, 3, 1)))

    for s in (-1, 1):
        lo, hi = (min(s * 0.29, s * 0.4), -0.385, 0.15), (max(s * 0.29, s * 0.4), 0.4, 0.6)
        P.append(rbox(f"arm{s}", lo, hi, 0.05, fab, mid=(1, 5, 4)))

    P.append(rbox("back", (-0.31, 0.25, 0.28), (0.31, 0.4, 0.85), 0.055, fab, mid=(4, 1, 4)))
    P.append(rbox("seat", (-0.288, -0.375, 0.29), (0.288, 0.27, 0.45), 0.045, fab,
                  puff=[(2, 1, 0.022), (1, -1, 0.01)], mid=(4, 5, 1)))
    bc = rbox("backc", (-0.288, 0.09, 0.445), (0.288, 0.255, 0.83), 0.06, fab,
              puff=[(1, -1, 0.035), (2, 1, 0.012)], mid=(4, 1, 4))
    sh = Matrix.Identity(4)
    sh[1][2] = 0.16
    bc.data.transform(T((0, -0.445 * 0.16, 0)) @ sh)
    P.append(bc)
    return P, None


# ------------------------------------------------------------------ Bookshelf 2.00 x 0.35 x 1.90
def build_bookshelf():
    wx, wz = walnut("P_Book_Wood"), walnut("P_Book_WoodV", "Z")
    cols = [(0.32, 0.07, 0.05), (0.07, 0.16, 0.24), (0.1, 0.22, 0.12), (0.55, 0.42, 0.2), (0.06, 0.06, 0.07),
            (0.6, 0.55, 0.45)]
    bm_ = [fm.pbr(f"P_Book_C{i}", "painted", c, rough=0.7, wear=0.0, grime=0.35, edge=0.0015) for i, c in enumerate(cols)]
    P = [box("plinth", (-0.98, -0.14, 0.0), (0.98, 0.175, 0.08), wz, 0.002),
         box("backpanel", (-0.98, 0.155, 0.08), (0.98, 0.175, 1.88), wz),
         box("top", (-1.0, -0.175, 1.86), (1.0, 0.175, 1.9), wx, 0.004, 3)]
    xs = (-1.0, -0.345, 0.32, 0.975)

    for i, x in enumerate(xs):
        P.append(box(f"side{i}", (x, -0.165, 0.08), (x + 0.025, 0.175, 1.86), wz, 0.002))

    zs = (0.08, 0.47, 0.83, 1.19, 1.55)
    rnd = random.Random(7)
    records, extra = (3, 0), (4, 0)                      #레코드 칸막이(record_props.py의 SHELF_AT)가 들어갈 빈칸, 대신 책을 채우는 칸
    rnd_extra = random.Random(11)                        #다른 칸의 책이 바뀌지 않도록 난수를 따로 씀

    for j, z in enumerate(zs):
        P.append(box(f"shelf{j}", (-0.975, -0.16, z), (0.975, 0.155, z + 0.025), wx, 0.0015))
        room = (zs[j + 1] if j + 1 < len(zs) else 1.86) - z - 0.025

        for b in range(3):
            x, x1 = xs[b] + 0.03, xs[b + 1] - 0.005
            skip = rnd.random() < 0.2                    #칸 일부는 비워 둠
            fill = x + (x1 - x) * rnd.uniform(0.55, 1.0)
            r = rnd

            if (j, b) == extra:
                r, skip, fill = rnd_extra, False, x + (x1 - x) * 0.93

            while not skip and x < fill - 0.05:
                t = r.uniform(0.02, 0.048)
                h = min(room - 0.02, r.uniform(0.2, 0.3))
                d = r.uniform(0.17, 0.23)
                y0 = -0.13 + r.uniform(0.0, 0.02)
                mat = r.choice(bm_)

                if (j, b) != records:
                    P.append(box(f"bk{j}{b}{len(P)}", (x, y0, z + 0.025), (x + t, y0 + d, z + 0.025 + h), mat))

                x += t + 0.0015

    return P, None


#면 종류마다 글자·나뭇결이 필요한 만큼 텍셀을 나눔 (나무 = 1)
BOOK_UV = {"spine": 3.2, "top": 1.3, "side": 1.0, "hidden": 0.3, "back": 0.12}


def unwrap_bookshelf(obj):
    """책등에 텍셀을 몰아 준 UV. 옆 책에 가린 옆면과 벽 쪽 뒷면은 작게 넣음"""
    from mathutils.bvhtree import BVHTree
    k.unwrap(obj)
    me = obj.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.faces.ensure_lookup_table()
    uv = bm.loops.layers.uv["UVMap"]
    tree = BVHTree.FromBMesh(bm)
    back = max(v.co.y for v in bm.verts)

    def kind(f):
        n, c = f.normal, f.calc_center_median()

        if n.y > 0.9 and c.y > back - 0.03 and c.y > 0.17:
            return "back"

        if not me.materials[f.material_index].name.startswith("P_Book_C"):
            return "wood"

        if n.y < -0.9:
            return "spine"

        if n.y > 0.9:
            return "back"

        if n.z > 0.9:
            return "top"

        pts = [c.lerp(v.co, t) for v in f.verts for t in (0.3, 0.6, 0.9)] + [c]
        hit = sum(tree.ray_cast(p + n * 1e-4, n, 0.004)[0] is not None for p in pts)
        return "hidden" if hit >= 0.6 * len(pts) else "side"

    seen, count = set(), {}

    for f0 in bm.faces:
        if f0.index in seen:
            continue

        isle, stack = [], [f0]
        seen.add(f0.index)

        while stack:
            f = stack.pop()
            isle.append(f)

            for lp in f.loops:
                o = lp.link_loop_radial_next

                if o.face.index in seen:
                    continue

                if (lp[uv].uv - o.link_loop_next[uv].uv).length < 1e-5 and (lp.link_loop_next[uv].uv - o[uv].uv).length < 1e-5:
                    seen.add(o.face.index)
                    stack.append(o.face)

        kd = kind(max(isle, key=lambda f: f.calc_area()))
        s = BOOK_UV.get(kd, 1.0)
        count[kd] = count.get(kd, 0) + 1
        loops = [lp for f in isle for lp in f.loops]
        c = sum((lp[uv].uv for lp in loops), Vector((0.0, 0.0))) / len(loops)

        for lp in loops:
            lp[uv].uv = c + (lp[uv].uv - c) * s

    bm.to_mesh(me)
    bm.free()
    k._activate(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, rotate_method="CARDINAL", scale=True, margin_method="FRACTION", margin=0.0022)
    bpy.ops.object.mode_set(mode="OBJECT")
    spine = [f for f in me.polygons if me.materials[f.material_index].name.startswith("P_Book_C") and f.normal.y < -0.9]
    f = max(spine, key=lambda f: f.area)
    p, q = (me.uv_layers["UVMap"].data[i].uv for i in f.loop_indices[:2])
    a, b = (me.vertices[me.loops[i].vertex_index].co for i in f.loop_indices[:2])
    print(f"BOOKUV {count} 책등 {(p - q).length * SIZE_BOOK / (a - b).length / 1000:.2f} px/mm")


# ------------------------------------------------------------------ Bed 1.50 x 2.05 x 1.00 (머리 +Y)
def build_bed():
    wx, wz = oak("P_Bed_Wood"), oak("P_Bed_WoodV", "Z")
    wy = oak("P_Bed_WoodY", "Y")
    sheet = fm.pbr("P_Bed_Sheet", "fabric", (0.75, 0.73, 0.68), scale=0.3, grime=0.2, edge=0.004, bump=0.2)
    duvet = fm.pbr("P_Bed_Duvet", "fabric", (0.2, 0.27, 0.33), scale=0.3, grime=0.25, edge=0.004, bump=0.3)
    P = [box("head", (-0.75, 0.97, 0.0), (0.75, 1.025, 1.0), wx, 0.006, 3),
         box("headcap", (-0.76, 0.955, 0.985), (0.76, 1.025, 1.0), wx, 0.004),
         box("foot", (-0.75, -1.025, 0.0), (0.75, -0.985, 0.42), wx, 0.006, 3)]

    for s in (-1, 1):
        x0, x1 = sorted((s * 0.71, s * 0.75))
        P.append(box(f"rail{s}", (x0, -0.985, 0.17), (x1, 0.97, 0.36), wy, 0.004))

    P.append(box("slats", (-0.71, -0.985, 0.25), (0.71, 0.97, 0.28), wy))
    P.append(rbox("mattress", (-0.705, -0.98, 0.28), (0.705, 0.965, 0.5), 0.05, sheet, mid=(4, 6, 1)))
    P.append(rbox("duvet", (-0.74, -1.0, 0.36), (0.74, 0.35, 0.56), 0.06, duvet,
                  puff=[(2, 1, 0.025)], mid=(6, 6, 1)))
    P.append(rbox("fold", (-0.74, 0.3, 0.5), (0.74, 0.5, 0.585), 0.04, sheet, mid=(6, 1, 1)))

    for s in (-1, 1):
        x0, x1 = sorted((s * 0.06, s * 0.66))
        pl = rbox(f"pillow{s}", (x0, 0.55, 0.5), (x1, 0.93, 0.63), 0.055, sheet,
                  puff=[(2, 1, 0.03)], mid=(5, 4, 1))
        P.append(pl)

    return P, [((-0.75, -1.025, 0.0), (0.75, 1.025, 0.56)), ((-0.75, 0.955, 0.56), (0.75, 1.025, 1.0))]


# ------------------------------------------------------------------ Nightstand 0.45 x 0.40 x 0.52
def build_nightstand():
    wx, wz, met = oak("P_Night_Wood"), oak("P_Night_WoodV", "Z"), brass("P_Night_Metal")
    P = [box("top", (-0.225, -0.2, 0.495), (0.225, 0.2, 0.52), wx, 0.004, 3),
         box("bottom", (-0.21, -0.185, 0.15), (0.21, 0.19, 0.17), wx, 0.002),
         box("backp", (-0.21, 0.175, 0.17), (0.21, 0.19, 0.495), wz)]

    for s in (-1, 1):
        x0, x1 = sorted((s * 0.195, s * 0.215))
        P.append(box(f"side{s}", (x0, -0.185, 0.15), (x1, 0.19, 0.495), wz, 0.002))

        for j, y in enumerate((-0.16, 0.16)):
            P.append(cyl(f"leg{s}{j}", 0.012, 0.02, 0.15, (s * 0.18, y, 0.075), wz, segs=16))

    P.append(box("divider", (-0.195, -0.185, 0.34), (0.195, 0.175, 0.355), wx))
    M = T((0, -0.195, 0.358))
    d = panel("drawer", 0.386, 0.134, 0.02, 0.0, 0.0, wx, bev=0.002)
    d.data.transform(M)
    P += [d, cyl("knob", 0.013, 0.01, 0.02, (0, -0.205, 0.425), met, axis="Y", segs=24)]
    return P, None


# ------------------------------------------------------------------ Wardrobe 1.00 x 0.58 x 1.95
def build_wardrobe():
    wx, wz, met = oak("P_Ward_Wood"), oak("P_Ward_WoodV", "Z"), brass("P_Ward_Metal")
    P = [box("plinth", (-0.48, -0.24, 0.0), (0.48, 0.28, 0.09), wz, 0.002),
         box("carcass", (-0.49, -0.265, 0.09), (0.49, 0.29, 1.9), wz, 0.003, 3),
         box("crown", (-0.5, -0.29, 1.9), (0.5, 0.29, 1.95), wx, 0.006, 3)]

    for s in (-1, 1):
        M = T((s * 0.2435, -0.287, 0.1))
        d = panel(f"door{s}", 0.483, 1.79, 0.022, 0.06, 0.006, wz, bev=0.002)
        d.data.transform(M)
        P += [d, pull(f"pull{s}", 0.3, True, met, M @ T((-s * 0.2, 0, 0.95)), r=0.007, off=0.03)]

    return P, None


# ------------------------------------------------------------------ Workbench 1.90 x 0.65 x 0.85
def build_workbench():
    wx, wz = oak("P_Bench_Wood"), oak("P_Bench_WoodV", "Z")
    wy = oak("P_Bench_WoodY", "Y")
    steel = fm.pbr("P_Bench_Steel", "painted", (0.03, 0.03, 0.034), color2=(0.45, 0.45, 0.46), rough=0.5, wear=0.4,
                  grime=0.35, edge=0.002)
    P = [box("top", (-0.95, -0.325, 0.79), (0.95, 0.325, 0.85), wx, 0.006, 3),
         box("shelf", (-0.86, -0.25, 0.2), (0.86, 0.25, 0.225), wx, 0.002),
         box("apronF", (-0.83, -0.27, 0.68), (0.83, -0.245, 0.79), wx, 0.002),
         box("apronB", (-0.83, 0.245, 0.68), (0.83, 0.27, 0.79), wx, 0.002)]

    for s in (-1, 1):
        for j, y in enumerate((-0.29, 0.21)):
            x0, x1 = sorted((s * 0.83, s * 0.91))
            P.append(box(f"leg{s}{j}", (x0, y, 0.0), (x1, y + 0.08, 0.79), wz, 0.004))

        x0, x1 = sorted((s * 0.84, s * 0.9))
        P.append(box(f"sideR{s}", (x0, -0.21, 0.16), (x1, 0.21, 0.24), wy, 0.003))
        P.append(box(f"sideT{s}", (x0, -0.21, 0.68), (x1, 0.21, 0.79), wy, 0.003))

    #서랍 (오른쪽)과 바이스 (왼쪽 앞)
    P.append(box("drawerbox", (0.3, -0.245, 0.62), (0.78, 0.2, 0.79), wx))
    M = T((0.54, -0.275, 0.625))
    d = panel("drawer", 0.48, 0.16, 0.02, 0.0, 0.0, wx, bev=0.002)
    d.data.transform(M)
    P += [d, pull("dpull", 0.16, False, steel, M @ T((0, 0, 0.08)), r=0.007)]
    P += [box("viseB", (-0.72, -0.335, 0.7), (-0.48, -0.325, 0.845), steel, 0.003),
          box("viseF", (-0.72, -0.395, 0.7), (-0.48, -0.37, 0.845), steel, 0.004),
          cyl("viseScrew", 0.012, 0.012, 0.06, (-0.6, -0.4, 0.76), steel, axis="Y", segs=16),
          cyl("viseBar", 0.006, 0.006, 0.16, (-0.6, -0.425, 0.76), steel, axis="X", segs=12)]
    return P, [((-0.95, -0.325, 0.0), (0.95, 0.325, 0.85))]


# ------------------------------------------------------------------ Stool 지름 0.36, 높이 0.63
def build_stool():
    wx, wz = oak("P_Stool_Wood"), oak("P_Stool_WoodV", "Z")
    steel = fm.pbr("P_Stool_Steel", "painted", (0.03, 0.03, 0.034), color2=(0.45, 0.45, 0.46), rough=0.5, wear=0.35,
                  grime=0.3, edge=0.001)
    P = [cyl("seat", 0.165, 0.17, 0.035, (0, 0, 0.6125), wx, segs=32, bev=0.006)]
    L, tilt = 0.61, 9.0

    for i in range(4):
        leg = cyl(f"leg{i}", 0.013, 0.018, L, (0, 0, -L / 2), wz, segs=16)
        leg.data.transform(RZ(45 + i * 90) @ T((0.085, 0, 0.6)) @ RY(-tilt))
        P.append(leg)

    r = 0.085 + math.sin(math.radians(tilt)) * 0.36
    ring = [(r * math.cos(math.radians(a)), r * math.sin(math.radians(a)), 0.24) for a in range(0, 361, 15)]
    P.append(tube("ring", ring, 0.007, steel))
    return P, None


# ------------------------------------------------------------------ Shelf 0.90 x 0.40 x 1.80
def build_shelf():
    wx = oak("P_Shelf_Wood")
    steel = fm.pbr("P_Shelf_Steel", "painted", (0.03, 0.03, 0.034), color2=(0.45, 0.45, 0.46), rough=0.5, wear=0.4,
                  grime=0.35, edge=0.002)
    card = fm.pbr("P_Shelf_Card", "painted", (0.42, 0.3, 0.17), rough=0.85, wear=0.0, grime=0.4, edge=0.002)
    tin = fm.pbr("P_Shelf_Tin", "painted", (0.3, 0.07, 0.05), color2=(0.5, 0.5, 0.5), rough=0.4, wear=0.3, grime=0.3,
                edge=0.002)
    P = []

    for s in (-1, 1):
        for j, y in enumerate((-0.2, 0.17)):
            x0, x1 = sorted((s * 0.42, s * 0.45))
            P.append(box(f"post{s}{j}", (x0, y, 0.0), (x1, y + 0.03, 1.8), steel, 0.002))

    for j, z in enumerate((0.12, 0.54, 0.96, 1.38, 1.76)):
        P.append(box(f"board{j}", (-0.42, -0.2, z), (0.42, 0.2, z + 0.025), wx, 0.002))
        P.append(box(f"lipF{j}", (-0.42, -0.2, z - 0.03), (0.42, -0.185, z), steel))
        P.append(box(f"lipB{j}", (-0.42, 0.185, z - 0.03), (0.42, 0.2, z), steel))

    for i, (x, w, d, h, z, m) in enumerate(((-0.38, 0.36, 0.3, 0.26, 0.145, card), (0.04, 0.3, 0.28, 0.2, 0.145, card),
                                            (-0.3, 0.4, 0.3, 0.24, 0.565, card), (0.18, 0.2, 0.2, 0.16, 0.565, tin),
                                            (-0.36, 0.22, 0.22, 0.2, 0.985, tin), (0.0, 0.36, 0.3, 0.28, 0.985, card),
                                            (-0.2, 0.34, 0.28, 0.22, 1.405, card))):
        P.append(box(f"item{i}", (x, -d / 2, z), (x + w, d / 2, z + h), m, 0.003))

    return P, None


# ------------------------------------------------------------------ Bathtub 1.70 x 0.75 x 0.56
def build_bathtub():
    cer, met = white("P_Tub_Ceramic"), chrome("P_Tub_Metal")
    tub = box("tub", (-0.85, -0.375, 0.0), (0.85, 0.375, 0.56), cer)
    cut(tub, (-0.77, -0.3, 0.14), (0.66, 0.3, 0.7))
    k.bevel(tub, 0.022, 4)
    P = [tub, cyl("drain", 0.028, 0.028, 0.004, (0.45, 0, 0.142), met, segs=24),
         cyl("overflow", 0.03, 0.03, 0.006, (0.657, 0, 0.42), met, axis="X", segs=24),
         cyl("spoutbase", 0.028, 0.022, 0.03, (0.76, 0, 0.575), met, segs=24)]
    pts = [(0.76, 0, 0.59), (0.76, 0, 0.7)] + [(0.7 + 0.06 * math.cos(math.radians(a)), 0, 0.7 + 0.06 * math.sin(math.radians(a)))
                                              for a in range(15, 181, 15)]
    P.append(tube("spout", pts, 0.012, met))

    for s in (-1, 1):
        P.append(cyl(f"tap{s}", 0.02, 0.016, 0.04, (0.76, s * 0.12, 0.58), met, segs=20))
        P.append(box(f"tapbar{s}", (0.73, s * 0.12 - 0.006, 0.6), (0.79, s * 0.12 + 0.006, 0.61), met, 0.002))

    return P, [((-0.85, -0.375, 0.0), (0.85, 0.375, 0.56))]


# ------------------------------------------------------------------ Toilet 0.40 x 0.68 x 0.78 (탱크 +Y)
def build_toilet():
    cer, met = white("P_Toilet_Ceramic"), chrome("P_Toilet_Metal")
    P = [box("tank", (-0.19, 0.16, 0.38), (0.19, 0.34, 0.75), cer, 0.018, 4),
         box("tanklid", (-0.2, 0.15, 0.75), (0.2, 0.34, 0.78), cer, 0.01, 3),
         cyl("button", 0.02, 0.02, 0.006, (0, 0.25, 0.782), met, segs=24),
         box("neck", (-0.11, 0.05, 0.0), (0.11, 0.3, 0.38), cer, 0.03, 4)]

    def oval(name, r1, r2, depth, z, sx, sy, mat, bev=0.0):
        o = cyl(name, r1, r2, depth, (0, 0, 0), mat, segs=32, bev=bev)
        S = Matrix.Diagonal((sx, sy, 1.0, 1.0))
        o.data.transform(T((0, -0.07, z)) @ S)
        return o

    P += [oval("foot", 1.0, 0.8, 0.12, 0.06, 0.13, 0.2, cer),
          oval("stem", 0.75, 1.0, 0.22, 0.26, 0.17, 0.25, cer),
          oval("rim", 1.0, 1.0, 0.04, 0.385, 0.185, 0.265, cer, 0.012),
          oval("seat", 1.0, 1.0, 0.02, 0.415, 0.19, 0.268, cer, 0.006),
          oval("lid", 1.0, 1.0, 0.018, 0.434, 0.186, 0.262, cer, 0.007)]

    for s in (-1, 1):
        P.append(cyl(f"hinge{s}", 0.012, 0.012, 0.04, (s * 0.08, 0.15, 0.43), met, axis="X", segs=16))

    return P, None


# ------------------------------------------------------------------ Vanity 0.80 x 0.48 x 0.85, 거울 상단 1.90
def build_vanity():
    paint = fm.pbr("P_Van_Paint", "painted", (0.62, 0.64, 0.6), rough=0.5, wear=0.0, grime=0.4, edge=0.002)
    kick = fm.pbr("P_Van_Kick", "painted", (0.05, 0.05, 0.05), rough=0.6, wear=0.0, grime=0.4, edge=0.002)
    cer, met = white("P_Van_Ceramic"), chrome("P_Van_Metal")
    wood = walnut("P_Van_Wood")
    mirror = fm.pbr("P_Van_Mirror", "metal", (0.85, 0.87, 0.88), rough=0.03, wear=0.0, grime=0.15, edge=0.0005)
    P = [box("kick", (-0.38, -0.17, 0.0), (0.38, 0.24, 0.1), kick),
         box("carcass", (-0.4, -0.2, 0.1), (0.4, 0.24, 0.81), paint, 0.002)]
    top = box("top", (-0.4, -0.24, 0.81), (0.4, 0.24, 0.85), cer)
    cut(top, (-0.22, -0.16, 0.7), (0.22, 0.12, 1.0))
    P += [top, basin("basin", (-0.22, -0.16, 0.7), (0.22, 0.12, 0.85), cer),
          cyl("drain", 0.022, 0.022, 0.004, (0, -0.02, 0.702), met, segs=24),
          cyl("faucet_base", 0.022, 0.018, 0.035, (0, 0.175, 0.867), met, segs=24)]
    pts = [(0, 0.175, 0.88), (0, 0.175, 0.99)] + [(0, 0.125 + 0.05 * math.cos(math.radians(a)), 0.99 + 0.05 * math.sin(math.radians(a)))
                                                  for a in range(15, 181, 15)]
    P.append(tube("faucet", pts, 0.01, met))
    P.append(cyl("lever", 0.005, 0.004, 0.06, (0.035, 0.175, 0.875), met, axis="X", segs=12))

    for s in (-1, 1):
        M = T((s * 0.199, -0.22, 0.12))
        d = panel(f"door{s}", 0.394, 0.67, 0.02, 0.05, 0.005, paint)
        d.data.transform(M)
        P += [d, pull(f"pull{s}", 0.13, True, met, M @ T((-s * 0.15, 0, 0.55)))]

    #벽 거울 (뒷면이 벽에 닿음)
    mr = panel("mirror", 0.6, 0.78, 0.022, 0.035, 0.006, wood, mirror, bev=0.002)
    mr.data.transform(T((0, 0.218, 1.12)))
    P.append(mr)
    return P, [((-0.4, -0.24, 0.0), (0.4, 0.24, 0.85)), ((-0.3, 0.218, 1.12), (0.3, 0.24, 1.9))]


# ------------------------------------------------------------------ PCChair 0.62 x 0.62 x 0.98
def build_pcchair():
    fab = fm.pbr("P_Chair_Fabric", "fabric", (0.06, 0.065, 0.075), scale=0.3, grime=0.3, edge=0.003, bump=0.3)
    pla = fm.pbr("P_Chair_Plastic", "plastic", (0.03, 0.03, 0.03), rough=0.45, wear=0.15, grime=0.3, edge=0.002)
    met = chrome("P_Chair_Metal")
    P = [cyl("hub", 0.04, 0.035, 0.07, (0, 0, 0.1), pla, segs=20),
         cyl("gas", 0.022, 0.022, 0.26, (0, 0, 0.26), met, segs=20),
         cyl("gascover", 0.032, 0.028, 0.12, (0, 0, 0.19), pla, segs=20),
         box("mech", (-0.1, -0.1, 0.39), (0.1, 0.12, 0.43), pla, 0.006)]

    for i in range(5):
        M = RZ(90 + i * 72)
        arm = box(f"arm{i}", (0.03, -0.022, 0.07), (0.3, 0.022, 0.105), pla, 0.006)
        arm.data.transform(M)
        w = cyl(f"wheel{i}", 0.027, 0.027, 0.04, (0.28, 0, 0.027), pla, axis="Y", segs=16)
        w.data.transform(M)
        st = cyl(f"stem{i}", 0.008, 0.008, 0.03, (0.28, 0, 0.06), met, segs=10)
        st.data.transform(M)
        P += [arm, w, st]

    P.append(rbox("seat", (-0.24, -0.25, 0.43), (0.24, 0.23, 0.51), 0.035, fab, puff=[(2, 1, 0.012)], mid=(4, 4, 1)))
    bk = rbox("back", (-0.23, -0.035, 0.0), (0.23, 0.035, 0.46), 0.03, fab, puff=[(1, -1, 0.02)], mid=(4, 1, 4))
    bk.data.transform(T((0, 0.24, 0.55)) @ RX(-8))
    P.append(bk)
    sp = box("spine", (-0.035, -0.012, 0.0), (0.035, 0.012, 0.36), pla, 0.004)
    sp.data.transform(T((0, 0.285, 0.41)) @ RX(-8))
    P += [sp, box("spinefoot", (-0.035, 0.1, 0.4), (0.035, 0.295, 0.425), pla, 0.004)]

    for s in (-1, 1):
        x0, x1 = sorted((s * 0.255, s * 0.285))
        P.append(box(f"armpost{s}", (x0, -0.02, 0.41), (x1, 0.02, 0.66), pla, 0.004))
        x0, x1 = sorted((s * 0.235, s * 0.305))
        P.append(rbox(f"armpad{s}", (x0, -0.15, 0.655), (x1, 0.1, 0.685), 0.012, pla, mid=(1, 3, 1)))
        x0, x1 = sorted((s * 0.1, s * 0.285))
        P.append(box(f"armbar{s}", (x0, -0.02, 0.4), (x1, 0.02, 0.42), pla, 0.004))

    return P, [((-0.3, -0.3, 0.0), (0.3, 0.3, 0.5)), ((-0.24, 0.2, 0.5), (0.24, 0.31, 0.98))]


# ------------------------------------------------------------------ KitchenIsland 1.30 x 0.75 x 0.90 (걸터앉는 쪽 -Y)
def build_kitchenisland():
    paint = fm.pbr("P_Isl_Paint", "painted", (0.25, 0.32, 0.24), rough=0.5, wear=0.0, grime=0.4, edge=0.002)
    kick = fm.pbr("P_Isl_Kick", "painted", (0.04, 0.045, 0.04), rough=0.6, wear=0.0, grime=0.4, edge=0.002)
    topx = fm.pbr("P_Isl_Top", "wood", (0.5, 0.3, 0.14), color2=(0.39, 0.225, 0.1), scale=1.4, wear=0.25, grime=0.3,
                 edge=0.003, axis="X")
    dark = fm.pbr("P_Isl_Dark", "metal", (0.1, 0.075, 0.05), rough=0.4, wear=0.3, grime=0.3, edge=0.001)
    P = [box("kick", (-0.6, -0.04, 0.0), (0.6, 0.31, 0.1), kick),
         box("carcass", (-0.62, -0.075, 0.1), (0.62, 0.335, 0.86), paint, 0.002),
         box("top", (-0.65, -0.375, 0.86), (0.65, 0.375, 0.9), topx, 0.005, 3)]

    #상판을 받치는 까치발 둘
    for s in (-1, 1):
        x0, x1 = sorted((s * 0.5, s * 0.53))
        br = box(f"bracket{s}", (x0, -0.3, 0.8), (x1, -0.095, 0.86), paint, 0.003)
        P.append(br)

    #걸터앉는 쪽 패널 셋
    for i in range(3):
        d = panel(f"fpanel{i}", 0.406, 0.73, 0.02, 0.05, 0.005, paint)
        d.data.transform(T((-0.413 + i * 0.413, -0.095, 0.115)))
        P.append(d)

    #주방 쪽(+Y): 문 둘 + 서랍 셋
    def back(name, a0, a1, z0, z1, handle, hside=1):
        w, h = a1 - a0 - 0.004, z1 - z0 - 0.004
        M = T(((a0 + a1) / 2, 0.355, z0 + 0.002)) @ RZ(180)
        d = panel(name, w, h, 0.02, 0.05 if h > 0.3 else 0.0, 0.005, paint)
        d.data.transform(M)
        P.append(d)

        if handle == "v":
            P.append(pull(name + "_h", 0.13, True, dark, M @ T((hside * (w / 2 - 0.035), 0, h - 0.11))))
        else:
            P.append(pull(name + "_h", 0.13, False, dark, M @ T((0, 0, h / 2))))

    back("d1", -0.62, -0.2, 0.12, 0.85, "v", -1)
    back("d2", -0.2, 0.22, 0.12, 0.85, "v", 1)
    back("dr1", 0.22, 0.62, 0.12, 0.4, "h")
    back("dr2", 0.22, 0.62, 0.4, 0.64, "h")
    back("dr3", 0.22, 0.62, 0.64, 0.85, "h")
    return P, [((-0.62, -0.095, 0.0), (0.62, 0.355, 0.9)), ((-0.65, -0.375, 0.84), (0.65, 0.375, 0.9))]


# ------------------------------------------------------------------ CeilingLight 지름 0.36, 높이 0.10
def build_ceilinglight():
    met = fm.pbr("P_CLight_Metal", "metal", (0.5, 0.36, 0.16), rough=0.4, wear=0.25, grime=0.35, edge=0.001)
    glow = k.flat("M_Glow", (1.0, 0.93, 0.8), rough=0.4, emit=(1.0, 0.8, 0.55), emit_strength=6.0)
    P = [cyl("base", 0.17, 0.18, 0.028, (0, 0, 0.086), met, segs=32),
         cyl("ring", 0.172, 0.166, 0.016, (0, 0, 0.066), met, segs=32)]
    G = [dome("diffuser", 0.158, 0.06, (0, 0, 0.06), glow)]
    return P, None, G


# ------------------------------------------------------------------ PendantLight 지름 0.34, 높이 0.65
def build_pendantlight():
    enamel = fm.pbr("P_PLight_Enamel", "painted", (0.05, 0.11, 0.09), color2=(0.3, 0.3, 0.3), rough=0.35, wear=0.15,
                   grime=0.3, edge=0.002)
    met = fm.pbr("P_PLight_Metal", "metal", (0.5, 0.36, 0.16), rough=0.4, wear=0.25, grime=0.35, edge=0.001)
    cord = fm.pbr("P_PLight_Cord", "rubber", (0.02, 0.02, 0.02), grime=0.2, edge=0.0005)
    glow = k.flat("M_Glow", (1.0, 0.93, 0.8), rough=0.4, emit=(1.0, 0.8, 0.55), emit_strength=6.0)
    P = [cyl("canopy", 0.05, 0.055, 0.025, (0, 0, 0.6375), met, segs=24),
         cyl("cord", 0.004, 0.004, 0.41, (0, 0, 0.42), cord, segs=8),
         cyl("socket", 0.028, 0.022, 0.06, (0, 0, 0.2), met, segs=20),
         cyl("shade", 0.17, 0.035, 0.15, (0, 0, 0.095), enamel, segs=32),
         cyl("lip", 0.172, 0.17, 0.02, (0, 0, 0.01), enamel, segs=32)]
    G = [cyl("glowdisc", 0.158, 0.158, 0.002, (0, 0, -0.0012), glow, segs=32),
         dome("bulb", 0.04, 0.035, (0, 0, -0.002), glow)]
    return P, None, G


# ------------------------------------------------------------------ GardenBench 1.80 x 0.50 x 0.45
def build_gardenbench():
    wx = fm.pbr("P_GBench_Wood", "wood", (0.3, 0.24, 0.18), color2=(0.22, 0.17, 0.125), scale=1.2, wear=0.5, grime=0.6,
               edge=0.003, axis="X")
    wz = fm.pbr("P_GBench_WoodV", "wood", (0.28, 0.22, 0.165), color2=(0.2, 0.155, 0.115), scale=1.2, wear=0.5,
               grime=0.6, edge=0.003, axis="Z")
    wy = fm.pbr("P_GBench_WoodY", "wood", (0.28, 0.22, 0.165), color2=(0.2, 0.155, 0.115), scale=1.2, wear=0.5,
               grime=0.6, edge=0.003, axis="Y")
    P = []

    for i, y in enumerate((-0.25, -0.08, 0.09)):
        P.append(box(f"plank{i}", (-0.9, y, 0.405), (0.9, y + 0.16, 0.45), wx, 0.005, 3))

    for s in (-1, 1):
        x0, x1 = sorted((s * 0.66, s * 0.74))

        for j, y in enumerate((-0.22, 0.14)):
            P.append(box(f"leg{s}{j}", (x0, y, 0.0), (x1, y + 0.08, 0.405), wz, 0.004))

        P.append(box(f"cleat{s}", (x0, -0.23, 0.345), (x1, 0.23, 0.405), wy, 0.004))
        P.append(box(f"foot{s}", (x0, -0.14, 0.08), (x1, 0.14, 0.14), wy, 0.004))

    P.append(box("stretcher", (-0.66, -0.03, 0.085), (0.66, 0.03, 0.135), wx, 0.004))
    return P, [((-0.9, -0.25, 0.0), (0.9, 0.25, 0.45))]


# ------------------------------------------------------------------ Monitor 0.62 x 0.18 x 0.46 (27인치)
def build_monitor():
    pla = fm.pbr("P_Mon_Plastic", "plastic", (0.025, 0.025, 0.028), rough=0.42, wear=0.1, grime=0.25, edge=0.002)
    met = fm.pbr("P_Mon_Metal", "metal", (0.3, 0.3, 0.31), rough=0.35, wear=0.1, grime=0.25, edge=0.001)
    scr = k.flat("M_Screen", (0.01, 0.012, 0.016), rough=0.15, emit=(0.05, 0.08, 0.14), emit_strength=0.5)
    P = [box("base", (-0.13, -0.09, 0.0), (0.13, 0.09, 0.012), met, 0.004, 3),
         box("neck", (-0.025, 0.03, 0.012), (0.025, 0.055, 0.3), met, 0.004),
         box("hinge", (-0.045, 0.01, 0.235), (0.045, 0.045, 0.325), pla, 0.004),
         box("body", (-0.31, -0.02, 0.1), (0.31, 0.012, 0.46), pla, 0.004, 3),
         box("back", (-0.2, 0.012, 0.16), (0.2, 0.03, 0.4), pla, 0.008, 3),
         box("chin", (-0.31, -0.0215, 0.1), (0.31, -0.02, 0.116), pla),
         cyl("led", 0.002, 0.002, 0.001, (0.285, -0.022, 0.108), met, axis="Y", segs=8)]

    for i in range(6):                                   #뒷면 통풍 홈
        z = 0.34 + i * 0.008
        P.append(box(f"vent{i}", (-0.12, 0.03, z), (0.12, 0.0315, z + 0.004), met))

    G = [box("screen", (-0.302, -0.0215, 0.118), (0.302, -0.0195, 0.452), scr)]
    return P, [((-0.31, -0.09, 0.0), (0.31, 0.09, 0.46))], G


# ------------------------------------------------------------------ PCTower 0.20 x 0.45 x 0.45
def build_pctower():
    pla = fm.pbr("P_Tower_Case", "painted", (0.03, 0.03, 0.033), color2=(0.25, 0.25, 0.25), rough=0.45, wear=0.1,
                grime=0.3, edge=0.002)
    front = fm.pbr("P_Tower_Front", "plastic", (0.05, 0.05, 0.055), rough=0.5, wear=0.1, grime=0.3, edge=0.002)
    met = fm.pbr("P_Tower_Metal", "metal", (0.45, 0.45, 0.46), rough=0.35, wear=0.15, grime=0.3, edge=0.001)
    dark = fm.pbr("P_Tower_Dark", "rubber", (0.01, 0.01, 0.01), grime=0.2, edge=0.0005)
    P = [box("case", (-0.1, -0.22, 0.012), (0.1, 0.22, 0.45), pla, 0.004, 3),
         box("front", (-0.092, -0.227, 0.03), (0.092, -0.22, 0.44), front, 0.003),
         cyl("power", 0.011, 0.011, 0.004, (0.06, -0.229, 0.41), met, axis="Y", segs=20),
         box("usb0", (-0.07, -0.2285, 0.404), (-0.056, -0.227, 0.41), dark),
         box("usb1", (-0.046, -0.2285, 0.404), (-0.032, -0.227, 0.41), dark),
         cyl("jack", 0.003, 0.003, 0.002, (-0.016, -0.228, 0.407), dark, axis="Y", segs=10),
         box("drive", (-0.078, -0.2285, 0.345), (0.078, -0.227, 0.385), front, 0.0015),
         box("side", (0.1, -0.19, 0.045), (0.1015, 0.19, 0.42), pla, 0.0),
         box("psu", (-0.08, 0.22, 0.03), (0.08, 0.2215, 0.12), met),
         cyl("fan", 0.048, 0.048, 0.003, (0.0, 0.2215, 0.34), dark, axis="Y", segs=28),
         cyl("fanhub", 0.016, 0.016, 0.004, (0.0, 0.222, 0.34), met, axis="Y", segs=16)]

    for i in range(9):                                   #앞면 아래 흡기 홈
        z = 0.06 + i * 0.028
        P.append(box(f"intake{i}", (-0.07, -0.2285, z), (0.07, -0.227, z + 0.012), dark))

    for i in range(7):                                   #뒷면 확장 슬롯
        z = 0.14 + i * 0.02
        P.append(box(f"slot{i}", (-0.085, 0.22, z), (-0.02, 0.2215, z + 0.014), met))

    for sx in (-1, 1):
        for sy in (-1, 1):
            P.append(cyl(f"foot{sx}{sy}", 0.016, 0.016, 0.012, (sx * 0.075, sy * 0.18, 0.006), dark, segs=14))

    return P, [((-0.1, -0.227, 0.0), (0.1, 0.22, 0.45))]


# ------------------------------------------------------------------ Keyboard 0.44 x 0.135 x 0.025
def build_keyboard():
    pla = fm.pbr("P_Key_Base", "plastic", (0.03, 0.03, 0.033), rough=0.5, wear=0.1, grime=0.3, edge=0.002)
    cap = fm.pbr("P_Key_Cap", "plastic", (0.07, 0.07, 0.075), rough=0.55, wear=0.2, grime=0.35, edge=0.0015)
    P = [box("base", (-0.22, -0.0675, 0.0), (0.22, 0.0675, 0.015), pla, 0.003, 3)]

    for r in range(5):
        y = -0.057 + r * 0.0235
        c = 0

        while c < 17:
            n = 6 if (r == 0 and c == 4) else 1          #맨 아래 줄 스페이스 바
            x0 = -0.2085 + c * 0.0246
            P.append(box(f"key{r}_{c}", (x0, y, 0.015), (x0 + 0.0246 * n - 0.004, y + 0.0195, 0.024), cap))
            c += n

    return P, None


# ------------------------------------------------------------------ Mouse 0.062 x 0.11 x 0.037
def mouse_top(y):
    """앞이 낮고 손바닥 자리가 솟은 등 높이 (m). y = -0.055(앞) ~ 0.055(뒤)"""
    t = (y + 0.055) / 0.11
    pts = ((0.0, 0.0225), (0.25, 0.0300), (0.58, 0.0358), (0.8, 0.0330), (1.0, 0.0255))

    for (t0, h0), (t1, h1) in zip(pts, pts[1:]):
        if t <= t1:
            s = min(max((t - t0) / (t1 - t0), 0.0), 1.0)
            return h0 + (h1 - h0) * s

    return pts[-1][1]


def build_mouse():
    pla = fm.pbr("P_Mouse_Body", "plastic", (0.03, 0.03, 0.033), rough=0.45, wear=0.15, grime=0.3, edge=0.001)
    rub = fm.pbr("P_Mouse_Wheel", "rubber", (0.01, 0.01, 0.01), grime=0.2, edge=0.0005)
    body = rbox("body", (-0.031, -0.055, 0.0), (0.031, 0.055, 0.034), 0.013, pla, n=3, mid=(4, 8, 2))
    body.data.materials.append(rub)
    bm = bmesh.new()
    bm.from_mesh(body.data)

    def cuts(ax, vals, keep=lambda f: True):
        for v in vals:
            co, no = Vector((0, 0, 0)), Vector((0, 0, 0))
            co[ax], no[ax] = v, 1.0
            fs = [f for f in bm.faces if keep(f)]
            geom = list({e for f in fs for e in f.edges} | {w for f in fs for w in f.verts}) + fs
            bmesh.ops.bisect_plane(bm, geom=geom, dist=1e-6, plane_co=co, plane_no=no)

    #등 모양을 매끈하게 하려고 세로로 더 나눈 뒤 높이와 옆선을 줌
    y0, y1 = -0.0410, -0.0150
    cuts(1, (y0, y1))

    for v in bm.verts:
        x, y, z = v.co
        t = (y + 0.055) / 0.11
        x *= 0.94 - 0.05 * math.sin(math.pi * min(t / 0.8, 1.0)) + 0.06 * max(0.0, (t - 0.45) / 0.55)
        z *= 1.0 + (mouse_top(y) / 0.034 - 1.0) * (z / 0.034)
        end = max(0.0, abs(y) / 0.055 - 0.55) / 0.45
        y -= math.copysign(0.011 * (x / 0.031) ** 2 * end, y)                    #앞뒤 끝을 둥글게
        v.co = (x, y, z)

    #두 버튼 사이 홈과 휠 자리를 파냄
    cuts(0, (-0.0006, 0.0006), lambda f: max(v.co.y for v in f.verts) < y0 + 1e-4 and f.normal.z > -0.2)
    well = 0.0060                                      #휠과 2 mm 넘게 띄움. 더 좁으면 k.cull이 휠 옆면을 가려진 면으로 보고 지움
    cuts(0, (-well, well), lambda f: y0 - 1e-4 < f.calc_center_median().y < y1 + 1e-4 and f.normal.z > 0.3)

    def sink(pick, offset):
        fs = [f for f in bm.faces if pick(f, f.calc_center_median())]
        ret = bmesh.ops.extrude_face_region(bm, geom=fs)["geom"]
        vs = [g for g in ret if isinstance(g, bmesh.types.BMVert)]
        moved = {v: offset(v) for v in vs}
        bmesh.ops.delete(bm, geom=[f for f in fs if f.is_valid], context="FACES")

        for v, d in moved.items():
            v.co += d

        inner = set(vs)

        for f in bm.faces:
            if any(v in inner for v in f.verts):
                f.material_index = 1

    sink(lambda f, c: y0 < c.y < y1 and abs(c.x) < well and f.normal.z > 0.3, lambda v: Vector((0, 0, -0.008)))
    sink(lambda f, c: c.y < y0 and abs(c.x) < 0.0006 and c.z > 0.011, lambda v: Vector((0, 0.0013, -0.0013)))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    #앉은 사람 쪽(-Y)에 손바닥, 화면 쪽(+Y)에 버튼이 오게 돌림
    half = Matrix.Rotation(math.pi, 4, "Z")
    bm.transform(half)
    print("MOUSE 열린 모서리", sum(len(e.link_faces) != 2 for e in bm.edges))
    bm.to_mesh(body.data)
    bm.free()
    k.shade(body, 40)
    wheel = cyl("wheel", 0.0095, 0.0095, 0.0072, (0.0, 0.028, mouse_top(-0.028) - 0.0068), rub, axis="X", segs=28, bev=0.0012)
    return [body, wheel], None


REST = {"RecordDesk": build_recorddesk, "Armchair": build_armchair, "Bookshelf": build_bookshelf, "Bed": build_bed,
        "Nightstand": build_nightstand, "Wardrobe": build_wardrobe, "Workbench": build_workbench, "Stool": build_stool,
        "Shelf": build_shelf, "Bathtub": build_bathtub, "Toilet": build_toilet, "Vanity": build_vanity,
        "PCChair": build_pcchair, "KitchenIsland": build_kitchenisland, "CeilingLight": build_ceilinglight,
        "PendantLight": build_pendantlight, "GardenBench": build_gardenbench, "Monitor": build_monitor,
        "PCTower": build_pctower, "Keyboard": build_keyboard, "Mouse": build_mouse}
VIEWS = {"Bed": (0.8, -1.0, 0.7), "KitchenIsland": (0.75, 1.0, 0.55), "CeilingLight": (0.75, -1.0, -0.5),
         "PendantLight": (0.75, -1.0, -0.25), "Wardrobe": (0.75, -1.0, 0.3), "Bookshelf": (0.6, -1.0, 0.3),
         "Shelf": (0.75, -1.0, 0.3)}
fl.BUILDERS.update({n: (fn, VIEWS.get(n, VIEW)) for n, fn in REST.items()})
fl.UNWRAP["Bookshelf"] = unwrap_bookshelf
fl.NOCOL.update({"CeilingLight", "PendantLight", "Keyboard", "Mouse"})

if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    names = [a for a in argv if not a.startswith("--")] or list(REST)

    for n in names:
        fl.make(n, "--nobake" not in argv)
