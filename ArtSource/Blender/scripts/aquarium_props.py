"""어항 채널의 메인 장비 3단계 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/aquarium_props.py -- [t1|t2|t3 ...] [--nobake] [--cpu]

받침(SM_AquariumStand, 1.60 x 0.65, 윗면 0.75) 위에 놓는다. 정면 -Y, 피벗은 바닥 가운데.
- t1: 70 x 40 x 40 cm 테 없는 유리 수조. 걸이식 여과기, 수조 위에 걸친 조명, 자갈과 돌 몇 개 (물 약 95 L)
- t2: 폭 1 m, 깊이 50 cm, 앞이 휜 유리에 호두나무·황동 테와 지붕. 유목과 붉은 수초를 채운 수초 어항 (약 180 L)
- t3: 폭 1.5 m, 깊이 58 cm 수조 위로 물이 찬 유리 관이 반원으로 솟은 "물 다리". 양 끝이 물에 잠겨 물고기가 공중을 건너다닌다.
      관 아래에는 이끼 섬과 분재, 작은 폭포, 달 모양 등 (약 350 L)

조각: SM_Aquarium_Tn(장비) + _Scape(바닥재·돌·유목) + _Glass(칸 0 유리, 1 유리 단면) + _Water(칸 0 수면, 1 물 옆면, 3단계만 2 폭포)
      + _Plants(잎 텍스처 T_AquaPlants, UV1에 흔들림) + _Light(빛나는 면)
물고기가 다닐 범위, 수면 높이, 조명 자리는 ArtSource/Export/Aquarium_kit.json에 UE 단위로 적는다.
"""
import math, os, random, sys

import bmesh, bpy
from mathutils import Matrix, Vector, noise

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import channel_kit as ck
from channel_kit import RX, RY, RZ, T, box, cyl, fl, fm, k, new_obj, pc, place, slab, smooth_path, tube

SHOTS = "D:/unreal/Streaming24/WorkData/Aquarium/shots"
KIT = f"{k.EXPORT_DIR}/Aquarium_kit.json"


def bumpy(x, y, s, seed=0.0):
    return noise.noise(Vector((x * s, y * s, seed)))


def clamp_in(P, top, margin=0.008):
    """잎이 유리와 수면을 뚫지 않게 안으로 밀어 넣음"""
    Q = [Vector(p) for p in ck.inset(P, margin)]

    def f(v):
        p = Vector((v.x, v.y))

        for i in range(len(Q)):
            a, b = Q[i], Q[(i + 1) % len(Q)]
            e = b - a

            if e.length < 1e-6:
                continue

            nrm = Vector((-e.y, e.x)).normalized()
            d = (p - a).dot(nrm)

            if d < 0:
                p = p - nrm * d

        return Vector((p.x, p.y, min(v.z, top - 0.004)))

    return f


def hardware(tag, warm=False):
    """장비 재질. 2·3단계는 받침과 같은 호두나무와 황동"""
    n = f"P_Aq{tag}_"
    M = dict(black=fm.pbr(n + "black", "plastic", (0.020, 0.020, 0.022), rough=0.38, wear=0.15, grime=0.3, edge=0.0008),
             rubber=fm.pbr(n + "rubber", "rubber", (0.018, 0.018, 0.019), rough=0.75, wear=0.0, grime=0.2, edge=0.0006),
             steel=fm.pbr(n + "steel", "metal", (0.60, 0.60, 0.61), rough=0.24, wear=0.1, grime=0.3, edge=0.0005))

    if warm:
        M.update(wood=fm.pbr(n + "wood", "wood", (0.150, 0.070, 0.034), color2=(0.080, 0.036, 0.018), rough=0.30, wear=0.10, grime=0.35, edge=0.0018, axis="X"),
                 brass=fm.pbr(n + "brass", "metal", (0.660, 0.440, 0.170), rough=0.24, wear=0.12, grime=0.5, edge=0.0006),
                 ivory=fm.pbr(n + "ivory", "plastic", (0.640, 0.580, 0.450), rough=0.35, wear=0.0, grime=0.2, edge=0.0004))

    return M


def scape_mats(tag, grain, gain=1.0, moss=0.2):
    n = f"P_Aq{tag}_"
    return dict(bed=ck.grain_mat(n + "bed", grain, gain),
                rock=ck.scan_mat(n + "rock", "rock_moss_set_02", (0.150, 0.145, 0.135), 1.15, moss=0.12, moss_col=(0.040, 0.062, 0.018)),
                mossy=ck.scan_mat(n + "mossy", "rock_moss_set_02", (0.120, 0.115, 0.105), 1.15, moss=0.95, moss_col=(0.060, 0.100, 0.022)),
                wood=ck.scan_mat(n + "driftwood", "bark_willow_02", (0.105, 0.062, 0.036), 0.9, moss=moss, moss_col=(0.045, 0.075, 0.018)))


def finish(tag, body, scape, loose, size, do_bake, tris_scape="hero"):
    name = f"Aquarium_{tag}"
    A = ck.make_kit(name, [(name, body)], "hero", size[0], do_bake)
    B = ck.make_kit(f"{name}_Scape", [(f"{name}_Scape", scape)], tris_scape, size[1], do_bake)

    if do_bake:
        ck.export_loose(name, loose)

    k.stats([o.name for o in loose])
    return A + B + loose


def light_sheet(name, w, d, z, y=0.0, mat=None):
    """아래를 보며 빛나는 판"""
    bm = bmesh.new()
    v = [bm.verts.new(p) for p in ((-w / 2, y - d / 2, z), (-w / 2, y + d / 2, z), (w / 2, y + d / 2, z), (w / 2, y - d / 2, z))]
    bm.faces.new(v)
    o = new_obj(name, bm)
    k.assign(o, mat or k.flat("M_AquaLight", (1, 1, 1), 0.5, emit=(1.0, 0.93, 0.82), emit_strength=12))
    return o


def lamp(loc, power, size, color=(1.0, 0.93, 0.82)):
    """미리보기용 조명"""
    li = bpy.data.lights.new("aq", "AREA")
    li.energy, li.shape, li.size, li.size_y, li.color = power, "RECTANGLE", *size, color
    o = bpy.data.objects.new("_aq", li)
    o.location = loc
    bpy.context.scene.collection.objects.link(o)
    return o


def stand():
    """크기 비교용 받침 (구워 둔 .blend 대신 상자)"""
    o = box("_stand", (-0.8, -0.325, -0.75), (0.8, 0.325, 0.0), k.flat("_M_stand", (0.10, 0.052, 0.028), 0.45), 0.004)
    return o


def views(tag, objs, hide=(), place_y=0.0):
    """place_y: 받침 위에 놓을 때 앞뒤로 옮기는 값(cm). 어항 대신 받침과 벽을 반대로 옮겨 찍음"""
    st = stand()
    fr = [box("_wall", (-2.2, 0.365, -0.75), (2.2, 0.385, 1.75), k.flat("_M_wall", (0.52, 0.46, 0.38), 0.85))]

    for o in fr + [st]:
        o.location.y -= place_y / 100

    show = [o for o in objs if o not in hide]
    ck.shot(show, f"{SHOTS}/{tag}_front.png", direction=(0.0, -1.0, 0.12), pad=0.92, size=(1400, 1000))
    ck.shot(show, f"{SHOTS}/{tag}_sofa.png", direction=(-0.55, -1.0, 0.38), pad=0.98, size=(1400, 1000))
    ck.shot(show, f"{SHOTS}/{tag}_side.png", direction=(-1.0, -0.12, 0.30), pad=0.90, size=(1400, 1000))

    for o in fr + [st]:
        bpy.data.objects.remove(o, do_unlink=True)


# ------------------------------------------------------------------ 1단계
def cord_path(pts, n):
    """받침 위를 지나 뒤 모서리(y 0.325)를 넘어 벽과의 틈으로 내려가는 전선. 마지막 점은 받침 위에 있어야 함"""
    x, back = pts[-1][0], 0.325
    pts = pts + [(x + 0.004, back - 0.006, 0.0035), (x + 0.005, back + 0.009, -0.012), (x + 0.005, back + 0.011, -0.080), (x + 0.012, back + 0.011, -0.300)]
    return [(p[0], p[1], max(p[2], 0.0030) if p[1] < back + 0.002 else p[2]) for p in smooth_path(pts, n)]


def make_t1(do_bake):
    W, D, H, t, B = 0.70, 0.40, 0.40, 0.006, 0.006
    water = 0.375
    SX, SY, SZ = W / 0.60, D / 0.30, 1.13               #안의 돌·수초 자리는 60 x 30 cm 수조 기준으로 적고 늘려 놓음
    UP = H - 0.36                                        #유리 위에 걸리는 장비가 따라 올라가는 높이
    M, S = hardware("1"), scape_mats("1", "gravel", 0.72)
    P = ck.outline(W, D)
    R = random.Random(4)
    #바닥 매트와 바닥 유리, 실리콘
    body = [slab("mat", W + 0.004, D + 0.004, 0.0, B - 0.001, 0.003, M["rubber"], 0.0008, 1, 2)]

    for sx in (-1, 1):
        for sy in (-1, 1):
            body.append(cyl(f"sil{sx}{sy}", 0.0022, 0.0022, H - B - 0.006, (sx * (W / 2 - t), sy * (D / 2 - t), (H + B) / 2), M["rubber"], "Z", 6))

    #걸이식 여과기: 수조 뒤 유리에 걸림
    x0, y0 = 0.195, D / 2
    body += [slab("hob", 0.118, 0.066, 0, 0.150, 0.014, M["black"], 0.0025, 3, 6)]
    place(body[-1], T((x0, y0 + 0.040, 0.205 + UP)))
    lid = slab("lid", 0.122, 0.070, 0, 0.012, 0.015, M["black"], 0.003, 3, 6)
    body.append(place(lid, T((x0, y0 + 0.040, 0.3560 + UP))))
    body.append(cyl("knob", 0.0075, 0.0068, 0.010, (x0 + 0.038, y0 + 0.022, 0.3725 + UP), M["steel"], "Z", 24, 0.0008))
    #물이 넘어오는 주둥이: 유리 위로 넘어가 수면으로 기울어진 혀
    bm = bmesh.new()
    prof = [(y0 + 0.012, 0.3650), (y0 - 0.020, 0.3650), (y0 - 0.046, 0.3400), (y0 - 0.048, 0.3365), (y0 - 0.022, 0.3610), (y0 + 0.012, 0.3610)]
    a, b = [[bm.verts.new((x0 + s * 0.043, y, z + UP)) for y, z in prof] for s in (-1, 1)]
    bm.faces.new(a)
    bm.faces.new(b[::-1])

    for i in range(len(prof)):
        j = (i + 1) % len(prof)
        bm.faces.new((a[i], b[i], b[j], a[j]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj("spout", bm)
    k.assign(o, M["black"])
    k.bevel(o, 0.0008, 2)
    body.append(o)
    #흡입관과 거름망
    ix, iy = x0 - 0.052, y0 - 0.026
    body.append(tube("intake", smooth_path([(ix, y0 + 0.012, 0.348 + UP), (ix, y0 - 0.006, 0.369 + UP), (ix, iy, 0.352 + UP), (ix, iy, 0.300), (ix, iy, 0.150)], 6), 0.0065, M["black"], 4))
    body.append(cyl("strain", 0.0098, 0.0092, 0.060, (ix, iy, 0.128), M["black"], "Z", 20, 0.001))
    body += [k.lathe(f"rib{i}", [(0.0095, z), (0.0112, z), (0.0112, z + 0.0022), (0.0095, z + 0.0022)], M["black"], 20) for i, z in enumerate((0.104, 0.112, 0.120, 0.128, 0.136, 0.144))]

    for o in body[-6:]:
        place(o, T((ix, iy, 0)))

    #히터: 유리관에 검은 머리
    hx, hy = -0.290, y0 - 0.022
    body += [cyl("heat", 0.0085, 0.0085, 0.150, (hx, hy, 0.185), M["steel"], "Z", 20, 0.003), cyl("heathead", 0.0105, 0.0100, 0.045, (hx, hy, 0.280), M["black"], "Z", 20, 0.002)]

    for z in (0.140, 0.262):
        body.append(cyl(f"cup{z}", 0.0110, 0.0040, 0.010, (hx, hy + 0.0115, z), M["rubber"], "Y", 16))

    #전선은 뒤로 내려 받침 뒤로 보냄
    body.append(tube("cord0", cord_path([(hx, hy, 0.300), (hx, hy, 0.350 + UP), (hx, y0 + 0.010, 0.374 + UP), (hx - 0.004, y0 + 0.020, 0.330 + UP), (hx - 0.010, y0 + 0.026, 0.120), (hx - 0.03, y0 + 0.030, 0.004), (hx - 0.07, y0 + 0.070, 0.0035)], 6), 0.0022, M["rubber"], 2))
    body.append(tube("cord1", cord_path([(x0 + 0.045, y0 + 0.070, 0.225 + UP), (x0 + 0.047, y0 + 0.080, 0.150), (x0 + 0.05, y0 + 0.070, 0.004), (x0 + 0.08, y0 + 0.074, 0.0035)], 6), 0.0022, M["rubber"], 2))
    #조명: 얇은 알루미늄 막대를 철사 다리로 유리 위에 걸침
    LZ, BL = 0.440 + UP, 0.600
    body.append(slab("bar", BL, 0.052, LZ, LZ + 0.011, 0.006, M["steel"], 0.0015, 2, 4))
    body += [box(f"fin{i}", (-BL / 2 + 0.015, -0.019 + 0.0095 * i, LZ + 0.0105), (BL / 2 - 0.015, -0.0165 + 0.0095 * i, LZ + 0.0150), M["steel"], 0.0004, 1) for i in range(5)]

    for s in (-1, 1):
        x, xb = s * (W / 2 - 0.038), s * (BL / 2 - 0.014)
        leg = [(xb, -0.014, LZ + 0.005), (x, -0.030, LZ + 0.005), (x + s * 0.030, -0.110, H + 0.010), (x + s * 0.0345, -0.120, H + 0.0035), (x + s * 0.0345, 0.120, H + 0.0035),
               (x + s * 0.030, 0.110, H + 0.010), (x, 0.030, LZ + 0.005), (xb, 0.014, LZ + 0.005)]
        body.append(tube(f"leg{s}", smooth_path(leg, 5), 0.0023, M["steel"], 3))
        body += [box(f"clip{s}{j}", (s * (W / 2 - 0.0095) - 0.0055, y - 0.009, H - 0.012), (s * (W / 2 - 0.0095) + 0.0125 * (1 if s > 0 else 0) + 0.0055, y + 0.009, H + 0.0065), M["rubber"], 0.0012, 2) for j, y in enumerate((-0.105, 0.105))]

    body.append(tube("cord2", cord_path([(-0.20, 0.022, LZ + 0.006), (-0.205, 0.080, LZ + 0.004), (-0.200, y0 + 0.020, 0.375 + UP), (-0.200, y0 + 0.030, 0.150), (-0.195, y0 + 0.040, 0.004), (-0.17, y0 + 0.072, 0.0035)], 6), 0.0019, M["rubber"], 2))

    #바닥: 뒤가 높은 자갈
    def height(x, y):
        v = min(1.0, max(0.0, (y + D / 2) / D))
        return B + 0.030 + 0.042 * v ** 1.4 + 0.010 * bumpy(x, y, 7) + 0.0035 * bumpy(x, y, 40, 3) + 0.012 * math.exp(-((x / SX + 0.10) / 0.12) ** 2 - ((y / SY - 0.03) / 0.08) ** 2)

    IN = ck.inset(P, t + 0.0005)
    scape = [ck.ground("bed", IN, B, height, S["bed"], "gravel")]
    rocks = ck.Rocks()
    inside = clamp_in(IN, 9.0, 0.002)

    for i, (x, y, size, rot, lift) in enumerate([(-0.115, 0.030, 0.185, (15, -50, 25), 0.052), (0.000, 0.058, 0.130, (0, 30, 120), 0.026), (-0.215, -0.010, 0.105, (10, 0, 200), 0.018),
                                                 (0.145, -0.030, 0.095, (0, -14, 300), 0.018), (-0.030, -0.050, 0.055, (20, 0, 70), 0.009), (0.195, 0.015, 0.060, (0, 12, 10), 0.012),
                                                 (-0.150, -0.075, 0.042, (0, 0, 140), 0.006), (0.085, -0.085, 0.036, (0, 0, 250), 0.005)]):
        x, y, size, lift = x * SX, y * SY, size * 1.17, lift * 1.17
        scape.append(rocks.add(i, (x, y, height(x, y) + lift), size, rot, S["rock"], 1500 if size > 0.1 else 700, sink=height, keep=inside))

    rocks.drop()

    for i in range(42):                                  #굵은 자갈
        x, y = R.uniform(-0.27, 0.27) * SX, R.uniform(-0.13, 0.12) * SY
        r = R.uniform(0.004, 0.0085)
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
        lay = bm.loops.layers.uv.new("src")

        for v in bm.verts:
            v.co *= 1 + 0.18 * noise.noise(v.co * 1.3 + Vector((i * 5.0, 0, 0)))

        u0 = (R.random(), R.random())

        for f in bm.faces:
            for lp in f.loops:
                lp[lay].uv = (u0[0] + lp.vert.co.x * 0.02, u0[1] + lp.vert.co.y * 0.02)

        o = new_obj(f"peb{i}", bm)
        k.assign(o, S["bed"])
        k.shade(o, 180)
        scape.append(place(o, T((x, y, height(x, y) + r * 0.25)) @ RZ(R.uniform(0, 360)) @ RX(R.uniform(-20, 20)) @ Matrix.Diagonal((r * 1.25, r, r * 0.72, 1))))

    #수초: 뒤쪽 양 끝에만
    L = ck.Leaves(8, clamp_in(P, water, t + 0.004))

    for x, y, h, n in ((-0.262, 0.095, 0.24, 8), (-0.225, 0.118, 0.29, 9), (-0.190, 0.100, 0.23, 8), (-0.150, 0.120, 0.27, 8), (-0.110, 0.115, 0.20, 7), (0.050, 0.118, 0.25, 8), (0.085, 0.120, 0.21, 7), (0.262, 0.110, 0.25, 8),
                       (-0.270, 0.060, 0.17, 7), (-0.205, 0.075, 0.20, 7), (0.262, 0.065, 0.18, 7), (0.010, 0.122, 0.20, 7)):
        x, y, h = x * SX, y * SY, h * SZ
        L.ribbon((x, y, height(x, y) - 0.004), h, n)

    on_bed = lambda x, y, dz=0.0: (x * SX, y * SY, height(x * SX, y * SY) + dz)
    L.tuft("sword", on_bed(0.215, 0.055), 18, 0.175, 0.021, lean=0.55, droop=0.95, sway=(0.0, 0.35), segs=8)

    for x, y, n, r, w in ((-0.045, 0.012, 9, 0.066, 0.025), (0.150, -0.012, 7, 0.054, 0.021), (-0.225, -0.050, 7, 0.050, 0.020)):
        L.tuft("broad", on_bed(x, y, 0.004), n, r, w, lean=1.9, droop=0.8, sway=(0.0, 0.12), segs=5)

    C = ck.clear_mats()
    loose = [ck.shell("SM_Aquarium_T1_Glass", P, t, B - 0.001, H, C["glass"], C["edge"], corner=True), ck.water_body("SM_Aquarium_T1_Water", IN, B, water, C["surface"], C["body"]),
             L.build("SM_Aquarium_T1_Plants", ck.leaf_mat()), light_sheet("SM_Aquarium_T1_Light", BL - 0.030, 0.030, LZ - 0.0006)]
    pc.save_json(KIT, T1=dict(size_cm=[70, 48, 49], glass_h=H * 100, water_z=round(water * 100, 1), bed_z=[round(height(0, -0.19) * 100, 1), round(height(0, 0.19) * 100, 1)],
                              swim_min=[-32, -17, 9], swim_max=[32, 17, 35], light=k.ue_transform(T((0, 0, LZ - 0.002)))["loc"], light_size=[57, 3], liters=95))
    objs = finish("T1", body, scape, loose, (1024, 1024), do_bake)
    lamp((0, 0, LZ - 0.004), 11, (BL - 0.030, 0.03))
    views("t1", objs)


# ------------------------------------------------------------------ 2단계
def make_t2(do_bake):
    W, D, BOW, t = 0.98, 0.42, 0.080, 0.008
    Z0, Z1, water = 0.078, 0.520, 0.492
    SY = (D + BOW) / 0.40                                #돌·유목의 앞뒤 자리는 깊이 40 cm 기준으로 적고 늘려 놓음
    M, S = hardware("2", True), scape_mats("2", "soil", 0.42, 0.72)
    P = ck.outline(W, D, 0.018, BOW, 4, 24)
    R = random.Random(9)
    OUT = lambda e: ck.inset(P, -e)
    ROOF = lambda e: ck.outline(W - 0.004 - 2 * e, D - 0.004 - 2 * e, max(0.002, 0.016 - e), BOW, 4, 24)
    #받침: 호두나무 단과 황동 띠
    body = [ck.molding("skirt", OUT(0.020), [(0.0, 0.020), (0.0, 0.036), (0.004, 0.042), (0.012, 0.046), (0.016, 0.052), (0.060, 0.052), (0.060, 0.020)], M["wood"]),
            ck.prism("floor", OUT(0.010), 0.024, 0.0765, M["wood"]),
            ck.molding("band0", OUT(0.0125), [(0.0, 0.0535), (-0.0022, 0.0555), (-0.0022, 0.0580), (0.0, 0.0600), (0.006, 0.0600), (0.006, 0.0535)], M["brass"]),
            ck.molding("sill", OUT(0.0115), [(0.0, 0.0740), (-0.0026, 0.0765), (-0.0026, 0.0800), (0.0010, 0.0835), (0.0110, 0.0850), (0.0110, 0.0740)], M["brass"])]
    feet = [(s * (W / 2 - 0.055), y) for s in (-1, 1) for y in (-D / 2 + 0.030, D / 2 - 0.045)]

    for i, (x, y) in enumerate(feet):
        body.append(place(k.lathe(f"foot{i}", [(0, 0), (0.014, 0), (0.021, 0.004), (0.024, 0.010), (0.021, 0.0165), (0.013, 0.0195), (0.018, 0.0225), (0, 0.0225)], M["brass"], 28), T((x, y, 0))))

    #네 모서리의 가는 황동 기둥
    col = [(0, Z0), (0.0125, Z0), (0.0125, Z0 + 0.008), (0.0085, Z0 + 0.013), (0.0100, Z0 + 0.020), (0.0060, Z0 + 0.030), (0.0052, 0.290), (0.0075, 0.296), (0.0085, 0.300), (0.0075, 0.304),
           (0.0052, 0.310), (0.0060, Z1 - 0.030), (0.0100, Z1 - 0.020), (0.0085, Z1 - 0.013), (0.0125, Z1 - 0.008), (0.0125, Z1 + 0.002), (0, Z1 + 0.002)]
    posts = [(s * (W / 2 + 0.002), y) for s in (-1, 1) for y in (-D / 2 - 0.001, D / 2 + 0.001)]
    body += [place(k.lathe(f"col{i}", col, M["brass"], 20), T((x, y, 0))) for i, (x, y) in enumerate(posts)]
    #지붕: 황동 테 → 호두나무 처마 → 낮은 지붕 → 황동 난간
    ZT = Z1
    body += [ck.molding("rim", OUT(0.0115), [(0.0, ZT - 0.012), (-0.0026, ZT - 0.009), (-0.0026, ZT - 0.004), (0.0, ZT), (0.0200, ZT), (0.0200, ZT - 0.012)], M["brass"]),
             ck.molding("cornice", OUT(0.014), [(0.0, ZT), (-0.002, ZT + 0.010), (-0.006, ZT + 0.020), (-0.014, ZT + 0.030), (-0.018, ZT + 0.034), (-0.018, ZT + 0.044), (0.004, ZT + 0.050),
                                                 (0.030, ZT + 0.050), (0.030, ZT)], M["wood"]),
             ck.molding("band1", OUT(0.0325), [(0.0, ZT + 0.0355), (-0.0016, ZT + 0.0372), (-0.0016, ZT + 0.0400), (0.0, ZT + 0.0420), (0.004, ZT + 0.0420), (0.004, ZT + 0.0355)], M["brass"]),
             ck.molding("roof", ROOF, [(0.0, ZT + 0.040), (0.0, ZT + 0.058), (0.010, ZT + 0.074), (0.030, ZT + 0.083), (0.060, ZT + 0.087), (0.140, ZT + 0.088), (0.140, ZT + 0.040)], M["wood"]),
             ck.prism("rooftop", ROOF(0.139), ZT + 0.070, ZT + 0.088, M["wood"])]
    rail = ck.inset(P, -0.010)
    path = [Vector((*p, ZT + 0.074)) for p in rail] + [Vector((*rail[0], ZT + 0.074))]
    body.append(tube("rail", path, 0.0024, M["brass"], 3))
    #난간 구슬
    acc, step = 0.0, 0.0338

    for a, b in zip(path, path[1:]):
        L0 = (b - a).length

        while acc < L0:
            q = a.lerp(b, acc / L0)
            bead = [(0, 0.0), (0.0030, 0.0), (0.0018, 0.004), (0.0034, 0.009), (0.0042, 0.0125), (0.0034, 0.016), (0.0018, 0.020), (0.0018, 0.025), (0, 0.025)]
            body.append(place(k.lathe("bal", bead, M["brass"], 10), T((q.x, q.y, ZT + 0.0485))))
            acc += step

        acc -= L0

    fin = [(0, 0), (0.0110, 0), (0.0120, 0.004), (0.0080, 0.010), (0.0050, 0.016), (0.0095, 0.024), (0.0115, 0.032), (0.0090, 0.041), (0.0040, 0.048), (0.0050, 0.052), (0.0025, 0.060), (0, 0.066)]
    body += [place(k.lathe(f"fin{i}", fin, M["brass"], 20), T((x, y, ZT + 0.044))) for i, (x, y) in enumerate([(s * (W / 2 + 0.010), y) for s in (-1, 1) for y in (-D / 2 - 0.008, D / 2 + 0.006)])]
    #앞 처마 가운데의 온도계 장식
    yf = -D / 2 - BOW - 0.0265
    dial = RX(90)
    body += [place(k.lathe("dialrim", [(0, 0), (0.0285, 0), (0.0300, 0.003), (0.0300, 0.008), (0.0270, 0.0115), (0.0235, 0.0105), (0.0235, 0.0070), (0, 0.0070)], M["brass"], 48), T((0, yf - 0.0005, ZT + 0.024)) @ dial),
             place(k.lathe("dialface", [(0, 0.0060), (0.0238, 0.0060), (0.0238, 0.0080), (0, 0.0080)], M["ivory"], 40), T((0, yf - 0.0005, ZT + 0.024)) @ dial)]

    for i in range(11):
        a = math.radians(-125 + 25 * i)
        body.append(place(box(f"tick{i}", (-0.0004, 0.0165, 0.0078), (0.0004, 0.0215, 0.0084), M["black"]), T((0, yf - 0.0005, ZT + 0.024)) @ dial @ Matrix.Rotation(-a, 4, "Z")))

    body.append(place(box("needle", (-0.0007, -0.005, 0.0082), (0.0007, 0.0190, 0.0090), M["black"]), T((0, yf - 0.0005, ZT + 0.024)) @ dial @ RZ(-32)))

    for s in (-1, 1):                                    #온도계 양옆의 덩굴 장식
        for q in (0, 1):
            pts = [(s * (0.036 + 0.020 * u + (0.012 if q else 0)), yf - 0.004 + 0.035 * (0.036 + 0.02 * u) * 0.6, ZT + 0.024 + (1 - 2 * q) * 0.011 * math.sin(u * 2.4)) for u in [j / 10 * 2.6 for j in range(11)]]
            body.append(tube(f"vine{s}{q}", pts, 0.0016, M["brass"], 2))

    #물 안의 유리관 대신 뒤 모서리에 선 황동 여과기 관
    for s, zlo in ((-1, 0.150), (1, 0.400)):
        x = s * (W / 2 - 0.050)
        y = D / 2 - 0.030
        body.append(tube(f"pipe{s}", smooth_path([(x, y, ZT + 0.01), (x, y, 0.45), (x, y, zlo + 0.03), (x - s * (0.0 if s < 0 else 0.03), y - (0.0 if s < 0 else 0.012), zlo)], 5), 0.0062, M["brass"], 4))

        if s < 0:
            body.append(cyl("rose", 0.0105, 0.0095, 0.050, (x, y, 0.135), M["brass"], "Z", 20, 0.0015))

    IN = ck.inset(P, t + 0.0005)

    def height(x, y):
        v = min(1.0, max(0.0, (y + D / 2 + BOW) / (D + BOW)))
        side = 0.050 * math.exp(-((x + 0.27) / 0.20) ** 2) + 0.034 * math.exp(-((x - 0.34) / 0.13) ** 2)
        return Z0 + 0.022 + 0.052 * v ** 1.5 + side * v ** 0.7 + 0.010 * bumpy(x, y, 6) + 0.0025 * bumpy(x, y, 45, 3)

    scape = [ck.ground("bed", IN, Z0, height, S["bed"], "soil")]
    rocks = ck.Rocks()
    inside = clamp_in(IN, 9.0, 0.002)

    for i, (x, y, size, rot, lift, mossy) in enumerate([(-0.300, 0.020, 0.200, (10, -24, 30), 0.045, 1), (-0.150, -0.010, 0.120, (0, 12, 130), 0.022, 0), (-0.385, -0.070, 0.110, (0, 0, 220), 0.020, 0),
                                                        (0.340, 0.020, 0.150, (0, 20, 300), 0.030, 1), (0.245, -0.055, 0.080, (15, 0, 80), 0.014, 0), (-0.060, -0.085, 0.052, (0, 0, 10), 0.008, 0),
                                                        (0.420, -0.060, 0.070, (0, 0, 160), 0.012, 0), (-0.215, -0.110, 0.060, (0, 30, 260), 0.010, 0)]):
        y, size, lift = y * SY, size * 1.12, lift * 1.12
        scape.append(rocks.add(i, (x, y, height(x, y) + lift), size, rot, S["mossy" if mossy else "rock"], 1500 if size > 0.1 else 700, sink=height, keep=inside))

    rocks.drop()
    #유목: 왼쪽 돌에서 오른쪽 위로 뻗음
    deep = lambda pts: [(x, y * SY, z) for x, y, z in pts]
    main, spine = ck.limb("wood0", deep([(-0.330, 0.030, 0.150), (-0.250, 0.015, 0.215), (-0.120, 0.000, 0.270), (0.030, -0.020, 0.330), (0.170, -0.010, 0.352), (0.290, 0.010, 0.420)]),
                          [0.034, 0.030, 0.024, 0.017, 0.011, 0.004], S["wood"], 14, 3)
    scape.append(main)
    twigs = [([(-0.180, 0.007, 0.248), (-0.140, 0.050, 0.310), (-0.120, 0.070, 0.390), (-0.060, 0.085, 0.455)], [0.018, 0.012, 0.008, 0.003]),
             ([(-0.060, -0.008, 0.296), (0.010, -0.060, 0.290), (0.090, -0.095, 0.250), (0.150, -0.110, 0.190)], [0.014, 0.010, 0.007, 0.003]),
             ([(0.090, -0.016, 0.343), (0.140, 0.035, 0.400), (0.170, 0.050, 0.460)], [0.010, 0.006, 0.0025]),
             ([(-0.270, 0.018, 0.200), (-0.330, -0.030, 0.270), (-0.400, -0.045, 0.350), (-0.420, -0.030, 0.430)], [0.016, 0.011, 0.007, 0.003]),
             ([(0.200, -0.006, 0.365), (0.270, -0.045, 0.350), (0.345, -0.060, 0.375)], [0.008, 0.005, 0.002]),
             ([(-0.300, 0.025, 0.165), (-0.240, -0.050, 0.130), (-0.150, -0.070, 0.095)], [0.022, 0.015, 0.008])]
    lines = [spine]

    for i, (pts, rad) in enumerate(twigs):
        o, ln = ck.limb(f"twig{i}", deep(pts), rad, S["wood"], 9, 20 + i)
        scape.append(o)
        lines.append(ln)

    L = ck.Leaves(21, clamp_in(P, water, t + 0.004))
    z = lambda x, y: height(x, y) - 0.003

    for i in range(42):                                  #뒤 오른쪽: 붉은 줄기 수초 숲
        x, y = R.uniform(0.18, 0.45), R.uniform(0.050, 0.185)
        L.stem((x, y, z(x, y)), R.uniform(0.18, 0.31) * (0.8 + (x - 0.18)), red=0.55, leaf=0.026)

    for i in range(32):                                  #뒤 왼쪽: 연두 줄기 수초
        x, y = R.uniform(-0.46, -0.30), R.uniform(0.060, 0.185)
        L.stem((x, y, z(x, y)), R.uniform(0.16, 0.27), red=0.0, leaf=0.023)

    for i in range(18):
        x, y = R.uniform(-0.24, 0.16), R.uniform(0.115, 0.190)
        L.ribbon((x, y, z(x, y)), R.uniform(0.24, 0.36), 6)

    for x, y, r in ((0.060, 0.050, 0.17), (0.130, 0.025, 0.13)):
        L.tuft("sword", (x, y, z(x, y)), 18, r, 0.020, lean=0.60, droop=0.95, sway=(0.0, 0.35), segs=7)

    for ln, picks in ((lines[0], (4, 9, 14, 19)), (lines[4], (4, 9)), (lines[2], (5,)), (lines[6], (3, 8))):
        for i in picks:                                  #유목에 붙은 음지 식물과 이끼
            p, r = ln[min(i, len(ln) - 1)]
            top = p + Vector((0, 0, r * 0.8))
            L.tuft("broad", top, 12, 0.052, 0.018, lean=2.2, droop=0.7, sway=(0.0, 0.12), segs=5)

    for ln in lines:
        for i, (p, r) in enumerate(ln):
            if i % 3 == 1 and r > 0.0045:
                L.moss(p + Vector((0, 0, r * 0.30)), r * 1.0 + 0.003, 70, size=0.0058, aspect=0.55)

    spots = []

    for _ in range(1900):                                #앞쪽 잔디 수초
        x, y = R.uniform(-0.47, 0.47), R.uniform(-D / 2 - BOW + 0.012, 0.01)

        if bumpy(x, y, 7, 9) + 0.25 * (y / SY + 0.12) / 0.12 > -0.12 and y > -D / 2 - BOW * (1 - (x / 0.49) ** 2) + 0.012:
            spots.append((x, y, z(x, y)))

    L.carpet(spots[:1030], 0.020, 4)
    C = ck.clear_mats()
    loose = [ck.shell("SM_Aquarium_T2_Glass", P, t, Z0, Z1 - 0.004, C["glass"], C["edge"]), ck.water_body("SM_Aquarium_T2_Water", IN, Z0, water, C["surface"], C["body"]),
             L.build("SM_Aquarium_T2_Plants", ck.leaf_mat()), light_sheet("SM_Aquarium_T2_Light", 0.880, 0.200, ZT + 0.0395, 0.01)]
    pc.save_json(KIT, T2=dict(size_cm=[105, 57, 65], place_y=-4.0, glass_h=44.2, water_z=round(water * 100, 1), bed_z=[round(height(0, -0.25) * 100, 1), round(height(0, 0.19) * 100, 1)],
                              swim_min=[-46, -18, 17], swim_max=[46, 18, 47], light=k.ue_transform(T((0, 0.01, ZT + 0.035)))["loc"], light_size=[88, 20], liters=180))
    objs = finish("T2", body, scape, loose, (2048, 2048), do_bake)
    lamp((0, 0.0, ZT + 0.036), 25, (0.88, 0.20))
    views("t2", objs, place_y=-4.0)


# ------------------------------------------------------------------ 3단계
def arch_tube(name, r, radius, zc, mat, below, segs=36, n=64, caps=False):
    """반원으로 솟은 관. 양 끝은 물속으로 below만큼 곧게 내려감"""
    rows = [((-radius, zc - below), (-1, 0))] + [((radius * -math.cos(math.pi * i / n), zc + radius * math.sin(math.pi * i / n)), (-math.cos(math.pi * i / n), math.sin(math.pi * i / n))) for i in range(n + 1)]
    rows += [((radius, zc - below), (1, 0))]
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    V, run, prev = [], [], None

    for (x, z), (nx, nz) in rows:
        run.append((run[-1] + math.dist((x, z), prev)) if prev else 0.0)
        prev = (x, z)
        V.append([bm.verts.new((x + nx * r * math.cos(math.tau * j / segs), r * math.sin(math.tau * j / segs), z + nz * r * math.cos(math.tau * j / segs))) for j in range(segs)])

    for i in range(len(V) - 1):
        for j in range(segs):
            q = (j + 1) % segs
            f = bm.faces.new((V[i][j], V[i][q], V[i + 1][q], V[i + 1][j]))

            for lp, c in zip(f.loops, ((j, i), (j + 1, i), (j + 1, i + 1), (j, i + 1))):
                lp[uv].uv = (run[c[1]], c[0] / segs * math.tau * r)

    bm.normal_update()
    bm.faces.ensure_lookup_table()
    f = bm.faces[0]
    c = f.calc_center_median()

    if f.normal.dot(c - Vector((-radius, 0, c.z))) < 0:
        bmesh.ops.reverse_faces(bm, faces=bm.faces[:])

    o = new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 180)
    return o


def make_t3(do_bake):
    W, D, t = 1.50, 0.58, 0.010
    SY = D / 0.40                                        #섬 밖의 돌·유목·수초의 앞뒤 자리는 깊이 40 cm 기준으로 적고 늘려 놓음
    Z0, Z1, water = 0.074, 0.500, 0.470
    AR, AZ, TR = 0.555, 0.440, 0.078                     #물 다리: 반원 반지름, 중심 높이, 관 바깥 반지름
    TOP = AZ + AR
    M, S = hardware("3", True), scape_mats("3", "gravel", 0.62, 0.6)
    P = ck.outline(W, D, 0.055, 0.0, 10)
    OUT = lambda e: ck.inset(P, -e)
    R = random.Random(31)
    #받침: 물결 테를 두른 호두나무와 황동 띠
    body = [ck.molding("skirt", OUT(0.020), [(0.0, 0.004), (0.0, 0.022), (0.003, 0.030), (0.010, 0.035), (0.014, 0.042), (0.080, 0.042), (0.080, 0.004)], M["wood"]),
            ck.prism("floor", OUT(0.009), 0.0, 0.0735, M["wood"]),
            ck.molding("band0", OUT(0.0225), [(0.0, 0.0085), (-0.0018, 0.0100), (-0.0018, 0.0150), (0.0, 0.0165), (0.006, 0.0165), (0.006, 0.0085)], M["brass"]),
            ck.molding("band1", OUT(0.0105), [(0.0, 0.0430), (-0.0020, 0.0448), (-0.0020, 0.0480), (0.0, 0.0498), (0.006, 0.0498), (0.006, 0.0430)], M["brass"]),
            ck.molding("sill", OUT(0.0105), [(0.0, 0.0705), (-0.0026, 0.0730), (-0.0026, 0.0765), (0.0010, 0.0800), (0.0100, 0.0815), (0.0100, 0.0705)], M["brass"]),
            ck.molding("rim", OUT(0.0032), [(0.0, Z1 - 0.010), (-0.0016, Z1 - 0.008), (-0.0016, Z1 - 0.001), (0.0006, Z1 + 0.0024), (0.0126, Z1 + 0.0024), (0.0140, Z1), (0.0140, Z1 - 0.010), (0.0128, Z1 - 0.010), (0.0128, Z1 - 0.0004),
                                                (0.0034, Z1 - 0.0004), (0.0034, Z1 - 0.010)], M["brass"])]
    yf = -D / 2 - 0.0095

    for i, x in enumerate((-0.090, -0.045, 0.045, 0.090)):  #물살·조명 손잡이
        body.append(place(k.lathe(f"knob{i}", [(0, 0), (0.0120, 0), (0.0120, 0.002), (0.0088, 0.003), (0.0088, 0.011), (0.0075, 0.0130), (0, 0.0130)], M["brass"], 28), T((x, yf, 0.0605)) @ RX(90)))

    body += [place(k.lathe("dialrim", [(0, 0), (0.0165, 0), (0.0175, 0.002), (0.0175, 0.006), (0.0150, 0.0080), (0.0132, 0.0072), (0.0132, 0.005), (0, 0.005)], M["brass"], 40), T((0, yf, 0.0560)) @ RX(90)),
             place(k.lathe("dialface", [(0, 0.0045), (0.0134, 0.0045), (0.0134, 0.0058), (0, 0.0058)], M["ivory"], 32), T((0, yf, 0.0560)) @ RX(90)),
             place(box("needle", (-0.0005, -0.003, 0.0058), (0.0005, 0.0110, 0.0064), M["black"]), T((0, yf, 0.0560)) @ RX(90) @ RZ(-28))]

    #물 다리를 잡는 황동 목테: 양 끝(물 위), 어깨 둘, 꼭대기
    def collar(name, ang, h, extra=0.0):
        """반원의 각도(도, 0이 왼쪽 끝) 자리에 관을 감싸는 테"""
        r = TR + 0.0008
        prof = [(r, -h / 2), (r + 0.0045 + extra, -h / 2), (r + 0.0065 + extra, -h / 2 + 0.003), (r + 0.0045 + extra, -h / 2 + 0.007), (r + 0.0045, h / 2 - 0.007), (r + 0.0065 + extra, h / 2 - 0.003), (r + 0.0045 + extra, h / 2), (r, h / 2)]
        a = math.radians(ang)
        o = k.lathe(name, prof, M["brass"], 56)
        return place(o, T((-AR * math.cos(a), 0, AZ + AR * math.sin(a))) @ RY(ang))

    lift = math.degrees(math.asin((Z1 + 0.030 - AZ) / AR))
    body += [collar("collarL", lift, 0.026, 0.002), collar("collarR", 180 - lift, 0.026, 0.002), collar("ringL", 48, 0.014), collar("ringR", 132, 0.014), collar("ringT", 90, 0.034, 0.001)]

    for s in (-1, 1):                                    #목테를 수조 테에 얹는 가로대와 받침 팔
        x = s * AR * math.cos(math.radians(lift))
        z = Z1 + 0.0065

        for sy in (-1, 1):
            body.append(tube(f"arm{s}{sy}", smooth_path([(x, sy * (TR + 0.003), Z1 + 0.030), (x, sy * (TR + 0.030), Z1 + 0.027), (x, sy * (D / 2 - 0.040), Z1 + 0.010), (x, sy * (D / 2 - 0.004), z)], 6), 0.0050, M["brass"], 4))
            body.append(slab(f"shoe{s}{sy}", 0.046, 0.024, Z1 + 0.001, Z1 + 0.008, 0.006, M["brass"], 0.0015, 2, 4))
            place(body[-1], T((x, sy * (D / 2 - 0.007), 0)))
            body.append(tube(f"scroll{s}{sy}", [(x, sy * (TR + 0.018 + 0.024 * u * math.cos(u * 5.5)), Z1 + 0.052 + 0.022 * u * math.sin(u * 5.5)) for u in [j / 22 for j in range(23)]], 0.0024, M["brass"], 2))

    #관 바깥을 따라 테를 잇는 황동 살. 유리가 옅게 보이는 낮에도 테가 떠 보이지 않게
    ribs = [math.radians(lift + (180 - 2 * lift) * i / 60) for i in range(61)]
    body += [tube(f"rib{s}", [(-(AR + (TR + 0.0030) * math.cos(0.42)) * math.cos(a), s * (TR + 0.0030) * math.sin(0.42), AZ + (AR + (TR + 0.0030) * math.cos(0.42)) * math.sin(a)) for a in ribs], 0.0024, M["brass"], 2) for s in (-1, 1)]
    #꼭대기: 공기를 빼는 밸브 (물이 관 안에 떠 있는 원리)
    zt = TOP + TR
    body += [place(k.lathe("valve", [(0, 0), (0.0200, 0), (0.0200, 0.005), (0.0120, 0.009), (0.0090, 0.014), (0.0090, 0.026), (0.0130, 0.030), (0.0130, 0.038), (0.0070, 0.043), (0, 0.044)], M["brass"], 32), T((0, 0, zt + 0.003))),
             cyl("valvebar", 0.0032, 0.0032, 0.052, (0, 0, zt + 0.037), M["brass"], "X", 14, 0.0008),
             tube("nip", smooth_path([(0, 0.008, zt + 0.022), (0, 0.026, zt + 0.023), (0, 0.038, zt + 0.012), (0, 0.040, zt + 0.000)], 5), 0.0036, M["brass"], 3)]
    #달 등: 꼭대기 테에 매달림
    MR, MZ = 0.062, TOP - TR - 0.030 - 0.062
    body += [tube("chain", [(0, 0, TOP - TR + 0.001), (0, 0, MZ + MR - 0.002)], 0.0018, M["brass"], 2),
             place(k.lathe("mooncap", [(0, -0.004), (0.0230, -0.0085), (0.0245, -0.0070), (0.0200, 0.0010), (0.0090, 0.0060), (0.0050, 0.0120), (0, 0.0130)], M["brass"], 32), T((0, 0, MZ + MR)))]
    #뒤쪽 양 끝에서 수초를 비추는 갓등
    lamps = []

    for s in (-1, 1):
        x, y = s * 0.300, D / 2 + 0.006
        hx, hy, hz = s * 0.330, 0.030, Z1 + 0.150
        body.append(tube(f"neck{s}", smooth_path([(x, y, Z1 - 0.050), (x, y, Z1 + 0.060), (x, y, Z1 + 0.170), (x + s * 0.008, y - 0.050, Z1 + 0.235), (hx, hy + 0.030, Z1 + 0.225), (hx, hy, hz + 0.040)], 7), 0.0042, M["brass"], 4))
        body.append(slab(f"clamp{s}", 0.036, 0.018, Z1 - 0.062, Z1 + 0.012, 0.005, M["brass"], 0.0015, 2, 4))
        place(body[-1], T((x, y + 0.001, 0)))
        shade = [(0, 0.046), (0.0100, 0.046), (0.0130, 0.038), (0.0200, 0.031), (0.0400, 0.019), (0.0520, 0.002), (0.0525, 0.0), (0.0505, 0.0), (0.0385, 0.0160), (0.0180, 0.0270), (0, 0.0275)]
        body.append(place(k.lathe(f"shade{s}", shade, M["brass"], 40), T((hx, hy, hz))))
        lamps.append((hx, hy, hz + 0.012))

    IN = ck.inset(P, t + 0.0005)

    def height(x, y):
        v = min(1.0, max(0.0, (y + D / 2) / D))
        isle = 0.085 * math.exp(-(x / 0.20) ** 2 - ((y - 0.02) / 0.18) ** 2)
        side = 0.030 * (abs(x) / 0.7) ** 3
        return Z0 + 0.022 + 0.030 * v ** 1.4 + isle + side * v + 0.010 * bumpy(x, y, 5) + 0.003 * bumpy(x, y, 42, 3)

    scape = [ck.ground("bed", IN, Z0, height, S["bed"], "gravel", 24)]
    rocks = ck.Rocks()
    inside = clamp_in(IN, 9.0, 0.002)
    #가운데 섬: 물속 받침돌 → 수면을 뚫고 나온 이끼 바위
    isle = [(0, -0.120, 0.030, 0.195, 0.290, (0, -15, 20), 1), (5, 0.120, 0.035, 0.190, 0.300, (10, 10, 200), 1), (4, 0.000, 0.060, 0.290, 0.330, (0, 0, 90), 1), (6, -0.075, 0.020, 0.340, 0.270, (0, 8, 300), 1),
            (4, 0.085, 0.035, 0.360, 0.260, (0, -10, 60), 1), (3, 0.000, 0.055, 0.455, 0.290, (0, 0, 10), 1), (6, 0.085, 0.070, 0.480, 0.185, (0, 6, 200), 1), (5, -0.110, 0.045, 0.450, 0.180, (0, 0, 20), 1),
            (1, 0.000, -0.065, 0.225, 0.190, (0, 0, 10), 0), (2, -0.190, -0.050, 0.160, 0.150, (0, 14, 170), 0), (3, 0.200, -0.045, 0.165, 0.150, (0, -8, 310), 0), (2, 0.050, -0.030, 0.310, 0.150, (0, 0, 60), 1),
            (4, 0.082, 0.030, 0.548, 0.175, (0, 0, 140), 1), (5, 0.020, 0.090, 0.330, 0.270, (0, 0, 130), 1), (6, -0.030, 0.085, 0.230, 0.250, (0, 0, 40), 1),       #폭포가 나오는 돌, 뒤가 비치는 틈을 막는 돌 둘
            (2, -0.105, -0.130, 0.165, 0.190, (0, 10, 70), 1), (0, 0.095, -0.150, 0.150, 0.170, (0, -8, 250), 0), (3, 0.020, 0.170, 0.205, 0.260, (0, 0, 30), 1), (1, -0.130, 0.150, 0.180, 0.200, (0, 0, 190), 1)]     #섬 앞뒤 기슭

    for i, x, y, z, size, rot, mossy in isle:
        scape.append(rocks.add(i, (x, y, z), size, rot, S["mossy" if mossy else "rock"], 1350, stretch=(1, 0.95, 1.15), sink=height, keep=inside))

    for i, (x, y, size, rot, lift) in enumerate([(-0.480, 0.040, 0.170, (0, -18, 80), 0.040), (-0.390, -0.050, 0.095, (0, 0, 220), 0.016), (0.500, 0.030, 0.185, (0, 22, 150), 0.045), (0.400, -0.070, 0.090, (0, 0, 40), 0.015),
                                                 (-0.620, -0.040, 0.080, (0, 0, 300), 0.014), (0.630, -0.060, 0.070, (0, 0, 100), 0.012), (-0.290, -0.110, 0.055, (0, 0, 0), 0.008), (0.300, -0.120, 0.050, (0, 0, 190), 0.008)]):
        y, size, lift = y * SY, size * 1.15, lift * 1.15
        scape.append(rocks.add(i + 3, (x, y, height(x, y) + lift), size, rot, S["rock"], 1000, sink=height, keep=inside))

    rocks.drop()
    #분재: 섬 왼쪽에서 오른쪽으로 휘어 오름
    ROOT = Vector((-0.045, 0.040, 0.535))
    trunk, spine = ck.limb("bonsai", [ROOT + Vector(v) for v in ((0.010, 0, -0.030), (0.000, 0, 0.000), (-0.022, -0.006, 0.034), (-0.010, 0.004, 0.066), (0.026, 0.002, 0.090), (0.040, 0.000, 0.120))],
                           [0.019, 0.0155, 0.0120, 0.0095, 0.0070, 0.0030], S["wood"], 12, 5, 0.22, 6, 0.2)
    scape.append(trunk)
    pads = []

    for i, (a, v, r0) in enumerate([(12, (-0.078, 0.010, 0.022), 0.0060), (17, (-0.050, -0.030, 0.030), 0.0046), (20, (0.052, -0.022, 0.006), 0.0050), (24, (0.050, 0.030, 0.014), 0.0042)]):
        p = spine[a][0]
        q = p + Vector(v)
        o, _ = ck.limb(f"branch{i}", [p, p.lerp(q, 0.5) + Vector((0, 0, 0.008)), q], [r0, r0 * 0.7, r0 * 0.35], S["wood"], 7, 40 + i, 0.15, 5, 0.2)
        scape.append(o)
        pads.append(q)

    for i, s in enumerate((-1, 1, -1)):                  #바위를 타고 내려가는 뿌리
        o, _ = ck.limb(f"root{i}", [ROOT + Vector((0.004, 0, 0.004)), ROOT + Vector((s * 0.026, -0.020 - 0.008 * i, -0.010)), ROOT + Vector((s * 0.046, -0.044 - 0.010 * i, -0.044)), ROOT + Vector((s * 0.052, -0.052 - 0.01 * i, -0.090))],
                       [0.0085, 0.0062, 0.0042, 0.0020], S["wood"], 7, 60 + i, 0.2, 5, 0.2)
        scape.append(o)

    #물속 유목: 섬에서 양옆으로 뻗은 뿌리
    lines = []

    for i, (pts, rad) in enumerate([([(0.040, 0.020, 0.310), (0.210, -0.010, 0.290), (0.310, 0.010, 0.230), (0.430, -0.020, 0.180)], [0.024, 0.018, 0.012, 0.005]),
                                    ([(-0.050, 0.010, 0.335), (-0.230, -0.030, 0.310), (-0.330, -0.020, 0.340), (-0.420, 0.000, 0.410)], [0.022, 0.016, 0.010, 0.004]),
                                    ([(-0.210, -0.022, 0.312), (-0.280, -0.070, 0.250), (-0.350, -0.090, 0.180)], [0.012, 0.008, 0.004]), ([(0.230, -0.008, 0.280), (0.300, 0.050, 0.330), (0.370, 0.060, 0.400)], [0.012, 0.008, 0.003])]):
        o, ln = ck.limb(f"drift{i}", [(x, y * SY, z) for x, y, z in pts], rad, S["wood"], 11, 80 + i)
        scape.append(o)
        lines.append(ln)

    keep = clamp_in(P, water, t + 0.004)
    L = ck.Leaves(33, keep)
    z = lambda x, y: height(x, y) - 0.003

    for s in (-1, 1):
        for _ in range(28):                              #양 끝 줄기 수초
            x, y = s * R.uniform(0.36, 0.70), R.uniform(0.070, 0.250)
            L.stem((x, y, z(x, y)), R.uniform(0.15, 0.29), red=0.50 if s > 0 else 0.0, leaf=0.026)

        for _ in range(12):
            x, y = s * R.uniform(0.24, 0.72), R.uniform(0.150, 0.260)
            L.ribbon((x, y, z(x, y)), R.uniform(0.24, 0.36), 6, 0.0085)

        L.tuft("sword", (s * 0.330, 0.070, z(s * 0.330, 0.070)), 18, 0.170, 0.021, lean=0.6, droop=0.95, sway=(0.0, 0.35), segs=8)
        L.tuft("broad", (s * 0.560, -0.085, z(s * 0.560, -0.085)), 9, 0.070, 0.027, lean=1.9, droop=0.8, sway=(0.0, 0.12), segs=5)

    for ln in lines:
        for i, (p, r) in enumerate(ln):
            if i % 3 == 1:
                L.moss(p + Vector((0, 0, r * 0.30)), r * 1.0 + 0.003, 60, size=0.0062, aspect=0.55)

        L.tuft("broad", ln[8][0] + Vector((0, 0, ln[8][1] * 0.7)), 12, 0.058, 0.020, lean=2.2, droop=0.7, sway=(0.0, 0.12), segs=5)

    spots = []

    for _ in range(2000):
        x, y = R.uniform(-0.72, 0.72), R.uniform(-0.270, 0.03)

        if bumpy(x, y, 6, 4) > 0.02:
            spots.append((x, y, z(x, y)))

    L.carpet(spots[:700], 0.021, 4, 0.0026)
    #물 밖: 분재 잎과 바위 이끼, 작은 고사리
    L.clip = None

    for q, (rx, ry, rz, n) in zip(pads + [spine[-1][0] + Vector((0, 0, 0.004)), spine[16][0] + Vector((-0.030, 0.012, 0.030))],
                                  ((0.040, 0.032, 0.014, 260), (0.032, 0.028, 0.012, 190), (0.036, 0.030, 0.013, 220), (0.034, 0.028, 0.012, 190), (0.046, 0.038, 0.020, 340), (0.030, 0.026, 0.012, 160))):
        L.pad(q + Vector((0, 0, 0.005)), rx, ry, rz, n, 0.0095)

    bpy.context.view_layer.update()
    rock_objs = [o for o in scape if o.data.materials[0] == S["mossy"]]
    dg = bpy.context.evaluated_depsgraph_get()
    from mathutils.bvhtree import BVHTree
    trees = []

    for o in rock_objs:
        k.join([o], o.name)
        trees.append(BVHTree.FromPolygons([v.co.copy() for v in o.data.vertices], [list(f.vertices) for f in o.data.polygons]))

    def top_of(x, y):
        hits = [q for q in (tr.ray_cast(Vector((x, y, 0.8)), Vector((0, 0, -1))) for tr in trees) if q[0]]
        return max(hits, key=lambda q: q[0].z) if hits else (None, None)

    for i in range(170):
        x, y = R.uniform(-0.19, 0.19), R.uniform(-0.09, 0.15)
        p, nrm = top_of(x, y)[:2]

        if p and p.z > water + 0.006 and nrm.z > 0.25:
            L.moss(p - nrm * 0.002, R.uniform(0.007, 0.014), 20, nrm, 0.0062)

    for x, y in ((0.060, 0.010), (-0.110, 0.020), (0.110, 0.070), (0.020, 0.000)):
        p = top_of(x, y)[0]

        if p and p.z > water:
            L.tuft("sword", p, 8, 0.045, 0.008, lean=0.9, droop=0.9, sway=(0.0, 0.15), segs=4)

    #작은 폭포: 섬 오른쪽 바위에서 수면으로
    C = ck.clear_mats()
    fall = None
    FX, G = 0.082, 9.81
    bm = bmesh.new()
    lay = bm.loops.layers.uv.new("UVMap")
    over = lambda y: max((q[0].z for q in (top_of(FX + e, y) for e in (-0.018, 0, 0.018)) if q[0]), default=water)
    top = [Vector((FX, 0.045 - 0.004 * i, over(0.045 - 0.004 * i) + 0.0025)) for i in range(40)]
    lip = next(i for i in range(4, 39) if top[i].z - top[i + 1].z > 0.006)   #돌 윗면이 꺾이는 곳

    for i in range(1, lip + 1):
        top[i].z = min(top[i].z, top[i - 1].z - 0.0003)

    top[0].z -= 0.008                                    #돌 틈에서 솟는 시작점

    for speed in [0.20 + 0.04 * i for i in range(15)]:   #아래 바위에 걸리지 않는 가장 느린 물살
        T1 = math.sqrt(2 * (top[lip].z - water) / G)
        drop = [top[lip] + Vector((0, -speed * u, -G / 2 * u * u)) for u in [T1 * j / 16 for j in range(1, 17)]]

        if all(p.z >= over(p.y) for p in drop[:-1]):
            break

    path = top[:lip + 1] + drop
    path[-1].z = water + 0.001
    print("FALL lip", tuple(round(c, 3) for c in top[lip]), "end", tuple(round(c, 3) for c in path[-1]), "speed", round(speed, 2))
    rows, run = [], 0.0

    for i, p in enumerate(path):
        w = 0.018 + 0.010 * i / len(path)
        run += (p - path[i - 1]).length if i else 0
        rows.append(([bm.verts.new(p + Vector((w * u, -0.0040 * (1 - u * u), 0.0030 * (1 - u * u)))) for u in [-1 + j / 4 for j in range(9)]], run))

    for (a, ra), (b, rb) in zip(rows, rows[1:]):
        for j in range(8):
            f = bm.faces.new((a[j], a[j + 1], b[j + 1], b[j]))

            for lp, c in zip(f.loops, ((j, ra), (j + 1, ra), (j + 1, rb), (j, rb))):
                lp[lay].uv = (c[0] / 8 * 0.03, -c[1])     #폭 방향 0~0.03. 재질이 양 가장자리를 옅게 함

    for i in range(80):                                  #떨어진 자리의 거품
        a, d, r = R.uniform(0, math.tau), R.random() ** 0.7, R.uniform(0.0022, 0.0058)
        c = path[-1] + Vector((0.046 * d * math.cos(a), 0.026 * d * math.sin(a), 0.0006))
        ball = bmesh.ops.create_icosphere(bm, subdivisions=1, radius=r, matrix=T(c))["verts"]

        for f in {f for v in ball for f in v.link_faces}:
            for lp in f.loops:
                q = lp.vert.co - c
                lp[lay].uv = (0.015 + q.x, q.y + q.z - 1.0)   #재질이 시작점(v=0)을 옅게 하므로 멀리 둠

    fall = new_obj("fall", bm)
    k.assign(fall, C["fall"])
    k.shade(fall, 180)

    for f in fall.data.polygons:
        if len(f.vertices) == 4 and f.normal.y > 0:
            f.flip()

    glass = k.join([ck.shell("g0", P, t, Z0, Z1 - 0.004, C["glass"], C["edge"]), arch_tube("g1", TR, AR, AZ, C["tube"], 0.080)], "SM_Aquarium_T3_Glass")
    wat = k.join([ck.water_body("w0", IN, Z0, water, C["surface"], C["body"], 14), arch_tube("w1", TR - 0.005, AR, AZ, C["body"], 0.02), fall], "SM_Aquarium_T3_Water")
    emit = k.flat("M_AquaLight", (1, 1, 1), 0.5, emit=(1.0, 0.93, 0.82), emit_strength=8)
    moon_mat = k.flat("M_AquaMoon", (0.9, 0.86, 0.74), 0.6, emit=(1.0, 0.86, 0.60), emit_strength=1.6)
    nt = moon_mat.node_tree
    tx = nt.nodes.new("ShaderNodeTexImage")
    tx.image = ck.image(f"{k.EXPORT_DIR}/Aquarium_T3/T_AquaMoon_BC.png", True)
    nt.links.new(tx.outputs["Color"], next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED").inputs["Emission Color"])
    parts = []

    for q in lamps:
        parts.append(place(k.lathe("bulb", [(0, -0.004), (0.020, -0.002), (0.030, 0.004), (0.026, 0.010), (0, 0.011)], emit, 24), T(q)))

    bpy.ops.mesh.primitive_uv_sphere_add(segments=40, ring_count=24, radius=MR, location=(0, 0, 0))
    moon = bpy.context.object
    k.assign(moon, moon_mat)

    k.shade(moon, 180)
    parts.append(place(moon, T((0, 0, MZ)) @ RZ(75)))
    light = k.join(parts, "SM_Aquarium_T3_Light")
    loose = [glass, wat, L.build("SM_Aquarium_T3_Plants", ck.leaf_mat()), light]
    pc.save_json(KIT, T3=dict(size_cm=[154, 62, round((zt + 0.047) * 100, 1)], glass_h=round((Z1 - Z0) * 100, 1), water_z=round(water * 100, 1), bed_z=[round(height(0.4, -0.28) * 100, 1), round(height(0.4, 0.28) * 100, 1)],
                              swim_min=[-71, -25, 16], swim_max=[71, 25, 45], island=dict(half_x=26, half_y=26, note="물고기 높이에서 잰 바위 범위. 섬 앞뒤로는 지나갈 틈이 없어 좌우는 arch로 건넘"), light=[k.ue_transform(T(q))["loc"] for q in lamps], moon=k.ue_transform(T((0, 0, MZ)))["loc"],
                              moon_r=MR * 100, arch=dict(center_z=AZ * 100, radius=AR * 100, tube_r=round((TR - 0.005) * 100, 1), note="XZ 평면의 반원. 중심 (0, 0, center_z)에서 radius 떨어진 선이 물고기가 건너는 길. 양 끝은 수면 아래로 이어짐"), liters=350))
    objs = finish("T3", body, scape, loose, (2048, 2048), do_bake, "hero")

    for q in lamps:
        lamp((q[0], q[1], q[2] - 0.016), 9, (0.05, 0.05))

    p = bpy.data.lights.new("moon", "POINT")
    p.energy, p.color, p.shadow_soft_size = 2.5, (1.0, 0.86, 0.60), MR
    o = bpy.data.objects.new("_moon", p)
    o.location = (0, -0.09, MZ)
    bpy.context.scene.collection.objects.link(o)
    views("t3", objs)
    ck.shot(objs, f"{SHOTS}/t3_isle.png", direction=(-0.25, -1.0, 0.12), pad=0.42, size=(1400, 1000))


MAKE = dict(t1=make_t1, t2=make_t2, t3=make_t3)

if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []

    if "--nobake" in args:                               #메시를 내보내지 않으니 자리 값도 바꾸지 않음
        KIT = f"{SHOTS}/_preview_kit.json"

    for name in [a for a in args if not a.startswith("--")] or list(MAKE):
        fl.reset()
        k.setup_scene()
        MAKE[name]("--nobake" not in args)
        print("DONE", name)
