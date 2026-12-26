"""레코드판 재킷·라벨·비닐 텍스처 (Blender 4.5 헤드리스, 그림은 넘파이 계산).

    blender.exe -b --python ArtSource/Blender/scripts/record_art.py -- [Ambient LofiHipHop CityPop Jazz ClassicalPiano] [shared] [label] [vinyl] [sheet]

대상을 생략하면 전부. 서로 독립이라 대상별로 나눠 동시에 돌려도 된다(CPU만 씀). shared는 재킷 공용 N·ORM, sheet는 확인용 모음 그림(재킷이 끝난 뒤)

산출물 (ArtSource/Export 아래):
- RecordJacket/T_RecordJacket_<장르>_BC.png 2048x1024 (왼쪽 앞면, 오른쪽 뒷면, 칸마다 오른쪽 24 px은 옆면) + 공용 T_RecordJacket_N/_ORM
- RecordDisc/T_RecordLabel_<장르>_BC.png 1024×512(왼쪽 A면, 오른쪽 B면) + 공용 T_RecordLabel_N/_ORM, T_RecordVinyl_BC/_N/_ORM 1024
UV 배치는 record_props.py의 make_jacket·make_disc와 맞물린다.
음반사(LOW LANTERN)와 제목은 모두 지어낸 것이고, 그림은 도형·색·글자만 쓴다. 제목이 곧 잘 맞는 시간대와 날씨다.
"""
import math, os, sys

import bpy
import numpy as np

EXPORT = "D:/unreal/Streaming24/ArtSource/Export"
SHOTS = "D:/unreal/Streaming24/WorkData/Record/shots"
FONT = "C:/Windows/Fonts/"
W, H, STRIP = 1000, 1024, 24                             #재킷 한 면의 픽셀과 옆면 띠
BRAND = "LOW LANTERN"
SMALL = "seguisb.ttf"                                    #작은 글자. 가변 글꼴(bahnschrift 등)은 획이 겹친 자리가 뚫려 쓰지 않음

GENRES = {
    "Ambient": dict(title="Morning Fog", genre="AMBIENT", no="LL-001", spine=(0.55, 0.67, 0.67), ink=(0.20, 0.29, 0.31), paper=(0.87, 0.88, 0.85),
                    label=((0.62, 0.73, 0.72), (0.88, 0.87, 0.81)), font="segoeuil.ttf",
                    tracks=("Low Sun", "Harbour, Unseen", "Dew Point", "A Path Between Fields", "White Morning", "Lifting")),
    "LofiHipHop": dict(title="Overcast Loops", genre="LO-FI HIP HOP", no="LL-002", spine=(0.80, 0.56, 0.22), ink=(0.28, 0.17, 0.12), paper=(0.90, 0.84, 0.73),
                       label=((0.80, 0.56, 0.22), (0.62, 0.29, 0.18)), font="CENTURY.TTF",
                       tracks=("Grey Window", "Second Cup", "Library Card", "Soft Traffic", "Two O'Clock", "Homework")),
    "CityPop": dict(title="Clear Evening Drive", genre="CITY POP", no="LL-003", spine=(0.90, 0.42, 0.46), ink=(0.98, 0.90, 0.78), paper=(0.20, 0.13, 0.33),
                    label=((0.90, 0.42, 0.46), (0.99, 0.73, 0.38)), font="trebucbd.ttf",
                    tracks=("Coast Road", "Neon Cassette", "Last Exit Before Summer", "Top Down", "Bay Bridge 7 PM", "Afterglow")),
    "Jazz": dict(title="Rain After Dark", genre="JAZZ", no="LL-004", spine=(0.12, 0.19, 0.34), ink=(0.95, 0.80, 0.42), paper=(0.07, 0.10, 0.18),
                 label=((0.12, 0.19, 0.34), (0.93, 0.74, 0.32)), font="ARIALNB.TTF",
                 tracks=("Umbrella Blues", "Corner Lamp", "Wet Pavement", "Quarter to One", "The Long Way Home", "Gutter Song")),
    "ClassicalPiano": dict(title="Snow at Night", genre="CLASSICAL PIANO", no="LL-005", spine=(0.88, 0.86, 0.80), ink=(0.92, 0.91, 0.87), paper=(0.13, 0.15, 0.19),
                           label=((0.88, 0.86, 0.80), (0.17, 0.19, 0.24)), font="GARAIT.TTF",
                           tracks=("Nocturne in Grey", "First Snow", "Prelude for an Empty Street", "Lamplight", "Berceuse", "Footprints")),
}


# ------------------------------------------------------------------ 계산 도우미
def grid(w, h):
    """x 오른쪽, y 위쪽 0~1. 배열의 첫 줄이 그림의 맨 아래 (Blender 픽셀 순서)"""
    return np.meshgrid((np.arange(w) + 0.5) / w, (np.arange(h) + 0.5) / h)


def fill(d, px=1.0 / W):
    """부호 거리 → 가장자리를 다듬은 채움"""
    return np.clip(0.5 - d / px, 0.0, 1.0)


def over(img, mask, col):
    m = mask[..., None]
    img[:] = img * (1.0 - m) + np.asarray(col, np.float32) * m


def lerp(a, b, t):
    return np.asarray(a) * (1.0 - t[..., None]) + np.asarray(b) * t[..., None]


def noise(shape, size, seed, stretch=(1.0, 1.0)):
    """size 픽셀 크기의 부드러운 잡음, 평균 0 표준편차 1"""
    f = np.fft.rfft2(np.random.default_rng(seed).standard_normal(shape))
    fy, fx = np.fft.fftfreq(shape[0])[:, None] * stretch[1], np.fft.rfftfreq(shape[1])[None] * stretch[0]
    out = np.fft.irfft2(f * np.exp(-((fx * fx + fy * fy) * (size * 2.0) ** 2)), shape)
    out -= out.mean()
    return (out / out.std()).astype(np.float32)


def spot(img, X, Y, x0, y0, x1, y1, fn, col, alpha=1.0):
    """작은 도형 하나. 그 둘레만 계산해 전체 그림을 매번 훑지 않음. fn(X, Y)는 부호 거리"""
    h, w = X.shape
    i0, i1 = max(0, int(x0 * w) - 3), min(w, int(x1 * w) + 4)
    j0, j1 = max(0, int(y0 * h) - 3), min(h, int(y1 * h) + 4)

    if i0 < i1 and j0 < j1:
        s = np.s_[j0:j1, i0:i1]
        over(img[s], fill(fn(X[s], Y[s])) * alpha, col)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def rect(X, Y, x0, y0, x1, y1):
    return np.maximum(np.maximum(x0 - X, X - x1), np.maximum(y0 - Y, Y - y1))


def save(path, a):
    h, w = a.shape[:2]
    im = bpy.data.images.new(os.path.basename(path), w, h, alpha=False)
    px = np.ones((h, w, 4), np.float32)
    px[..., :3] = np.clip(a if a.ndim == 3 else a[..., None], 0.0, 1.0)
    im.pixels.foreach_set(px.ravel())
    im.filepath_raw, im.file_format = path, "PNG"
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save()
    bpy.data.images.remove(im)


def normal_dx(height, scale, tx=None, ty=None):
    """높이(m 비율)나 기울기 → DirectX 노멀 색"""
    if tx is None:
        ty, tx = np.gradient(height)
        tx, ty = tx * scale, ty * scale

    n = np.stack([-tx, ty, np.ones_like(tx)], -1)         #위쪽이 +인 GL의 y를 뒤집음
    return n / np.linalg.norm(n, axis=-1, keepdims=True) * 0.5 + 0.5


def letters(items, w, h):
    """글자만 그린 RGBA. items: (내용, 글꼴, 크기, x, y, 정렬, 색). 단위는 세로 1, 색은 sRGB"""
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)

    sc = bpy.context.scene

    for body, font, size, x, y, align, col in items:
        cu = bpy.data.curves.new("t", "FONT")
        cu.body, cu.size, cu.align_x, cu.align_y = body, size * 10, align, "CENTER"
        cu.font = bpy.data.fonts.load(FONT + font, check_existing=True)
        m = bpy.data.materials.new("ink")
        m.use_nodes = True
        nt = m.node_tree
        nt.nodes.clear()
        em, out = nt.nodes.new("ShaderNodeEmission"), nt.nodes.new("ShaderNodeOutputMaterial")
        em.inputs["Color"].default_value = (*(((c + 0.055) / 1.055) ** 2.4 if c > 0.04045 else c / 12.92 for c in col), 1.0)
        nt.links.new(em.outputs[0], out.inputs["Surface"])
        cu.materials.append(m)
        o = bpy.data.objects.new("t", cu)
        o.location = (x * 10, y * 10, 0)
        sc.collection.objects.link(o)

    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.type, cam.data.ortho_scale = "ORTHO", 10.0 * max(1.0, w / h)
    cam.location = (5.0 * w / h, 5.0, 10)
    sc.render.resolution_x, sc.render.resolution_y, sc.render.resolution_percentage = w, h, 100
    sc.render.engine, sc.cycles.samples, sc.cycles.use_denoising = "CYCLES", 32, False
    sc.render.film_transparent = True
    sc.view_settings.view_transform, sc.view_settings.look = "Standard", "None"
    sc.render.image_settings.file_format, sc.render.image_settings.color_mode = "PNG", "RGBA"
    path = os.path.join(bpy.app.tempdir, "letters.png")
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
    im = bpy.data.images.load(path)
    a = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(a)
    bpy.data.images.remove(im)
    return a.reshape(h, w, 4)


# ------------------------------------------------------------------ 앞면 그림
def art_ambient(X, Y):
    """안개 낀 아침: 겹친 능선이 아래로 갈수록 안개에 잠김"""
    fog = np.array((0.88, 0.88, 0.84))
    img = lerp((0.90, 0.86, 0.80), (0.72, 0.80, 0.81), smooth(0.35, 1.0, Y)).astype(np.float32)
    d = np.hypot(X - 0.66, Y - 0.655)
    over(img, np.exp(-(d / 0.24) ** 2) * 0.55, (0.98, 0.90, 0.78))
    over(img, fill(d - 0.105), (0.97, 0.84, 0.69))
    rng = np.random.default_rng(3)

    for i in range(7):
        t = i / 6.0
        base = 0.62 - 0.092 * i
        amp = 0.045 + 0.012 * i
        ridge = base + sum(amp / (j + 1) ** 1.25 * np.sin(math.tau * (1.1 * (j + 1) * X * rng.uniform(0.7, 1.2) + rng.random())) for j in range(6))
        col = np.array((0.70, 0.77, 0.77)) * (1 - t) + np.array((0.19, 0.29, 0.31)) * t
        sink = smooth(0.0, 0.17, ridge - Y)[..., None] * (0.75 - 0.35 * t)
        m = fill(Y - ridge)[..., None]
        img[:] = img * (1 - m) + (col * (1 - sink) + fog * sink) * m

    return img


def art_lofi(X, Y):
    """흐린 낮: 옛날 느낌의 둥근 줄무늬 위로 구름"""
    img = np.broadcast_to(np.array((0.62, 0.70, 0.69), np.float32), X.shape + (3,)).copy()
    r = np.hypot(X - 0.02, Y + 0.10)

    for r1, col in ((0.83, (0.90, 0.84, 0.73)), (0.76, (0.86, 0.64, 0.28)), (0.66, (0.80, 0.44, 0.22)), (0.56, (0.62, 0.29, 0.18)), (0.46, (0.34, 0.20, 0.15)),
                    (0.36, (0.90, 0.84, 0.73))):
        over(img, fill(r - r1), col)

    def cloud(cx, cy, s, col):
        d = np.full_like(X, 9.0)

        for ox, oy, rr in ((-0.20, 0.045, 0.075), (-0.085, 0.10, 0.115), (0.065, 0.085, 0.100), (0.190, 0.040, 0.070)):
            d = np.minimum(d, np.hypot(X - cx - ox * s, Y - cy - oy * s) - rr * s)

        d = np.minimum(d, rect(X, Y, cx - 0.20 * s, cy - 0.030 * s, cx + 0.190 * s, cy + 0.05 * s))
        over(img, fill(np.maximum(d, cy - 0.030 * s - Y)), col)

    cloud(0.735, 0.690, 0.95, (0.80, 0.82, 0.79))
    cloud(0.40, 0.475, 1.25, (0.95, 0.92, 0.85))
    cloud(0.80, 0.33, 0.72, (0.88, 0.87, 0.81))
    return img


def art_citypop(X, Y):
    """맑은 저녁: 줄무늬 해, 불 켜진 스카이라인, 물에 비친 빛"""
    hz = 0.335
    stops = [(hz, (1.00, 0.74, 0.42)), (0.52, (0.95, 0.44, 0.45)), (0.74, (0.52, 0.25, 0.52)), (1.0, (0.17, 0.12, 0.33))]
    img = np.stack([np.interp(Y, [s[0] for s in stops], [s[1][c] for s in stops]) for c in range(3)], -1).astype(np.float32)
    cx, cy, R = 0.60, 0.515, 0.205
    d = np.hypot(X - cx, Y - cy) - R
    t = (Y - (cy - R)) / (2 * R)
    band = (cy + 0.02 - Y) / 0.036                        #아래로 갈수록 굵어지는 빈 줄
    gap = np.where(Y < cy + 0.02, (band % 1.0) - (0.16 + 0.09 * np.floor(band)), 1.0)
    over(img, fill(d) * np.clip(gap / 0.03 + 0.5, 0, 1), lerp((0.99, 0.52, 0.45), (1.00, 0.90, 0.55), np.clip(t, 0, 1)))
    rng = np.random.default_rng(12)
    x = -0.02

    while x < 1.0:
        w = rng.uniform(0.045, 0.10)
        h = rng.uniform(0.05, 0.20) * (1.25 if x < 0.42 or x > 0.8 else 0.55)
        over(img, fill(rect(X, Y, x, hz, x + w, hz + h)), (0.15, 0.10, 0.26))
        nx, ny = max(2, int(w / 0.016)), int(h / 0.018)

        for i in range(nx):
            for j in range(ny):
                if rng.random() < 0.33:
                    wx, wy = x + (i + 0.5) * w / nx, hz + (j + 0.6) * h / max(ny, 1)
                    box = (wx - 0.0032, wy - 0.0040, wx + 0.0032, wy + 0.0040)
                    spot(img, X, Y, *box, lambda x_, y_: rect(x_, y_, *box), (1.0, 0.80, 0.48))

        x += w + rng.choice((0.0, 0.0, 0.012))

    sea = lerp((0.13, 0.11, 0.29), (0.45, 0.24, 0.47), smooth(0.0, hz, Y))
    m = fill(Y - hz)[..., None]
    img[:] = img * (1 - m) + sea * m

    for i in range(30):
        y = hz - 0.008 - 0.30 * (i / 30.0) ** 1.25
        half = (0.19 - 0.12 * i / 30.0) * rng.uniform(0.25, 1.0)
        c = cx + rng.uniform(-0.05, 0.05)
        over(img, fill(rect(X, Y, c - half, y - 0.0016 - 0.00008 * i, c + half, y + 0.0016 + 0.00008 * i)) * 0.9, (1.0, 0.66, 0.43))

    return img


def art_jazz(X, Y):
    """비 오는 밤: 가로등 불빛과 빗줄기, 겹친 건물"""
    img = lerp((0.09, 0.15, 0.27), (0.045, 0.07, 0.14), smooth(0.2, 1.0, Y)).astype(np.float32)
    cx, cy = 0.70, 0.56
    d = np.hypot(X - cx, Y - cy)
    over(img, np.exp(-(d / 0.30) ** 2) * 0.38, (0.55, 0.45, 0.28))
    over(img, fill(d - 0.135), (0.95, 0.78, 0.36))

    for x0, x1, h, col in ((0.00, 0.17, 0.44, (0.07, 0.11, 0.20)), (0.13, 0.31, 0.31, (0.10, 0.18, 0.30)), (0.29, 0.43, 0.38, (0.055, 0.085, 0.16)),
                           (0.86, 1.00, 0.49, (0.07, 0.11, 0.20)), (0.77, 0.90, 0.27, (0.12, 0.21, 0.33))):
        over(img, fill(rect(X, Y, x0, -0.1, x1, h)), col)

    over(img, fill(rect(X, Y, cx - 0.0065, -0.1, cx + 0.0065, cy - 0.12)), (0.03, 0.045, 0.09))     #가로등 기둥
    over(img, fill(rect(X, Y, cx - 0.045, cy - 0.145, cx + 0.045, cy - 0.128)), (0.03, 0.045, 0.09))

    for wx, wy in ((0.055, 0.35), (0.215, 0.21), (0.215, 0.13), (0.925, 0.39)):
        over(img, fill(rect(X, Y, wx - 0.013, wy - 0.02, wx + 0.013, wy + 0.02)), (0.93, 0.72, 0.34))

    rng = np.random.default_rng(8)
    s, c = math.sin(math.radians(14)), math.cos(math.radians(14))

    for i in range(230):                                  #빗줄기: 가로등 앞에서는 밝게
        px, py, ln = rng.uniform(-0.05, 1.05), rng.uniform(0.0, 1.05), rng.uniform(0.02, 0.10)
        near = math.exp(-((px - cx) ** 2 + (py - cy) ** 2) / 0.05)
        col = np.array((0.42, 0.55, 0.70)) * (1 - near) + np.array((0.99, 0.93, 0.74)) * near
        half = rng.uniform(0.0007, 0.0016)
        drop = lambda x_, y_: np.maximum(np.abs((x_ - px) * c - (y_ - py) * s) - half, np.abs((x_ - px) * s + (y_ - py) * c) - ln / 2)
        spot(img, X, Y, px - ln, py - ln, px + ln, py + ln, drop, col, rng.uniform(0.35, 0.95))

    return img


def art_piano(X, Y):
    """눈 오는 밤: 건반 위에 쌓인 눈"""
    img = lerp((0.20, 0.23, 0.29), (0.10, 0.115, 0.15), smooth(0.35, 1.0, Y)).astype(np.float32)
    rng = np.random.default_rng(21)

    for i in range(330):
        z, px, py = rng.random(), rng.random(), rng.uniform(0.36, 1.0)
        rr = 0.0012 + 0.0050 * z ** 3
        spot(img, X, Y, px - rr, py - rr, px + rr, py + rr, lambda x_, y_: np.hypot(x_ - px, y_ - py) - rr, (0.93, 0.93, 0.91), 0.35 + 0.6 * z)

    top, n = 0.375, 9
    over(img, fill(rect(X, Y, -1, -1, 2, top)), (0.90, 0.885, 0.845))

    for i in range(1, n):
        over(img, fill(rect(X, Y, i / n - 0.0016, -1, i / n + 0.0016, top)), (0.34, 0.34, 0.36))

    for i in range(n + 1):
        if i % 7 not in (0, 3):                           #흰건반 일곱 개마다 검은건반 다섯 개
            over(img, fill(rect(X, Y, i / n - 0.029, 0.135, i / n + 0.029, top + 0.01) - 0.004), (0.085, 0.09, 0.11))

    drift = top + 0.018 + sum(0.013 / (j + 1) * np.sin(math.tau * ((j + 1) * 1.7 * X + p)) for j, p in enumerate(rng.random(5)))
    under = top - 0.016 - 0.012 * np.abs(np.sin(math.pi * n * X * 1.0))
    over(img, fill(Y - drift) * fill(under - Y), (0.96, 0.955, 0.94))
    return img


ART = {"Ambient": art_ambient, "LofiHipHop": art_lofi, "CityPop": art_citypop, "Jazz": art_jazz, "ClassicalPiano": art_piano}


def front_text(key, g):
    ink, f, t = g["ink"], g["font"], g["title"]
    small = SMALL
    brand = [(BRAND, small, 0.017, 0.945, 0.955, "RIGHT", ink)]

    if key == "Ambient":
        return [("morning fog", f, 0.092, 0.055, 0.905, "LEFT", ink), (g["genre"].lower(), f, 0.027, 0.062, 0.835, "LEFT", ink)] + brand

    if key == "LofiHipHop":
        ink = (0.95, 0.92, 0.85)
        return [("Overcast", f, 0.105, 0.055, 0.905, "LEFT", ink), ("Loops", f, 0.105, 0.055, 0.815, "LEFT", ink),
                ("LO-FI HIP HOP", small, 0.021, 0.945, 0.055, "RIGHT", (0.28, 0.17, 0.12))] + [(BRAND, small, 0.017, 0.945, 0.955, "RIGHT", ink)]

    if key == "CityPop":
        return [("CLEAR EVENING", f, 0.078, 0.055, 0.900, "LEFT", ink), ("DRIVE", f, 0.078, 0.055, 0.822, "LEFT", (1.0, 0.68, 0.45)),
                ("CITY POP", small, 0.021, 0.055, 0.050, "LEFT", ink), (g["no"], small, 0.017, 0.945, 0.050, "RIGHT", ink)] + brand

    if key == "Jazz":
        return [("RAIN", f, 0.150, 0.050, 0.885, "LEFT", ink), ("AFTER", f, 0.150, 0.050, 0.760, "LEFT", (0.62, 0.74, 0.84)),
                ("DARK", f, 0.150, 0.050, 0.635, "LEFT", ink), ("JAZZ", small, 0.021, 0.945, 0.050, "RIGHT", ink)] + brand

    return [("Snow at Night", f, 0.105, 0.5, 0.840, "CENTER", ink), ("CLASSICAL PIANO", "GARA.TTF", 0.026, 0.5, 0.765, "CENTER", ink)] + brand


def back_text(g, x0):
    ink, small = g["ink"], SMALL
    out = [(g["title"], g["font"], 0.058, x0 + 0.07, 0.905, "LEFT", ink), (g["genre"], small, 0.020, x0 + 0.072, 0.852, "LEFT", ink)]

    for side, (label, y) in enumerate((("SIDE A", 0.74), ("SIDE B", 0.50))):
        out.append((label, small, 0.020, x0 + 0.072, y, "LEFT", ink))

        for i, name in enumerate(g["tracks"][side * 3:side * 3 + 3]):
            out.append((f"{side * 3 + i + 1}   {name}", small, 0.026, x0 + 0.072, y - 0.048 - 0.042 * i, "LEFT", ink))

    return out + [(f"{BRAND}   {g['no']}   STEREO  33 RPM", small, 0.016, x0 + 0.072, 0.065, "LEFT", ink)]


def lantern(X, Y, cx, cy, s, img, col):
    """음반사 표시: 등불"""
    over(img, fill(np.maximum(np.hypot(X - cx, Y - cy - 0.62 * s) - 0.42 * s, 0.32 * s - np.hypot(X - cx, Y - cy - 0.62 * s))), col)
    over(img, fill(rect(X, Y, cx - 0.55 * s, cy + 0.48 * s, cx + 0.55 * s, cy + 0.62 * s)), col)
    over(img, fill(np.maximum(np.abs(rect(X, Y, cx - 0.44 * s, cy - 0.52 * s, cx + 0.44 * s, cy + 0.50 * s)) - 0.05 * s, -9)), col)
    over(img, fill(rect(X, Y, cx - 0.58 * s, cy - 0.68 * s, cx + 0.58 * s, cy - 0.52 * s)), col)
    over(img, fill(np.hypot((X - cx) * 1.5, Y - cy + 0.08 * s) - 0.26 * s), col)


# ------------------------------------------------------------------ 재킷
def wear_maps():
    """모든 재킷이 함께 쓰는 닳음(0~1)과 높이. 앞·뒤 한 면씩"""
    X, Y = grid(W, H)
    out = []

    for side in (0, 1):
        r = np.hypot(X - 0.5, Y - 0.5)
        broken = noise(X.shape, 14, 40 + side) * 0.5 + noise(X.shape, 3, 50 + side) * 0.5
        ring = np.exp(-((r - 0.481) / 0.0045) ** 2) * smooth(-0.2, 1.6, broken)                    #속의 판이 눌러 남긴 원
        edge = np.minimum(np.minimum(X, 1 - X), np.minimum(Y, 1 - Y))
        corner = np.minimum(np.hypot(np.minimum(X, 1 - X), np.minimum(Y, 1 - Y)), 9.0)
        rub = smooth(0.0035, 0.0, edge + np.maximum(broken, -0.5) * 0.0016) * 0.7 + smooth(0.020, 0.0, corner + broken * 0.005)
        fibre = noise(X.shape, 0.8, 60 + side)
        height = np.exp(-((r - 0.481) / 0.007) ** 2) * 1.6 + fibre * 0.10 + noise(X.shape, 30, 70 + side) * 0.5
        out.append((np.clip(ring * 0.16 + rub * 0.60, 0, 1), height, broken, fibre))

    return out


def make_jackets(keys, shared):
    X, Y = grid(W, H)
    wear = wear_maps()

    for key in keys:
        g = GENRES[key]
        front, back = ART[key](X, Y), np.broadcast_to(np.array(g["paper"], np.float32), X.shape + (3,)).copy()

        if key in ("Ambient", "LofiHipHop"):              #밝은 뒷면에는 띠 하나
            over(back, fill(rect(X, Y, -1, 0.115, 2, 0.122)), g["spine"])
        else:
            over(back, fill(rect(X, Y, -1, 0.115, 2, 0.122)), g["label"][0] if key != "Jazz" else g["label"][1])

        lantern(X, Y, 0.90, 0.905, 0.040, back, g["ink"])
        both = letters(front_text(key, g) + back_text(g, 1.0), 2048, 1024)
        out = np.zeros((H, 2048, 3), np.float32)

        for s, art in enumerate((front, back)):
            tx = np.clip(((np.arange(W) + 0.5) / W * 1024 - 0.5), 0, 1023)
            i0 = np.floor(tx).astype(int)
            f = (tx - i0)[None, :, None]
            sheet = both[:, s * 1024:(s + 1) * 1024]
            txt = sheet[:, i0] * (1 - f) + sheet[:, np.minimum(i0 + 1, 1023)] * f
            art = art * (1 - txt[..., 3:]) + txt[..., :3] * txt[..., 3:]
            w, _, broken, fibre = wear[s]
            art = art * (1.0 + 0.012 * fibre + 0.018 * broken)[..., None]                         #인쇄 농도의 고르지 않음
            art = art * (1 - w[..., None]) + np.array((0.86, 0.82, 0.75)) * w[..., None]
            out[:, s * 1024:s * 1024 + W] = art
            strip = np.array(g["spine"], np.float32) * (1.0 + 0.04 * noise((H, STRIP), 5, 90 + s))[..., None]
            rub = np.clip(smooth(0.03, 0.0, np.minimum(Y[:, :1], 1 - Y[:, :1])) * 0.5 + 0.10 * (noise((H, 1), 4, 95) > 1.2), 0, 1)[..., None]
            out[:, s * 1024 + W:(s + 1) * 1024] = strip * (1 - rub) + np.array((0.86, 0.82, 0.75)) * rub

        save(f"{EXPORT}/RecordJacket/T_RecordJacket_{key}_BC.png", out)

    if not shared:
        return

    n, orm = np.full((H, 2048, 3), (0.5, 0.5, 1.0), np.float32), np.ones((H, 2048, 3), np.float32)
    orm[..., 1], orm[..., 2] = 0.62, 0.0

    for s, (w, height, broken, fibre) in enumerate(wear):
        n[:, s * 1024:s * 1024 + W] = normal_dx(height, 0.55)
        orm[:, s * 1024:s * 1024 + W, 1] = np.clip(0.46 + 0.05 * broken + 0.02 * fibre + 0.30 * w, 0, 1)   #얇게 코팅한 인쇄지

    save(f"{EXPORT}/RecordJacket/T_RecordJacket_N.png", n)
    save(f"{EXPORT}/RecordJacket/T_RecordJacket_ORM.png", orm)


def contact_sheet():
    """재킷 다섯 장을 한 장에 모은 확인용 그림 (위 앞면, 아래 뒷면)"""
    sheets = []

    for key in GENRES:
        im = bpy.data.images.load(f"{EXPORT}/RecordJacket/T_RecordJacket_{key}_BC.png")
        a = np.empty(2048 * H * 4, np.float32)
        im.pixels.foreach_get(a)
        sheets.append(a.reshape(H, 2048, 4)[..., :3])

    save(f"{SHOTS}/jackets.png", np.concatenate([np.concatenate([a[::2, s * 1024:s * 1024 + W:2] for a in sheets], 1) for s in (1, 0)], 0))


# ------------------------------------------------------------------ 라벨
def label_side(g, side, X, Y, r, grain):
    """한 면의 라벨 (N×N). B면은 두 색의 위아래를 바꿔 글자를 읽지 않아도 앞뒤가 구별됨"""
    N = len(X)
    px = 1.0 / N
    a, b = g["label"][::-1] if side else g["label"]
    img = np.broadcast_to(np.array(a, np.float32), (N, N, 3)).copy()
    over(img, fill(Y - 0.40, px), b)                      #아래쪽을 다른 색으로 나눠 도는 것이 보이게 함
    lum = lambda c: 0.3 * c[0] + 0.6 * c[1] + 0.1 * c[2]
    ink_a = (0.12, 0.12, 0.13) if lum(a) > 0.45 else (0.95, 0.90, 0.78)
    ink_b = (0.12, 0.12, 0.13) if lum(b) > 0.45 else (0.95, 0.90, 0.78)
    ring = fill(np.abs(r - 0.93) - 0.006, px * 2)
    over(img, ring * (Y >= 0.40), ink_a)
    over(img, ring * (Y < 0.40), ink_b)
    lantern(X, Y, 0.5, 0.765, 0.062, img, ink_a)
    small, name = SMALL, "AB"[side]
    txt = letters([(BRAND, small, 0.052, 0.5, 0.665, "CENTER", ink_a), ("SIDE", small, 0.030, 0.185, 0.565, "CENTER", ink_a), (name, small, 0.110, 0.185, 0.500, "CENTER", ink_a),
                   ("33 RPM", small, 0.034, 0.815, 0.535, "CENTER", ink_a), (f"{g['no']}-{name}", small, 0.028, 0.815, 0.485, "CENTER", ink_a), ("STEREO", small, 0.028, 0.815, 0.440, "CENTER", ink_a),
                   (g["title"], g["font"], min(0.080, 1.05 / len(g["title"])), 0.5, 0.315, "CENTER", ink_b), (g["genre"], small, 0.032, 0.5, 0.235, "CENTER", ink_b)], N, N)
    img = img * (1 - txt[..., 3:]) + txt[..., :3] * txt[..., 3:]
    img *= (1.0 + 0.018 * grain)[..., None]
    img *= (1.0 - 0.75 * fill(r - 0.078, px * 2) - 0.18 * np.exp(-((r - 0.085) / 0.03) ** 2))[..., None]        #축 구멍과 그 둘레의 닳음
    return img


def make_labels():
    """라벨 한 장은 왼쪽 칸이 A면, 오른쪽 칸이 B면 (record_props.make_disc의 UV와 짝)"""
    N = 512
    X, Y = grid(N, N)
    r = np.hypot(X - 0.5, Y - 0.5) * 2.0
    grain = [noise((N, N), 1.0, seed) for seed in (5, 6)]
    sheets = []

    for key, g in GENRES.items():
        img = np.concatenate([label_side(g, i, X, Y, r, grain[i]) for i in (0, 1)], 1)
        save(f"{EXPORT}/RecordDisc/T_RecordLabel_{key}_BC.png", img)
        sheets.append(img)

    press = 3.0 * np.exp(-((r[::2, ::2] - 0.62) / 0.012) ** 2)                                      #압착 때 생기는 얕은 고리
    save(f"{EXPORT}/RecordDisc/T_RecordLabel_N.png", np.concatenate([normal_dx(0.25 * n[::2, ::2] + press, 0.10) for n in grain], 1))
    orm = np.ones((N // 2, N, 3), np.float32)
    orm[..., 1], orm[..., 2] = 0.60 + 0.03 * np.concatenate([n[::2, ::2] for n in grain], 1), 0.0
    save(f"{EXPORT}/RecordDisc/T_RecordLabel_ORM.png", orm)
    save(f"{SHOTS}/labels.png", np.concatenate(sheets, 0))


# ------------------------------------------------------------------ 비닐
def make_vinyl():
    """소릿골은 텍셀(0.3 mm)보다 가늘어, 여러 굵기의 동심원 기울기로 대신함. 이 기울기가 하이라이트를 반지름 방향으로 늘여
    실물 판의 부채꼴 반사가 된다. 가는 것만 넣으면 멀리서 밉에 묻혀 사라지므로 굵은 성분도 섞는다"""
    N, half = 1024, 0.152
    X, Y = grid(N, N)
    dx, dy = (X - 0.5) * 2 * half, (Y - 0.5) * 2 * half
    r = np.hypot(dx, dy)
    th = np.arctan2(dy, dx)
    rng = np.random.default_rng(4)
    line = np.zeros(4096)
    axis = np.linspace(0.0, half * 1.5, 4096)

    for wave, amp in ((0.0007, 0.075), (0.0016, 0.060), (0.0042, 0.050), (0.011, 0.035)):
        k = rng.standard_normal(4096)
        s = wave / (axis[1] - axis[0]) / 2.5
        f = np.fft.rfft(k) * np.exp(-((np.fft.rfftfreq(4096) * s * 2.0) ** 2) * 4)
        k = np.fft.irfft(f, 4096)
        line += k / k.std() * amp

    ends = (0.1455, 0.1265, 0.1090, 0.0915, 0.0765, 0.0610)                                     #곡 사이의 빈 골
    groove = smooth(0.0600, 0.0608, r) * smooth(0.1460, 0.1452, r)
    gap = np.zeros_like(r)

    for e in ends[1:-1]:
        gap = np.maximum(gap, np.exp(-((r - e) / 0.00055) ** 2))

    spiral = np.exp(-((((r - 0.0535) / 0.0024 - th / math.tau) % 1.0 - 0.5) / 0.09) ** 2) * smooth(0.0535, 0.0545, r) * smooth(0.0602, 0.0592, r)
    cut = groove * (1 - gap)
    slope = np.interp(r, axis, line) * cut + spiral * 0.12
    loud = np.interp(r, axis, np.interp(axis, np.linspace(0, half * 1.5, 160), rng.random(160)))    #소리 크기에 따른 골의 밝기
    wob = noise((N, N), 26, 9)
    n = normal_dx(None, 1.0, -slope * dx / np.maximum(r, 1e-6), -slope * dy / np.maximum(r, 1e-6))
    specks = (noise((N, N), 0.7, 31) > 4.1).astype(np.float32)
    base = 0.105 + 0.020 * cut * loud - 0.012 * gap
    bc = np.stack([base * 0.98, base * 0.98, base * 1.03], -1) + specks[..., None] * 0.22
    orm = np.ones((N, N, 3), np.float32)
    orm[..., 1] = np.clip(0.17 + cut * (0.10 + 0.05 * loud) + 0.012 * wob + specks * 0.4, 0.05, 1.0)
    orm[..., 2] = 0.0
    save(f"{EXPORT}/RecordDisc/T_RecordVinyl_BC.png", bc)
    save(f"{EXPORT}/RecordDisc/T_RecordVinyl_N.png", n)
    save(f"{EXPORT}/RecordDisc/T_RecordVinyl_ORM.png", orm)


if __name__ == "__main__":
    want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    want = want or [*GENRES, "shared", "label", "vinyl", "sheet"]
    bpy.ops.wm.read_factory_settings(use_empty=True)
    keys = [k for k in GENRES if k in want]

    if keys or "shared" in want:
        make_jackets(keys, "shared" in want)

    for name, fn in (("label", make_labels), ("vinyl", make_vinyl), ("sheet", contact_sheet)):
        if name in want:
            fn()

    print("DONE", *want)
