"""모닥불 불꽃 플립북을 유체 시뮬레이션으로 직접 굽는다 (Blender 4.5 헤드리스, Mantaflow 기체).

    blender.exe -b --factory-startup --python ArtSource/Blender/scripts/campfire_flame_sim.py -- [이름=값 ...]

장작 자리(ArtSource/Export/Campfire_kit.json의 Slots)를 장애물로 놓고, 숯불 더미와 장작 윗면에서 연료 기체를 내보내
태운다. 프레임마다 불꽃 격자를 읽어 그을음 온도를 정하고, 보는 방향으로 흑체 복사 밝기를 더해 한 장으로 만든다.
- R: 밝기 (log2, 1.0이 가장 밝은 곳, 0이면 STOPS 단 아래)
- G: 밝기로 가중한 평균 온도 (TMIN~TMAX K)
- B: 연기 밀도 (보는 방향 합)
마지막 FADE 프레임을 앞쪽과 섞어 끊김 없이 돈다. 결과는 ArtSource/Export/CampfireFlame/, 측정값은 같은 폴더의 json.
기준 수치: 평균 화염 높이 L = 0.235 Q^0.4 - 1.02 D (Heskestad, Q kW, D m), 맥동 주기 f = 1.5 / sqrt(D) Hz
"""
import json, math, os, shutil, sys, time

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Quaternion, Vector

ROOT = "D:/unreal/Streaming24"
KIT_JSON = f"{ROOT}/ArtSource/Export/Campfire_kit.json"
OUT_DIR = f"{ROOT}/ArtSource/Export/CampfireFlame"
WORK_DIR = f"{ROOT}/WorkData/Campfire/sim"
LOGS = {"A": (0.34, 0.070), "B": (0.36, 0.052), "C": (0.31, 0.062)}     #campfire_props.LOGS의 길이, 반지름
STOPS = 12.0                                                #R 채널이 담는 밝기 범위 (단)
WIEN = 25240.0                                              #c2 / 0.57 um: 눈에 보이는 밝기의 온도 의존 (K)

P = dict(tag="test", res=96, noise=0, fps=30, warm=40, frames=64, fade=16, cell=256, cols=8,
         fuel=1.0, rate=0.75, vort=0.2, fvort=0.5, alpha=1.0, beta=1.0, temp=1.0, tscale=1.0, smoke=0.2,
         ignite=1.5, maxtemp=3.0, logs=1, bed=0.16, tmax=1650.0, tmin=1000.0, tex=0.12, drift=2.0, top=1.5, wide=1.3, blur=2, bedfuel=1.0, logfuel=0.7, contrast=2.2, peak=0.5, band=0.0, keep=0)


def parse_args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []

    for a in argv:
        key, value = a.split("=", 1)
        P[key] = type(P[key])(value) if not isinstance(P[key], str) else value


def new_obj(name, bm, matrix=None):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)

    if matrix is not None:
        ob.matrix_world = matrix

    return ob


def box(name, size, loc):
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.scale(bm, vec=Vector(size), verts=bm.verts)
    return new_obj(name, bm, Matrix.Translation(loc))


def cylinder(name, radius, depth, matrix, segs=14):
    bm = bmesh.new()
    bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=True, segments=segs, radius1=radius, radius2=radius, depth=depth)
    return new_obj(name, bm, matrix)


def blob(name, scale, matrix):
    bm = bmesh.new()
    bmesh.ops.create_icosphere(bm, subdivisions=2, radius=1.0)
    bmesh.ops.scale(bm, vec=Vector(scale), verts=bm.verts)
    return new_obj(name, bm, matrix)


def slot_matrices():
    """Campfire_kit.json의 UE 좌표(cm, Y 반전) 슬롯을 Blender 행렬(m)로 되돌림"""
    flip = Matrix.Diagonal((1.0, -1.0, 1.0, 1.0))
    out = []

    for s in json.load(open(KIT_JSON))["Slots"]:
        q = Quaternion((s["quat"][3], s["quat"][0], s["quat"][1], s["quat"][2]))
        U = Matrix.Translation(Vector(s["loc"]) / 100.0) @ q.to_matrix().to_4x4()
        out.append((s["mesh"], flip @ U @ flip))

    return out


def add_flow(ob, fuel, tex, phase):
    mod = ob.modifiers.new("Fluid", "FLUID")
    mod.fluid_type = "FLOW"
    fs = mod.flow_settings
    fs.flow_type = "FIRE"
    fs.flow_behavior = "INFLOW"
    fs.fuel_amount = fuel
    fs.temperature = P["temp"]
    fs.surface_distance = 1.0
    fs.volume_density = 1.0
    fs.use_texture = True
    fs.noise_texture = tex
    fs.texture_size = 1.0
    #연료가 나오는 자리가 천천히 옮겨 다니게 함 (장작 틈에서 가스가 고르지 않게 나오는 것)
    end = P["warm"] + P["frames"] + P["fade"]
    fs.texture_offset = phase
    fs.keyframe_insert("texture_offset", frame=1)
    fs.texture_offset = phase + P["drift"]
    fs.keyframe_insert("texture_offset", frame=end)
    ob.hide_render = True


def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.fps = P["fps"]
    sc.frame_start = 1
    sc.frame_end = P["warm"] + P["frames"] + P["fade"]

    dom = box("Domain", (P["wide"], P["wide"], P["top"]), (0.0, 0.0, P["top"] * 0.5 - 0.02))
    mod = dom.modifiers.new("Fluid", "FLUID")
    mod.fluid_type = "DOMAIN"
    ds = mod.domain_settings
    ds.domain_type = "GAS"
    ds.resolution_max = P["res"]
    ds.use_adaptive_domain = False
    ds.use_collision_border_bottom = True                   #지면. 나머지 면은 열어 둠
    ds.alpha = P["alpha"]
    ds.beta = P["beta"]
    ds.vorticity = P["vort"]
    ds.use_dissolve_smoke = True
    ds.dissolve_speed = 30
    ds.burning_rate = P["rate"]
    ds.flame_smoke = P["smoke"]
    ds.flame_vorticity = P["fvort"]
    ds.flame_ignition = P["ignite"]
    ds.flame_max_temp = P["maxtemp"]
    ds.time_scale = P["tscale"]
    ds.cfl_condition = 4.0
    ds.use_noise = P["noise"] > 1
    ds.noise_scale = max(P["noise"], 1)
    ds.cache_type = "REPLAY"
    ds.cache_directory = f"{WORK_DIR}/cache_{P['tag']}"
    ds.cache_frame_start = 1
    ds.cache_frame_end = sc.frame_end

    tex = bpy.data.textures.new("FuelNoise", "CLOUDS")
    tex.noise_scale = P["tex"]
    tex.noise_depth = 2
    tex.contrast = P["contrast"]
    tex.intensity = 0.9

    bed = cylinder("Bed", P["bed"], 0.03, Matrix.Translation((0.0, 0.0, 0.065)), segs=24)
    add_flow(bed, P["fuel"] * P["bedfuel"], tex, 0.0)

    if P["logs"]:
        for i, (mesh, M) in enumerate(slot_matrices()):
            length, radius = LOGS[mesh]
            r = radius * 0.72                               #쪼갠 장작이라 원기둥보다 가늚
            log = cylinder(f"Log{i}", r, length, M @ Matrix.Rotation(math.radians(90.0), 4, "Y"))
            m = log.modifiers.new("Fluid", "FLUID")
            m.fluid_type = "EFFECTOR"
            m.effector_settings.effector_type = "COLLISION"
            m.effector_settings.surface_distance = 0.0
            #장작 윗면(불 중심 쪽 절반)에서도 가스가 나옴
            axis = (M.to_3x3() @ Vector((1.0, 0.0, 0.0))).normalized()
            center = M.to_translation()
            inner = center - axis * (length * 0.2 * (1.0 if axis.dot(center) > 0.0 else -1.0))
            up = Vector((0.0, 0.0, 1.0))
            side = axis.cross(up).normalized()
            rot = Matrix((axis, side, axis.cross(side))).transposed().to_4x4()
            patch = blob(f"Patch{i}", (length * 0.3, r * 0.7, 0.012), Matrix.Translation(inner + up * (r + 0.02)) @ rot)
            add_flow(patch, P["fuel"] * P["logfuel"], tex, 0.37 * (i + 1))

    return sc, dom


def luminance(flame):
    """불꽃 격자(1 = 막 불붙은 곳, 0 = 다 탄 곳) → 그을음 온도(K)와 눈에 보이는 밝기(TMAX에서 1)"""
    if P["band"] > 0.0:
        #확산 화염: 연료 가스 한가운데(1에 가까운 곳)는 아직 타지 않아 어둡고, 공기와 만나 타는 얇은 층이 가장 뜨겁고 밝음
        heat = np.exp(-((flame - P["peak"]) / P["band"]) ** 2)
        heat = np.where(flame < P["peak"], np.maximum(heat, flame / P["peak"]), heat)     #다 타 가는 쪽은 천천히 식음
    else:
        heat = flame

    T = P["tmin"] + (P["tmax"] - P["tmin"]) * heat
    soot = np.clip((flame - 0.02) / 0.1, 0.0, 1.0)
    return soot * np.exp(WIEN * (1.0 / P["tmax"] - 1.0 / T)), T


def read_frame(dom):
    dg = bpy.context.evaluated_depsgraph_get()
    ds = dom.evaluated_get(dg).modifiers["Fluid"].domain_settings
    res = tuple(ds.domain_resolution)
    n = len(ds.flame_grid)

    if n == 0:
        return None

    up = int(round((n / (res[0] * res[1] * res[2])) ** (1.0 / 3.0)))
    shape = (res[2] * up, res[1] * up, res[0] * up)
    flame = np.empty(n, np.float32)
    ds.flame_grid.foreach_get(flame)
    dens = np.empty(n, np.float32)
    ds.density_grid.foreach_get(dens)
    flame = flame.reshape(shape)
    dens = dens.reshape(shape)
    cell = ds.cell_size[0] / up
    Y, T = luminance(flame)
    origin = dom.matrix_world.translation - dom.dimensions * 0.5
    return dict(I=Y.sum(axis=1) * cell, IT=(Y * T).sum(axis=1) * cell, D=dens.sum(axis=1) * cell, cell=cell,
                origin=(origin.x, origin.z), fuel=float(flame.max()))


def resample(a, cell, origin, win, n):
    """격자 (z, x) 배열을 창 (x0, z0, 한 변)의 n x n 그림으로. 0행이 위"""
    x0, z0, side = win
    px = side / n
    xs = (x0 + (np.arange(n) + 0.5) * px - origin[0]) / cell - 0.5
    zs = (z0 + side - (np.arange(n) + 0.5) * px - origin[1]) / cell - 0.5
    xi = np.clip(np.floor(xs).astype(int), 0, a.shape[1] - 2)
    zi = np.clip(np.floor(zs).astype(int), 0, a.shape[0] - 2)
    xf = np.clip(xs - xi, 0.0, 1.0)[None, :]
    zf = np.clip(zs - zi, 0.0, 1.0)[:, None]
    out = (a[zi][:, xi] * (1 - xf) + a[zi][:, xi + 1] * xf) * (1 - zf) + (a[zi + 1][:, xi] * (1 - xf) + a[zi + 1][:, xi + 1] * xf) * zf
    inside = ((xs > -0.5) & (xs < a.shape[1] - 0.5))[None, :] & ((zs > -0.5) & (zs < a.shape[0] - 0.5))[:, None]
    out = out * inside

    for _ in range(P["blur"]):                              #격자 눈금이 보이지 않게 살짝 번짐
        p = np.pad(out, 1, mode="edge")
        out = (p[:-2, 1:-1] + 2.0 * out + p[2:, 1:-1]) * 0.25
        p = np.pad(out, 1, mode="edge")
        out = (p[1:-1, :-2] + 2.0 * out + p[1:-1, 2:]) * 0.25

    return out


def chroma(T):
    """흑체 색 (선형 sRGB, R = 1). 1000~2000 K 표 값에 맞춘 근사. 이 온도에서 파랑은 0"""
    return np.stack([np.ones_like(T), 1.563 * np.exp(-3666.0 / np.maximum(T, 500.0)), np.zeros_like(T)], axis=-1)


def tonemap(rgb):
    """미리보기용: 밝은 곳이 흰 쪽으로 빠지는 필름식 곡선"""
    lum = rgb.mean(axis=-1, keepdims=True)
    rgb = rgb + 0.12 * np.maximum(lum - 1.0, 0.0)           #센서가 넘칠 때 다른 채널로 번지는 것
    rgb = rgb / (1.0 + rgb)
    return np.clip(rgb, 0.0, 1.0) ** (1.0 / 2.2)


def save_png(path, rgb):
    h, w = rgb.shape[:2]
    img = bpy.data.images.new("out", w, h, alpha=False, is_data=True)
    rgba = np.concatenate([rgb, np.ones((h, w, 1), np.float32)], axis=-1)[::-1]
    img.pixels.foreach_set(rgba.astype(np.float32).ravel())
    img.filepath_raw = path
    img.file_format = "PNG"
    img.save()
    bpy.data.images.remove(img)


def main():
    parse_args()
    os.makedirs(OUT_DIR, exist_ok=True)
    os.makedirs(WORK_DIR, exist_ok=True)
    sc, dom = build()
    t0 = time.time()
    frames = []
    end = sc.frame_end

    for f in range(1, end + 1):
        sc.frame_set(f)

        if f > P["warm"]:
            data = read_frame(dom)

            if data is None:
                print(f"FAIL no grid at frame {f}")
                return

            frames.append(data)

        if f % 20 == 0:
            print(f"SIM frame {f}/{end} {time.time() - t0:.0f}s")

    sim_time = time.time() - t0
    cell, origin = frames[0]["cell"], frames[0]["origin"]
    I = np.stack([d["I"] for d in frames])
    ref = float(np.percentile(I[I > 0.0], 99.7)) if (I > 0.0).any() else 1.0
    seen = ref * 2.0 ** -7.0                                #이보다 어두우면 불꽃으로 보이지 않음
    zc = origin[1] + (np.arange(I.shape[1]) + 0.5) * cell
    xc = origin[0] + (np.arange(I.shape[2]) + 0.5) * cell
    tops = np.array([zc[np.nonzero((fr > seen).any(axis=1))[0].max()] if (fr > seen).any() else 0.0 for fr in I])
    cols = (I > seen).any(axis=(0, 1))
    half = float(np.abs(xc[cols]).max()) if cols.any() else 0.3
    base = 0.04
    #맥동 주기: 불꽃 꼭대기 높이의 주파수 성분 중 가장 큰 것
    h = tops - tops.mean()
    spec = np.abs(np.fft.rfft(h * np.hanning(len(h)), 1024))
    freqs = np.fft.rfftfreq(1024, 1.0 / P["fps"])
    band = (freqs > 0.7) & (freqs < 8.0)
    puff = float(freqs[band][spec[band].argmax()])
    #밑동 폭: 지면 위 10 cm 안에서 불꽃이 보이는 폭 (시간 중앙값)
    low = (zc > base) & (zc < base + 0.12)
    widths = [float(np.ptp(xc[(fr[low] > seen).any(axis=0)])) if (fr[low] > seen).any() else 0.0 for fr in I]
    #무늬가 위로 올라가는 속도: 이웃한 두 프레임의 높이별 밝기 분포가 가장 잘 겹치는 이동량
    prof = I[:, zc > base + 0.1, :].sum(axis=2)
    prof = prof - prof.mean(axis=0, keepdims=True)
    shifts = []

    for t in range(len(prof) - 1):
        score = [float((prof[t, :prof.shape[1] - s] * prof[t + 1, s:]).sum()) for s in range(0, min(16, prof.shape[1] - 4))]
        shifts.append(int(np.argmax(score)))

    rise = float(np.mean(shifts)) * cell * P["fps"]
    stats = dict(params=P, rise_speed=round(rise, 2), sim_seconds=round(sim_time), grid=list(I.shape[1:]), cell=round(cell, 5), ref=ref,
                 height_median=round(float(np.median(tops)) - base, 3), height_p10=round(float(np.percentile(tops, 10)) - base, 3),
                 height_p90=round(float(np.percentile(tops, 90)) - base, 3), height_max=round(float(tops.max()) - base, 3),
                 base_width=round(float(np.median(widths)), 3), half_width=round(half, 3), puff_hz=round(puff, 2),
                 puff_target=round(1.5 / math.sqrt(max(float(np.median(widths)), 0.05)), 2))

    #끊김 없는 반복: 앞쪽 FADE 프레임을 반복 끝 뒤에 이어지는 프레임과 섞음
    n, fade = P["frames"], P["fade"]
    loop = []

    for i in range(n):
        w = min(i / fade, 1.0) if fade else 1.0
        j = i + n if i < fade else i
        loop.append({key: frames[i][key] * w + frames[j][key] * (1.0 - w) for key in ("I", "IT", "D")})

    side = max(2.0 * half, float(np.percentile(tops, 99)) - base) * 1.1
    win = (-side * 0.5, base - side * 0.03, side)
    stats["window"] = dict(x0=round(win[0], 4), z0=round(win[1], 4), side=round(side, 4))
    c, k = P["cell"], P["cols"]
    rows = int(math.ceil(n / k))
    atlas = np.zeros((rows * c, k * c, 3), np.float32)
    yy = (np.arange(c) + 0.5) / c
    edge = np.clip(yy / 0.08, 0.0, 1.0)[:, None] * np.clip(np.minimum(yy, 1.0 - yy) / 0.05, 0.0, 1.0)[None, :]
    dref = max(float(np.percentile(np.stack([d["D"] for d in loop]), 99.9)), 1e-6)
    shots = []

    for i, fr in enumerate(loop):
        Ii = resample(fr["I"], cell, origin, win, c) * edge
        Ti = resample(fr["IT"], cell, origin, win, c) * edge / np.maximum(Ii, 1e-12)
        Di = resample(fr["D"], cell, origin, win, c)
        r = np.clip(1.0 + np.log2(np.maximum(Ii, 1e-20) / ref) / STOPS, 0.0, 1.0)
        g = np.clip((Ti - P["tmin"]) / (P["tmax"] - P["tmin"]), 0.0, 1.0) * (r > 0.0)
        b = np.clip(Di / dref, 0.0, 1.0)
        y, x = divmod(i, k)
        atlas[y * c:(y + 1) * c, x * c:(x + 1) * c] = np.stack([r, g, b], axis=-1)

        if i % (n // 8) == 0:
            #텍스처에 담긴 값을 되풀어 미리보기로 (재질이 하는 계산과 같음)
            lum = np.where(r > 0.0, 2.0 ** ((r - 1.0) * STOPS), 0.0)
            T = P["tmin"] + g * (P["tmax"] - P["tmin"])
            shots.append(tonemap(chroma(T) * lum[..., None] * 24.0))

    name = f"T_Campfire_FlameSim_{P['tag']}"
    save_png(f"{OUT_DIR}/{name}.png", atlas)
    save_png(f"{WORK_DIR}/preview_{P['tag']}.png", np.concatenate(shots, axis=1))
    json.dump(stats, open(f"{OUT_DIR}/{name}.json", "w"), indent=1)

    if not P["keep"]:
        shutil.rmtree(f"{WORK_DIR}/cache_{P['tag']}", ignore_errors=True)

    print("DONE " + json.dumps({key: stats[key] for key in stats if key != "params"}))


if __name__ == "__main__":
    main()
