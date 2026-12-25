"""레코드판 채널의 2·3단계 기계 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/record_machines.py -- [changer|jukebox ...] [--nobake]

- changer: 2단계. 호두나무 몸체에 황동 부품. 백조 목처럼 휜 황동 기둥이 다음 판 두 장을 플래터 위에 매달아 두었다가 차례로 내려놓음
           SM_RecordChanger_Body / _Platter / _Arm, 텍스처 T_RecordChanger(+ _Mask: 빛나는 표시등)
- jukebox: 3단계. 둥근 아치와 빛나는 관이 있는 탁상 주크박스. 유리 안에서 판이 앞을 보고 서서 돌고, 양옆에 다음 판들이 꽂혀 있음
           SM_RecordJukebox_Body / _Platter / _Arm, 텍스처 T_RecordJukebox(+ _Mask: 빛나는 자리)
           SM_RecordJukebox_Tubes(빛나는 관), SM_RecordJukebox_Glass(앞유리)는 굽지 않고 UE 재질로 그림

플래터·판·톤암의 자리와 각도는 1단계(record_props.py)와 같은 "데크 좌표"를 쓰고, 기계마다 데크의 위치·회전·크기만 다르다.
데크 값과 다음 판 자리는 ArtSource/Export/RecordMachines/machine_kit.json에 UE 단위로 적는다. 정면은 -Y, 원점은 바닥 가운데.
"""
import math, os, sys

import bmesh, bpy
import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_living as fl
import furniture_mats as fm
import prop_common as pc
import record_props as rp
from furniture_living import T, box, cyl, k, new_obj, tube
from record_props import ARM_L, DISC_H, DISC_Z, NECK, OFFSET, PIVOT, PIVOT_H, PLATTER_H, PLATTER_Z, RX, RZ, SPIN, STYLUS, TIP, TOP, place, slab

SHOTS = "D:/unreal/Streaming24/WorkData/Record/shots"
KIT = f"{k.EXPORT_DIR}/RecordMachines/machine_kit.json"
SY = Matrix.Rotation(math.radians(90), 4, "Y")


def smooth_path(pts, n=8):
    """통과점을 지나는 부드러운 곡선 (한 구간을 n등분)"""
    P = [Vector(p) for p in pts]
    P = [2 * P[0] - P[1]] + P + [2 * P[-1] - P[-2]]
    out = []

    for i in range(1, len(P) - 2):
        a, b, c, d = P[i - 1:i + 3]
        out += [0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3) for t in (j / n for j in range(n))]

    return out + [P[-2]]


# ------------------------------------------------------------------ 2단계: 매달아 두는 교환식
W2, D2, FOOT2, TOP2 = 0.57, 0.40, 0.018, 0.092
LIFT2 = TOP2 - TOP                                       #1단계보다 높은 만큼 데크를 올림
POST = Vector((-0.236, 0.050))                           #휜 기둥이 선 자리
HANG, HANG_GAP = 0.080, 0.0085                           #플래터 위 판에서 첫 번째로 매달린 판까지, 매달린 판 사이


def changer_mats():
    return dict(
        wood=fm.pbr("P_RC_wood", "wood", (0.150, 0.066, 0.031), color2=(0.075, 0.032, 0.016), rough=0.30, wear=0.10, grime=0.3, edge=0.0015, axis="X"),
        brass=fm.pbr("P_RC_brass", "metal", (0.660, 0.440, 0.170), rough=0.24, wear=0.12, grime=0.45, edge=0.0006),
        dull=fm.pbr("P_RC_dull", "metal", (0.420, 0.270, 0.105), rough=0.42, wear=0.15, grime=0.5, edge=0.0006),
        felt=fm.pbr("P_RC_felt", "fabric", (0.150, 0.022, 0.028), rough=0.95, wear=0.0, grime=0.15, edge=0.0008),
        black=fm.pbr("P_RC_black", "plastic", (0.020, 0.017, 0.016), rough=0.40, wear=0.2, grime=0.3, edge=0.0008),
        ivory=fm.pbr("P_RC_ivory", "plastic", (0.640, 0.560, 0.420), rough=0.32, wear=0.0, grime=0.35, edge=0.0005),
        jewel=fm.pbr("P_RC_jewel", "ceramic", (0.620, 0.170, 0.030), rough=0.10, wear=0.0, grime=0.0, edge=0.0002))


def changer_body(M):
    z = TOP2
    P = [slab("plinth", W2, D2, 0.034, z - 0.0075, 0.050, M["wood"], 0.0020, 3, 14),
         slab("skirt", W2 + 0.012, D2 + 0.012, FOOT2 - 0.002, 0.031, 0.056, M["wood"], 0.0050, 4, 14),
         slab("lid", W2 + 0.006, D2 + 0.006, z - 0.0055, z, 0.053, M["wood"], 0.0022, 3, 14),
         #몸체를 두르는 황동 띠 둘
         slab("band0", W2 + 0.0030, D2 + 0.0030, 0.0305, 0.0345, 0.0515, M["brass"], 0.0008, 2, 14),
         slab("band1", W2 + 0.0014, D2 + 0.0014, z - 0.0078, z - 0.0052, 0.0507, M["brass"], 0.0005, 1, 14)]

    for i, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        P.append(place(k.lathe(f"foot{i}", [(0, 0), (0.016, 0), (0.021, 0.0035), (0.0225, 0.0090), (0.019, 0.0145), (0.015, 0.0185), (0, 0.0185)], M["brass"], 32),
                       T((sx * (W2 / 2 - 0.045), sy * (D2 / 2 - 0.045), 0))))

    #플래터 자리의 황동 테와 축 받침
    P.append(place(k.lathe("well", [(0.1575, z - 0.0005), (0.1575, z + 0.0014), (0.1590, z + 0.0024), (0.1620, z + 0.0024), (0.1635, z + 0.0012), (0.1635, z - 0.0005)], M["brass"], 96), T((*SPIN, 0))))
    P.append(place(k.lathe("bearing", [(0, z - 0.001), (0.080, z - 0.001), (0.080, z + 0.003), (0, z + 0.003)], M["black"], 48), T((*SPIN, 0))))

    #톤암 받침: 계단식 황동 기둥
    x, y, pz = PIVOT.x, PIVOT.y, PIVOT.z + LIFT2
    top = pz - 0.0165
    P.append(place(k.lathe("armbase", [(0, z - 0.001), (0.0350, z - 0.001), (0.0350, z + 0.0022), (0.0335, z + 0.0036), (0.0290, z + 0.0042), (0.0280, z + 0.0062), (0.0225, z + 0.0075),
                                       (0.0190, z + 0.0110), (0.0180, top - 0.0060), (0.0205, top - 0.0030), (0.0205, top), (0, top)], M["brass"], 56), T((x, y, 0))))

    #톤암 거치대: 황동 기둥과 상아색 받침
    rx, ry = rp.arm_line(0.105)
    rx, ry = rx + x, ry + y
    P.append(place(k.lathe("rest", [(0, z - 0.001), (0.0105, z - 0.001), (0.0105, z + 0.0014), (0.0060, z + 0.0034), (0.0036, z + 0.0070), (0.0036, pz - 0.0125), (0.0058, pz - 0.0105),
                                    (0.0058, pz - 0.0085), (0, pz - 0.0085)], M["brass"], 28), T((rx, ry, 0))))
    clip = [(rx + 0.0076 * math.cos(math.radians(a)), ry, pz + 0.0002 + 0.0076 * math.sin(math.radians(a))) for a in range(-200, 21, 20)]
    P.append(tube("restclip", clip, 0.0017, M["ivory"]))

    #백조 목 기둥: 플래터 왼쪽 뒤에서 올라와 축 위로 휘어 내려옴
    lay = [DISC_Z + LIFT2 + HANG + i * HANG_GAP for i in range(2)]
    hub = lay[1] + DISC_H + 0.0050
    top = hub + 0.076
    px, py, sx, sy = POST.x, POST.y, SPIN.x, SPIN.y
    path = smooth_path([(px, py, z + 0.012), (px, py, z + 0.060), (px - 0.006, py + 0.001, z + 0.120), (px + 0.004, py - 0.002, top - 0.046), (px + 0.046, py - 0.013, top - 0.010),
                        (px + 0.104, py - 0.031, top - 0.001), (sx - 0.034, sy + 0.010, top - 0.016), (sx - 0.005, sy + 0.0015, hub + 0.040), (sx, sy, hub + 0.020)], 7)
    P.append(tube("neck", path, 0.0072, M["brass"], 5))
    P.append(place(k.lathe("postfoot", [(0, z - 0.001), (0.0300, z - 0.001), (0.0300, z + 0.0022), (0.0285, z + 0.0038), (0.0225, z + 0.0048), (0.0165, z + 0.0085), (0.0125, z + 0.0150),
                                        (0.0110, z + 0.0220), (0.0122, z + 0.0235), (0.0122, z + 0.0262), (0.0100, z + 0.0275), (0.0072, z + 0.0275)], M["brass"], 48), T((px, py, 0))))
    #판을 붙드는 머리: 종 모양 덮개, 상아색 고리, 판 구멍을 지나는 핀
    P.append(place(k.lathe("bell", [(0.0070, hub + 0.030), (0.0090, hub + 0.0290), (0.0095, hub + 0.0240), (0.0130, hub + 0.0190), (0.0215, hub + 0.0110), (0.0265, hub + 0.0050),
                                    (0.0270, hub + 0.0020), (0.0255, hub + 0.0010), (0.0, hub + 0.0010)][::-1], M["brass"], 56), T((sx, sy, 0))))
    P.append(place(k.lathe("pad", [(0, hub - 0.0050), (0.0200, hub - 0.0050), (0.0215, hub - 0.0040), (0.0215, hub + 0.0012), (0, hub + 0.0012)], M["ivory"], 48), T((sx, sy, 0))))
    P.append(place(k.lathe("pin", [(0, lay[0] - 0.0100), (0.0014, lay[0] - 0.0092), (0.0030, lay[0] - 0.0050), (0.0033, lay[0] - 0.0030), (0.0033, hub), (0, hub)], M["brass"], 20), T((sx, sy, 0))))

    for i in range(3):
        a = math.radians(90 + 120 * i)
        P.append(place(box(f"claw{i}", (0.0020, -0.0011, lay[0] - 0.0030), (0.0072, 0.0011, lay[0] - 0.0006), M["dull"], 0.0004), T((sx, sy, 0)) @ Matrix.Rotation(a, 4, "Z")))

    #앞면: 손잡이 둘과 보석등 셋 (몇 번째 판인지)
    front = -D2 / 2
    F = lambda x0, z0: T((x0, front, z0)) @ RX(90)
    zc = 0.0600

    for i, x0 in enumerate((0.125, 0.185)):
        P.append(place(k.lathe(f"rose{i}", [(0, -0.001), (0.0195, -0.001), (0.0195, 0.0012), (0.0180, 0.0022), (0, 0.0022)], M["dull"], 48), F(x0, zc)))
        P.append(place(k.lathe(f"knob{i}", [(0, 0.002), (0.0135, 0.002), (0.0150, 0.0040), (0.0150, 0.0130), (0.0140, 0.0150), (0.0100, 0.0160), (0.0085, 0.0150), (0, 0.0145)], M["brass"], 40), F(x0, zc)))

        for j in range(20):                              #손잡이 둘레의 골
            a = 2 * math.pi * j / 20
            P.append(place(cyl(f"rib{i}{j}", 0.0009, 0.0009, 0.0085, (0.0150 * math.cos(a), 0.0150 * math.sin(a), 0.0085), M["brass"], "Z", 6), F(x0, zc)))

    for i in range(3):
        x0 = -0.185 + i * 0.026
        P.append(place(k.lathe(f"bezel{i}", [(0.0048, 0.0010), (0.0052, 0.0028), (0.0066, 0.0030), (0.0078, 0.0018), (0.0080, -0.001)][::-1], M["brass"], 32), F(x0, zc)))
        P.append(place(k.lathe(f"gem{i}", [(0, -0.001), (0.0052, -0.001), (0.0052, 0.0014), (0.0044, 0.0034), (0.0026, 0.0046), (0, 0.0050)], M["jewel"], 24), F(x0, zc)))

    return P


def changer_platter(M):
    H = PLATTER_H
    m0, m1 = H - 0.0006, H + rp.MAT_H
    rim = [(0, 0), (0.1420, 0), (0.1470, 0.0022), (0.1500, 0.0040), (0.1512, 0.0062), (0.1512, 0.0084), (0.1496, 0.0098), (0.1496, 0.0114), (0.1512, 0.0128),
           (0.1512, H - 0.0024), (0.1500, H - 0.0006), (0.1480, H), (0.1466, m0), (0, m0)]
    mat = [(0, m0), (0.1462, m0), (0.1462, m1 - 0.0010), (0.1450, m1), (0.0560, m1), (0.0545, m1 - 0.0010), (0, m1 - 0.0010)]
    pin = [(0, m0), (0.0120, m0), (0.0120, m1 - 0.0006), (0.0036, m1 - 0.0002), (0.0036, m1 + 0.0090), (0.0024, m1 + 0.0120), (0, m1 + 0.0130)]
    return [k.lathe("platter", rim, M["brass"], 96), k.lathe("mat", mat, M["felt"], 72), k.lathe("pin", pin, M["brass"], 24)]


def s_arm(M, metal, shell, trim, dark):
    """S자로 휜 톤암. 원점은 받침축, 바늘 끝은 1단계와 같은 (0, -ARM_L, -PIVOT_H)"""
    A = RZ(math.degrees(math.atan2(NECK.x, -NECK.y)))
    d, L = NECK.normalized(), NECK.length
    out = Vector((-d.y, d.x, 0.0))                       #판 반대쪽
    out = out if out.x > 0 else -out
    P = []

    def along(name, r0, r1, y0, y1, mat, segs=24, bev=0.0):
        P.append(place(cyl(name, r0, r1, y1 - y0, (0, (y0 + y1) / 2, 0), mat, "Y", segs, bev), A))

    path = [Vector((0, 0, 0)) + d * 0.012, d * L * 0.22 + out * 0.0006, d * L * 0.42 + out * 0.0070, d * L * 0.62 + out * 0.0170, d * L * 0.80 + out * 0.0175, NECK - TIP * 0.014, NECK + TIP * 0.002]
    P.append(tube("wand", smooth_path(path, 6), 0.0044, M[metal], 4))
    along("sleeve", 0.0084, 0.0084, -0.024, 0.020, M[metal], 32, 0.0014)
    along("collar", 0.0064, 0.0064, -0.031, -0.023, M[trim], 28, 0.0008)
    along("stub", 0.0044, 0.0044, 0.018, 0.074, M[metal], 20)
    P.append(place(k.lathe("weight", [(0, 0.034), (0.0120, 0.034), (0.0165, 0.0375), (0.0180, 0.0440), (0.0180, 0.0540), (0.0165, 0.0605), (0.0120, 0.0640), (0, 0.0640)], M[metal], 48), A @ RX(-90)))
    P.append(place(cyl("wring", 0.0184, 0.0184, 0.0030, (0, 0.0490, 0), M[trim], "Y", 48, 0.0005), A))
    P.append(k.lathe("yaw", [(0, -0.0160), (0.0185, -0.0160), (0.0190, -0.0150), (0.0190, -0.0112), (0.0178, -0.0100), (0, -0.0100)], M[metal], 48))

    for s in (-1, 1):
        P.append(place(box(f"yoke{s}", (s * 0.0142 - 0.0027, -0.0075, -0.0105), (s * 0.0142 + 0.0027, 0.0075, 0.0085), M[metal], 0.0014, 3), A))
        P.append(place(cyl(f"screw{s}", 0.0036, 0.0036, 0.0030, (s * 0.0176, 0, 0), M[trim], "X", 20, 0.0005), A))

    #헤드셸: 나무(또는 도장) 몸체에 금속 고리
    H = T(STYLUS) @ RZ(-OFFSET)
    bm = bmesh.new()
    outline = [(-0.0050, 0.036), (-0.0088, 0.024), (-0.0092, -0.004), (-0.0076, -0.0105), (-0.0040, -0.0135), (0.0040, -0.0135), (0.0076, -0.0105), (0.0092, -0.004), (0.0088, 0.024), (0.0050, 0.036)]
    lo, hi = [bm.verts.new((x, y, -0.0030)) for x, y in outline], [bm.verts.new((x * 0.86, y, 0.0036)) for x, y in outline]
    bm.faces.new(hi)
    bm.faces.new(lo[::-1])

    for i in range(len(outline)):
        j = (i + 1) % len(outline)
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj("shell", bm)
    k.assign(o, M[shell])
    k.bevel(o, 0.0014, 3)
    P.append(place(o, H))
    P.append(place(cyl("ferrule", 0.0062, 0.0062, 0.0070, (0, 0.0365, 0), M[metal], "Y", 28, 0.0008), H))
    P.append(place(tube("finger", smooth_path([(0.0080, -0.002, 0.0010), (0.0130, -0.003, 0.0020), (0.0170, -0.006, 0.0050), (0.0185, -0.011, 0.0085)], 4), 0.0011, M[metal]), H))
    P.append(place(box("cart", (-0.0070, -0.0070, -0.0098), (0.0070, 0.0140, -0.0025), M[dark], 0.0010, 2), H))
    P.append(place(box("stylus", (-0.0046, -0.0088, -0.0112), (0.0046, 0.0050, -0.0060), M[trim], 0.0008, 2), H))
    P.append(place(tube("cantilever", [(0, 0.0055, -0.0100), (0, 0.0002, -PIVOT_H + 0.0006)], 0.0004, M[metal], 1), H))
    P.append(place(cyl("needle", 0.00015, 0.0005, 0.0014, (0, 0, -PIVOT_H + 0.0007), M[metal], "Z", 8), H))
    return P


def preview_disc(M, label=(0.62, 0.30, 0.12)):
    """미리보기용 판. 데크 좌표 → 기계 좌표 M"""
    o = k.lathe("_disc", [(0.0037, 0), (0.050, 0), (0.151, 0.0004), (0.151, DISC_H - 0.0004), (0.050, DISC_H), (0.0037, DISC_H)], k.flat("P_vinyl", (0.012, 0.012, 0.013), 0.22), 96)
    o.data.materials.append(k.flat("P_label", label, 0.6))

    for f in o.data.polygons:
        f.material_index = int(math.hypot(*f.center.xy) < 0.049)

    o.data.transform(M)
    k.link(o, "_studio_disc")
    return o


def pose(platter, arm, deck, r=0.115):
    platter.matrix_world = deck @ T((*SPIN, PLATTER_Z))
    arm.matrix_world = deck @ T(PIVOT) @ RZ(rp.arm_yaw(r))


def make_changer(do_bake):
    M = changer_mats()
    deck = T((0, 0, LIFT2))
    body, platter, arm = rp.make_kit("RecordChanger", [("RecordChanger_Body", changer_body(M)), ("RecordChanger_Platter", changer_platter(M)),
                                                       ("RecordChanger_Arm", s_arm(M, "brass", "wood", "ivory", "black"))], "hero", 2048, do_bake,
                                     weights={"wood": 0.85, "black": 0.6, "jewel": 1.4}, wrap=("P_RC_wood", W2, D2),
                                     glow=lambda co, mat: (mat == "jewel").astype(np.float32))
    pc.save_json(KIT, changer=dict(deck=k.ue_transform(deck), waiting=[k.ue_transform(T((*SPIN, DISC_Z + HANG + i * HANG_GAP)))["loc"] for i in range(2)]))
    pose(platter, arm, deck)
    show = [body, platter, arm, preview_disc(deck @ T((*SPIN, DISC_Z)))] + [preview_disc(deck @ T((*SPIN, DISC_Z + HANG + i * HANG_GAP))) for i in range(2)]
    pc.shot(show, f"{SHOTS}/changer_front.png", direction=(0.0, -1.0, 0.21), pad=0.9, size=(1000, 700))
    pc.shot(show, f"{SHOTS}/changer_side.png", direction=(-0.75, -1.0, 0.65), pad=0.9, size=(1000, 800))


# ------------------------------------------------------------------ 3단계: 탁상 주크박스
HW, ZC, FRONT, BACK = 0.330, 0.240, -0.185, 0.185        #아치 바깥 반지름, 아치 중심 높이, 앞면, 뒷면 → 높이 57 cm
ZB, SILL = 0.046, 0.190                                  #몸통 아래, 유리창 아래
TUBE_R, TUBE_AT = 0.0240, 0.2920                         #빛나는 관의 굵기와 아치 위 자리
WIN = 0.238                                              #창 안쪽 반지름
DECK_S = 0.75                                            #판과 톤암을 줄이는 비율 (주크박스용 작은 판)
SPIN3 = Vector((-0.030, -0.055, 0.326))                  #도는 판의 중심
DECK3 = T(SPIN3) @ RX(90) @ Matrix.Scale(DECK_S, 4) @ T((-SPIN.x, -SPIN.y, -DISC_Z))
FILES = [s * (0.156 + i * 0.0075) for s in (-1, 1) for i in range(6)]
FILE_C = Vector((0.0, -0.030, 0.238))                    #꽂혀 있는 판의 중심
STORED = T((FILES[0] + 0.006, FILE_C.y, FILE_C.z)) @ SY.inverted() @ Matrix.Scale(DECK_S, 4)


def arch(r, zb, n=40):
    """아치를 따라 (x, z)와 바깥 방향. 왼쪽 아래에서 시작해 오른쪽 아래로"""
    P = [((-r, zb), (-1, 0))] if zb < ZC else []

    for i in range(n + 1):
        a = math.pi - math.pi * i / n
        P.append(((r * math.cos(a), ZC + r * math.sin(a)), (math.cos(a), math.sin(a))))

    return P + ([((r, zb), (1, 0))] if zb < ZC else [])


def loft(name, prof, mat, zb, closed=False, n=40, smooth=40):
    """단면 (아치 중심에서의 거리, y)을 아치를 따라 이음. 열린 단면은 바깥 → 앞 → 안쪽 순서로 줘야 면이 밖을 봄"""
    bm = bmesh.new()
    base = arch(1.0, zb, n)
    rows = []

    for i, (_, (nx, nz)) in enumerate(base):
        z0 = zb if (zb < ZC and i in (0, len(base) - 1)) else ZC
        rows.append([bm.verts.new((nx * r, y, z0 + nz * r)) for r, y in prof])

    m = len(prof)

    for a, b in zip(rows, rows[1:]):
        for j in range(m if closed else m - 1):
            bm.faces.new((a[j], a[(j + 1) % m], b[(j + 1) % m], b[j]))

    if closed:
        bm.faces.new(rows[0])
        bm.faces.new(rows[-1][::-1])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])

    o = new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, smooth)
    return o


def arch_face(name, r, zb, y, mat, back=False):
    """아치 모양 평면. 앞(-Y)을 보고, back이면 뒤를 봄"""
    bm = bmesh.new()
    vs = [bm.verts.new((x, y, z)) for (x, z), _ in arch(r, zb)]
    f = bm.faces.new(vs)
    f.normal_update()

    if (f.normal.y > 0) != back:
        f.normal_flip()

    o = new_obj(name, bm)
    k.assign(o, mat)
    return o


def jukebox_mats():
    return dict(
        wood=fm.pbr("P_RJ_wood", "wood", (0.170, 0.070, 0.030), color2=(0.080, 0.032, 0.015), rough=0.24, wear=0.08, grime=0.25, edge=0.0015, axis="X"),
        side=fm.pbr("P_RJ_side", "wood", (0.170, 0.070, 0.030), color2=(0.080, 0.032, 0.015), rough=0.24, wear=0.08, grime=0.25, edge=0.0015, axis="Z"),
        chrome=fm.pbr("P_RJ_chrome", "metal", (0.740, 0.735, 0.725), rough=0.13, wear=0.05, grime=0.35, edge=0.0006),
        satin=fm.pbr("P_RJ_satin", "metal", (0.500, 0.495, 0.485), rough=0.32, wear=0.1, grime=0.35, edge=0.0005),
        black=fm.pbr("P_RJ_black", "plastic", (0.018, 0.016, 0.016), rough=0.38, wear=0.1, grime=0.3, edge=0.0008),
        vinyl=fm.pbr("P_RJ_vinyl", "plastic", (0.014, 0.014, 0.015), rough=0.28, wear=0.0, grime=0.2, edge=0.0002),
        red=fm.pbr("P_RJ_red", "plastic", (0.330, 0.030, 0.026), rough=0.25, wear=0.05, grime=0.25, edge=0.0006),
        cream=fm.pbr("P_RJ_cream", "plastic", (0.700, 0.600, 0.430), rough=0.34, wear=0.0, grime=0.3, edge=0.0005),
        title=fm.pbr("P_RJ_title", "plastic", (0.780, 0.690, 0.500), rough=0.45, wear=0.0, grime=0.1, edge=0.0003),
        ink=fm.pbr("P_RJ_ink", "plastic", (0.200, 0.050, 0.035), rough=0.6, wear=0.0, grime=0.0, edge=0.0002),
        cloth=fm.pbr("P_RJ_cloth", "fabric", (0.250, 0.130, 0.055), rough=0.95, wear=0.0, grime=0.3, edge=0.0005),
        velvet=fm.pbr("P_RJ_velvet", "painted", (0.310, 0.055, 0.045), rough=0.55, wear=0.0, grime=0.35, edge=0.0005),
        rubber=fm.pbr("P_RJ_rubber", "rubber", (0.022, 0.022, 0.023), rough=0.8, wear=0.0, grime=0.2, edge=0.0005))


def jukebox_body(M):
    f = FRONT
    P = [slab("base", 2 * HW + 0.020, BACK - FRONT + 0.020, 0.010, 0.040, 0.030, M["wood"], 0.0050, 4, 10),
         slab("basetrim", 2 * HW + 0.010, BACK - FRONT + 0.010, 0.0395, 0.0465, 0.026, M["chrome"], 0.0018, 2, 10)]

    for i, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        P.append(place(k.lathe(f"foot{i}", [(0, 0), (0.021, 0), (0.0225, 0.0015), (0.0225, 0.0110), (0, 0.0110)], M["rubber"], 24), T((sx * (HW - 0.045), sy * 0.140, 0))))

    #나무 몸통: 앞 테두리에서 옆면을 지나 뒤까지
    P.append(loft("shell", [(0.3220, f + 0.040), (0.3205, f + 0.004), (0.3215, f + 0.0012), (0.3240, f), (0.3265, f + 0.0008), (0.3290, f + 0.0035), (HW, f + 0.0080), (HW, BACK - 0.0080),
                            (0.3275, BACK - 0.0025), (0.3220, BACK)][::-1], M["side"], ZB))
    P.append(arch_face("backpanel", 0.3225, ZB, BACK - 0.0002, M["black"], True))
    #관 뒤의 반사판과 크롬 테
    P.append(loft("gutter", [(0.2660, f + 0.0385), (0.2800, f + 0.0400), (0.3060, f + 0.0400), (0.3222, f + 0.0385)][::-1], M["satin"], ZB))
    P.append(loft("ring", [(0.2665, f + 0.040), (0.2665, f - 0.0020), (0.2650, f - 0.0046), (0.2620, f - 0.0060), (0.2585, f - 0.0050), (0.2565, f - 0.0020), (0.2545, f - 0.0005), (0.2520, f - 0.0020),
                           (0.2490, f - 0.0024), (0.2465, f - 0.0008), (0.2455, f + 0.0040), (0.2455, f + 0.0120)], M["chrome"], ZB))
    #창 안쪽: 비스듬한 테와 옆벽, 뒷벽
    P.append(loft("bevel", [(0.2456, f + 0.0115), (0.2400, f + 0.0200), (WIN, f + 0.0230), (WIN, f + 0.0260)], M["black"], SILL))
    P.append(loft("liner", [(WIN, f + 0.0255), (WIN, 0.092), (WIN - 0.006, 0.100)], M["velvet"], SILL))
    P.append(arch_face("backwall", WIN - 0.0055, SILL, 0.0998, M["velvet"]))

    #뒷벽에서 퍼지는 크롬 빛살과 판 뒤의 둥근 장식
    c = Vector((SPIN3.x, 0.0, SPIN3.z))

    for i in range(21):
        a = math.radians(-6 + 192 * i / 20)
        dx, dz = math.cos(a), math.sin(a)
        #빛살이 창 테두리에서 끝나는 거리
        t = next(q for q in np.linspace(0.30, 0.10, 200) if math.hypot(c.x + dx * q, max(0.0, c.z + dz * q - ZC)) < WIN - 0.012 and c.z + dz * q > SILL + 0.004)
        P.append(tube(f"ray{i}", [(c.x + dx * 0.085, 0.0975, c.z + dz * 0.085), (c.x + dx * t, 0.0975, c.z + dz * t)], 0.0016, M["chrome"], 1))

    P.append(place(k.lathe("boss", [(0, 0), (0.096, 0), (0.096, 0.004), (0.090, 0.007), (0.060, 0.010), (0.040, 0.020), (0.030, 0.060), (0.028, 0.105), (0, 0.105)], M["chrome"], 56), T((c.x, 0.1000, c.z)) @ RX(90)))

    #톤암을 받치는 기둥
    pivot = DECK3 @ PIVOT
    P.append(place(k.lathe("post", [(0, 0), (0.026, 0), (0.026, 0.004), (0.016, 0.008), (0.0125, 0.014), (0.0125, 0.0998 - pivot.y - 0.0165 * DECK_S - 0.004), (0.0165, 0.0998 - pivot.y - 0.0165 * DECK_S - 0.002),
                                    (0.0165, 0.0998 - pivot.y - 0.0165 * DECK_S), (0, 0.0998 - pivot.y - 0.0165 * DECK_S)], M["satin"], 40), T((pivot.x, 0.0998, pivot.z)) @ RX(90)))

    #양옆에 세워 꽂은 판. 아래는 턱 밑으로 들어감
    R = rp.DISC_R * DECK_S

    for i, x in enumerate(FILES):
        d = k.lathe(f"file{i}", [(0, 0), (0.0375, 0), (R, 0.0003), (R, 0.0014), (0.0375, 0.0017), (0, 0.0017)], M["vinyl"], 56)
        d.data.materials.append(M["cream"] if i % 3 else M["red"])

        for q in d.data.polygons:
            q.material_index = int(max(math.hypot(*d.data.vertices[v].co.xy) for v in q.vertices) < 0.038)

        P.append(place(d, T((x, FILE_C.y, FILE_C.z)) @ SY))

    #판꽂이 바닥과 칸막이
    for s in (-1, 1):
        P.append(box(f"rack{s}", (s * 0.1752 - 0.0270, -0.150, SILL - 0.004), (s * 0.1752 + 0.0270, 0.095, SILL + 0.0050), M["satin"], 0.0010))

        for x in (0.1500, 0.2010):
            P.append(tube(f"guard{s}{x}", smooth_path([(s * x, -0.146, SILL), (s * x, -0.146, SILL + 0.050), (s * x, -0.120, SILL + 0.074), (s * x, 0.020, SILL + 0.080), (s * x, 0.092, SILL + 0.080)], 5), 0.0019, M["chrome"], 2))

    P.append(box("floor", (-0.2440, f + 0.020, SILL - 0.006), (0.2440, 0.100, SILL), M["velvet"]))

    #곡명표: 창 아래의 비스듬한 판
    tilt = T((0, f + 0.0010, 0.1660)) @ RX(-22)
    P.append(place(box("panel", (-0.2440, -0.0040, -0.0265), (0.2440, 0.0300, 0.0265), M["black"], 0.0015), tilt))

    for z in (-0.0250, 0.0250):
        P.append(place(cyl(f"paneltrim{z}", 0.0022, 0.0022, 0.4860, (0, -0.0042, z), M["chrome"], "X", 12), tilt))

    for i in range(8):
        for j in range(2):
            x, z = -0.2065 + i * 0.0590, -0.0115 + j * 0.0230
            P.append(place(box(f"card{i}{j}", (x - 0.0265, -0.0052, z - 0.0095), (x + 0.0265, -0.0035, z + 0.0095), M["title"], 0.0004), tilt))
            P.append(place(box(f"stripe{i}{j}", (x - 0.0265, -0.0055, z - 0.0016), (x + 0.0265, -0.0045, z + 0.0016), M["ink"]), tilt))

            #곡명 자리의 흐린 글줄 (읽히는 글자는 넣지 않음)
            for m, (dz, w) in enumerate(((0.0054, 0.036), (-0.0054, 0.028))):
                w = w * (0.75 + 0.25 * math.sin(i * 2.1 + j * 4.0 + m * 1.7))
                P.append(place(box(f"line{i}{j}{m}", (x - w / 2, -0.0055, z + dz - 0.0009), (x + w / 2, -0.0045, z + dz + 0.0009), M["black"]), tilt))

    #단추 줄
    P.append(box("keybed", (-0.2440, f - 0.0060, 0.1240), (0.2440, f + 0.0200, 0.1405), M["chrome"], 0.0020, 2))

    for i in range(20):
        x = -0.2185 + i * 0.0230
        P.append(box(f"key{i}", (x - 0.0088, f - 0.0125, 0.1268), (x + 0.0088, f - 0.0040, 0.1377), M["red"] if i in (0, 19) else M["cream"], 0.0018, 3))

    #스피커 망: 천 위에 세로 크롬 살과 가운데 문장
    P.append(box("cloth", (-0.2440, f + 0.0080, ZB), (0.2440, f + 0.0200, 0.1245), M["cloth"]))

    for i in range(25):
        x = -0.2280 + i * 0.0190
        bow = 0.0050 + 0.0040 * math.cos(x / 0.244 * math.pi / 2)
        pts = [(x, f + 0.0040 - bow * math.sin(math.pi * j / 6), ZB + 0.0010 + 0.0770 * j / 6) for j in range(7)]
        P.append(tube(f"bar{i}", pts, 0.0024, M["chrome"], 2))

    P.append(place(k.lathe("crest", [(0, 0.012), (0.0150, 0.0115), (0.0250, 0.0085), (0.0272, 0.0060), (0.0290, 0.0060), (0.0310, 0.0075), (0.0335, 0.0060), (0.0340, 0.0), (0, 0.0)][::-1], M["chrome"], 48), T((0, f - 0.002, 0.0850)) @ RX(90)))
    P.append(place(k.lathe("crestin", [(0, 0.0128), (0.0120, 0.0122), (0.0180, 0.0108), (0.0185, 0.0080), (0, 0.0080)][::-1], M["red"], 40), T((0, f - 0.002, 0.0850)) @ RX(90)))

    #관을 붙드는 크롬 고리와 꼭대기 장식
    yt = f + 0.0140

    for i, deg in enumerate((180, 135, 45, 0)):
        a = math.radians(deg)
        P.append(place(k.lathe(f"clamp{i}", [(TUBE_R - 0.001, -0.0080), (TUBE_R + 0.0030, -0.0080), (TUBE_R + 0.0045, -0.0062), (TUBE_R + 0.0030, -0.0030), (TUBE_R + 0.0030, 0.0030), (TUBE_R + 0.0045, 0.0062), (TUBE_R + 0.0030, 0.0080), (TUBE_R - 0.001, 0.0080)], M["chrome"], 32),
                       T((TUBE_AT * math.cos(a), yt, ZC + TUBE_AT * math.sin(a))) @ Matrix.Rotation(-a, 4, "Y")))

    for s in (-1, 1):
        P.append(place(k.lathe(f"cup{s}", [(0, 0), (TUBE_R + 0.0065, 0), (TUBE_R + 0.0065, 0.0060), (TUBE_R + 0.0045, 0.0085), (TUBE_R + 0.0045, 0.0200), (TUBE_R + 0.0020, 0.0220), (TUBE_R - 0.001, 0.0220)], M["chrome"], 32), T((s * TUBE_AT, yt, ZB))))

    for i, (w, h0, h1, d) in enumerate(((0.050, 0.2560, 0.3265, 0.022), (0.034, 0.2520, 0.3300, 0.027), (0.018, 0.2480, 0.3345, 0.032))):
        P.append(box(f"key_top{i}", (-w / 2, f - d + 0.012, ZC + h0), (w / 2, f + 0.040, ZC + h1), M["chrome"] if i != 1 else M["red"], 0.0030, 3))

    return P


def jukebox_platter(M):
    """판 뒤를 받치는 원판과 앞을 누르는 꼭지 (데크 좌표의 플래터 밑면이 원점)"""
    H = PLATTER_H + rp.MAT_H
    return [k.lathe("back", [(0, 0.004), (0.030, 0.004), (0.060, 0.012), (0.074, 0.0165), (0.076, 0.0180), (0.076, H - 0.0014), (0.0745, H), (0, H)], M["chrome"], 64),
            k.lathe("cap", [(0, H), (0.0110, H), (0.0110, H + DISC_H + 0.0020), (0.0095, H + DISC_H + 0.0050), (0.0050, H + DISC_H + 0.0068), (0, H + DISC_H + 0.0072)], M["chrome"], 32)]


def jukebox_tubes():
    """빛나는 관. UV: U 둘레, V 길이(m). 재질이 V로 색을 바꾸고 거품을 올림"""
    path = arch(TUBE_AT, ZB + 0.012, 56)
    segs, yt = 20, FRONT + 0.0140
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    rows, run, prev = [], 0.0, None

    for (x, z), (nx, nz) in path:
        c = Vector((x, yt, z))
        run += (c - prev).length if prev else 0.0
        prev = c
        rows.append((run, [bm.verts.new(c + TUBE_R * (math.cos(2 * math.pi * j / segs) * Vector((nx, 0, nz)) + math.sin(2 * math.pi * j / segs) * Vector((0, 1, 0)))) for j in range(segs)]))

    for (v0, a), (v1, b) in zip(rows, rows[1:]):
        for j in range(segs):
            q = bm.faces.new((a[j], b[j], b[(j + 1) % segs], a[(j + 1) % segs]))

            for lp, (u, v) in zip(q.loops, ((j, v0), (j, v1), (j + 1, v1), (j + 1, v0))):
                lp[uv].uv = (u / segs, v)

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj("SM_RecordJukebox_Tubes", bm)
    k.assign(o, k.flat("P_tube", (0.9, 0.42, 0.12), 0.25, emit=(1.0, 0.36, 0.07), emit_strength=1.6))
    k.shade(o, 180)
    print("관 길이", round(run, 4))
    return o


def jukebox_glass():
    """앞유리. 가운데가 살짝 부풀어 창밖 빛이 휘어 비침"""
    bm = bmesh.new()
    uv = bm.loops.layers.uv.new("UVMap")
    y0 = FRONT + 0.0215
    edge = [p for p, _ in arch(WIN + 0.0005, SILL, 40)]
    c = (0.0, SILL + 0.110)
    rings = [[bm.verts.new((c[0] + (x - c[0]) * t, y0 - 0.010 * (1 - t * t), c[1] + (z - c[1]) * t)) for x, z in edge] for t in (1.0, 0.85, 0.65, 0.42, 0.20)]
    mid = bm.verts.new((c[0], y0 - 0.010, c[1]))
    n = len(edge)

    for a, b in zip(rings, rings[1:]):
        for j in range(n):
            bm.faces.new((a[j], a[(j + 1) % n], b[(j + 1) % n], b[j]))

    for j in range(n):
        bm.faces.new((rings[-1][j], rings[-1][(j + 1) % n], mid))

    for q in bm.faces:
        q.normal_update()

        if q.normal.y > 0:
            q.normal_flip()

        for lp in q.loops:
            lp[uv].uv = (lp.vert.co.x / 0.5 + 0.5, (lp.vert.co.z - SILL) / 0.3)

    o = new_obj("SM_RecordJukebox_Glass", bm)
    k.shade(o, 180)
    return o


def wrap_arch(obj):
    """몸통 결을 아치 둘레로 이어지게 감음. scan_layers는 면 방향으로 축을 골라 45도에서 결이 꺾인다"""
    me = obj.data
    uv, part = me.uv_layers["scan"].data, me.color_attributes["part"].data

    for f in me.polygons:
        if me.materials[f.material_index].name != "P_RJ_side":
            continue

        for li in f.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co

            if co.z < ZC:
                r, s = abs(co.x), co.z - ZC if co.x < 0 else math.pi * HW + ZC - co.z
            else:
                r, s = math.hypot(co.x, co.z - ZC), HW * (math.pi - math.atan2(co.z - ZC, co.x))

            uv[li].uv = (s + 0.31, co.y + (HW - r) * (1.0 if f.center.y > 0 else -1.0) + 0.27)
            c = part[li].color
            part[li].color = (c[0], 0.0, c[2], c[3])


def make_jukebox(do_bake):
    M = jukebox_mats()

    def glow(co, mat):
        #곡명표는 뒤에서 비추고, 창 안쪽 벽은 위쪽 전구에서 멀어질수록 어두워짐
        wall = np.clip((co[:, 2] - SILL) / (ZC + WIN - SILL), 0, 1) ** 1.5 * 0.45
        return np.where(mat == "title", 1.0, np.where(mat == "velvet", wall, 0.0)).astype(np.float32)

    body, platter, arm = rp.make_kit("RecordJukebox", [("RecordJukebox_Body", jukebox_body(M)), ("RecordJukebox_Platter", jukebox_platter(M)),
                                                       ("RecordJukebox_Arm", s_arm(M, "chrome", "cream", "red", "black"))], "hero", 2048, do_bake,
                                     weights={"black": 0.35, "side": 0.75, "cloth": 0.8, "velvet": 0.45, "rubber": 0.4, "title": 1.5, "ink": 1.5, "vinyl": 0.5, "satin": 0.6}, wrap=wrap_arch, glow=glow)
    tubes, glass = jukebox_tubes(), jukebox_glass()

    if do_bake:
        for o in (tubes, glass):
            k.export_objs([o], f"{k.EXPORT_DIR}/RecordJukebox/{o.name}.fbx")

    k.stats([tubes.name, glass.name])
    pc.save_json(KIT, jukebox=dict(deck=k.ue_transform(DECK3), stored=k.ue_transform(DECK3.inverted() @ STORED), light=k.ue_transform(T((0, -0.10, 0.42)))["loc"]))
    pose(platter, arm, DECK3)
    lamp = bpy.data.objects.new("_lamp", bpy.data.lights.new("_lamp", "POINT"))
    bpy.context.scene.collection.objects.link(lamp)
    lamp.location, lamp.data.energy, lamp.data.color, lamp.data.shadow_soft_size = (0, -0.125, 0.43), 1.6, (1.0, 0.72, 0.45), 0.02
    glass.hide_render = True
    show = [body, platter, arm, tubes, preview_disc(DECK3 @ T((*SPIN, DISC_Z)))]
    pc.shot(show, f"{SHOTS}/jukebox_front.png", direction=(0.0, -1.0, 0.21), pad=0.9, size=(1000, 900))
    pc.shot(show, f"{SHOTS}/jukebox_side.png", direction=(-0.8, -1.0, 0.45), pad=0.9, size=(1000, 900))


MAKE = {"changer": make_changer, "jukebox": make_jukebox}

if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []

    for name in [a for a in args if not a.startswith("--")] or list(MAKE):
        fl.reset()
        k.setup_scene()
        MAKE[name]("--nobake" not in args)
        print("DONE", name)
