"""새 모이주기 채널의 모이통 3단계 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/feeder_props.py -- [t1|t2|t3 ...] [--nobake] [--cpu]

- t1: 기둥 위의 삼나무 쟁반
- t2: 유리 옆면과 너와지붕이 있는 호퍼. 양 끝에 수엣 케이지, 기둥에 다람쥐 막이
- t3: 구리 지붕 육각 정자. 가운데 유리 사일로, 양쪽 팔에 매단 관형 모이통, 앞의 물그릇

기둥은 땅 아래 0.3 m까지 내려가 울퉁불퉁한 마당에도 뜨지 않는다. 원점은 지면 가운데.
단계마다 따로 내보내는 메시 (굽지 않음)
- SM_BirdFeeder_Tn_Seed: 쟁반에 깔린 모이 / _Fill: 통 안의 모이 / _TubeFill: 매단 통 두 개의 모이
  원점이 모이 바닥이라 Z 배율로 남은 양을 줄일 수 있다. 재질은 T_BirdSeed 타일
- _Glass: 유리(칸 0)와 단면(칸 1), _Water: 물그릇의 물
모이 바닥 자리와 새가 앉을 자리는 ArtSource/Export/BirdFeeder_kit.json에 UE 단위(cm)로 적는다.
"""
import math, os, random, sys

import bmesh, bpy
from mathutils import Matrix, Vector, noise

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import channel_kit as ck
from channel_kit import RX, RY, RZ, T, box, cyl, fl, fm, k, new_obj, pc, place, prism, slab, smooth_path, tube

SHOTS = "D:/unreal/Streaming24/WorkData/BirdFeeder/shots"
KIT = f"{k.EXPORT_DIR}/BirdFeeder_kit.json"
DEEP = -0.30


def ue(p):
    return k.ue_transform(T(p))["loc"]


def ngon(n, r, turn=0.0):
    return [(r * math.cos(math.tau * i / n + turn), r * math.sin(math.tau * i / n + turn)) for i in range(n)]


def turned(name, prof, mat, M=None, segs=40, angle=40):
    o = k.lathe(name, prof, mat, segs, angle)
    return place(o, M) if M else o


def plate(name, pts, x0, x1, mat, bev=0.002):
    """(y, z) 윤곽을 X로 두껍게 만든 판"""
    bm = bmesh.new()
    a, b = [[bm.verts.new((x, y, z)) for y, z in pts] for x in (x0, x1)]
    bm.faces.new(a)
    bm.faces.new(b[::-1])

    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        bm.faces.new((a[i], b[i], b[j], a[j]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj(name, bm)
    k.assign(o, mat)
    k.bevel(o, bev, 2, angle=35)
    return o


def rod(name, a, b, r, mat, segs=12):
    a, b = Vector(a), Vector(b)
    v = b - a
    o = cyl(name, r, r, v.length, (0, 0, v.length / 2), mat, "Z", segs)
    return place(o, T(a) @ v.to_track_quat("Z", "Y").to_matrix().to_4x4())


def seed_bed(name, P, z0, height, M=None, rings=14, shape=None):
    """모이 더미. 원점이 z0이 되도록 만들고 M으로 옮김. shape: 정점을 고치는 함수(기울어진 통)"""
    o = ck.ground(name, P, 0.0, lambda x, y: height(x, y) - z0, bpy.data.materials["M_BirdSeed"], "seed", rings)
    o.data.uv_layers["src"].name = "UVMap"

    if shape:
        for v in o.data.vertices:
            v.co = shape(v.co)

    return place(o, M) if M else o


def lump(x, y, amp=0.006, f=22.0):
    return amp * noise.noise(Vector((x * f, y * f, 3.1))) + amp * 0.4 * noise.noise(Vector((x * f * 3, y * f * 3, 7.7)))


def mats(tag):
    n = f"P_Feed{tag}_"
    wood = lambda key, a, b, axis: fm.pbr(f"P_GBench_Feed{tag}{key}", "wood", a, color2=b, rough=0.68, wear=0.45, grime=0.55, edge=0.003, axis=axis)
    A, B = (0.40, 0.255, 0.150), (0.27, 0.165, 0.095)    #삼나무
    M = dict(wx=wood("wx", A, B, "X"), wy=wood("wy", A, B, "Y"), wz=wood("wz", A, B, "Z"),
             roof=wood("roof", (0.27, 0.215, 0.165), (0.17, 0.135, 0.105), "Y"),
             iron=fm.pbr(n + "iron", "painted", (0.022, 0.023, 0.024), color2=(0.22, 0.20, 0.18), rough=0.48, wear=0.35, grime=0.5, edge=0.0010),
             zinc=fm.pbr(n + "zinc", "metal", (0.50, 0.51, 0.52), rough=0.42, wear=0.2, grime=0.5, edge=0.0008),
             brass=fm.pbr(n + "brass", "metal", (0.600, 0.390, 0.150), rough=0.30, wear=0.15, grime=0.6, edge=0.0008),
             copper=fm.pbr(n + "copper", "metal", (0.200, 0.078, 0.042), rough=0.58, wear=0.2, grime=0.7, edge=0.0010),
             green=fm.pbr(n + "green", "painted", (0.135, 0.270, 0.225), color2=(0.42, 0.19, 0.11), rough=0.55, wear=0.55, grime=0.5, edge=0.0025),
             cream=fm.pbr(n + "cream", "painted", (0.50, 0.455, 0.365), color2=(0.24, 0.18, 0.13), rough=0.50, wear=0.35, grime=0.5, edge=0.0020),
             suet=fm.pbr(n + "suet", "stone", (0.50, 0.38, 0.22), rough=0.7, grime=0.3, edge=0.004))
    m, N, b, _ = ck.mk.new_mat("M_BirdSeed")
    uv = ck.uv_node(N, "UVMap")
    d = f"{k.EXPORT_DIR}/BirdSeed/T_BirdSeed"
    N.l(ck.mk.tex(N, ck.image(f"{d}_BC.png", True), uv), b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.6
    M["glass"], M["edge"] = ck.clear("M_FeederGlass", (0.96, 0.985, 0.975)), ck.clear("M_FeederGlassEdge", (0.45, 0.80, 0.70), 1.6)
    M["water"] = ck.clear("M_FeederWater", (0.90, 0.97, 0.96), 1.0, 0.04, 1.33)
    return M


def screws(tag, spots, mat, r=0.0045):
    """[(위치, 바깥 방향)] 나사 머리"""
    out = []

    for i, (p, d) in enumerate(spots):
        Q = T(p) @ Vector(d).to_track_quat("Z", "Y").to_matrix().to_4x4()
        out += [turned(f"{tag}{i}", [(0, -0.002), (r, -0.002), (r, 0.0006), (r * 0.7, 0.0017), (0, 0.0020)], mat, Q, 14)]

    return out


def finish(tag, body, loose, info, pad, do_bake, size=2048):
    """loose: {접미사: (부품 목록, 원점)}"""
    name = f"BirdFeeder_{tag}"
    out = ck.make_kit(name, [(name, body)], "hero", size, do_bake, gap=6.0)
    extra, origin = [], {}

    for key, (parts, o0) in loose.items():
        o = k.join(parts, f"SM_{name}_{key}") if len(parts) > 1 else parts[0]
        o.name = f"SM_{name}_{key}"
        o.data.transform(T(-Vector(o0)))
        k.link(o, "Pieces")
        extra.append(o)
        origin[key] = ue(o0)

    k.stats([o.name for o in extra])

    if do_bake:
        ck.export_loose(name, extra)

    pc.save_json(KIT, **{tag: dict(origin=origin, **info)})

    for o, (_, o0) in zip(extra, loose.values()):
        o.matrix_world = T(o0)

    man = box("_h175", (-1.25, -0.15, 0.0), (-0.95, 0.15, 1.75), k.flat("_M_man", (0.22, 0.24, 0.28), 0.8), 0.05)
    bpy.context.view_layer.update()
    every = out + extra
    low = tag.lower()
    ck.shot(every + [man], f"{SHOTS}/{low}_size.png", direction=(0.45, -1.0, 0.18), pad=1.0, size=(1200, 1200))
    bpy.data.objects.remove(man, do_unlink=True)
    ck.shot(every, f"{SHOTS}/{low}_all.png", direction=(-0.7, -1.0, 0.45), pad=0.8, size=(1200, 1400))
    #기둥은 빼고 모이통에 맞춘 구도
    ck.shot([o for o in extra if not o.name.endswith("Water")], f"{SHOTS}/{low}_near.png", direction=(0.6, -1.0, 0.40), pad=pad, size=(1400, 1100))

    for o, _ in zip(extra, loose):
        o.matrix_world = Matrix()


def post(M, s, top):
    return [box("post", (-s / 2, -s / 2, DEEP), (s / 2, s / 2, top), M["wz"], 0.004, 2)]


def brace(name, a, b, w, mat, M):
    """기둥에서 쟁반 밑으로 가는 비스듬한 버팀대. (x, z) 평면에서 a → b"""
    (x0, z0), (x1, z1) = a, b
    pts = [(x0, z0), (x0, z0 + 0.050), (x1 - 0.050, z1), (x1, z1)]
    o = plate(name, pts, -w / 2, w / 2, mat, 0.003)
    return place(o, M @ RZ(-90))


# ------------------------------------------------------------------ 1단계
def make_t1(do_bake):
    M = mats("1")
    H, W, t = 1.120, 0.200, 0.014                        #쟁반 바닥 높이, 반폭, 판 두께
    P = post(M, 0.070, H - 0.022)
    P.append(box("flange", (-0.085, -0.085, H - 0.022), (0.085, 0.085, H), M["wx"], 0.003, 2))
    P += [brace(f"brace{a}", (0.034, H - 0.165), (0.150, H - 0.001), 0.028, M["wz"], RZ(a)) for a in (0, 90, 180, 270)]
    #바닥: 물이 빠지게 틈을 둔 널 네 장
    n, gap = 4, 0.004
    w = (2 * (W - t) - gap * (n - 1)) / n

    for i in range(n):
        y = -(W - t) + i * (w + gap)
        P.append(box(f"floor{i}", (-(W - t), y, H), (W - t, y + w, H + 0.012), M["wx"], 0.0015))

    for s in (-1, 1):                                    #테: 앞뒤가 길고 옆이 사이에 끼임
        P.append(box(f"rimy{s}", (-W, min(s * W, s * (W - t)), H - 0.006), (W, max(s * W, s * (W - t)), H + 0.046), M["wx"], 0.0025, 2))
        P.append(box(f"rimx{s}", (min(s * W, s * (W - t)), -W + t, H - 0.006), (max(s * W, s * (W - t)), W - t, H + 0.046), M["wy"], 0.0025, 2))

    P += screws("sc", [((sx * (W - t / 2), sy * W, H + z), (0, sy, 0)) for sx in (-1, 1) for sy in (-1, 1) for z in (0.008, 0.032)], M["zinc"])
    IN = W - t - 0.0005
    h = lambda x, y: H + 0.016 + 0.020 * math.exp(-((x * 0.9) ** 2 + (y + 0.02) ** 2) / 0.011) + 0.006 * math.exp(-((x + 0.09) ** 2 + (y - 0.09) ** 2) / 0.004) + lump(x, y)
    seed = seed_bed("seed", ck.outline(2 * IN, 2 * IN), H + 0.010, h, T((0, 0, H + 0.010)))
    finish("T1", P, dict(Seed=([seed], (0, 0, H + 0.010))),
           dict(perch=[ue(p) for p in ((0, -W + t / 2, H + 0.046), (W - t / 2, 0, H + 0.046), (-W + t / 2, 0, H + 0.046), (0, W - t / 2, H + 0.046))]), 1.1, do_bake)


# ------------------------------------------------------------------ 2단계
def shingles(tag, y0, z0, L, pitch, half, mat, seed):
    """한쪽 지붕면. 처마(y0, z0)에서 위로 겹쳐 올린 너와. y0의 부호가 지붕면의 방향"""
    R, out, s = random.Random(seed), [], math.copysign(1, y0)
    rows = 6
    step = L / rows
    B = T((0, y0, z0)) @ RZ(0 if s < 0 else 180) @ RX(math.degrees(pitch))

    for r in range(rows):
        x = -half + R.uniform(-0.03, 0.0)

        while x < half:
            w = R.uniform(0.045, 0.085)
            a, b = max(x, -half), min(x + w, half)
            x += w + 0.0025

            if b - a < 0.012:
                continue

            o = box(f"{tag}{r}_{len(out)}", (a, 0, 0), (b, min(step * 1.75, L - r * step + 0.004), 0.0070), mat, 0.0015)
            out.append(place(o, B @ T((0, r * step + R.uniform(-0.003, 0.003), 0.0075)) @ RX(-3.2 + R.uniform(-0.5, 0.5))))

    out.append(place(box(f"{tag}deck", (-half + 0.004, 0.004, -0.012), (half - 0.004, L, 0.001), mat, 0.001), B))
    return out


def make_t2(do_bake):
    M = mats("2")
    H, X, Y = 1.150, 0.290, 0.190                        #쟁반 높이, 반폭, 반깊이
    P = post(M, 0.090, H - 0.024)
    P += [box("flange", (-0.130, -0.110, H - 0.024), (0.130, 0.110, H), M["wx"], 0.003, 2)]
    P += [brace(f"brace{a}", (0.044, H - 0.215), (0.190 if a % 180 == 0 else 0.150, H - 0.001), 0.034, M["wz"], RZ(a)) for a in (0, 90, 180, 270)]
    #다람쥐 막이: 기둥을 두르는 고깔
    P.append(turned("baffle", [(0.066, 0.838), (0.072, 0.846), (0.075, 0.838), (0.140, 0.796), (0.215, 0.742), (0.222, 0.734), (0.2215, 0.728), (0.2185, 0.730), (0.212, 0.738), (0.140, 0.790), (0.070, 0.832)], M["iron"], None, 56))
    P.append(turned("bafring", [(0.060, 0.830), (0.0735, 0.830), (0.0735, 0.862), (0.060, 0.862)], M["zinc"], None, 40))
    P.append(turned("bafp", [(0, 0.828), (0.064, 0.828), (0.064, 0.858), (0, 0.858)], M["iron"], None, 40))
    #쟁반
    t = 0.016
    P.append(box("floor", (-X + 0.002, -Y + 0.002, H), (X - 0.002, Y - 0.002, H + 0.016), M["wx"], 0.002))

    for s in (-1, 1):
        P.append(box(f"rimy{s}", (-X - 0.006, min(s * Y, s * (Y + t)), H - 0.008), (X + 0.006, max(s * Y, s * (Y + t)), H + 0.036), M["wx"], 0.004, 3))
        P.append(box(f"rimx{s}", (min(s * (X - 0.004), s * (X + 0.012)), -Y, H - 0.008), (max(s * (X - 0.004), s * (X + 0.012)), Y, H + 0.036), M["wy"], 0.004, 3))
        #앞뒤 횃대
        P.append(rod(f"perch{s}", (-X + 0.030, s * (Y + 0.070), H + 0.030), (X - 0.030, s * (Y + 0.070), H + 0.030), 0.0080, M["wx"], 16))
        P += [rod(f"perchs{s}{x}", (x, s * (Y + 0.012), H + 0.014), (x, s * (Y + 0.078), H + 0.030), 0.0045, M["brass"], 12) for x in (-0.20, 0.0, 0.20)]

    #양 끝 판: 집 모양. 아래가 좁고 위로 벌어지는 유리 홈
    EX, E0, E1, RIDGE = 0.235, H + 0.016, H + 0.300, H + 0.435
    y_lo, y_hi = 0.070, 0.128
    pitch = math.atan2(RIDGE - E1, 0.150)

    for s in (-1, 1):
        pts = [(-0.108, E0), (0.108, E0), (0.125, E0 + 0.05), (0.150, E1), (0.0, RIDGE), (-0.150, E1), (-0.125, E0 + 0.05)]
        P.append(plate(f"end{s}", pts, min(s * EX, s * (EX + 0.018)), max(s * EX, s * (EX + 0.018)), M["wz"], 0.003))

        for q in (-1, 1):                                #유리를 잡는 쫄대
            a, b = Vector((s * (EX - 0.006), q * (y_lo + 0.005), E0 + 0.020)), Vector((s * (EX - 0.006), q * (y_hi + 0.004), E1 + 0.004))
            v = b - a
            P.append(place(box(f"stop{s}{q}", (-0.0065, -0.005, 0), (0.0065, 0.005, v.length), M["wz"], 0.0015), T(a) @ v.to_track_quat("Z", "Y").to_matrix().to_4x4()))

        #수엣 케이지
        x0 = s * (EX + 0.018)
        zc = E0 + 0.150
        P.append(box(f"suet{s}", (min(x0 + s * 0.006, x0 + s * 0.036), -0.056, zc - 0.056), (max(x0 + s * 0.006, x0 + s * 0.036), 0.056, zc + 0.056), M["suet"], 0.005, 3))
        x1 = x0 + s * 0.043

        for i in range(6):
            c = -0.064 + 0.0256 * i
            P.append(rod(f"cv{s}{i}", (x1, c, zc - 0.066), (x1, c, zc + 0.066), 0.0017, M["iron"], 8))
            P.append(rod(f"ch{s}{i}", (x1, -0.066, zc + c), (x1, 0.066, zc + c), 0.0017, M["iron"], 8))

        for i in range(6):
            c = -0.064 + 0.0256 * i

            for q in (-1, 1):
                P.append(rod(f"cs{s}{i}{q}", (x0, q * 0.066, zc + c), (x1, q * 0.066, zc + c), 0.0017, M["iron"], 8))
                P.append(rod(f"ct{s}{i}{q}", (x0, c, zc + q * 0.066), (x1, c, zc + q * 0.066), 0.0017, M["iron"], 8))

        P += [tube(f"cf{s}{q}", [(x1, -0.066, zc + q * 0.066), (x1, 0.066, zc + q * 0.066)], 0.0028, M["iron"], 3) for q in (-1, 1)]
        #박공의 둥근 황동 문장
        P.append(turned(f"badge{s}", [(0, 0), (0.024, 0), (0.026, 0.002), (0.024, 0.005), (0.019, 0.004), (0, 0.005)], M["brass"], T((s * (EX + 0.018), 0, E1 + 0.050)) @ RY(90 * s), 36))
        P += screws(f"es{s}", [((x0, y, E0 + 0.030), (s, 0, 0)) for y in (-0.085, 0.085)], M["brass"])

    #모이를 양쪽으로 가르는 바닥 쐐기
    P.append(plate("wedge", [(-0.060, E0), (0.060, E0), (0.0, E0 + 0.045)], -EX, EX, M["wx"], 0.001))
    #지붕
    ov, half = 0.075, EX + 0.090
    L = math.hypot(0.150 + ov, (0.150 + ov) * math.tan(pitch)) + 0.004
    ez = E1 - ov * math.tan(pitch) + 0.004

    for s in (-1, 1):
        P += shingles(f"sh{s}", s * (0.150 + ov), ez, L, pitch, half, M["roof"], 5 + s)

    top = RIDGE + 0.022
    P.append(plate("ridge", [(-0.052, top - 0.046), (-0.046, top - 0.050), (0.0, top - 0.004), (0.046, top - 0.050), (0.052, top - 0.046), (0.006, top + 0.004), (-0.006, top + 0.004)], -half - 0.004, half + 0.004, M["copper"], 0.0012))

    for s in (-1, 1):
        P.append(turned(f"fin{s}", [(0, 0), (0.011, 0), (0.013, 0.004), (0.007, 0.010), (0.006, 0.018), (0.014, 0.028), (0.016, 0.037), (0.012, 0.047), (0.005, 0.054), (0.003, 0.066), (0, 0.068)], M["copper"], T((s * (half - 0.020), 0, top + 0.002)), 28))
        #처마 끝 박공널
        for q in (-1, 1):
            a = Vector((s * (half + 0.004), 0, RIDGE + 0.006))
            b = Vector((s * (half + 0.004), q * (0.150 + ov + 0.004), ez - 0.002))
            v = b - a
            o = box(f"barge{s}{q}", (-0.005, 0, -0.024), (0.005, v.length, 0.010), M["wy"], 0.0015)
            P.append(place(o, T(a) @ (RZ(180) if q < 0 else Matrix()) @ RX(math.degrees(math.atan2(v.z, abs(v.y))))))

    #유리 두 장
    G = []

    for q in (-1, 1):
        a, b = (q * y_lo, E0 + 0.022), (q * y_hi, E1 + 0.002)
        bm = bmesh.new()
        xs = (EX - 0.002)
        v = [bm.verts.new(c) for c in ((-xs, *a), (xs, *a), (xs, *b), (-xs, *b))]
        bm.faces.new(v if q < 0 else v[::-1])
        e = [bm.verts.new(c) for c in ((-xs, a[0], a[1]), (xs, a[0], a[1]), (xs, a[0] - q * 0.003, a[1]), (-xs, a[0] - q * 0.003, a[1]))]
        f = bm.faces.new(e if q > 0 else e[::-1])
        f.material_index = 1
        o = new_obj(f"pane{q}", bm)
        o.data.materials.append(M["glass"])
        o.data.materials.append(M["edge"])
        G.append(o)

    glass = G
    #통 안의 모이: 위로 벌어진 모양
    z_f = E0 + 0.002
    half_y = lambda z: y_lo - 0.003 + (y_hi - y_lo) * max(0.0, z - 0.020) / (E1 - E0 - 0.020)

    def taper(c):
        return Vector((c.x, c.y / 0.100 * half_y(c.z), c.z))

    fill = seed_bed("fill", ck.outline(2 * EX - 0.002, 0.200), z_f, lambda x, y: z_f + 0.205 + 0.012 * math.cos(x * 7) + lump(x, y, 0.005), T((0, 0, z_f)), 12, taper)
    z_s = H + 0.014
    beds = []

    for q in (-1, 1):
        w = Y - 0.050
        beds.append(seed_bed(f"seed{q}", ck.outline(2 * X - 0.010, w), z_s, lambda x, y, q=q: z_s + 0.006 + 0.022 * max(0.0, 0.5 - q * y / w) ** 1.2 * max(0.0, 1 - (abs(x) / 0.27) ** 4) + lump(x, y + q, 0.004), T((0, q * (0.049 + w / 2), z_s)), 12))

    finish("T2", P, dict(Seed=(beds, (0, 0, z_s)), Fill=([fill], (0, 0, z_f)), Glass=(glass, (0, 0, 0))),
           dict(perch=[ue((x, s * (Y + 0.070), H + 0.038)) for s in (-1, 1) for x in (-0.18, 0.0, 0.18)] + [ue((0, 0, top + 0.004))]), 1.5, do_bake)


# ------------------------------------------------------------------ 3단계
def hexloft(name, prof, mat, angle=30):
    """육각 단면을 [(꼭짓점 반지름, z)...]으로 쌓음"""
    bm = bmesh.new()
    rings = [[bm.verts.new((x, y, z)) for x, y in ngon(6, r)] for r, z in prof]

    for a, b in zip(rings, rings[1:]):
        for i in range(6):
            j = (i + 1) % 6
            bm.faces.new((a[i], a[j], b[j], b[i]))

    o = new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, angle)
    return o


def make_t3(do_bake):
    M = mats("3")
    H, R = 1.260, 0.390                                  #바닥판 윗면, 꼭짓점 반지름
    #돌림 기둥과 주철 밑동
    P = [turned("post", [(0, DEEP), (0.050, DEEP), (0.050, 0.200), (0.058, 0.215), (0.062, 0.240), (0.054, 0.265), (0.047, 0.285), (0.052, 0.400), (0.053, 0.560), (0.047, 0.720), (0.043, 0.800), (0.052, 0.815), (0.056, 0.835), (0.052, 0.855), (0.043, 0.870), (0.043, 1.060), (0.054, 1.080), (0.060, 1.100), (0.060, 1.130), (0, 1.130)], M["cream"], None, 44),
         turned("shoe", [(0.048, -0.05), (0.165, -0.05), (0.165, 0.012), (0.158, 0.022), (0.120, 0.032), (0.095, 0.050), (0.078, 0.090), (0.068, 0.140), (0.070, 0.150), (0.066, 0.160), (0.048, 0.160)], M["iron"], None, 48)]
    P += [place(plate(f"rib{i}", [(0.060, 0.020), (0.142, 0.018), (0.110, 0.045), (0.086, 0.085), (0.068, 0.138), (0.060, 0.138)], -0.005, 0.005, M["iron"], 0.0015), RZ(60 * i)) for i in range(6)]
    #바닥판 밑의 받침: 잔 모양 + 까치발 여섯
    P.append(turned("cup", [(0.050, 1.115), (0.070, 1.125), (0.095, 1.155), (0.135, 1.190), (0.175, 1.205), (0.180, H - 0.040), (0, H - 0.040)], M["cream"], None, 48))

    for i in range(6):
        c = smooth_path([(0.050, 0, 1.030), (0.095, 0, 1.060), (0.150, 0, 1.130), (0.230, 0, 1.180), (0.330, 0, H - 0.044)], 6)
        P.append(place(tube(f"arm{i}", c, 0.0070, M["iron"], 4), RZ(60 * i)))
        curl = [(0.165 + 0.030 * (1 - j / 16 * 0.75) * math.cos(math.radians(30 + 24 * j)), 0, 1.178 + 0.030 * (1 - j / 16 * 0.75) * math.sin(math.radians(30 + 24 * j)) - 0.010) for j in range(17)]
        P.append(place(tube(f"curl{i}", [(x + 0.045, y, z - 0.032) for x, y, z in curl], 0.0040, M["iron"], 3), RZ(60 * i)))

    #바닥판
    P.append(prism("floor", ngon(6, R), H - 0.040, H - 0.012, M["wx"], 0.004))
    P.append(prism("floor2", ngon(6, R - 0.018), H - 0.014, H, M["wx"], 0.0015))
    P.append(ck.molding("rail", ngon(6, R + 0.004), [(0, H - 0.030), (0, H + 0.016), (0.005, H + 0.024), (0.013, H + 0.024), (0.018, H + 0.016), (0.018, H - 0.030)], M["cream"], 35))
    P.append(ck.molding("railb", ngon(6, R + 0.0065), [(0, H - 0.004), (0, H + 0.004), (0.006, H + 0.005), (0.006, H - 0.005)], M["brass"], 35))
    #깎은 기둥 여섯
    RP, C0, C1 = R - 0.036, H, H + 0.400
    col = [(0, 0), (0.019, 0), (0.019, 0.030), (0.015, 0.036), (0.017, 0.044), (0.012, 0.054), (0.010, 0.070), (0.0135, 0.110), (0.0140, 0.150), (0.0105, 0.215), (0.0095, 0.250), (0.0135, 0.258), (0.0145, 0.266), (0.0115, 0.276), (0.018, 0.290), (0.018, C1 - C0), (0, C1 - C0)]

    for i in range(6):
        x, y = ngon(6, RP)[i]
        P.append(turned(f"col{i}", [(r, C0 + z) for r, z in col], M["cream"], T((x, y, 0)), 18))

    #기둥 사이의 아치 널
    side = RP                                            #정육각형은 변 = 반지름
    for i in range(6):
        n, w, z0 = 16, side / 2 - 0.010, C0 + 0.290
        arch = [(w - 2 * w * j / n, z0 + 0.082 * math.sqrt(max(0.0, 1 - (1 - 2 * j / n) ** 2)) ** 0.9) for j in range(n + 1)]
        pts = [(-w, C1), (w, C1)] + arch
        o = plate(f"arch{i}", pts, -0.006, 0.006, M["cream"], 0.0012)
        P.append(place(o, RZ(60 * i + 30) @ T((RP * math.cos(math.radians(30)), 0, 0))))
        P.append(place(turned(f"drop{i}", [(0, 0.006), (0.004, 0.005), (0.0075, -0.004), (0.0065, -0.013), (0, -0.018)], M["brass"], None, 18), RZ(60 * i + 30) @ T((RP * math.cos(math.radians(30)), 0, z0 + 0.078))))

    P.append(ck.molding("frieze", ngon(6, RP + 0.028), [(0, C1 - 0.004), (0, C1 + 0.022), (-0.010, C1 + 0.034), (0.060, C1 + 0.034), (0.060, C1 - 0.004)], M["cream"], 30))
    #종 모양 구리 지붕
    E = C1 + 0.028
    bell = [(0.455, E - 0.010), (0.470, E - 0.008), (0.472, E - 0.002), (0.462, E + 0.006), (0.410, E + 0.022), (0.350, E + 0.048), (0.295, E + 0.084), (0.245, E + 0.130), (0.200, E + 0.182), (0.158, E + 0.236), (0.118, E + 0.285), (0.080, E + 0.325), (0.050, E + 0.350), (0.036, E + 0.362)]
    under = [(0.040, E + 0.004), (0.440, E + 0.004), (0.455, E - 0.010)]
    P.append(hexloft("roof", under + bell[1:], M["green"], angle=28))

    for i in range(6):                                   #추녀 마루와 면의 이음 줄
        M6 = RZ(60 * i)
        P.append(place(tube(f"hip{i}", smooth_path([(r + 0.001, 0, z + 0.002) for r, z in bell[3:]], 2), 0.0070, M["green"], 3), M6))
        P.append(place(turned(f"hipb{i}", [(0, -0.012), (0.007, -0.010), (0.0115, 0.0), (0.007, 0.010), (0, 0.012)], M["copper"], T((0.474, 0, E + 0.002)), 18), M6))

        for q in (-0.36, 0.0, 0.36):
            pts = []

            for r, z in bell[3:12]:
                a, b = Vector((r, 0, z)), Vector((r * 0.5, r * math.sin(math.radians(60)), z))
                f = 0.5 + q * 0.9
                pts.append(a.lerp(b, f) + Vector((0, 0, 0.0015)))

            P.append(place(tube(f"seam{i}{q}", pts, 0.0030, M["green"], 2), M6))

    #꼭대기 장식과 새 풍향계
    zt = E + 0.355
    P.append(turned("finial", [(0, zt - 0.010), (0.052, zt - 0.010), (0.054, zt), (0.040, zt + 0.010), (0.022, zt + 0.018), (0.016, zt + 0.030), (0.030, zt + 0.044), (0.036, zt + 0.062), (0.030, zt + 0.080), (0.014, zt + 0.092), (0.008, zt + 0.104), (0.0045, zt + 0.112), (0.0045, zt + 0.245), (0, zt + 0.247)], M["copper"], None, 32))
    vz = zt + 0.185
    P += [rod("vane", (-0.125, 0, vz), (0.125, 0, vz), 0.0036, M["copper"], 10), plate("vtip", [(-0.150, vz), (-0.115, vz + 0.020), (-0.122, vz), (-0.115, vz - 0.020)], -0.0015, 0.0015, M["copper"], 0.0005)]
    P[-1] = place(P[-1], RZ(-90))
    P.append(place(plate("vtail", [(0.090, vz), (0.108, vz + 0.022), (0.146, vz + 0.022), (0.130, vz), (0.146, vz - 0.022), (0.108, vz - 0.022)], -0.0015, 0.0015, M["copper"], 0.0005), RZ(-90)))
    bird = [(-0.052, 0.040), (-0.040, 0.046), (-0.033, 0.053), (-0.022, 0.053), (-0.012, 0.046), (0.004, 0.038), (0.024, 0.030), (0.062, 0.022), (0.066, 0.012), (0.028, 0.012), (0.012, 0.004), (-0.006, 0.001), (-0.024, 0.006), (-0.036, 0.018), (-0.041, 0.034)]
    P.append(place(plate("vbird", [(y, vz + 0.056 + z) for y, z in bird], -0.004, 0.004, M["copper"], 0.0025), RZ(-90)))
    P.append(turned("vball", [(0, vz + 0.044), (0.0075, vz + 0.050), (0.0090, vz + 0.056), (0.006, vz + 0.064), (0, vz + 0.066)], M["copper"], None, 18))
    #가운데 사일로: 황동 받침과 배출구, 뚜껑
    SR = 0.092
    S0, S1 = H + 0.055, C1 - 0.012
    P += [turned("sbase", [(0, H - 0.002), (0.108, H - 0.002), (0.112, H + 0.004), (0.104, H + 0.014), (0.080, H + 0.022), (0.078, H + 0.044), (0.098, H + 0.052), (0.1000, S0 + 0.012), (SR + 0.0012, S0 + 0.012), (SR + 0.0012, S0 + 0.002), (0, S0 + 0.002)], M["brass"], None, 48),
          turned("scap", [(SR + 0.0012, S1 - 0.016), (0.0995, S1 - 0.016), (0.1010, S1 - 0.010), (0.1010, S1), (0.094, S1 + 0.012), (0, S1 + 0.014)], M["brass"], None, 48)]

    for i in range(6):
        Q = RZ(60 * i + 30)
        P += [place(turned(f"port{i}", [(0.0115, 0), (0.0165, 0), (0.0165, 0.006), (0.0140, 0.012), (0.0115, 0.012)], M["brass"], None, 24), Q @ T((0.0775, 0, H + 0.033)) @ RY(90)), place(cyl(f"porth{i}", 0.0118, 0.0118, 0.004, (0, 0, 0.002), M["iron"], "Z", 20), Q @ T((0.0775, 0, H + 0.033)) @ RY(90))]
        P.append(place(rod(f"strap{i}", (SR + 0.0040, 0, S0 + 0.006), (SR + 0.0040, 0, S1 - 0.010), 0.0022, M["brass"], 10), Q))

    glass = [ck.shell("silo", ngon(40, SR), 0.003, S0 + 0.004, S1 - 0.004, M["glass"], M["edge"])]
    fz = S0 + 0.004
    fill = seed_bed("fill", ngon(32, SR - 0.0022), fz, lambda x, y: fz + 0.215 + 0.030 * (1 - math.hypot(x, y) / SR) + lump(x, y, 0.004), T((0, 0, fz)), 8)
    #매단 관형 모이통 둘
    tubes, TX, TZ = [], 0.640, 1.205

    for s in (-1, 1):
        Q = RZ(0 if s > 0 else 180)
        path = smooth_path([(0.045, 0, 0.890), (0.200, 0, 0.880), (0.400, 0, 0.930), (0.520, 0, 1.070), (0.545, 0, 1.280), (0.548, 0, 1.480), (0.570, 0, 1.585), (0.610, 0, 1.612), (TX, 0, 1.585), (TX + 0.004, 0, 1.560)], 7)
        P.append(place(tube(f"hook{s}", path, 0.0085, M["iron"], 5), Q))
        sp = [(0.300 + (0.052 - 0.0024 * j) * math.cos(math.radians(-90 - 26 * j)), 0, 0.952 + (0.052 - 0.0024 * j) * math.sin(math.radians(-90 - 26 * j))) for j in range(19)]
        P += [place(tube(f"scroll{s}", sp, 0.0050, M["iron"], 3), Q), place(turned(f"hookb{s}", [(0, -0.010), (0.007, -0.008), (0.011, 0.0), (0.007, 0.008), (0, 0.010)], M["iron"], T((TX + 0.004, 0, 1.553)), 18), Q)]
        B = Q @ T((TX, 0, 0))
        P.append(place(tube(f"bail{s}", smooth_path([(0, -0.040, TZ + 0.262), (0, -0.036, TZ + 0.310), (0, 0, TZ + 0.345), (0, 0.036, TZ + 0.310), (0, 0.040, TZ + 0.262)], 5), 0.0022, M["brass"], 3), B))
        P.append(place(turned(f"tcap{s}", [(0.0385, TZ + 0.246), (0.052, TZ + 0.244), (0.060, TZ + 0.248), (0.054, TZ + 0.260), (0.036, TZ + 0.276), (0.014, TZ + 0.288), (0.010, TZ + 0.296), (0, TZ + 0.299)], M["green"], None, 36), B))
        P.append(place(turned(f"tbase{s}", [(0, TZ - 0.022), (0.030, TZ - 0.022), (0.075, TZ - 0.010), (0.084, TZ + 0.002), (0.0825, TZ + 0.004), (0.072, TZ - 0.004), (0.042, TZ - 0.008), (0.042, TZ + 0.014), (0.0385, TZ + 0.014), (0.0385, TZ), (0, TZ)], M["green"], None, 40), B))

        for j, (z, a) in enumerate(((TZ + 0.055, 0), (TZ + 0.055, 180), (TZ + 0.135, 90), (TZ + 0.135, 270))):
            F = B @ RZ(a)
            P += [place(rod(f"tp{s}{j}", (0.034, 0, z - 0.020), (0.096, 0, z - 0.020), 0.0032, M["brass"], 10), F), place(turned(f"th{s}{j}", [(0.0080, 0), (0.0125, 0), (0.0125, 0.004), (0.0100, 0.007), (0.0080, 0.007)], M["brass"], T((0.0365, 0, z)) @ RY(90), 20), F), place(cyl(f"ti{s}{j}", 0.0084, 0.0084, 0.003, (0, 0, 0.0025), M["iron"], "Z", 16), F @ T((0.0365, 0, z)) @ RY(90))]

        glass.append(place(ck.shell(f"tg{s}", ngon(28, 0.0380), 0.002, TZ + 0.001, TZ + 0.250, M["glass"], M["edge"]), B))
        tubes.append(seed_bed(f"tf{s}", ngon(24, 0.0366), TZ + 0.002, lambda x, y, s=s: TZ + (0.200 if s > 0 else 0.170) + lump(x, y, 0.003), B @ T((0, 0, TZ + 0.002)), 5))

    #앞의 물그릇
    WZ = 0.930
    W = T((0, -0.330, WZ))
    P += [turned("bowl", [(0, -0.030), (0.040, -0.030), (0.090, -0.020), (0.128, 0.004), (0.142, 0.022), (0.148, 0.024), (0.149, 0.028), (0.143, 0.031), (0.136, 0.026), (0.122, 0.006), (0.086, -0.013), (0.040, -0.022), (0, -0.022)], M["copper"], W, 56), turned("bowlk", [(0, -0.052), (0.008, -0.048), (0.012, -0.040), (0.022, -0.034), (0.030, -0.028), (0, -0.028)], M["copper"], W, 28)]
    P.append(tube("bowla", smooth_path([(0, -0.045, 0.760), (0, -0.130, 0.755), (0, -0.240, 0.790), (0, -0.310, 0.850), (0, -0.330, WZ - 0.040)], 6), 0.0080, M["iron"], 4))
    P.append(turned("collar", [(0.040, 0.868), (0.062, 0.868), (0.064, 0.873), (0.064, 0.907), (0.062, 0.912), (0.040, 0.912)], M["iron"], None, 36))
    P.append(turned("collar2", [(0.040, 0.742), (0.056, 0.742), (0.058, 0.747), (0.058, 0.775), (0.056, 0.780), (0.040, 0.780)], M["iron"], None, 36))
    bm = bmesh.new()
    rings = [[bm.verts.new((x, y, 0.0125 + (0.0010 if q == 0.1290 else 0))) for x, y in ngon(36, q)] for q in (0.1290, 0.120, 0.080, 0.040)]
    mid = bm.verts.new((0, 0, 0.0125))

    for i in range(36):
        j = (i + 1) % 36

        for a, b in zip(rings, rings[1:]):
            bm.faces.new((a[i], a[j], b[j], b[i]))

        bm.faces.new((rings[-1][i], rings[-1][j], mid))

    water = new_obj("water", bm)
    k.assign(water, M["water"])
    k.shade(water)
    uv = water.data.uv_layers.new(name="UVMap").data

    for lp in water.data.loops:
        c = water.data.vertices[lp.vertex_index].co
        uv[lp.index].uv = (c.x, c.y)

    place(water, W)
    #바닥판에 깔린 모이
    hs = lambda x, y: H + 0.004 + 0.018 * math.exp(-max(0.0, math.hypot(x, y) - 0.105) ** 2 / 0.0035) + lump(x, y, 0.004)
    seed = seed_bed("seed", ngon(6, R - 0.0150), H - 0.004, hs, T((0, 0, H - 0.004)), 20)
    ap = R * math.cos(math.radians(30))
    finish("T3", P, dict(Seed=([seed], (0, 0, H - 0.004)), Fill=([fill], (0, 0, fz)), TubeFill=(tubes, (0, 0, TZ + 0.002)), Glass=(glass, (0, 0, 0)), Water=([water], (0, 0, 0))),
           dict(perch=[ue((ap * math.cos(math.radians(a)), ap * math.sin(math.radians(a)), H + 0.024)) for a in (-90, -30, 30, 90, 150, 210)] + [ue((s * TX + 0.085 * c, 0, TZ + 0.040)) for s in (-1, 1) for c in (-1, 1)] + [ue((0, -0.330 - 0.146, WZ + 0.030))]), 1.05, do_bake)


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
