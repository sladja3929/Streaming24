"""레코드판 채널 소품 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/record_props.py -- [대상...] [--nobake]

대상 (생략하면 전부):
- turntable: 1단계 턴테이블. SM_RecordTurntable_Body / _Platter / _Arm, 텍스처 한 벌(T_RecordTurntable)
- disc:      SM_RecordDisc (칸 0 비닐, 칸 1 라벨. 라벨 텍스처의 왼쪽 절반이 앞면 A, 오른쪽 절반이 뒷면 B)
- jacket:    SM_RecordJacket (텍스처는 record_art.py)
- rack:      SM_RecordShelfRack(서재 책장 빈자리에 넣는 장르 칸막이) + SM_RecordStand(재생 중인 재킷 받침), 텍스처 한 벌(T_RecordRack)
- stand3:    SM_RecordStand3 (3단계용 재킷 3장 받침. 자리는 record_kit.json의 stand3_slots, 뽑는 방향은 stand3_pull)
- brush:     SM_RecordBrush (판 닦는 솔. 피벗은 밑면 가운데, +Z가 판에서 멀어지는 쪽)

정면은 -Y. 톤암은 받침축이 원점이고 각도 0이 거치대 위치(바늘이 -Y 쪽).
자리와 각도는 ArtSource/Export/RecordTurntable/record_kit.json에 UE 값(cm)으로 적고 C++·BP 기본값에 넣는다.
비닐·라벨·재킷 텍스처는 record_art.py가 계산한다.
"""
import json, math, os, sys

import bmesh, bpy
from bpy_extras.mesh_utils import mesh_linked_uv_islands
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_living as fl
import furniture_mats as fm
import prop_common as pc
from furniture_living import k, T, box, cyl, tube, new_obj

ROOT = "D:/unreal/Streaming24"
SHOTS = f"{ROOT}/WorkData/Record/shots"
KIT = f"{ROOT}/ArtSource/Export/RecordTurntable/record_kit.json"
GAP = 1.0                                                #한 텍스처를 나눠 쓰는 조각 사이 거리 (AO가 묻지 않게)

# ------------------------------------------------------------------ 치수 (m)
W, D = 0.44, 0.36                                        #본체
FOOT, TOP = 0.014, 0.066                                 #받침 발 높이, 본체 윗면
SPIN = Vector((-0.045, 0.0))                             #판 중심
PIVOT_D, ARM_L, OFFSET = 0.2115, 0.229, 22.0             #중심–받침축 거리, 유효 길이, 헤드셸 각도 (9인치 톤암 규격)
PLATTER_Z, PLATTER_H, MAT_H = TOP + 0.004, 0.020, 0.003
DISC_R, LABEL_R, DISC_H = 0.151, 0.050, 0.0022
DISC_Z = PLATTER_Z + PLATTER_H + MAT_H                   #판 밑면
PIVOT_H = 0.014                                          #판 윗면에서 톤암 축까지
PIVOT = Vector((SPIN.x + 0.19, SPIN.y + math.sqrt(PIVOT_D ** 2 - 0.19 ** 2), DISC_Z + DISC_H + PIVOT_H))
JACKET, JACKET_T = 0.314, 0.0036


def RX(deg):
    return Matrix.Rotation(math.radians(deg), 4, "X")


def RZ(deg):
    return Matrix.Rotation(math.radians(deg), 4, "Z")


def place(o, M):
    for m in list(o.modifiers):
        k._activate(o)
        bpy.ops.object.modifier_apply(modifier=m.name)

    o.data.transform(M)
    return o


def save_kit(**kw):
    data = json.load(open(KIT, encoding="utf-8")) if os.path.exists(KIT) else {}
    data.update(kw)
    os.makedirs(os.path.dirname(KIT), exist_ok=True)
    json.dump(data, open(KIT, "w", encoding="utf-8"), indent=1, ensure_ascii=False)


def slab(name, w, d, z0, z1, r, mat, bev=0.003, seg=3, corner=8):
    """모서리가 둥근 판"""
    bm = bmesh.new()
    pts = []

    for i, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        for j in range(corner + 1):
            a = math.radians(90.0 * i + 90.0 * j / corner)
            pts.append((sx * (w / 2 - r) + r * math.cos(a), sy * (d / 2 - r) + r * math.sin(a)))

    lo, hi = [bm.verts.new((x, y, z0)) for x, y in pts], [bm.verts.new((x, y, z1)) for x, y in pts]
    bm.faces.new(hi)
    bm.faces.new(lo[::-1])

    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))

    o = new_obj(name, bm)
    k.assign(o, mat)
    k.bevel(o, bev, seg)
    return o


# ------------------------------------------------------------------ 재질
def oak(name, axis="X"):
    return fm.pbr(name, "wood", (0.46, 0.265, 0.125), color2=(0.36, 0.20, 0.09), rough=0.42, wear=0.12, grime=0.3, edge=0.0015, axis=axis)


def mats():
    return dict(
        wood=oak("P_TT_Wood"),
        alu=fm.pbr("P_TT_Alu", "metal", (0.66, 0.66, 0.67), rough=0.27, wear=0.1, grime=0.3, edge=0.0008),
        satin=fm.pbr("P_TT_Satin", "metal", (0.50, 0.50, 0.515), rough=0.34, wear=0.1, grime=0.35, edge=0.0006),
        black=fm.pbr("P_TT_Black", "plastic", (0.018, 0.018, 0.02), rough=0.42, wear=0.25, grime=0.3, edge=0.0008),
        rubber=fm.pbr("P_TT_Rubber", "rubber", (0.022, 0.022, 0.023), rough=0.78, wear=0.0, grime=0.3, edge=0.0008),
        mark=fm.pbr("P_TT_Mark", "painted", (0.75, 0.73, 0.68), rough=0.5, wear=0.0, grime=0.1, edge=0.0004))


# ------------------------------------------------------------------ 1단계 턴테이블
def build_body(M):
    P = [slab("plinth", W, D, FOOT + 0.005, TOP, 0.016, M["wood"], 0.0035, 4),
         slab("base", W - 0.012, D - 0.012, FOOT - 0.001, FOOT + 0.006, 0.012, M["black"], 0.001, 1)]

    for i, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        c = k.lathe(f"foot{i}", [(0, 0), (0.019, 0), (0.0205, 0.0015), (0.0205, 0.004), (0.018, 0.005), (0.018, FOOT), (0, FOOT)], M["rubber"], 32)
        P.append(place(c, T((sx * (W / 2 - 0.038), sy * (D / 2 - 0.038), 0))))

    #회전축 받침: 플래터 밑 틈으로 보이는 어두운 원판
    P.append(place(k.lathe("bearing", [(0, TOP - 0.001), (0.072, TOP - 0.001), (0.072, TOP + 0.003), (0, TOP + 0.003)], M["black"], 48), T((*SPIN, 0))))

    #톤암 받침대
    x, y, z = PIVOT
    top = z - 0.0165
    P.append(place(k.lathe("armbase", [(0, TOP - 0.001), (0.0310, TOP - 0.001), (0.0310, TOP + 0.0035), (0.0300, TOP + 0.0045), (0.0215, TOP + 0.0045),
                                       (0.0205, TOP + 0.0055), (0.0205, top - 0.001), (0.0195, top), (0, top)], M["satin"], 48), T((x, y, 0))))
    P.append(place(k.lathe("collar", [(0.0200, TOP + 0.012), (0.0222, TOP + 0.0125), (0.0222, TOP + 0.0175), (0.0200, TOP + 0.018)], M["black"], 48), T((x, y, 0))))
    #안티스케이팅 손잡이와 눈금 점
    P.append(cyl("skate", 0.0065, 0.0065, 0.010, (x + 0.0245, y + 0.004, TOP + 0.015), M["alu"], "X", 24, 0.0008))
    #바늘 들어 올리는 레버와 받침 막대
    P.append(cyl("cuepost", 0.0032, 0.0032, 0.030, (x + 0.006, y - 0.0275, TOP + 0.014), M["alu"], "Z", 16))
    P.append(tube("cuebar", [(x - 0.020, y - 0.0215, z - 0.0085), (x - 0.008, y - 0.0275, z - 0.0085), (x + 0.008, y - 0.0275, z - 0.0085),
                             (x + 0.019, y - 0.0215, z - 0.0085)], 0.0017, M["black"]))
    P.append(tube("lever", [(x + 0.019, y - 0.012, TOP + 0.013), (x + 0.036, y - 0.018, TOP + 0.015), (x + 0.040, y - 0.030, TOP + 0.020),
                            (x + 0.040, y - 0.056, TOP + 0.030)], 0.0016, M["alu"]))
    P.append(cyl("levertip", 0.0028, 0.0024, 0.012, (x + 0.040, y - 0.058, TOP + 0.0307), M["black"], "Y", 16, 0.0006))

    #톤암 거치대: 기둥과 U자 집게
    rx, ry = arm_line(0.105)
    rx, ry = rx + x, ry + y
    P.append(place(k.lathe("restfoot", [(0, TOP - 0.001), (0.0085, TOP - 0.001), (0.0085, TOP + 0.002), (0.0042, TOP + 0.004), (0.0042, z - 0.0085), (0, z - 0.0085)],
                           M["satin"], 24), T((rx, ry, 0))))
    clip = [(rx + 0.0072 * math.cos(math.radians(a)), ry, z + 0.0002 + 0.0072 * math.sin(math.radians(a))) for a in range(-205, 26, 23)]
    P.append(tube("restclip", clip, 0.0016, M["black"]))

    #전원·속도 손잡이
    kx, ky = -W / 2 + 0.034, -D / 2 + 0.034
    P.append(place(k.lathe("knobring", [(0.0, TOP - 0.001), (0.0165, TOP - 0.001), (0.0165, TOP + 0.0008), (0.0, TOP + 0.0008)], M["black"], 40), T((kx, ky, 0))))
    P.append(place(k.lathe("knob", [(0, TOP), (0.0132, TOP), (0.0132, TOP + 0.011), (0.0122, TOP + 0.0125), (0, TOP + 0.0125)], M["alu"], 40), T((kx, ky, 0))))
    P.append(box("knobmark", (kx - 0.0007, ky + 0.004, TOP + 0.0122), (kx + 0.0007, ky + 0.0115, TOP + 0.0128), M["black"]))

    for i, a in enumerate((-40, 0, 40)):
        s, c = math.sin(math.radians(a)), math.cos(math.radians(a))
        P.append(cyl(f"dot{i}", 0.0011, 0.0011, 0.0010, (kx + 0.0205 * s, ky + 0.0205 * c, TOP + 0.0001), M["mark"], "Z", 12))

    return P


def build_platter(M):
    """원점은 회전축의 플래터 밑면"""
    H = PLATTER_H
    rim = [(0, 0), (0.1440, 0), (0.1490, 0.0030), (0.1500, 0.0045), (0.1500, 0.0085), (0.1490, 0.0090), (0.1490, 0.0102), (0.1500, 0.0107),
           (0.1500, H - 0.0015), (0.1488, H), (0.1470, H), (0.1466, H - 0.0006), (0, H - 0.0006)]
    m0, m1 = H - 0.0006, H + MAT_H
    mat = [(0, m0), (0.1460, m0), (0.1460, m1 - 0.0008), (0.1452, m1)]

    for r in (0.128, 0.110, 0.092, 0.074):                #고무 매트의 동심원 홈
        mat += [(r + 0.0022, m1), (r + 0.0014, m1 - 0.0010), (r - 0.0014, m1 - 0.0010), (r - 0.0022, m1)]

    mat += [(0.0540, m1), (0.0530, m1 - 0.0010), (0, m1 - 0.0010)]
    pin = [(0, m0), (0.0036, m0), (0.0036, m1 + 0.0100), (0.0026, m1 + 0.0125), (0, m1 + 0.0135)]
    return [k.lathe("platter", rim, M["alu"], 96), k.lathe("mat", mat, M["rubber"], 72), k.lathe("pin", pin, M["alu"], 24)]


TIP = Vector((-math.sin(math.radians(OFFSET)), -math.cos(math.radians(OFFSET)), 0.0))
STYLUS = Vector((0.0, -ARM_L, 0.0))
NECK = STYLUS - TIP * 0.036                              #관이 헤드셸과 만나는 곳


def arm_line(dist):
    """받침축에서 관을 따라 dist만큼 간 자리 (음수면 뒤쪽)"""
    d = NECK.normalized() * dist
    return d.x, d.y


def build_arm(M):
    """원점은 받침축과 관이 만나는 곳. 바늘 끝은 (0, -ARM_L, -PIVOT_H)"""
    A = RZ(math.degrees(math.atan2(NECK.x, -NECK.y)))      #-Y를 관 방향으로
    L = NECK.length
    P = []

    def along(name, r0, r1, y0, y1, mat, segs=24, bev=0.0):
        """관 방향 원기둥. y0 앞쪽 끝(음수), y1 뒤쪽 끝"""
        P.append(place(cyl(name, r0, r1, y1 - y0, (0, (y0 + y1) / 2, 0), mat, "Y", segs, bev), A))

    along("wand", 0.0037, 0.0047, -L - 0.002, -0.016, M["alu"], 24)
    along("sleeve", 0.0074, 0.0074, -0.022, 0.020, M["satin"], 32, 0.001)
    along("stub", 0.0042, 0.0042, 0.018, 0.074, M["satin"], 20)
    along("dial", 0.0150, 0.0150, 0.0310, 0.0365, M["black"], 40, 0.0006)
    along("weight", 0.0170, 0.0170, 0.0370, 0.0660, M["satin"], 48, 0.0014)
    along("ferrule", 0.0052, 0.0052, -L - 0.004, -L + 0.009, M["black"], 24, 0.0005)

    #좌우로 도는 받침과 위아래 축
    P.append(k.lathe("yaw", [(0, -0.0160), (0.0180, -0.0160), (0.0185, -0.0150), (0.0185, -0.0110), (0.0178, -0.0100), (0, -0.0100)], M["satin"], 48))

    for s in (-1, 1):
        P.append(place(box(f"yoke{s}", (s * 0.0135 - 0.0027, -0.0075, -0.0105), (s * 0.0135 + 0.0027, 0.0075, 0.0085), M["satin"], 0.0012, 2), A))
        P.append(place(cyl(f"screw{s}", 0.0034, 0.0034, 0.0030, (s * 0.0168, 0, 0), M["black"], "X", 20, 0.0004), A))

    P.append(place(cyl("axle", 0.0026, 0.0026, 0.024, (0, 0, 0), M["alu"], "X", 16), A))

    #헤드셸: 바늘 자리 기준 좌표를 OFFSET만큼 돌려 놓음 (앞쪽이 -Y)
    H = T(STYLUS) @ RZ(-OFFSET)
    bm = bmesh.new()
    outline = [(-0.0042, 0.036), (-0.0085, 0.022), (-0.0085, -0.007), (-0.0060, -0.0115), (0.0060, -0.0115), (0.0085, -0.007), (0.0085, 0.022), (0.0042, 0.036)]
    lo, hi = [bm.verts.new((x, y, -0.0012)) for x, y in outline], [bm.verts.new((x, y, 0.0012)) for x, y in outline]
    bm.faces.new(hi)
    bm.faces.new(lo[::-1])

    for i in range(len(outline)):
        j = (i + 1) % len(outline)
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    shell = new_obj("shell", bm)
    k.assign(shell, M["black"])
    k.bevel(shell, 0.0006, 2)
    P.append(place(shell, H))

    for i, sx in enumerate((-1, 1)):
        P.append(place(cyl(f"bolt{i}", 0.0014, 0.0014, 0.0014, (sx * 0.0048, 0.004, 0.0017), M["alu"], "Z", 12), H))

    P.append(place(tube("finger", [(0.0075, 0.000, 0.0004), (0.0125, -0.001, 0.0010), (0.0165, -0.004, 0.0035), (0.0185, -0.009, 0.0070)], 0.0010, M["alu"]), H))
    P.append(place(box("cart", (-0.0078, -0.0060, -0.0095), (0.0078, 0.0150, -0.0010), M["black"], 0.0010, 2), H))
    P.append(place(box("stylusbody", (-0.0052, -0.0085, -0.0112), (0.0052, 0.0060, -0.0050), M["mark"], 0.0008, 2), H))
    P.append(place(tube("cantilever", [(0, 0.0055, -0.0100), (0, 0.0002, -PIVOT_H + 0.0006)], 0.0004, M["alu"], 1), H))
    P.append(place(cyl("needle", 0.00015, 0.0005, 0.0014, (0, 0, -PIVOT_H + 0.0007), M["alu"], "Z", 8), H))
    return P


def arm_yaw(r):
    """바늘이 판 중심에서 r만큼 떨어진 자리에 놓이는 톤암 각도. 거치대가 0, 판 쪽으로 돌릴 때 Blender에서 시계 방향(음수)"""
    to = Vector((SPIN.x - PIVOT.x, SPIN.y - PIVOT.y))
    base = math.atan2(to.x, -to.y)                       #-Y에서 중심 방향까지 (판이 왼쪽이라 음수)
    gap = math.acos((PIVOT_D ** 2 + ARM_L ** 2 - r * r) / (2 * PIVOT_D * ARM_L))
    return math.degrees(base + gap)


# ------------------------------------------------------------------ UV와 굽기
def cut_frames(me, sectors=8):
    """가운데가 빈 고리·테두리 UV 조각을 부채꼴로 나눔. 통째로 두면 안쪽 빈 자리가 텍스처를 차지함"""
    uv = me.uv_layers["UVMap"].data

    for isle in mesh_linked_uv_islands(me):
        faces = [me.polygons[i] for i in isle]
        pts = [uv[li].uv for f in faces for li in f.loop_indices]
        lo, hi = Vector(map(min, zip(*pts))), Vector(map(max, zip(*pts)))
        mid = (lo + hi) / 2
        hole = min(min((uv[li].uv - mid).length for li in f.loop_indices) for f in faces)

        if len(faces) < 16 or hole < 0.3 * min(hi - lo):
            continue

        for f in faces:
            c = sum((uv[li].uv for li in f.loop_indices), Vector((0, 0))) / f.loop_total - mid
            n = round(math.atan2(c.y, c.x) / math.tau * sectors) % sectors

            for li in f.loop_indices:
                uv[li].uv = uv[li].uv + Vector((10.0 * (n + 1), 0.0))


def strip_uv(o, prof, r_min=0.0, sectors=8):
    """회전체의 옆면을 둘레 방향으로 곧게 편 UV를 strip 층에 넣음. 얇은 모서리가 휜 조각으로 잘리면 텍셀 계단이 톱니처럼 보임.
    prof: k.lathe에 준 단면. 반지름 r_min 안쪽 면은 빼고 fine_unwrap이 펼치게 둠"""
    me = o.data
    uv = me.uv_layers.new(name="strip").data
    run = [0.0]

    for a, b in zip(prof, prof[1:]):
        run.append(run[-1] + math.dist(a, b))

    big = max(p[0] for p in prof)

    for f in me.polygons:
        co = [me.vertices[me.loops[li].vertex_index].co for li in f.loop_indices]
        rz = [(math.hypot(c.x, c.y), c.z) for c in co]

        if min(q[0] for q in rz) < r_min:
            continue

        seg = min(range(len(prof) - 1), key=lambda i: sum(min(math.dist(q, prof[i]), math.dist(q, prof[i + 1])) for q in rz))
        mid = math.atan2(f.center.y, f.center.x)
        n = round(mid / math.tau * sectors)
        base = n * math.tau / sectors

        for li, c, q in zip(f.loop_indices, co, rz):
            a = (math.atan2(c.y, c.x) - base + math.pi) % math.tau - math.pi
            e = seg if math.dist(q, prof[seg]) < math.dist(q, prof[seg + 1]) else seg + 1
            uv[li].uv = (100.0 + 10.0 * (n % sectors) + a * big, run[e])

    return o


def apply_strips(me):
    uv, src = me.uv_layers["UVMap"].data, me.uv_layers["strip"].data
    marked = [src[f.loop_start].uv.x > 50.0 for f in me.polygons]
    a2 = a3 = 0.0

    for f, m in zip(me.polygons, marked):
        if not m:
            p = [uv[i].uv for i in f.loop_indices]
            a2 += abs(sum(p[i].x * p[(i + 1) % len(p)].y - p[(i + 1) % len(p)].x * p[i].y for i in range(len(p)))) / 2
            a3 += f.area

    scale = math.sqrt(a2 / a3)

    for f, m in zip(me.polygons, marked):
        if m:
            #물건마다 단면 길이가 겹쳐도 이어 붙지 않게 조각 자리로 띄움
            far = 5.0 * round(f.center.y / GAP)

            for li in f.loop_indices:
                uv[li].uv = (src[li].uv + Vector((0.0, far))) * scale


def fine_unwrap(obj, weights=None, cut=False):
    """조각 간격을 장 크기의 0.4%(2K에서 8 px)로 맞춘 UV. weights: 재질 이름 끝 → 텍스처 자리 배율. cut: 고리 모양 조각을 잘라 배치"""
    me = obj.data

    if not me.uv_layers.get("UVMap"):
        me.uv_layers.new(name="UVMap")

    me.uv_layers.active = me.uv_layers["UVMap"]
    me.uv_layers["UVMap"].active_render = True
    k._activate(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.0, scale_to_bounds=False)
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.average_islands_scale()
    bpy.ops.object.mode_set(mode="OBJECT")

    if cut:
        cut_frames(me)

    if me.uv_layers.get("strip"):
        apply_strips(me)

    if weights:
        uv = me.uv_layers["UVMap"].data

        for f in me.polygons:
            w = weights.get(me.materials[f.material_index].name.rsplit("_", 1)[-1], 1.0)

            for li in f.loop_indices:
                uv[li].uv = uv[li].uv * w

    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method="FRACTION", margin=0.004, shape_method="CONCAVE")
    bpy.ops.object.mode_set(mode="OBJECT")
    uv = me.uv_layers["UVMap"].data
    a3 = sum(f.area for f in me.polygons)
    a2 = 0.0

    for f in me.polygons:
        p = [uv[i].uv for i in f.loop_indices]
        a2 += abs(sum(p[i].x * p[(i + 1) % len(p)].y - p[(i + 1) % len(p)].x * p[i].y for i in range(len(p)))) / 2

    print(f"UV {obj.name}: 채움 {a2:.2f}, 1K당 {1024 * math.sqrt(a2 / a3):.0f} px/m")


def wrap_veneer(obj, mat, w=W, d=D):
    """본체 옆면의 결을 앞면에서 옆면으로 이어지게 감음. scan_layers는 짧은 옆면에 나이테 단면을 넣는데, 실물은 무늬목이 둘레를 감는다"""
    me = obj.data
    uv, part = me.uv_layers["scan"].data, me.color_attributes["part"].data

    for f in me.polygons:
        n = f.normal

        if me.materials[f.material_index].name != mat or abs(n.z) > 0.7:
            continue

        sx = -1.0 if f.center.x < -1e-4 else 1.0

        for li in f.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            side = co.y + d / 2
            u = sx * (w / 2 + side) + w / 2 * sx - co.x if n.y > 0.01 else co.x + sx * side
            uv[li].uv = (u + 0.31, co.z + 0.17)
            c = part[li].color
            part[li].color = (c[0], 0.0, c[2], c[3])


def split(obj, name, y_mid, collection, baked=False):
    """키트에서 한 조각만 남긴 사본을 원점으로 옮김"""
    o = k.dup(obj, "SM_" + name, collection)

    if baked:
        #기본 도형이 남긴 UV 층이 앞에 있으면 UE가 그것을 0번으로 읽어 텍스처가 어긋남
        for extra in [u.name for u in o.data.uv_layers if u.name != "UVMap"]:
            o.data.uv_layers.remove(o.data.uv_layers[extra])

    bm = bmesh.new()
    bm.from_mesh(o.data)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if abs(f.calc_center_median().y - y_mid) > GAP / 2], context="FACES")
    bmesh.ops.translate(bm, verts=bm.verts, vec=Vector((0.0, -y_mid, 0.0)))
    bm.to_mesh(o.data)
    bm.free()
    return o


def make_kit(name, builders, budget, size, do_bake, weights=None, wrap=None, glow=None, cut=False):
    """여러 조각을 한 텍스처로 굽고 SM_<조각>으로 나눠 내보냄. builders: [(조각 이름, 부품 목록)]
    wrap: 결을 둘레로 감을 본체의 (재질 이름, 폭, 깊이), 또는 scan 층을 고치는 함수(obj). glow: 발광 마스크 값(prop_common.glow_layer). cut: fine_unwrap 참고"""
    parts = []

    for i, (_, P) in enumerate(builders):
        parts += [place(o, T((0, i * GAP, 0))) for o in P]

    obj = k.join(parts, name)
    k.link(obj, name)
    k.finalize(obj, origin="keep")
    k.cull(obj, ground=False)

    if do_bake:
        if glow:
            pc.glow_layer(obj, glow)

        fm.scan_layers(obj)

        if wrap:
            wrap(obj) if callable(wrap) else wrap_veneer(obj, *wrap)

        fine_unwrap(obj, weights, cut)
        k.bake(obj, size=size, samples=32, keep_uv=True)
        fm.drop_layers(obj)

        if glow:
            pc.bake_glow(obj, name, size)

    out = []

    for i, (piece, _) in enumerate(builders):
        o = split(obj, piece, i * GAP, "Pieces", do_bake)
        out.append(o)

        if do_bake:
            k.export_objs([o], f"{k.EXPORT_DIR}/{name}/SM_{piece}.fbx")

    k.stats([o.name for o in out], budget=budget)
    obj.hide_render = True
    obj.hide_set(True)
    bpy.ops.wm.save_as_mainfile(filepath=f"{k.BLEND_DIR}/{name}.blend")
    return out


def make_turntable(do_bake):
    M = mats()
    body, platter, arm = make_kit("RecordTurntable", [("RecordTurntable_Body", build_body(M)), ("RecordTurntable_Platter", build_platter(M)),
                                                      ("RecordTurntable_Arm", build_arm(M))], "hero", 2048, do_bake, wrap=("P_TT_Wood", W, D))
    save_kit(platter=k.ue_transform(T((*SPIN, PLATTER_Z)))["loc"], disc=k.ue_transform(T((*SPIN, DISC_Z)))["loc"],
             arm=k.ue_transform(T(PIVOT))["loc"], arm_yaw_lead_in=round(-arm_yaw(0.1455), 2), arm_yaw_lead_out=round(-arm_yaw(0.0600), 2),
             note="톤암 각도는 UE Yaw(도), 거치대 0")
    platter.location = (*SPIN, PLATTER_Z)
    arm.location = PIVOT
    arm.rotation_euler = (0, 0, math.radians(arm_yaw(0.115)))
    objs = [body, platter, arm]
    k.shot(objs, f"{SHOTS}/turntable_game.png", direction=(-0.25, -1.0, 0.62), pad=1.25)
    k.shot(objs, f"{SHOTS}/turntable_arm.png", direction=(0.9, -0.55, 0.5), pad=1.15)
    k.shot([arm], f"{SHOTS}/turntable_armclose.png", direction=(-0.6, -0.8, 0.5), pad=1.1)


# ------------------------------------------------------------------ 판
def make_disc(do_bake):
    """피벗은 판 밑면 중심. UV는 위에서 본 평면이고 밑면은 좌우를 뒤집어 글자가 바로 읽힘.
    라벨은 텍스처의 왼쪽 칸이 앞면(A), 오른쪽 칸이 뒷면(B). 비닐은 두 면이 같은 자리를 씀(먼지는 UV가 아닌 메시 좌표로 그림)"""
    vinyl, label = k.flat("M_RecordVinyl", (0.012, 0.012, 0.013), 0.25), k.flat("M_RecordLabel", (0.7, 0.45, 0.2), 0.7)
    h, g = DISC_H, 0.0003
    prof = [(0.0037, g), (LABEL_R, g), (LABEL_R + 0.0012, 0.0005), (0.1455, 0.0005), (0.1480, g), (0.1500, g), (DISC_R, 0.0007), (DISC_R, h - 0.0007),
            (0.1500, h - g), (0.1480, h - g), (0.1455, h - 0.0005), (LABEL_R + 0.0012, h - 0.0005), (LABEL_R, h - g), (0.0037, h - g)]
    o = k.lathe("SM_RecordDisc", prof, vinyl, 96)
    o.data.materials.append(label)
    me = o.data
    uv = me.uv_layers.new(name="UVMap").data

    for f in me.polygons:
        r = max(math.hypot(*me.vertices[v].co.xy) for v in f.vertices)
        is_label = r < LABEL_R + 0.0002
        f.material_index = 1 if is_label else 0
        half = LABEL_R + 0.0005 if is_label else DISC_R + 0.001
        flip = -1.0 if f.center.z < h / 2 else 1.0

        for li in f.loop_indices:
            c = me.vertices[me.loops[li].vertex_index].co
            u = 0.5 + flip * c.x / half / 2

            if is_label:
                u = u / 2 + (0.5 if flip < 0 else 0.0)

            uv[li].uv = (u, 0.5 + c.y / half / 2)

    k.link(o, "RecordDisc")
    k.stats([o.name], budget="interact")
    k.export_objs([o], f"{k.EXPORT_DIR}/RecordDisc/SM_RecordDisc.fbx")
    bpy.ops.wm.save_as_mainfile(filepath=f"{k.BLEND_DIR}/RecordDisc.blend")


# ------------------------------------------------------------------ 재킷
def make_jacket(do_bake):
    """세워 놓은 재킷. 피벗은 밑변 중앙, 앞면 -Y. UV는 가로 두 칸: 왼쪽 앞면, 오른쪽 뒷면 (칸마다 오른쪽 끝 24 px은 옆면)"""
    n, s, t = 10, JACKET, JACKET_T
    bm = bmesh.new()
    layer = bm.loops.layers.uv.new("UVMap")
    paper = (1024 - 24) / 1024

    def surf(u, v, side):
        """판이 든 가운데가 살짝 부풀고 가장자리는 얇음"""
        a, b = 2 * u - 1, 2 * v - 1
        puff = 0.0011 * max(0.0, 1.0 - (a * a + b * b)) ** 0.7
        return Vector(((u - 0.5) * s, side * (t / 2 - 0.0008 + puff), v * s))

    for side in (-1, 1):
        g = [[bm.verts.new(surf(i / n, j / n, side)) for j in range(n + 1)] for i in range(n + 1)]

        for i in range(n):
            for j in range(n):
                q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
                f = bm.faces.new([g[a][b] for a, b in (q if side < 0 else q[::-1])])

                for lp in f.loops:
                    a, b = next((a, b) for a, b in q if g[a][b] is lp.vert)
                    u = a / n if side < 0 else 1.0 - a / n
                    lp[layer].uv = ((u * paper * 0.5) + (0.0 if side < 0 else 0.5), b / n)

        if side < 0:
            front = g
        else:
            back = g

    ring = [(i, 0) for i in range(n)] + [(n, j) for j in range(n)] + [(i, n) for i in range(n, 0, -1)] + [(0, j) for j in range(n, 0, -1)]

    for e, (a, b) in enumerate(ring):
        c, d = ring[(e + 1) % len(ring)]
        f = bm.faces.new((front[a][b], back[a][b], back[c][d], front[c][d]))
        t0, t1 = (e % n) / n, (e % n + 1) / n

        for lp, uv in zip(f.loops, ((0.4925, t0), (0.4975, t0), (0.4975, t1), (0.4925, t1))):
            lp[layer].uv = uv

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj("SM_RecordJacket", bm)
    k.assign(o, k.flat("M_RecordJacket", (0.6, 0.55, 0.45), 0.6))
    k.shade(o, 40)
    k.link(o, "RecordJacket")
    k.stats([o.name], budget="interact")
    k.export_objs([o], f"{k.EXPORT_DIR}/RecordJacket/SM_RecordJacket.fbx")
    bpy.ops.wm.save_as_mainfile(filepath=f"{k.BLEND_DIR}/RecordJacket.blend")


# ------------------------------------------------------------------ 책장 칸막이와 받침대
#서재 책장(SM_Bookshelf)의 4번째 선반 왼쪽 칸(폭 0.630, 높이 0.335, 깊이 0.315)을 통째로 쓰는 장르 5칸
SHELF_W, SHELF_D, SHELF_H, SHELF_N = 0.620, 0.300, 0.300, 5
SHELF_AT = Vector((-0.6600, -0.0040, 1.215))             #책장 기준 자리 (밑면 중앙)
PLATE = 0.0014
SHELF_STEP = (SHELF_W - PLATE) / SHELF_N
STAND_LEAN = 16.0


def shelf_slot(i):
    """왼쪽에서 i번째 칸의 가운데. 재킷의 왼쪽 옆면(책등)이 앞을 봄"""
    return T((-SHELF_W / 2 + PLATE / 2 + SHELF_STEP * (i + 0.5), -0.0010, 0.0016)) @ RZ(90)


def stand_slot():
    return T((0.0, -0.018, 0.0160)) @ RX(-STAND_LEAN)


def build_shelf_rack(metal):
    """ㄷ자로 접은 얇은 철판. 앞쪽 위 모서리는 둥글게 낮춤"""
    P = [box("tray", (-SHELF_W / 2, -SHELF_D / 2, 0.0), (SHELF_W / 2, SHELF_D / 2, PLATE), metal, 0.0004, 1)]
    y0, y1, h, r = -SHELF_D / 2, SHELF_D / 2, SHELF_H, 0.12
    side = [(y1, PLATE), (y1, h), (y0 + r, h)]
    side += [(y0 + r - r * math.sin(math.radians(a)), h - r * 1.25 + r * 1.25 * math.cos(math.radians(a))) for a in range(10, 91, 10)] + [(y0, PLATE)]

    for i in range(SHELF_N + 1):
        x = -SHELF_W / 2 + SHELF_STEP * i
        bm = bmesh.new()
        lo, hi = [bm.verts.new((x, y, z)) for y, z in side], [bm.verts.new((x + PLATE, y, z)) for y, z in side]
        bm.faces.new(lo)
        bm.faces.new(hi[::-1])

        for j in range(len(side)):
            q = (j + 1) % len(side)
            bm.faces.new((lo[j], hi[j], hi[q], lo[q]))

        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        o = new_obj(f"plate{i}", bm)
        k.assign(o, metal)
        k.bevel(o, 0.0004, 1)
        P.append(o)

    return P


def build_stand(wx, wz):
    P = [slab("foot", 0.250, 0.105, 0.0, 0.0150, 0.008, wx, 0.002, 2, 5),
         box("lip", (-0.118, -0.0415, 0.0145), (0.118, -0.0335, 0.0290), wx, 0.0018, 2)]
    M = T((0, -0.018 + 0.0035, 0.0145)) @ RX(-STAND_LEAN)

    for s in (-1, 1):
        P.append(place(box(f"rail{s}", (s * 0.075 - 0.013, 0.0, 0.0), (s * 0.075 + 0.013, 0.011, 0.205), wz, 0.0018, 2), M))

    P.append(place(box("cross", (-0.0625, 0.0015, 0.135), (0.0625, 0.0105, 0.165), wx, 0.0018, 2), M))
    return P


TIERS, TIER_D, TIER_H = 3, 0.031, 0.045                  #재킷 3장 받침: 칸 수, 칸마다 뒤로 가는 거리와 올라가는 높이


def tier_slot(i):
    """재킷 3장 받침의 i번째 자리. 0이 맨 앞이고 한 장용 받침의 자리와 같음"""
    return T((0.0, TIER_D * i, TIER_H * i)) @ stand_slot()


def extrude_x(name, yz, x0, x1, mat, bev=0.0015):
    """(y, z) 다각형을 X 방향으로 늘린 판"""
    bm = bmesh.new()
    rows = [[bm.verts.new((x, y, z)) for y, z in yz] for x in (x0, x1)]

    for i in range(len(yz)):
        j = (i + 1) % len(yz)
        bm.faces.new((rows[0][i], rows[0][j], rows[1][j], rows[1][i]))

    bm.faces.new(rows[0])
    bm.faces.new(rows[1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj(name, bm)
    k.assign(o, mat)
    k.bevel(o, bev, 2)
    return o


def build_tiers(wx, wz):
    """재킷 3장을 계단처럼 세우는 받침. 앞 두 장은 바로 뒷칸의 턱에, 맨 뒷장은 등받이 두 개에 기댐"""
    y0, z0, base = -0.018, 0.0160, 0.0150
    lip = lambda i: y0 + TIER_D * i - 0.0120
    P = [place(slab("foot", 0.250, 0.166, 0.0, base, 0.010, wx, 0.0025, 3, 6), T((0, 0.0305, 0)))]

    for i in range(TIERS):
        z = z0 - 0.0010 + TIER_H * i                     #기운 재킷의 뒤쪽 모서리가 0.5 mm 내려가므로 바닥은 자리보다 1 mm 낮음
        P.append(box(f"lip{i}", (-0.1175, lip(i), z - 0.0120 if i else base - 0.0005), (0.1175, lip(i) + 0.0080, z + 0.0125), wx, 0.0018, 3))

        if i:
            back = lip(i + 1) if i + 1 < TIERS else y0 + TIER_D * i + 0.026
            P.append(box(f"board{i}", (-0.1165, lip(i) + 0.0060, z - 0.0115), (0.1165, back + 0.004, z), wx, 0.0012, 2))

    #계단 모양 옆판
    a, b, c = lip(1) + 0.0030, lip(2) + 0.0030, y0 + TIER_D * 2 + 0.024
    z1, z2 = z0 + TIER_H - 0.0110, z0 + TIER_H * 2 - 0.0110

    for s in (-1, 1):
        P.append(extrude_x(f"side{s}", [(a, base - 0.0005), (a, z1), (b, z1), (b, z2), (c, z2), (c + 0.018, base - 0.0005)], s * 0.092 - 0.0065, s * 0.092 + 0.0065, wz))

    M = tier_slot(TIERS - 1) @ T((0, 0.0035, -0.0020))

    for s in (-1, 1):
        P.append(place(box(f"rail{s}", (s * 0.075 - 0.013, 0.0, 0.0), (s * 0.075 + 0.013, 0.011, 0.180), wz, 0.0018, 2), M))

    P.append(place(box("cross", (-0.0625, 0.0015, 0.115), (0.0625, 0.0105, 0.145), wx, 0.0018, 2), M))
    return P


def make_tiers(do_bake):
    wx, wz = oak("P_RStand_Wood"), oak("P_RStand_WoodV", "Z")
    o, = make_kit("RecordStand3", [("RecordStand3", build_tiers(wx, wz))], "prop", 1024, do_bake)
    #재킷을 뺄 때는 기운 면을 따라 먼저 뽑아야 턱과 앞 재킷에 닿지 않음
    a = math.radians(STAND_LEAN)
    save_kit(stand3_slots=[k.ue_transform(tier_slot(i)) for i in range(TIERS)], stand3_pull=[0.0, round(-33.0 * math.sin(a), 2), round(33.0 * math.cos(a), 2)])
    k.shot([o], f"{SHOTS}/stand3.png", direction=(-0.5, -1.0, 0.5), pad=1.2)
    k.shot([o], f"{SHOTS}/stand3_side.png", direction=(-1.0, -0.05, 0.05), pad=1.2)


BRUSH_R = 0.035                                          #닦는 면 반지름. RecordItem.h의 BrushRadius와 같음


def turned_grain(obj):
    """깎아 만든 나무(회전체)의 결. 면마다 투영 방향을 고르면 굽은 면에서 결이 계단처럼 끊겨, 높이를 섞은 한 방향 투영으로 이음 없이 이음"""
    me = obj.data
    uv, part = me.uv_layers["scan"].data, me.color_attributes["part"].data

    for f in me.polygons:
        if me.materials[f.material_index].name != "P_RBrush_Wood":
            continue

        for li in f.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            uv[li].uv = (co.x + 0.35 * co.z + 0.31, co.y + 0.60 * co.z + 0.17)
            c = part[li].color
            part[li].color = (c[0], 0.0, c[2], c[3])                                               #단면 표시도 면마다 갈리므로 끔


def drop_faces(obj, test):
    bm = bmesh.new()
    bm.from_mesh(obj.data)
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if test(f)], context="FACES")
    bm.to_mesh(obj.data)
    bm.free()


def round_profile(pts, first, last):
    """회전체 단면의 first~last번 점 사이마다 곡선 위의 가운데 점을 하나씩 더해 옆선을 둥글게 함"""
    out = []

    for i, p in enumerate(pts):
        out.append(p)

        if first <= i < last:
            a, b, c = pts[i - 1], pts[i + 1], pts[i + 2]
            out.append(tuple((9 * (p[n] + b[n]) - a[n] - c[n]) / 16 for n in range(2)))

    return out


def make_brush(do_bake):
    """판 닦는 둥근 벨벳 솔. 피벗은 판에 닿는 밑면 가운데, +Z가 판에서 멀어지는 쪽"""
    wood = fm.pbr("P_RBrush_Wood", "wood", (0.150, 0.066, 0.031), color2=(0.075, 0.032, 0.016), rough=0.28, wear=0.12, grime=0.3, edge=0.0008, axis="X")
    brass = fm.pbr("P_RBrush_Brass", "metal", (0.660, 0.440, 0.170), rough=0.24, wear=0.10, grime=0.4, edge=0.0004)
    fm.CLOTH["P_RBrush_Felt"] = ("Fabric030", 0.10, 0.0, 0.0, 0.8)                             #벨벳처럼 보이게 짜임을 가늘게
    felt = fm.pbr("P_RBrush_Felt", "fabric", (0.150, 0.022, 0.028), rough=0.95, wear=0.0, grime=0.1, edge=0.0008)
    R = BRUSH_R
    pad = [(0, 0), (R - 0.0030, 0), (R - 0.0012, 0.0006), (R - 0.0002, 0.0020), (R, 0.0040), (R - 0.0006, 0.0062), (R - 0.0020, 0.0070), (0, 0.0070)]
    band = [(R - 0.0030, 0.0062), (R + 0.0004, 0.0062), (R + 0.0010, 0.0067), (R + 0.0010, 0.0083), (R + 0.0004, 0.0088), (R - 0.0030, 0.0088)]
    top = [(R - 0.0006, 0.0084), (R + 0.0002, 0.0092), (R + 0.0002, 0.0125), (R - 0.0008, 0.0146), (R - 0.0035, 0.0162), (R - 0.0100, 0.0180), (0.0180, 0.0200),
           (0.0130, 0.0228), (0.0108, 0.0262), (0.0104, 0.0295), (0.0118, 0.0328), (0.0148, 0.0358), (0.0172, 0.0392), (0.0180, 0.0430), (0.0172, 0.0468),
           (0.0146, 0.0498), (0.0108, 0.0516), (0.0078, 0.0520), (0, 0.0520), (0, 0.0084)]
    top = round_profile(top, 7, 16)                                                                 #목에서 손잡이 위까지
    cap = [(0.0080, 0.0512), (0.0080, 0.0522), (0.0072, 0.0527), (0.0030, 0.0531), (0, 0.0532)]
    ring = [(0.0100, 0.0268), (0.0112, 0.0268), (0.0117, 0.0273), (0.0117, 0.0283), (0.0112, 0.0288), (0.0100, 0.0288)]
    P = [k.lathe("pad", pad, felt, 64), k.lathe("band", band, brass, 64), k.lathe("top", top, wood, 64), k.lathe("cap", cap, brass, 40), k.lathe("ring", ring, brass, 40)]
    #맞붙어 보이지 않는 넓은 원판은 텍스처만 차지하므로 지움
    drop_faces(P[0], lambda f: f.normal.z > 0.9 and f.calc_center_median().z > 0.0066)
    drop_faces(P[2], lambda f: f.normal.z < -0.9 and f.calc_center_median().z < 0.0086)
    o, = make_kit("RecordBrush", [("RecordBrush", P)], "interact", 1024, do_bake, wrap=turned_grain)
    k.shot([o], f"{SHOTS}/brush.png", direction=(-0.4, -1.0, 0.7), pad=1.3)


def make_rack(do_bake):
    metal = fm.pbr("P_RRack_Metal", "painted", (0.030, 0.030, 0.032), color2=(0.30, 0.30, 0.31), rough=0.5, wear=0.25, grime=0.3, edge=0.0004)
    wx, wz = oak("P_RRack_Wood"), oak("P_RRack_WoodV", "Z")
    rack, stand = make_kit("RecordRack", [("RecordShelfRack", build_shelf_rack(metal)), ("RecordStand", build_stand(wx, wz))], "prop", 1024, do_bake,
                           {"Metal": 0.3})
    save_kit(shelf_slots=[k.ue_transform(shelf_slot(i)) for i in range(SHELF_N)], shelf_at=k.ue_transform(T(SHELF_AT))["loc"],
             stand_slot=k.ue_transform(stand_slot()))
    k.shot([rack], f"{SHOTS}/shelfrack.png", direction=(-0.5, -1.0, 0.6), pad=1.2)
    k.shot([stand], f"{SHOTS}/stand.png", direction=(-0.5, -1.0, 0.5), pad=1.2)


MAKE = {"turntable": make_turntable, "disc": make_disc, "jacket": make_jacket, "rack": make_rack, "stand3": make_tiers, "brush": make_brush}

if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    bake = "--nobake" not in args
    names = [a for a in args if not a.startswith("--")] or list(MAKE)

    for name in names:
        fl.reset()
        k.setup_scene()
        MAKE[name](bake)
        print("DONE", name)
