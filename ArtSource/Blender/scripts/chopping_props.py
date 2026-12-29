"""장작 패기 소품 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/chopping_props.py -- [block stump cage rack axe] [--nobake]

대상을 생략하면 전부 만든다. 껍질·결·절단면 재질은 campfire_props.py의 장작 재질을 그대로 써서 같은 수종이 같은 나무로 보인다.
- 절단목 SM_FirewoodBlock / _Half / _Quarter: 세워 둔 토막과 갈라진 조각. 원점은 셋 모두 토막 밑면 가운데이고
  UE 축으로 _Half는 +Y 쪽 반, _Quarter는 +X+Y 쪽 4분의 1. UV를 나눠 쓰고 수종별 텍스처(Pine/Birch/Oak)를 굽는다
- 그루터기 SM_ChoppingStump: 윗면에 도끼 자국. 원점은 밑면 가운데
- 쪼갬목 보관함 SM_FirewoodCage: 철망을 두른 사각 틀의 한 칸. 여러 개를 CAGE_PITCH 간격으로 붙여 긴 보관함 하나로 씀.
  원점은 밑면 가운데, UE의 +Y가 위쪽이 트인 앞면. 장작을 눕혀 쌓을 자리(slots)를 Campfire_kit.json에 적는다
- 절단목 받침 SM_BlockRack: 굄목 넷과 말뚝 넷. 윗면 높이 RACK_TOP
- 도끼 SM_SplittingAxe: 원점은 자루 끝, +Z가 머리 쪽, +X가 날 쪽
"""
import json, math, os, random, sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector, noise as mnoise

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import campfire_props as cp
import furniture_mats as fm
from campfire_props import R, SPECIES, T, TAU, fl, k, mul, place, save_kit, wood_material
from matkit import attr, combine, scale_col, tex

PREVIEW_DIR = "D:/unreal/Streaming24/WorkData/Campfire/chop/preview"
BLOCK_R, BLOCK_LEN = 0.11, 0.33
GAP = cp.GAP
UPRIGHT = R("Y", -90.0)                                  #결 방향 X를 위(+Z)로 세움. 단면의 -Z가 +X, Y는 그대로

STUMP_H = 0.38
#보관함 한 칸의 폭·깊이·높이, 바닥 철망 높이, 앞쪽 가로대 높이, 틀 굵기, 철사 굵기
CAGE_W, CAGE_D, CAGE_H, CAGE_FLOOR, CAGE_GATE = 0.80, 0.44, 1.08, 0.12, 0.62
CAGE_BAR, CAGE_WIRE, CAGE_PITCH = 0.026, 0.005, 0.80
CAGE_COUNT = 60
RACK_POLE, RACK_TOP = 0.026, 0.05
#베어 둔 지 오래된 참나무. 절단면이 회색으로 바램
STUMP = dict(SPECIES["Oak"], bark=("bark_willow_02", 0.34, (0.095, 0.083, 0.07), 1.3, 1.8),
             wood=("Wood059", 0.32, 0.2, (0.24, 0.2, 0.15), 1.6), heart=(0.1, 0.08, 0.058), thick=0.0042, inner=(0.06, 0.042, 0.03),
             end=("TreeEnd002", 0.42, 0.5, 0.28, (0.135, 0.115, 0.09)))


# ------------------------------------------------------------------ 통나무
def chunk(name, length, radius, seed, mat, v0=0.0, a0=0.0, sweep=360.0, arc=48, rings=16, flat=8, flare=0.0, bend=0.0, cap_rings=1, lump=1.0):
    """X 방향 통나무에서 각 a0부터 sweep(도)만큼의 조각. 단면은 y = cos, z = sin. 원점은 심의 길이 중앙.
    같은 seed면 껍질 윤곽이 같아 토막과 갈라진 조각이 서로 맞는다. flare: x가 작은 쪽 끝이 벌어지는 비율.
    색 속성(cap·pith·scan)의 뜻은 campfire_props.split_log와 같음"""
    rng = random.Random(seed)
    off = Vector([rng.uniform(0.0, 50.0) for _ in range(3)])
    knot = [(rng.uniform(0.25, 0.8), rng.uniform(0.0, TAU), rng.uniform(0.004, 0.008) * lump, rng.uniform(0.02, 0.03)) for _ in range(2)]
    whole = sweep >= 360.0
    n_arc = max(4, round(arc * sweep / 360.0))
    start, span = math.radians(a0), math.radians(sweep)
    bm = bmesh.new()
    cap, pith, scan = [bm.loops.layers.float_color.new(n) for n in ("cap", "pith", "scan")]
    info = {}

    def n3(a, b, c):
        return mnoise.noise(Vector((a, b, c)) + off)

    def rim(th, x):
        c, s = math.cos(th), math.sin(th)
        size = radius / 0.11
        r = radius * (1.0 + lump * (0.05 * n3(x * 3.0, c * 1.3, s * 1.3) + 0.022 * n3(x * 7.0 / size, c * 5.0, s * 5.0)
                                    - 0.03 * abs(n3(x * 3.5, c * 12.0, s * 12.0))))

        for kt, ka, kh, kr in knot:
            d = (th - ka + math.pi) % TAU - math.pi
            r += kh * math.exp(-((x + length / 2.0 - kt * length) / kr) ** 2 - (d * radius / kr) ** 2)

        low = max(0.0, 1.0 - (x + length / 2.0) / (length * 0.45))
        r *= 1.0 + flare * low * low * (1.0 + 0.7 * math.sin(3.0 * th + 1.0) + 0.4 * math.sin(5.0 * th))
        return Vector((0.0, c * r, s * r))

    def vert(p, x, u, around, to_bark):
        v = bm.verts.new(p + Vector((x, bend * math.sin(math.pi * (x / length + 0.5)), 0.0)))
        info[v] = (min(1.0, p.length / radius), 0.5 + 0.4 * p.y / radius, 0.5 + 0.4 * p.z / radius, u, around, to_bark)
        return v

    def section(i):
        x = length * (i / rings - 0.5)
        ring, out = [], []
        pts = [(rim(start + span * j / n_arc, x), radius * span * j / n_arc, 0.0) for j in range(n_arc if whole else n_arc + 1)]

        if not whole:
            #갈라진 면: 결을 따라 뜯긴 단차. 양 끝(심과 껍질)은 평면에 붙임
            def face(end, side):
                d = end.normalized()
                nrm = Vector((0.0, -d.z, d.y)) * side
                got = []

                for j in range(1, flat):
                    f = j / flat
                    w = f * end.length
                    h = (0.004 * n3(x * 3.5, side * 3.0, w * 6.0) + 0.0016 * n3(x * 2.5, w * 45.0, side * 5.0)
                         + 0.0026 * round(1.4 * n3(x * 1.3, w * 16.0, side * 9.0))) * min(1.0, 4.0 * f, 4.0 * (1.0 - f))
                    got.append((end * f + nrm * h, radius * f, radius * (1.0 - f)))

                return got

            first, last = pts[0][0], pts[-1][0]
            lead = [(p, a, b) for p, a, b in face(first, 1.0)]
            tail = [(p, a, b) for p, a, b in face(last, -1.0)][::-1]
            arc_len = radius * span
            pts = ([(Vector(), 0.0, radius)] + lead + [(p, radius + a, b) for p, a, b in pts]
                   + [(p, 2.0 * radius + arc_len - a, b) for p, a, b in tail])

        return [vert(p, x, i / rings, a, b) for p, a, b in pts]

    secs = [section(i) for i in range(rings + 1)]
    count = len(secs[0])
    total = radius * span if whole else 2.0 * radius + radius * span
    flats = 0 if whole else flat

    def paint(f, end, split, wrap=False):
        for lp in f.loops:
            dist, py, pz, u, a, d = info[lp.vert]
            a = total if wrap and a < total * 0.25 else a
            lp[cap] = (dist, float(end), float(split), 1.0)
            lp[pith] = (py, pz, 0.0, 1.0)
            lp[scan] = (0.02 + u * length, v0 + a, d, 1.0)

    for a, c in zip(secs, secs[1:]):
        for j in range(count):
            j2 = (j + 1) % count
            split = not whole and not (flats <= j and 0 < j2 <= flats + n_arc)
            paint(bm.faces.new((a[j], a[j2], c[j2], c[j])), False, split, j2 == 0)

    for x, vs in ((-length / 2.0, secs[0]), (length / 2.0, secs[-1])):
        inner = vs
        mid = sum((v.co for v in vs), Vector()) / count

        for ring in range(1, cap_rings):
            f = 1.0 - ring / cap_rings
            nxt = []

            for v in vs:
                p = mid.lerp(v.co, f)
                q = Vector((0.0, p.y, p.z))
                nxt.append(vert(q, x + 0.003 * n3(p.y * 14.0, p.z * 14.0, 3.0) * min(1.0, 3.0 * (1.0 - f)), 0.0, 0.0, 0.0))

            for j in range(count):
                paint(bm.faces.new((inner[j], inner[(j + 1) % count], nxt[(j + 1) % count], nxt[j])), True, False)

            inner = nxt

        hub = vert(Vector((0.0, mid.y, mid.z)), x, 0.0, 0.0, 0.0)

        for j in range(count):
            paint(bm.faces.new((hub, inner[j], inner[(j + 1) % count])), True, False)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = fl.new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 50)
    return o


def slab(name, size, mat, bev):
    """원점에 가운데를 둔 상자"""
    half = Vector(size) / 2.0
    return fl.box(name, -half, half, mat, bev)


def triangulate(obj):
    k._activate(obj)
    tm = obj.modifiers.new("UE_Tri", "TRIANGULATE")
    tm.keep_custom_normals = True
    bpy.ops.object.modifier_apply(modifier=tm.name)


def start():
    fl.reset()
    k.setup_scene()


def save(name):
    bpy.ops.wm.save_as_mainfile(filepath=f"{k.BLEND_DIR}/{name}.blend")


# ------------------------------------------------------------------ 절단목
#(이름, 시작 각, 벌어진 각). 세웠을 때 UE의 +Y 반쪽은 Blender의 -Y, +X+Y 조각은 +X-Y
PIECES = (("FirewoodBlock", 0.0, 360.0), ("FirewoodBlock_Half", 90.0, 180.0), ("FirewoodBlock_Quarter", 180.0, 90.0))


def make_block(do_bake):
    start()
    tmp = wood_material("P_Pine", SPECIES["Pine"])
    parts = [place(chunk(f"p{i}", BLOCK_LEN, BLOCK_R, 31, tmp, v0=0.13 * i, a0=a, sweep=s, arc=56, bend=0.004), T((0.0, i * GAP, 0.0)))
             for i, (_, a, s) in enumerate(PIECES)]
    obj = k.join(parts, "FirewoodBlock")
    k.link(obj, "FirewoodBlock")
    k.finalize(obj, origin="keep")
    triangulate(obj)
    k.unwrap(obj, margin=0.008)
    k.stats(["FirewoodBlock"], budget="interact")
    folder = f"{k.EXPORT_DIR}/FirewoodBlock"
    os.makedirs(folder, exist_ok=True)
    kits = {}

    for name, sp in SPECIES.items():
        c = kits[name] = k.dup(obj, f"FirewoodBlock_{name}", "FirewoodBlock")
        k.assign(c, wood_material(f"P_{name}", sp))

        if do_bake:
            k.bake(c, size=2048, keep_uv=True)

    obj.hide_render = True
    info = {}

    for i, (name, _, _) in enumerate(PIECES):
        o = cp.split(kits["Pine"], name, i * GAP, "FirewoodBlock")
        o.data.transform(T((0.0, 0.0, BLOCK_LEN / 2.0)) @ UPRIGHT)
        bpy.context.view_layer.update()
        info[name] = dict(size=[round(v, 4) for v in o.dimensions], tris=len(o.data.polygons))

        if do_bake:
            k.export_objs([o], f"{folder}/SM_{name}.fbx")

        o.hide_render = True

    save_kit("FirewoodBlock", dict(length=BLOCK_LEN, radius=BLOCK_R, pieces=info))
    show = []

    for ci, c in enumerate(kits.values()):
        c.hide_render = True

        for i in range(len(PIECES)):
            o = cp.split(c, f"pv{ci}{i}", i * GAP, "FirewoodBlock")
            o.hide_render = False
            o.matrix_world = T((ci * 0.95 + i * 0.27, 0.0, BLOCK_LEN / 2.0)) @ R("Z", 200.0 if i else 0.0) @ UPRIGHT
            show.append(o)

    k.shot(show, f"{PREVIEW_DIR}/FirewoodBlock.png", direction=(0.15, -1.0, 0.75), pad=1.1, size=(1800, 800))

    for ci, name in enumerate(kits):
        k.shot(show[ci * 3:ci * 3 + 3], f"{PREVIEW_DIR}/FirewoodBlock_{name}.png", direction=(0.15, -1.0, 0.75), pad=0.9)

    for o in show:
        bpy.data.objects.remove(o, do_unlink=True)

    if do_bake:
        save("FirewoodBlock")

    print(f"DONE FirewoodBlock {json.dumps(info)}")


# ------------------------------------------------------------------ 그루터기
def axe_marks(size=1024, count=70, seed=8):
    """윗면의 도끼 자국 (0 없음 ~ 1 가장 깊음). 가운데로 몰리고 방향은 치는 쪽(세로)에 가까움. 그림 한 변은 지름의 1.25배"""
    rng = np.random.default_rng(seed)
    yy, xx = np.mgrid[0:size, 0:size] / size * 2.5 - 1.25
    out = np.zeros((size, size))

    for _ in range(count):
        cx, cy = rng.normal(0.0, 0.3, 2)
        a = rng.normal(math.pi / 2.0, 0.35)
        half, wide, deep = rng.uniform(0.12, 0.26), rng.uniform(0.007, 0.018), rng.uniform(0.35, 1.0)
        along = (xx - cx) * math.cos(a) + (yy - cy) * math.sin(a)
        across = -(xx - cx) * math.sin(a) + (yy - cy) * math.cos(a) + 0.003 * np.sin(along * 17.0 + cx * 9.0)
        taper = np.clip(1.0 - (along / half) ** 2, 0.0, 1.0) ** 0.5
        out = np.maximum(out, deep * np.clip(1.0 - np.abs(across) / (wide * np.maximum(taper, 0.05)), 0.0, 1.0) * (taper > 0.0))

    out *= np.clip((0.9 - np.hypot(xx, yy)) / 0.08, 0.0, 1.0)
    img = bpy.data.images.new("axe_marks", size, size, alpha=False, float_buffer=True, is_data=True)
    px = np.ones((size, size, 4), dtype=np.float32)
    px[..., :3] = out[..., None]
    img.pixels.foreach_set(px.ravel())
    img.pack()
    return img


def stump_material():
    """장작 재질 위에 도끼 자국과 땅에서 올라온 흙때를 더함"""
    m = wood_material("P_Stump", STUMP)
    N = k._NT(m)
    tree = m.node_tree
    b = next(n for n in tree.nodes if n.type == "BSDF_PRINCIPLED")
    col, nrm = b.inputs["Base Color"].links[0].from_socket, b.inputs["Normal"].links[0].from_socket
    _, endf, _ = attr(N, "cap")
    py, pz, _ = attr(N, "pith")
    u, _, _ = attr(N, "scan")

    def spread(s):
        return N.math("ADD", mul(N, N.math("SUBTRACT", s, 0.5), 1.0 / (0.4 * 2.5)), 0.5)

    bw = N.n("ShaderNodeRGBToBW")
    N.l(tex(N, axe_marks(), combine(N, spread(pz), spread(py))), bw.inputs["Color"])
    mark = mul(N, bw.outputs["Val"], endf)
    #자국 안은 덜 바랜 속살이다가 가장 깊은 곳은 어두움
    col = N.mix(N.maprange(mark, 0.0, 0.35, 0.0, 0.55), col, scale_col(SPECIES["Oak"]["wood"][3], 0.75))
    col = N.mix(N.maprange(mark, 0.35, 0.9, 0.0, 0.85), col, (0.03, 0.022, 0.015))
    dirt = mul(N, N.maprange(u, 0.02, 0.13, 0.75, 0.0), N.math("SUBTRACT", 1.0, endf))
    col = N.mix(dirt, col, (0.045, 0.036, 0.026))
    N.l(col, b.inputs["Base Color"])
    bump = N.n("ShaderNodeBump")
    bump.invert = True
    bump.inputs["Distance"].default_value = 0.003
    N.l(mark, bump.inputs["Height"])
    N.l(nrm, bump.inputs["Normal"])
    N.l(bump.outputs["Normal"], b.inputs["Normal"])
    return m


def make_simple(name, build, cat, size, do_bake, shots, extra=None, layers=False):
    """부품을 합쳐 한 벌로 굽고 내보냄. build는 부품 목록을 돌려줌"""
    start()
    obj = k.join(build(), name)
    k.link(obj, name)
    k.finalize(obj, origin="keep")
    k.cull(obj, ground=name != "SplittingAxe")
    finish_simple(obj, name, cat, size, do_bake, shots, extra, layers)


def make_logs(name, logs, cat, size, do_bake, shots, extra=None):
    """통나무로만 된 소품. 나무 재질은 결 방향이 X일 때만 맞으므로 눕혀서 구운 뒤 제자리로 옮긴다.
    logs: (조각, 놓을 자리 행렬, 바닥에 묻혀 지울 끝면이 있는지)"""
    start()
    parts = []

    made = logs()

    for i, (o, _, bury) in enumerate(made):
        if bury:
            bm = bmesh.new()
            bm.from_mesh(o.data)
            lo = min(v.co.x for v in bm.verts)
            bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.normal.x < -0.8 and f.calc_center_median().x < lo + 0.012], context="FACES")
            bm.to_mesh(o.data)
            bm.free()

        parts.append(place(o, T((0.0, i * GAP, 0.0))))

    moves = [M for _, M, _ in made]
    obj = k.join(parts, name)
    k.link(obj, name)
    k.finalize(obj, origin="keep")
    triangulate(obj)

    def settle(o):
        for v in o.data.vertices:
            i = round(v.co.y / GAP)
            v.co = moves[i] @ (v.co - Vector((0.0, i * GAP, 0.0)))

        o.data.update()

    finish_simple(obj, name, cat, size, do_bake, shots, extra, False, settle)


def finish_simple(obj, name, cat, size, do_bake, shots, extra, layers, settle=None):
    info = dict(tris=k.stats([name], budget=cat), **(extra or {}))

    if do_bake:
        if layers:
            fm.scan_layers(obj)

        k.unwrap(obj, margin=0.006)
        k.bake(obj, size=size, keep_uv=True)

        if layers:
            fm.drop_layers(obj)

    if settle:
        settle(obj)

    if do_bake:
        k.export(name)

    info["size"] = [round(v, 4) for v in obj.dimensions]
    save_kit(name, info)

    for tag, direction, pad in shots:
        k.shot([obj], f"{PREVIEW_DIR}/{name}{tag}.png", direction=direction, pad=pad)

    print(f"DONE {name} {json.dumps(info)}")


def build_stump():
    o = chunk("stump", STUMP_H, 0.21, 77, stump_material(), arc=72, rings=18, flare=0.13, cap_rings=9, lump=0.9)
    return [(o, T((0.0, 0.0, STUMP_H / 2.0)) @ UPRIGHT, True)]


# ------------------------------------------------------------------ 쪼갬목 보관함
def wire(name, a, b, mat):
    """a에서 b까지의 철사. 끝은 틀에 묻히므로 막지 않는다"""
    a, b = Vector(a), Vector(b)
    axis = (b - a).normalized()
    side = axis.orthogonal().normalized()
    other = axis.cross(side)
    bm = bmesh.new()
    rings = []

    for p in (a, b):
        rings.append([bm.verts.new(p + (side * math.cos(TAU * i / 6) + other * math.sin(TAU * i / 6)) * CAGE_WIRE * 0.5) for i in range(6)])

    for i in range(6):
        bm.faces.new((rings[0][i], rings[0][(i + 1) % 6], rings[1][(i + 1) % 6], rings[1][i]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = fl.new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 80)
    return o


def grid(name, origin, u, v, out, mat, step=0.066):
    """origin에서 u, v로 펼친 용접 철망. 세로 철사가 바깥(out)에 겹쳐 붙는다"""
    origin, u, v, out = Vector(origin), Vector(u), Vector(v), Vector(out)
    made = []

    for a, b, lift in ((u, v, 0.5), (v, u, -0.5)):
        count = max(2, round(a.length / step))

        for i in range(1, count):
            p = origin + a * (i / count) + out * CAGE_WIRE * lift * 0.9
            made.append(wire(f"{name}{len(made)}", p, p + b, mat))

    return made


def build_cage():
    steel = fm.pbr("P_CageSteel", "painted", (0.062, 0.063, 0.063), color2=(0.3, 0.29, 0.275), rough=0.5, wear=0.75, grime=0.55, edge=0.0015)
    parts = []
    x, y, b = CAGE_W / 2.0 - CAGE_BAR / 2.0, CAGE_D / 2.0 - CAGE_BAR / 2.0, CAGE_BAR
    low, top = CAGE_FLOOR - b / 2.0, CAGE_H - b / 2.0

    def bar(size, at):
        parts.append(place(slab(f"bar{len(parts)}", size, steel, 0.0022), T(at)))

    for sx in (-x, x):
        for sy in (-y, y):
            bar((b, b, CAGE_H - 0.006), (sx, sy, CAGE_H / 2.0 + 0.003))
            bar((0.058, 0.058, 0.006), (sx * 0.985, sy, 0.003))

        for z in (low, top):
            bar((b, 2.0 * y - b, b), (sx, 0.0, z))

    for z in (low, top):
        bar((2.0 * x - b, b, b), (0.0, y, z))

    bar((2.0 * x - b, b, b), (0.0, -y, low))
    bar((2.0 * x - b, b, b), (0.0, -y, CAGE_GATE - b / 2.0))
    #바닥을 받치는 가로대
    bar((b * 0.8, 2.0 * y - b, b * 0.8), (0.0, 0.0, low - b * 0.1))

    #앞 문을 거는 걸쇠
    for side in (-1.0, 1.0):
        bar((0.05, 0.005, 0.03), (side * (x - 0.012), -y - b / 2.0 - 0.0025, CAGE_GATE - b / 2.0))
        parts.append(fl.cyl("pin", 0.0055, 0.0055, 0.05, (side * (x - 0.012), -y - b / 2.0 - 0.009, CAGE_GATE - 0.02), steel, segs=10))

    w, d = 2.0 * x - b, 2.0 * y - b
    parts += grid("back", (-w / 2.0, y, low), (w, 0.0, 0.0), (0.0, 0.0, top - low), (0.0, 1.0, 0.0), steel)
    parts += grid("front", (-w / 2.0, -y, low), (w, 0.0, 0.0), (0.0, 0.0, CAGE_GATE - b / 2.0 - low), (0.0, -1.0, 0.0), steel)
    parts += grid("floor", (-w / 2.0, -d / 2.0, CAGE_FLOOR - 0.004), (w, 0.0, 0.0), (0.0, d, 0.0), (0.0, 0.0, -1.0), steel)

    for side in (-1.0, 1.0):
        parts += grid(f"side{side}", (side * x, -d / 2.0, low), (0.0, d, 0.0), (0.0, 0.0, top - low), (side, 0.0, 0.0), steel)

    return parts


def cage_slots(count, stacks=3, tries=30):
    """보관함에 눕혀 쌓은 장작 자리. 단면의 위아래 윤곽으로 하나씩 가장 낮은 곳에 내려놓아, 몇 개가 있어도 떠 있는 것이 없다.
    칸마다 여러 번 쌓아 보고 가장 고르고 촘촘한 것을 고른다"""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=f"{k.EXPORT_DIR}/Firewood/SM_Firewood_A.fbx")
    log = next(o for o in bpy.data.objects if o not in before and o.type == "MESH")
    points = np.array([log.matrix_world @ v.co for v in log.data.vertices])
    cell = 0.002
    half = CAGE_W / 2.0 - CAGE_BAR - 0.004
    trim = 2
    shapes = []

    #길이 방향 X를 깊이로 돌릴 때 앞뒤를 바꾼 것까지 두 가지. 단면은 가로로 뒤집힌다
    for turn, side in ((90.0, -1.0), (-90.0, 1.0)):
        for angle in range(0, 360, 15):
            a = math.radians(angle)
            across = side * (points[:, 1] * math.cos(a) - points[:, 2] * math.sin(a))
            up = points[:, 1] * math.sin(a) + points[:, 2] * math.cos(a)
            lo = across.min()
            bins = ((across - lo) / cell).astype(int)
            n = bins.max() + 1
            bottom, over = np.full(n, np.inf), np.full(n, -np.inf)
            np.minimum.at(bottom, bins, up)
            np.maximum.at(over, bins, up)
            ok = np.isfinite(bottom)
            idx = np.arange(n)
            #양 끝의 삐죽한 곳은 이웃과 살짝 물리게 잘라 냄
            area = slice(trim, n - trim)
            shapes.append((R("Z", turn) @ R("X", angle), lo + trim * cell, np.interp(idx, idx[ok], bottom[ok])[area], np.interp(idx, idx[ok], over[ok])[area]))

    def stack(seed):
        rng = random.Random(seed)
        height = np.full(int(half * 2.0 / cell), CAGE_FLOOR)
        slots, rough = [], 0.0

        for _ in range(count):
            best = None

            #손에 집히는 대로 쌓은 듯, 한 번에 몇 가지 방향만 대 봄
            for shape in rng.sample(shapes, 9):
                _, _, bottom, over = shape
                width, last = len(bottom), len(height) - len(bottom)

                for at in sorted({*range(0, last, 5), last}):
                    under = height[at:at + width]
                    z = float((under - bottom).max())
                    after = height.copy()
                    after[at:at + width] = np.maximum(under, z + over)
                    #윗면이 낮고 고르며 밑에 빈틈이 적은 자리
                    score = float(np.square(after - CAGE_FLOOR).mean()) * 3.0 + float((z + bottom - under).sum()) * 0.02 + z * 0.35 + rng.uniform(0.0, 0.004)

                    if best is None or score < best[0]:
                        best = (score, shape, at, z, after)

            _, (turned, lo, _, _), at, z, height = best
            rough += float(height.max() - height.min())
            slots.append(T((-half + at * cell - lo, rng.uniform(-0.012, 0.012), z - 0.003)) @ turned)

        return rough / count + float(height.max()), float(height.max()), slots

    made = []

    for i in range(stacks):
        cost, top, slots = min((stack(i * tries + t) for t in range(tries)), key=lambda r: r[0])
        print("CAGE top", round(top, 3), "limit", CAGE_H, "cost", round(cost, 3))
        made.append(slots)

    return log, made


def make_cage(do_bake):
    make_simple("FirewoodCage", build_cage, "prop", 2048, do_bake, (("", (0.6, -1.0, 0.5), 1.2),), None, True)
    cage = bpy.data.objects["FirewoodCage"]
    log, made = cage_slots(CAGE_COUNT)
    info = json.load(open(f"{k.EXPORT_DIR}/Campfire_kit.json", encoding="utf-8"))["FirewoodCage"]
    save_kit("FirewoodCage", dict(info, pitch=CAGE_PITCH, slots=[[k.ue_transform(M) for M in slots] for slots in made]))
    k.assign(log, k.flat("P_PreviewWood", (0.35, 0.22, 0.12)))
    logs = [log]

    for _ in range(CAGE_COUNT - 1):
        o = log.copy()
        bpy.context.scene.collection.objects.link(o)
        logs.append(o)

    views = (("_full", 0, CAGE_COUNT, (0.5, -1.0, 0.35)), ("_part", 1, 23, (0.0, -1.0, 0.3)), ("_front0", 0, CAGE_COUNT, (0.0, -1.0, 0.0)),
             ("_front1", 1, CAGE_COUNT, (0.0, -1.0, 0.0)), ("_front2", 2, CAGE_COUNT, (0.0, -1.0, 0.0)))

    for tag, which, count, direction in views:
        for i, o in enumerate(logs):
            o.matrix_world = made[which][i]
            o.hide_render = i >= count

        k.shot([cage], f"{PREVIEW_DIR}/FirewoodCage{tag}.png", direction=direction, pad=1.2)


# ------------------------------------------------------------------ 절단목 받침
def build_rack():
    mat = wood_material("P_Rack", SPECIES["Pine"])
    logs = []

    for i, y in enumerate((-0.275, -0.085, 0.085, 0.275)):
        pole = chunk(f"pole{i}", 0.8, RACK_POLE, 100 + i, mat, v0=0.19 * i, arc=16, rings=10, bend=0.006, lump=1.3)
        logs.append((pole, T((0.0, y, RACK_TOP - RACK_POLE)) @ R("X", 70.0 * i), False))

    #양옆에서 굴러 나가지 않게 박은 말뚝
    for i, (x, y) in enumerate(((-0.37, -0.18), (-0.37, 0.18), (0.37, -0.18), (0.37, 0.18))):
        stake = chunk(f"stake{i}", 0.44, 0.021, 120 + i, mat, v0=0.23 * i, arc=16, rings=8, bend=0.004, lump=1.3)
        logs.append((stake, T((x, y, 0.15)) @ R("Y", 5.0 if x > 0 else -5.0) @ R("Z", 80.0 * i) @ UPRIGHT, True))

    return logs


# ------------------------------------------------------------------ 도끼
def loft(name, sections, mat_of, segs, angle=40):
    """단면(점 목록)을 차례로 이은 입체. 양 끝을 막음"""
    bm = bmesh.new()
    rows = [[bm.verts.new(p) for p in s] for s in sections]
    mats = []

    for i, (a, c) in enumerate(zip(rows, rows[1:])):
        for j in range(segs):
            f = bm.faces.new((a[j], a[(j + 1) % segs], c[(j + 1) % segs], c[j]))
            f.material_index = mat_of(i)

    bm.faces.new(rows[0]).material_index = mat_of(0)
    bm.faces.new(rows[-1]).material_index = mat_of(len(rows) - 2)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = fl.new_obj(name, bm)
    k.shade(o, angle)
    return o


def superellipse(n, power):
    pts = []

    for j in range(n):
        a = TAU * (j + 0.5) / n
        c, s = math.cos(a), math.sin(a)
        pts.append((math.copysign(abs(c) ** power, c), math.copysign(abs(s) ** power, s)))

    return pts


AXE_HEAD_Z = 0.645


def axe_head_material():
    """벼린 채 검게 둔 머리와 숫돌로 갈아 밝은 날. 경계는 둥근 날을 따라가고 조금 들쭉날쭉하다"""
    m = k.pbr("P_AxeHead", "metal", (0.13, 0.122, 0.115), rough=0.5, wear=0.55, grime=0.45, edge=0.0012, bump=0.0)
    N = k._NT(m)
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    col, nrm = b.inputs["Base Color"].links[0].from_socket, b.inputs["Normal"].links[0].from_socket
    vec = N.n("ShaderNodeTexCoord").outputs["Object"]
    sep = N.n("ShaderNodeSeparateXYZ")
    N.l(vec, sep.inputs["Vector"])
    s = mul(N, N.math("SUBTRACT", sep.outputs["Z"], AXE_HEAD_Z), 1.0 / 0.05)
    rim = N.math("SUBTRACT", 0.1135, mul(N, N.math("MULTIPLY", s, s), 0.0125))
    dist = N.math("SUBTRACT", rim, sep.outputs["X"])                                 #날에서 떨어진 거리
    wob = mul(N, N.math("SUBTRACT", N.noise(55.0, 3, vec).outputs["Fac"], 0.5), 0.012)
    keen = N.maprange(N.math("ADD", dist, wob), 0.0265, 0.0235, 0.0, 1.0)

    #벼린 면: 얼룩진 산화 피막과 얕은 망치 자국
    patch = N.noise(38.0, 5, vec, 0.6).outputs["Fac"]
    scale = N.ramp(patch, (0.62, 0.6, 0.58), (1.45, 1.4, 1.34), 0.35, 0.68)
    col = N.mix(1.0, col, scale, "MULTIPLY")
    #간 면: 날과 직각으로 난 숫돌 자국
    mp = N.n("ShaderNodeMapping")
    mp.inputs["Scale"].default_value = (14.0, 14.0, 900.0)
    N.l(vec, mp.inputs["Vector"])
    hone = N.noise(1.0, 3, mp.outputs["Vector"]).outputs["Fac"]
    col = N.mix(keen, col, N.ramp(hone, (0.4, 0.4, 0.395), (0.62, 0.62, 0.61), 0.3, 0.7))
    N.l(col, b.inputs["Base Color"])
    rough = N.mix(keen, N.maprange(patch, 0.3, 0.7, 0.62, 0.46), N.maprange(hone, 0.3, 0.7, 0.34, 0.24))
    N.l(rough, b.inputs["Roughness"])

    dents = N.n("ShaderNodeBump")
    dents.inputs["Distance"].default_value = 0.0012
    dents.inputs["Strength"].default_value = 0.6
    big = N.noise(70.0, 2, vec).outputs["Fac"]
    N.l(N.mix(keen, N.math("ADD", big, mul(N, patch, 0.35)), mul(N, hone, 0.05)), dents.inputs["Height"])
    N.l(nrm, dents.inputs["Normal"])
    N.l(dents.outputs["Normal"], b.inputs["Normal"])
    return m


def build_axe():
    ash = fm.pbr("P_AxeAsh", "wood", (0.33, 0.215, 0.115), rough=0.55, axis="Z", wear=0.45, grime=0.55, edge=0.001)
    steel = axe_head_material()

    #자루: 끝은 손이 빠지지 않게 벌어지고, 머리 쪽은 곧음
    segs = 24
    oval = superellipse(segs, 0.92)
    rows = []

    for z, along, across, shift in ((0.0, 0.0195, 0.0145, -0.012), (0.004, 0.0235, 0.017, -0.012), (0.02, 0.0245, 0.0175, -0.011), (0.045, 0.0205, 0.0155, -0.006),
                                    (0.08, 0.017, 0.0138, 0.0), (0.16, 0.0165, 0.0135, 0.007), (0.28, 0.0172, 0.0138, 0.009), (0.4, 0.018, 0.0138, 0.006),
                                    (0.5, 0.0195, 0.014, 0.001), (0.58, 0.022, 0.0145, 0.0), (0.62, 0.023, 0.0142, 0.0), (0.685, 0.0232, 0.0142, 0.0), (0.69, 0.0215, 0.0128, 0.0)):
        rows.append([(shift + along * c, across * s, z) for c, s in oval])

    handle = loft("handle", rows, lambda i: 0, segs, 50)
    k.assign(handle, ash)

    #머리: 뒤(망치)에서 날로 갈수록 얇아지고 높아짐. (x, 두께 반, 위쪽 높이, 아래쪽 높이, 날의 둥글기)
    ring = superellipse(28, 0.38)
    rows = []

    for x, thick, up, down, bow in ((-0.056, 0.0205, 0.025, 0.025, 0.0), (-0.053, 0.0235, 0.028, 0.028, 0.0), (-0.034, 0.0245, 0.029, 0.029, 0.0), (-0.012, 0.027, 0.029, 0.031, 0.0),
                                    (0.012, 0.0265, 0.029, 0.032, 0.0), (0.036, 0.0205, 0.029, 0.032, 0.0), (0.06, 0.0145, 0.032, 0.037, 0.003), (0.084, 0.0088, 0.037, 0.045, 0.007),
                                    (0.098, 0.0052, 0.041, 0.05, 0.01), (0.112, 0.0011, 0.044, 0.054, 0.013), (0.1135, 0.0003, 0.0445, 0.0545, 0.0135)):
        rows.append([(x - bow * s * s, thick * c, AXE_HEAD_Z + (up if s > 0 else down) * s) for c, s in ring])

    head = loft("head", rows, lambda i: 0, len(ring), 35)
    k.assign(head, steel)
    #자루 끝에 박은 쇠 쐐기
    wedge = place(slab("wedge", (0.03, 0.0035, 0.004), steel, 0.0008), T((0.0, 0.0, 0.691)))
    return [handle, head, wedge]


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    bake_on = "--nobake" not in argv
    want = [a for a in argv if not a.startswith("--")] or ["block", "stump", "cage", "rack", "axe"]
    os.makedirs(PREVIEW_DIR, exist_ok=True)

    if "block" in want:
        make_block(bake_on)

    if "stump" in want:
        make_logs("ChoppingStump", build_stump, "prop", 2048, bake_on, (("", (0.6, -1.0, 0.8), 1.3), ("_top", (0.05, -0.3, 1.0), 0.9)), dict(height=STUMP_H))

    if "cage" in want:
        make_cage(bake_on)

    if "rack" in want:
        make_logs("BlockRack", build_rack, "prop", 1024, bake_on, (("", (0.5, -1.0, 0.7), 1.2),), dict(top=RACK_TOP))

    if "axe" in want:
        make_simple("SplittingAxe", build_axe, "interact", 1024, bake_on, (("", (-0.25, -1.0, 0.15), 2.2), ("_head", (0.25, -1.0, 1.1), 1.2)), dict(edge=[0.1135, 0.0, AXE_HEAD_Z]), True)
