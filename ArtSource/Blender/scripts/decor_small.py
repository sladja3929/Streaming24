"""꾸미기 소품: 캔들, 향꽂이, 스노글로브 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/decor_small.py -- [candle|incense|snowglobe ...] [--nobake]

- candle: SM_Candle(접시와 기둥 양초 2개), SM_CandleFlame(불꽃 하나. 심지 끝마다 놓음)
- incense: SM_Incense(청자 그릇과 선향), SM_IncenseSmoke(연기 관)
- snowglobe: SM_SnowGlobe(받침과 속 풍경), SM_SnowGlobe_Glass(유리구), SM_SnowGlobe_Flakes(눈송이)

T_<이름>_Mask의 R은 스스로 빛나는 자리(불꽃 가까운 밀랍, 향 끝의 불씨, 오두막 창문)다. 불꽃·연기·유리·눈송이는 굽지 않고 UE 재질로 그린다.
불꽃·연기 자리는 ArtSource/Export/DecorSmall/decor_kit.json에 UE 단위로 적는다. 원점은 바닥 가운데, 정면은 -Y.
"""
import math, os, random, sys

import bmesh, bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_living as fl
import prop_common as pc
import record_props as rp
from decor_props import noise1, noise2, smooth
from furniture_living import T, box, fm, k, new_obj, tube

sys.path.insert(0, "D:/unreal/Streaming24/.claude/skills/texture-material/scripts")
import matkit as mk

SHOTS = "D:/unreal/Streaming24/WorkData/Record/shots"
KIT = f"{k.EXPORT_DIR}/DecorSmall/decor_kit.json"


def grid(name, rows, mat, close_top=True, close_bottom=False):
    """rows: 고리마다 (n, 3) 좌표. 이웃한 고리를 면으로 이음"""
    bm = bmesh.new()
    V = [[bm.verts.new(p) for p in ring] for ring in rows]
    n = len(V[0])

    for a, b in zip(V, V[1:]):
        for i in range(n):
            bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))

    if close_top:
        bm.faces.new(V[-1])

    if close_bottom:
        bm.faces.new(V[0][::-1])

    o = new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 60)
    return o


def finish(name, parts, do_bake, size=1024, weights=None, glow=None, extra=(), angle=40):
    obj = k.join(parts, name)
    k.link(obj, name)
    k.finalize(obj, origin="keep")
    k.shade(obj, angle)

    if do_bake:
        if glow:
            pc.glow_layer(obj, glow)

        fm.scan_layers(obj)
        rp.fine_unwrap(obj, weights)
        k.bake(obj, size=size, samples=32, keep_uv=True)
        fm.drop_layers(obj)
        pc.keep_uvmap(obj)

        if glow:
            pc.bake_glow(obj, name, size)

        k.export(name)

        for o in extra:
            k.export_objs([o], f"{k.EXPORT_DIR}/{name}/{o.name}.fbx")

    k.stats([name], budget="prop")
    return obj


# ------------------------------------------------------------------ 캔들
#위치, 반지름, 높이, 난수 번호
CANDLES = [((-0.027, 0.018), 0.0315, 0.118, 3), ((0.0375, -0.021), 0.0295, 0.070, 8)]
DISH_Z = 0.0055                                          #접시 안쪽 바닥
POOL = 0.011                                             #테두리에서 촛농 웅덩이까지 깊이
WICK = 0.010


def wax_material():
    m, N, b, vec = mk.new_mat("P_Candle_wax")
    col = N.ramp(N.noise(38.0, 4, vec).outputs["Fac"], (0.690, 0.560, 0.395, 1), (0.790, 0.685, 0.520, 1), 0.3, 0.7)
    #밀랍 겉면의 흰 가루 얼룩
    bloom = N.maprange(N.noise(95.0, 5, vec, 0.65).outputs["Fac"], 0.55, 0.75, 0.0, 0.35)
    col = N.mix(bloom, col, (0.850, 0.790, 0.680, 1))
    rough = N.maprange(N.noise(70.0, 4, vec).outputs["Fac"], 0.3, 0.7, 0.42, 0.56)
    mk.finish(N, b, mk.ao_mul(N, col, 0.012, 0.62), rough, N.noise(60.0, 4, vec).outputs["Fac"], 0.35, 0.0008)
    return m


def pool_material():
    """녹은 촛농: 젖어서 매끈하고 조금 더 진함"""
    m, N, b, vec = mk.new_mat("P_Candle_pool")
    col = N.ramp(N.noise(60.0, 3, vec).outputs["Fac"], (0.560, 0.405, 0.225, 1), (0.640, 0.490, 0.300, 1), 0.3, 0.7)
    mk.finish(N, b, col, 0.10, N.noise(30.0, 2, vec).outputs["Fac"], 0.1, 0.0005)
    return m


def build_pillar(i, wax, pool, wick):
    (cx, cy), R, H, seed = CANDLES[i]
    n = 72
    a = np.arange(n) / n * 2 * math.pi
    loop = lambda per, s: noise1(np.cos(a) * R + 0.5, per, s) * 0.5 + noise1(np.sin(a) * R + 0.9, per, s + 40) * 0.5
    #녹아서 높낮이가 생긴 테두리
    rim = H + loop(0.022, seed) * 0.0055 - np.maximum(0, loop(0.03, seed + 5)) * 0.006
    rng = random.Random(seed)
    #흘러내린 촛농: (각도, 길이, 폭, 두께)
    drips = [(rng.uniform(0, 2 * math.pi), rng.uniform(0.018, 0.062), rng.uniform(0.0030, 0.0046), rng.uniform(0.0014, 0.0024)) for _ in range(6)]
    drips += [(math.radians(-100 + 45 * i), 0.050, 0.0045, 0.0024), (math.radians(-62 + 45 * i), 0.027, 0.0038, 0.0020)]

    def outer(z, base):
        out = np.full(n, base) + loop(0.03, seed + 9) * 0.0006

        for ang, length, w, th in drips:
            d = np.abs((a - ang + math.pi) % (2 * math.pi) - math.pi) * R
            end = rim - length
            #끝의 방울이 조금 더 두꺼움
            along = smooth(end - w * 0.9, end + w * 0.6, z) * (0.75 + 0.45 * np.exp(-((z - end - w) / (w * 1.3)) ** 2))
            out = out + th * np.exp(-(d / w) ** 2 * 1.6) * along

        return out

    ring = lambda r, z: np.stack((cx + r * np.cos(a), cy + r * np.sin(a), z), 1)
    z0 = DISH_Z
    rows = [ring(np.full(n, R - 0.0022), np.full(n, z0)), ring(np.full(n, R - 0.0006), np.full(n, z0 + 0.0006)), ring(np.full(n, R), np.full(n, z0 + 0.0024))]
    m = 22 if i == 0 else 16

    for t in np.linspace(0, 1, m)[1:]:
        z = z0 + 0.0024 + (rim - 0.0022 - z0 - 0.0024) * t ** 0.8
        rows.append(ring(outer(z, R), z))

    top = outer(rim - 0.0022, R)
    rows += [ring(top - 0.0007, rim - 0.0007), ring(top - 0.0022, rim), ring(np.full(n, R - 0.0046), rim - 0.0009),
             ring(np.full(n, R - 0.0066), rim - 0.0045), ring(np.full(n, R - 0.0095), np.full(n, H - POOL + 0.0012)), ring(np.full(n, R - 0.0125), np.full(n, H - POOL))]
    body = grid(f"pillar{i}", rows, wax, close_top=False)
    P = [body, grid(f"pool{i}", [rows[-1], ring(np.full(n, 0.0035), np.full(n, H - POOL)), ring(np.full(n, 0.0012), np.full(n, H - POOL + 0.0012))], pool)]
    z = H - POOL
    pts = [(cx, cy, z - 0.001), (cx, cy, z + 0.004), (cx + 0.0008, cy - 0.0004, z + 0.0075), (cx + 0.0024, cy - 0.0010, z + WICK)]
    P.append(tube(f"wick{i}", pts, 0.0011, wick, 2))
    return P, Vector((cx + 0.0012, cy - 0.0005, z + 0.0065))


def teardrop(name, h, r, segs=16, rows=14):
    """물방울 모양 불꽃. UV의 V가 아래 0, 위 1"""
    prof = []

    for i in range(rows + 1):
        t = i / rows
        #아래가 둥글고 위가 길게 뾰족한 윤곽 (t = 0.3에서 최대)
        prof.append((r * (t / 0.3) ** 0.6 * ((1 - t) / 0.7) ** 1.4, h * t))

    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    V = [[bm.verts.new((max(q, 1e-5) * math.cos(2 * math.pi * j / segs), max(q, 1e-5) * math.sin(2 * math.pi * j / segs), z)) for j in range(segs)] for q, z in prof]

    for i in range(rows):
        for j in range(segs):
            f = bm.faces.new((V[i][j], V[i][(j + 1) % segs], V[i + 1][(j + 1) % segs], V[i + 1][j]))

            for lp, (u, v) in zip(f.loops, ((j, i), (j + 1, i), (j + 1, i + 1), (j, i + 1))):
                lp[uv].uv = (u / segs, v / rows)

    o = new_obj(name, bm)
    k.shade(o, 180)
    return o


def make_candle(do_bake):
    wax, pool = wax_material(), pool_material()
    dish = fm.pbr("P_Candle_dish", "ceramic", (0.052, 0.050, 0.050), rough=0.46, wear=0.0, grime=0.35, edge=0.0008)
    lip = fm.pbr("P_Candle_lip", "ceramic", (0.225, 0.120, 0.060), rough=0.40, wear=0.0, grime=0.2, edge=0.0005)
    wick = fm.pbr("P_Candle_wick", "fabric", (0.016, 0.013, 0.011), rough=0.95, wear=0.0, grime=0.0, edge=0.0002)
    P = [k.lathe("dish", [(0.0, DISH_Z), (0.074, DISH_Z), (0.0800, 0.0072), (0.0850, 0.0125), (0.0872, 0.0170)][::1]
                 + [(0.0905, 0.0170), (0.0885, 0.0105), (0.0820, 0.0042), (0.0700, 0.0022), (0.0690, 0.0), (0.0640, 0.0), (0.0630, 0.0018), (0.0, 0.0018)], dish, 72),
         k.lathe("lip", [(0.0870, 0.0165), (0.0872, 0.0176), (0.0882, 0.0185), (0.0896, 0.0185), (0.0905, 0.0176), (0.0906, 0.0165)], lip, 72)]
    tips = []

    for i in range(len(CANDLES)):
        q, tip = build_pillar(i, wax, pool, wick)
        P += q
        tips.append(tip)

    flame = teardrop("SM_CandleFlame", 0.030, 0.0050)

    def glow(co, mat):
        out = np.zeros(len(co), np.float32)

        for ((cx, cy), R, H, _), tip in zip(CANDLES, tips):
            on = np.hypot(co[:, 0] - cx, co[:, 1] - cy) < R + 0.005
            on &= co[:, 2] > DISH_Z + 0.0001
            #밀랍 속으로 퍼진 빛: 불꽃에서 멀어질수록 어두워짐
            d = np.linalg.norm(co - np.array(tip), axis=1)
            depth = np.maximum(0, H - POOL - co[:, 2])
            out = np.maximum(out, on * np.exp(-np.maximum(0, d - R) / 0.013) * np.exp(-depth / 0.030))

        return out

    obj = finish("Candle", P, do_bake, weights={"wick": 0.7, "dish": 0.8}, glow=glow, extra=[flame], angle=50)
    pc.save_json(KIT, candle_flames=[k.ue_transform(T(t)) for t in tips])
    shown = [obj]

    for t in tips:
        f = k.dup(flame, "_f", "_studio_flames")
        f.data.transform(T(t))
        k.assign(f, k.flat("P_flame", (1, 0.6, 0.2), emit=(1.0, 0.50, 0.14), emit_strength=6.0))
        shown.append(f)

    flame.hide_render = True
    pc.shot(shown, f"{SHOTS}/candle_front.png", direction=(0.0, -1.0, 0.21), pad=0.95, size=(700, 700))
    pc.shot(shown, f"{SHOTS}/candle_top.png", direction=(0.5, -1.0, 0.9), pad=0.85, size=(700, 700))


# ------------------------------------------------------------------ 향꽂이
STICK_L, STICK_R, LEAN = 0.185, 0.00135, 5.0
BOWL_R, BOWL_H = 0.046, 0.030


def celadon():
    """빙렬이 든 청자 유약"""
    m, N, b, vec = mk.new_mat("P_Incense_glaze")
    col = N.ramp(N.noise(24.0, 3, vec).outputs["Fac"], (0.265, 0.385, 0.315, 1), (0.360, 0.475, 0.390, 1), 0.3, 0.7)
    v = N.n("ShaderNodeTexVoronoi", Scale=120.0)
    v.feature = "DISTANCE_TO_EDGE"
    warp = N.n("ShaderNodeVectorMath")
    N.l(vec, warp.inputs[0])
    nz = N.noise(60.0, 2, vec)
    sc = N.n("ShaderNodeVectorMath")
    sc.operation = "SCALE"
    N.l(nz.outputs["Color"], sc.inputs[0])
    sc.inputs["Scale"].default_value = 0.006
    N.l(sc.outputs["Vector"], warp.inputs[1])
    N.l(warp.outputs["Vector"], v.inputs["Vector"])
    crack = N.maprange(v.outputs["Distance"], 0.0, 0.035, 1.0, 0.0)
    col = N.mix(N.math("MULTIPLY", crack, 0.42), col, (0.120, 0.115, 0.075, 1))
    mk.finish(N, b, mk.ao_mul(N, col, 0.015, 0.5), N.maprange(N.noise(40.0, 3, vec).outputs["Fac"], 0.3, 0.7, 0.12, 0.20), N.noise(20.0, 2, vec).outputs["Fac"], 0.15, 0.0006)
    return m


def ash_material():
    m, N, b, vec = mk.new_mat("P_Incense_ash")
    f = N.noise(420.0, 6, vec, 0.7).outputs["Fac"]
    col = N.ramp(f, (0.235, 0.225, 0.215, 1), (0.560, 0.545, 0.525, 1), 0.25, 0.75)
    mk.finish(N, b, mk.ao_mul(N, col, 0.01, 0.5), 0.95, f, 0.7, 0.0008)
    return m


def make_incense(do_bake):
    glaze, ash = celadon(), ash_material()
    stick = fm.pbr("P_Incense_stick", "rubber", (0.120, 0.062, 0.032), rough=0.9, wear=0.0, grime=0.0, edge=0.0002)
    burnt = fm.pbr("P_Incense_burnt", "stone", (0.330, 0.315, 0.300), rough=0.95, wear=0.0, grime=0.2, edge=0.0002, scale=30.0)
    ember = fm.pbr("P_Incense_ember", "rubber", (0.300, 0.050, 0.012), rough=0.9, wear=0.0, grime=0.0, edge=0.0002)
    P = [k.lathe("bowl", [(0.0, 0.0045), (0.030, 0.0050), (0.0390, 0.0100), (0.0425, 0.0190), (0.0420, 0.0275), (0.0428, 0.0296), (0.0445, BOWL_H), (0.0458, 0.0292),
                          (0.0462, 0.0200), (0.0425, 0.0090), (0.0330, 0.0042), (0.0300, 0.0030), (0.0290, 0.0), (0.0250, 0.0), (0.0240, 0.0020), (0.0, 0.0020)], glaze, 64)]
    #고르게 채운 재. 가장자리가 낮고 떨어진 재 부스러기로 울퉁불퉁함
    n, rows = 48, []

    for r in (0.0424, 0.036, 0.029, 0.022, 0.015, 0.009, 0.004, 0.0012):
        a = np.arange(n) / n * 2 * math.pi
        x, y = r * np.cos(a), r * np.sin(a)
        z = 0.0195 + 0.0035 * (1 - (r / 0.0424) ** 2) + noise1(x * 1.3 + y * 2.1 + 0.7, 0.008, 5) * 0.0010 + noise1(y * 1.7 - x + 0.4, 0.004, 9) * 0.0006
        rows.append(np.stack((x, y, z), 1))

    P.append(grid("ash", rows, ash))
    d = Matrix.Rotation(math.radians(LEAN), 3, "Y") @ Vector((0, 0, 1))
    base = Vector((-0.004, 0.0, 0.012))
    at = lambda s: base + d * s
    burn = STICK_L - 0.016
    #발광 값은 정점 사이를 이으므로 불씨 바로 아래에 고리를 하나 더 두어 향대로 번지지 않게 함
    P.append(tube("stick", [at(0), at(burn - 0.004), at(burn)], STICK_R, stick, 3))
    P.append(tube("ember", [at(burn), at(burn + 0.0035)], STICK_R * 1.02, ember, 3))
    #아직 떨어지지 않고 휘어 매달린 재
    P.append(tube("hang", [at(burn + 0.0033), at(burn + 0.008) + Vector((0.0004, 0, 0)), at(burn + 0.012) + Vector((0.0014, 0, -0.0003)), at(STICK_L) + Vector((0.0032, 0.0002, -0.0012))], STICK_R * 0.95, burnt, 3))
    #부러져 떨어진 재 토막
    for i, (x, y, ang, L) in enumerate(((0.017, -0.012, 30, 0.010), (0.022, 0.004, -40, 0.007), (0.010, -0.020, 75, 0.006))):
        c = Vector((x, y, 0.0243))
        e = Vector((math.cos(math.radians(ang)), math.sin(math.radians(ang)), 0.0)) * L / 2
        P.append(tube(f"bit{i}", [c - e, c + Vector((0, 0, 0.0004)), c + e], STICK_R * 0.95, burnt, 2))

    tip = at(burn + 0.002)

    def glow(co, mat):
        s = (co - np.array(base)) @ np.array(d)
        near = np.linalg.norm(co - np.array(tip), axis=1) < 0.006
        return (near * np.clip(1.0 - np.abs(s - burn - 0.002) / 0.0030, 0, 1)).astype(np.float32)

    #연기: 위로 갈수록 넓어지는 관. 흔들림과 옅어짐은 UE 재질이 맡음
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    seg, cnt, H = 10, 44, 0.42
    V = [[bm.verts.new(((0.0011 + 0.0100 * (i / cnt) ** 1.25) * math.cos(2 * math.pi * j / seg), (0.0011 + 0.0100 * (i / cnt) ** 1.25) * math.sin(2 * math.pi * j / seg), H * i / cnt)) for j in range(seg)] for i in range(cnt + 1)]

    for i in range(cnt):
        for j in range(seg):
            f = bm.faces.new((V[i][j], V[i][(j + 1) % seg], V[i + 1][(j + 1) % seg], V[i + 1][j]))

            for lp, (u, v) in zip(f.loops, ((j, i), (j + 1, i), (j + 1, i + 1), (j, i + 1))):
                lp[uv].uv = (u / seg, v / cnt)

    smoke = new_obj("SM_IncenseSmoke", bm)
    k.shade(smoke, 180)
    obj = finish("Incense", P, do_bake, weights={"stick": 1.6, "burnt": 1.6, "ember": 2.5}, glow=glow, extra=[smoke], angle=50)
    pc.save_json(KIT, incense_tip=k.ue_transform(T(tip)))
    smoke.hide_render = True
    pc.shot([obj], f"{SHOTS}/incense_front.png", direction=(0.0, -1.0, 0.21), pad=0.95, size=(600, 800))
    pc.shot([obj], f"{SHOTS}/incense_top.png", direction=(0.4, -1.0, 0.9), pad=0.45, size=(700, 700))


# ------------------------------------------------------------------ 스노글로브
GLOBE_R, GLOBE_Z, BASE_H = 0.047, 0.0665, 0.034
GROUND_Z = 0.0465                                        #눈밭 가장자리 높이


def snow_material():
    m, N, b, vec = mk.new_mat("P_Globe_snow")
    f = N.noise(260.0, 5, vec, 0.6).outputs["Fac"]
    col = N.ramp(f, (0.700, 0.730, 0.770, 1), (0.840, 0.850, 0.865, 1), 0.3, 0.7)
    mk.finish(N, b, mk.ao_mul(N, col, 0.008, 0.55), 0.62, f, 0.35, 0.0006)
    return m


def ground_at(x, y):
    """눈밭 높이. 집 자리가 가장 높은 완만한 언덕"""
    r2 = (x * x + y * y) / 0.040 ** 2
    return GROUND_Z + 0.0050 * max(0.0, 1 - r2) + 0.0014 * float(noise1(np.array(x * 1.2 + y * 0.8 + 0.3), 0.014, 4)) * max(0.0, 1 - r2)


def pine(x, y, h, green, snow, bark, seed):
    """층층이 처진 전나무. 층마다 위쪽에 눈이 얹힘"""
    rng = random.Random(seed)
    z = ground_at(x, y) - 0.0008
    P = [rp.place(k.lathe("trunk", [(0, 0), (h * 0.045, 0), (h * 0.035, h * 0.2), (0, h * 0.2)], bark, 8), T((x, y, z)))]
    tiers = 4

    for t in range(tiers):
        f = t / tiers
        r, z0, z1 = h * 0.30 * (1 - f * 0.78), z + h * (0.13 + 0.215 * t), z + h * (0.13 + 0.215 * t + 0.335)
        n = 18

        for kind, mat, scale, lift, reach in (("leaf", green, 1.0, 0.0, 1.0), ("snow", snow, 0.90, h * 0.020, 0.72)):
            bm = bmesh.new()
            tip = bm.verts.new((x, y, z1 + lift))
            low, mid = [], []

            for j in range(n):
                a = 2 * math.pi * j / n + seed + t
                w = (1.0 if j % 2 == 0 else 0.74) * rng.uniform(0.90, 1.08) * r * scale * reach
                zz = z0 + (z1 - z0) * (1 - reach) + lift
                low.append(bm.verts.new((x + w * math.cos(a), y + w * math.sin(a), zz - (0.03 * h if j % 2 == 0 else 0.0) * reach)))
                mid.append(bm.verts.new((x + w * 0.5 * math.cos(a), y + w * 0.5 * math.sin(a), zz + (z1 - zz) * 0.42 + lift)))

            under = bm.verts.new((x, y, z0 + (z1 - z0) * (1 - reach) + lift + 0.05 * h * reach))

            for j in range(n):
                i2 = (j + 1) % n
                bm.faces.new((low[j], low[i2], mid[i2], mid[j]))
                bm.faces.new((mid[j], mid[i2], tip))
                bm.faces.new((low[i2], low[j], under))

            o = new_obj(f"{kind}{t}", bm)
            k.assign(o, mat)
            P.append(o)

    return P


def cabin(M, snow, log, dark, light):
    """통나무 오두막: 폭 24, 깊이 19, 처마 높이 13 mm"""
    W, D, H, R = 0.024, 0.019, 0.013, 0.0095
    P = []

    #통나무 다섯 켜
    for i in range(5):
        z = 0.0013 + i * 0.0026

        for sy in (-1, 1):
            P.append(fl.cyl(f"lx{i}{sy}", 0.00135, 0.00135, W + 0.0036, (0, sy * D / 2, z), log, "X", 10))

        for sx in (-1, 1):
            P.append(fl.cyl(f"ly{i}{sx}", 0.00135, 0.00135, D + 0.0036, (sx * W / 2, 0, z + 0.0004), log, "Y", 10))

    P.append(box("core", (-W / 2, -D / 2, 0), (W / 2, D / 2, H), dark))

    def prism(name, w, d, z0, rise, thick, mat):
        """맞배지붕. thick이 0이면 속이 찬 박공"""
        bm = bmesh.new()
        prof = [(-w / 2, z0), (0, z0 + rise), (w / 2, z0)]
        prof = prof + ([(w / 2, z0 + thick), (0, z0 + rise + thick * 1.15), (-w / 2, z0 + thick)] if thick else [])
        f, g = [bm.verts.new((x, -d / 2, z)) for x, z in prof], [bm.verts.new((x, d / 2, z)) for x, z in prof]
        n = len(prof)

        if thick:
            for q in ((0, 1, 4, 5), (1, 2, 3, 4)):
                bm.faces.new([f[i] for i in q])
                bm.faces.new([g[i] for i in q[::-1]])
        else:
            bm.faces.new(f)
            bm.faces.new(g[::-1])

        for i in range(n):
            bm.faces.new((f[i], g[i], g[(i + 1) % n], f[(i + 1) % n]))

        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        o = new_obj(name, bm)
        k.assign(o, mat)
        return o

    P.append(prism("gable", W + 0.001, D + 0.0010, H, R * 0.94, 0, log))
    P.append(prism("roof", W + 0.0075, D + 0.0075, H - 0.0022, R + 0.0026, 0.0011, dark))
    s = prism("cap", W + 0.0072, D + 0.0078, H - 0.0010, R + 0.0024, 0.0030, snow)
    k.bevel(s, 0.0010, 3, 20)
    P.append(s)
    P.append(box("chimney", (0.0050, 0.0010, H + 0.002), (0.0090, 0.0050, H + R + 0.0065), dark, 0.0003))
    P.append(box("chimcap", (0.0046, 0.0006, H + R + 0.0063), (0.0094, 0.0054, H + R + 0.0082), snow, 0.0008, 3))
    P.append(box("door", (-0.0072, -D / 2 - 0.0018, 0), (-0.0020, -D / 2 - 0.0008, 0.0092), dark, 0.0002))
    #노란 불이 켜진 창
    P.append(box("win", (0.0020, -D / 2 - 0.0017, 0.0044), (0.0078, -D / 2 - 0.0007, 0.0094), light, 0.0002))
    P.append(box("winv", (0.0046, -D / 2 - 0.0021, 0.0042), (0.0052, -D / 2 - 0.0009, 0.0096), dark))
    P.append(box("winh", (0.0018, -D / 2 - 0.0021, 0.0066), (0.0080, -D / 2 - 0.0009, 0.0072), dark))
    P.append(fl.cyl("winr", 0.0022, 0.0022, 0.0016, (0, -D / 2 - 0.0002, H + 0.0036), light, "Y", 16))
    return [rp.place(o, M) for o in P]


def make_snowglobe(do_bake):
    snow = snow_material()
    wood = fm.pbr("P_Globe_wood", "wood", (0.150, 0.072, 0.034), color2=(0.085, 0.038, 0.018), rough=0.32, wear=0.1, grime=0.3, edge=0.0006, axis="X")
    brass = fm.pbr("P_Globe_brass", "metal", (0.640, 0.430, 0.170), rough=0.26, wear=0.15, grime=0.45, edge=0.0004)
    green = fm.pbr("P_Globe_green", "rubber", (0.038, 0.098, 0.058), rough=0.75, wear=0.0, grime=0.35, edge=0.0002)
    log = fm.pbr("P_Globe_log", "wood", (0.300, 0.140, 0.062), color2=(0.170, 0.075, 0.032), rough=0.65, wear=0.0, grime=0.5, edge=0.0002, axis="X")
    dark = fm.pbr("P_Globe_dark", "rubber", (0.095, 0.045, 0.026), rough=0.7, wear=0.0, grime=0.3, edge=0.0002)
    light = fm.pbr("P_Globe_light", "rubber", (0.900, 0.560, 0.170), rough=0.4, wear=0.0, grime=0.0, edge=0.0001)
    P = [k.lathe("base", [(0, 0), (0.0450, 0), (0.0466, 0.0012), (0.0466, 0.0060), (0.0450, 0.0078), (0.0436, 0.0086), (0.0430, 0.0110), (0.0412, 0.0190), (0.0398, 0.0235),
                          (0.0400, 0.0262), (0.0412, 0.0282), (0.0412, 0.0305), (0.0398, 0.0318), (0.0, 0.0318)], wood, 72),
         k.lathe("ring", [(0.0300, 0.0300), (0.0392, 0.0300), (0.0398, 0.0316), (0.0392, 0.0336), (0.0372, BASE_H + 0.0016), (0.0352, BASE_H + 0.0020), (0.0300, BASE_H + 0.0004)], brass, 72)]
    #황동 명판
    P.append(rp.place(rp.slab("plate", 0.020, 0.0075, 0, 0.0009, 0.0012, brass, 0.0003, 2, 3), T((0, -0.0418, 0.0158)) @ rp.RX(82)))
    #구 안쪽 벽에 닿는 눈밭
    n, rows = 64, []
    a = np.arange(n) / n * 2 * math.pi
    inner = GLOBE_R - 0.0016

    for z in (0.0365, 0.0400, 0.0435):
        r = math.sqrt(inner ** 2 - (GLOBE_Z - z) ** 2)
        rows.append(np.stack((r * np.cos(a), r * np.sin(a), np.full(n, z)), 1))

    edge = math.sqrt(inner ** 2 - (GLOBE_Z - GROUND_Z) ** 2)

    for r in (edge, 0.036, 0.031, 0.026, 0.021, 0.016, 0.011, 0.006, 0.002):
        rows.append(np.array([(r * math.cos(t), r * math.sin(t), ground_at(r * math.cos(t), r * math.sin(t))) for t in a]))

    P.append(grid("ground", rows, snow))
    P += cabin(T((0.004, 0.001, ground_at(0.004, 0.001) - 0.0012)) @ Matrix.Rotation(math.radians(-24), 4, "Z"), snow, log, dark, light)

    for x, y, h, seed in ((-0.0205, 0.0060, 0.0400, 1), (-0.0110, 0.0205, 0.0440, 2), (0.0230, 0.0160, 0.0350, 3), (-0.0250, -0.0120, 0.0225, 4), (0.0270, -0.0100, 0.0190, 5)):
        P += pine(x, y, h, green, snow, dark, seed)

    #울타리
    for i in range(5):
        x, y = -0.012 + i * 0.0052, -0.0225 - 0.0022 * math.sin(i * 0.8)
        z = ground_at(x, y)
        P.append(box(f"post{i}", (x - 0.0006, y - 0.0006, z - 0.001), (x + 0.0006, y + 0.0006, z + 0.0056), log, 0.0002))

        if i:
            for dz in (0.0020, 0.0042):
                P.append(tube(f"rail{i}{dz}", [(px, py, pz + dz), (x, y, z + dz)], 0.00045, log, 1))

        px, py, pz = x, y, z

    #유리구: 링 속에 묻히는 아래쪽은 뺌
    prof = []

    for i in range(25):
        t = math.radians(-46 + 136 * i / 24)
        prof.append((GLOBE_R * math.cos(t) if i < 24 else 0.0, GLOBE_Z + GLOBE_R * math.sin(t)))

    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    n = 48
    V = [[bm.verts.new((r * math.cos(2 * math.pi * j / n), r * math.sin(2 * math.pi * j / n), z)) for j in range(n)] for r, z in prof[:-1]]
    top = bm.verts.new((0, 0, prof[-1][1]))

    for i in range(len(V)):
        for j in range(n):
            q = (V[i][j], V[i][(j + 1) % n], V[i + 1][(j + 1) % n], V[i + 1][j]) if i + 1 < len(V) else (V[i][j], V[i][(j + 1) % n], top)
            f = bm.faces.new(q)

            for lp in f.loops:
                lp[uv].uv = (lp.vert.co.x / GLOBE_R / 2 + 0.5, (lp.vert.co.z - GLOBE_Z) / GLOBE_R / 2 + 0.5)

    glass = new_obj("SM_SnowGlobe_Glass", bm)
    k.shade(glass, 180)
    print("유리 바닥", round(min(z for _, z in prof), 4), "반지름", round(prof[0][0], 4))

    #눈송이: 눈밭 높이에 두고 재질이 UV(시작 위상, 올라가는 높이 / 10 cm)로 떨어뜨림
    rng = random.Random(11)
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")

    for _ in range(90):
        r, t = 0.040 * math.sqrt(rng.random()), rng.uniform(0, 2 * math.pi)
        x, y = r * math.cos(t), r * math.sin(t)
        z0, z1 = ground_at(x, y), GLOBE_Z + math.sqrt(inner ** 2 - r * r) - 0.001
        s, phase = rng.uniform(0.00045, 0.00085), rng.random()
        ico = bmesh.ops.create_icosphere(bm, subdivisions=1, radius=s, matrix=T((x, y, z0)))

        for v in ico["verts"]:
            for lp in v.link_loops:
                lp[uv].uv = (phase, (z1 - z0) / 0.1)

    flakes = new_obj("SM_SnowGlobe_Flakes", bm)
    k.shade(flakes, 180)

    obj = finish("SnowGlobe", P, do_bake, weights={"wood": 0.8, "log": 1.5, "light": 1.5, "dark": 1.2}, extra=[glass, flakes],
                 glow=lambda co, mat: (mat == "light").astype(np.float32))
    #미리보기: 유리와 흩어진 눈송이
    g, N, b, _ = mk.new_mat("P_glass")
    b.inputs["Transmission Weight"].default_value, b.inputs["Roughness"].default_value, b.inputs["IOR"].default_value = 1.0, 0.0, 1.12
    k.assign(glass, g)
    show = k.dup(flakes, "_flakes", "_studio_flakes")
    lay = show.data.uv_layers[0].data
    up = {show.data.loops[i].vertex_index: lay[i].uv[0] * lay[i].uv[1] * 0.1 for i in range(len(lay))}

    for i, dz in up.items():
        show.data.vertices[i].co.z += dz

    k.assign(show, snow)
    flakes.hide_render = True
    pc.shot([obj, glass], f"{SHOTS}/globe_front.png", direction=(0.0, -1.0, 0.21), pad=0.95, size=(800, 900))
    pc.shot([obj, glass], f"{SHOTS}/globe_side.png", direction=(-0.8, -1.0, 0.6), pad=0.95, size=(700, 800))


MAKE = {"candle": make_candle, "incense": make_incense, "snowglobe": make_snowglobe}

if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []

    for name in [a for a in args if not a.startswith("--")] or list(MAKE):
        fl.reset()
        k.setup_scene()
        MAKE[name]("--nobake" not in args)
        print("DONE", name)
