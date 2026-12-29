"""별 관측 채널의 망원경 3단계 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/telescope_props.py -- [t1|t2|t3 ...] [--nobake] [--clear] [--cpu] [--onair]

- t1: 구경 70 mm 굴절 망원경 + 알루미늄 삼각대. 입문용
- t2: 구경 8인치(203 mm) 슈미트 카세그레인 + 양팔 포크 전동 가대 + 강철 삼각대
- t3: 구경 16인치(406 mm) 트러스 돕소니언. 호두나무와 황동, 검은 트러스 봉

세 단계 모두 같은 구조라 하늘을 향하는 코드를 함께 쓸 수 있다. 단계마다 조각 다섯이 텍스처 한 벌을 나눠 쓴다.
- SM_Telescope_Tn_Base: 땅에 고정. 원점은 바닥 가운데
- SM_Telescope_Tn_Yaw: 좌우 회전. 원점은 Base의 yaw 자리, Z축으로 회전
- SM_Telescope_Tn_Tube: 고도. 원점은 Yaw의 pitch 자리, UE의 X축(좌우)으로 회전. 회전 0이면 경통이 수평으로 정면(-Y, UE +Y)을 봄
- SM_Telescope_Tn_Camera: 방송용 촬영 카메라와 연결부. Tube의 mount 자리(위치와 방향)에 붙어 함께 움직임. 조각의 정면(-Y, UE +Y)이 빛이 들어오는 쪽
- SM_Telescope_Tn_Tally: 방송 중에 켜지는 것(표시등, LIVE 글자). Camera와 같은 자리에 붙임. 굽지 않고 공용 방송 카메라의 M_CamTally·M_CamLive(2·3단계의 LIVE 등은 방송 중에만 보이는 M_CamSign·M_CamSignLive)를 씀
- SM_Telescope_Tn_Eyepiece: 눈으로 볼 때의 접안부. Camera와 같은 mount에 갈아 끼움
자리는 ArtSource/Export/Telescope_kit.json에 UE 단위(cm)로 적는다. mount는 Tube 기준 위치(loc)와 쿼터니언(quat), sign은 mount 기준 표시등 가운데(빛 번짐과 조명의 자리)
고도 한계는 실행할 때 나오는 CLEAR 줄(받침과의 최소 거리)로 정한다. pitch_limit은 카메라, pitch_limit_eyepiece는 접안부를 단 때
--onair는 Tally만 다시 만듦. 이미 내보낸 Camera 조각 위에 얹어 미리보기를 찍고, 텍스처와 .blend는 건드리지 않음
--nobake는 미리보기용이지만 ArtSource/Blender의 .blend를 굽지 않은 상태로 덮어쓴다. 쓴 뒤에는 다시 굽거나 .blend1에서 되돌린다
"""
import json, math, os, random, sys

import bmesh, bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import channel_kit as ck
from channel_kit import RX, RY, RZ, T, fl, fm, k, new_obj, pc, place, smooth_path, tube

SHOTS = "D:/unreal/Streaming24/WorkData/Telescope/shots"
KIT = f"{k.EXPORT_DIR}/Telescope_kit.json"
UP = RX(90)                                              #+Z로 만든 경통을 -Y로 눕힘. 이때 모델의 +Y가 위
LITE = 1.0                                               #둘레 분할 배율. 1보다 작으면 작은 모서리도 형태 대신 노멀 맵으로만 둥글림


def lite(scale):
    """방송 화면에 잡히지 않는 촬영 카메라는 0.5 안팎으로 줄여 만듦. 끝나면 1.0으로 되돌림"""
    global LITE
    LITE = scale


def _segs(n, low=8):
    return n if LITE >= 1.0 else min(n, max(low, 2 * round(n * LITE / 2)))


def box(name, lo, hi, mat=None, bev=0.0, seg=2):
    if LITE < 1.0:
        bev, seg = (bev, 1 if bev < 0.004 else 2) if bev >= 0.0015 else (0.0, 1)

    return ck.box(name, lo, hi, mat, bev, seg)


def cyl(name, r1, r2, depth, loc, mat=None, axis="Z", segs=24, bev=0.0):
    return ck.cyl(name, r1, r2, depth, loc, mat, axis, _segs(segs), bev if LITE >= 1.0 else 0.0)


def slab(name, w, d, z0, z1, r, mat, bev=0.003, seg=3, corner=8):
    return ck.slab(name, w, d, z0, z1, r, mat, bev, *((seg, corner) if LITE >= 1.0 else (1, 3)))


def beam(name, a, b, w, d, mat, bev=0.0015, twist=0.0):
    """두 점을 잇는 각재. w는 좌우, d는 앞뒤 두께"""
    a, b = Vector(a), Vector(b)
    v = b - a
    o = box(name, (-w / 2, -d / 2, 0), (w / 2, d / 2, v.length), mat, bev)
    return place(o, T(a) @ v.to_track_quat("Z", "Y").to_matrix().to_4x4() @ RZ(twist))


def rod(name, a, b, r, mat, segs=20, bev=0.0):
    a, b = Vector(a), Vector(b)
    v = b - a
    o = cyl(name, r, r, v.length, (0, 0, v.length / 2), mat, "Z", segs, bev)
    return place(o, T(a) @ v.to_track_quat("Z", "Y").to_matrix().to_4x4())


def turn(name, prof, mat, M=None, segs=48, angle=40):
    o = k.lathe(name, prof, mat, _segs(segs, 12), angle)
    return place(o, M) if M else o


def ring_teeth(name, r, h, n, depth, mat, M):
    """손으로 돌리는 톱니 손잡이"""
    n = _segs(n, 12)
    bm = bmesh.new()
    V = [[bm.verts.new(((r - depth * (i % 2)) * math.cos(math.tau * i / (2 * n)), (r - depth * (i % 2)) * math.sin(math.tau * i / (2 * n)), z)) for i in range(2 * n)] for z in (0, h)]
    bm.faces.new(V[1])
    bm.faces.new(V[0][::-1])

    for i in range(2 * n):
        j = (i + 1) % (2 * n)
        bm.faces.new((V[0][i], V[0][j], V[1][j], V[1][i]))

    o = new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 25)
    return place(o, M)


def eyepiece(tag, M, mat, chrome, rubber, s=1.0):
    """접안렌즈. +Z가 눈 쪽"""
    return [turn(f"{tag}a", [(0, -0.020 * s), (0.0155 * s, -0.020 * s), (0.0155 * s, 0.004 * s), (0, 0.004 * s)], chrome, M, 32),
            turn(f"{tag}b", [(0, 0.003 * s), (0.0185 * s, 0.003 * s), (0.0205 * s, 0.006 * s), (0.0205 * s, 0.032 * s), (0.0180 * s, 0.040 * s), (0, 0.040 * s)], mat, M, 32),
            turn(f"{tag}c", [(0.0120 * s, 0.038 * s), (0.0180 * s, 0.039 * s), (0.0195 * s, 0.050 * s), (0.0178 * s, 0.051 * s), (0.0150 * s, 0.043 * s), (0.0120 * s, 0.042 * s)], rubber, M, 32),
            turn(f"{tag}d", [(0, 0.0405 * s), (0.0125 * s, 0.0405 * s), (0.0090 * s, 0.0420 * s), (0, 0.0425 * s)], bpy.data.materials["P_Tel_lens"], M, 24)]


def finder(tag, M, r, L, mat, chrome, hood=1.18):
    """작은 파인더 망원경. +Z가 앞"""
    lens = bpy.data.materials["P_Tel_lens"]
    out = [turn(f"{tag}t", [(0, -L * 0.42), (r * 0.62, -L * 0.42), (r * 0.62, L * 0.10), (r, L * 0.20), (r, L * 0.40), (r * hood, L * 0.41), (r * hood, L * 0.58), (r * hood * 0.90, L * 0.58), (r * hood * 0.90, L * 0.44), (0, L * 0.44)], mat, M, 32),
           turn(f"{tag}l", [(0, L * 0.430), (r * hood * 0.89, L * 0.430), (r * 0.6, L * 0.452), (0, L * 0.460)], lens, M, 28),
           turn(f"{tag}e", [(0, -L * 0.54), (r * 0.55, -L * 0.54), (r * 0.72, -L * 0.52), (r * 0.72, -L * 0.41), (0, -L * 0.41)], mat, M, 28)]
    out += [turn(f"{tag}r{i}", [(r * 0.60, z - 0.006), (r * 1.25, z - 0.006), (r * 1.25, z + 0.006), (r * 0.60, z + 0.006)], mat, M, 32, 30) for i, z in enumerate((-L * 0.26, L * 0.05))]

    for i, z in enumerate((-L * 0.26, L * 0.05)):
        for a in (90, 210, 330):
            out.append(place(cyl(f"{tag}s{i}{a}", 0.0022, 0.0022, r * 0.9, (r * 1.30, 0, z), chrome, "X", 10), M @ RZ(a)))

    return out


def mats(tag, **kw):
    n = f"P_Tel{tag}_"
    M = dict(black=fm.pbr(n + "black", "plastic", (0.018, 0.018, 0.020), rough=0.42, wear=0.12, grime=0.3, edge=0.0010),
             dark=fm.pbr(n + "dark", "painted", (0.026, 0.027, 0.030), color2=(0.30, 0.30, 0.31), rough=0.34, wear=0.25, grime=0.35, edge=0.0010),
             chrome=fm.pbr(n + "chrome", "metal", (0.740, 0.735, 0.725), rough=0.14, wear=0.08, grime=0.25, edge=0.0006),
             rubber=fm.pbr(n + "rubber", "rubber", (0.017, 0.017, 0.018), rough=0.80, wear=0.0, grime=0.25, edge=0.0010),
             lens=fm.pbr("P_Tel_lens", "ceramic", (0.020, 0.032, 0.050), rough=0.04, wear=0.0, grime=0.0, edge=0.0002),
             white=fm.pbr(n + "white", "painted", (0.62, 0.62, 0.60), color2=(0.45, 0.45, 0.45), rough=0.35, wear=0.05, grime=0.1, edge=0.0005))
    M.update({key: fm.pbr(n + key, *a, **b) for key, (a, b) in kw.items()})
    return M


# ------------------------------------------------------------------ 촬영 카메라
#카메라는 +Z를 관측자 쪽(뒤), +Y를 위, +X를 관측자가 본 오른쪽으로 만든 뒤 OUT으로 조각 좌표(정면 -Y가 하늘 쪽)로 돌림
OUT = RX(-90) @ RZ(180)
#냉각 카메라의 (반지름, 앞면 z, 길이)와 2단계 송신기 자리. 촬영 카메라와 방송 중 표시가 함께 씀
CAM_BODY = dict(T2=(0.0430, 0.0250, 0.0840), T3=(0.0480, 0.0440, 0.0980))
TUBE_R2 = 0.1150                                         #2단계 경통 반지름
SENDER_T2 = RZ(24) @ T((0, TUBE_R2 + 0.0010, -0.190))      #경통 뒤쪽 윗면. +X가 파인더 쪽이라 반대로 기울임
CAM_LITE = 0.55                                          #방송 화면에 잡히지 않으므로 형태를 줄임(사용자 결정). 1인칭으로 옆에 섰을 때만 보임


def cam_mats(tag, color, color2=(0.40, 0.40, 0.41)):
    n = f"P_Tel{tag}_"
    return dict(shell=fm.pbr(n + "cshell", "painted", (0.022, 0.022, 0.024), color2=(0.26, 0.26, 0.27), rough=0.40, wear=0.12, grime=0.25, edge=0.0006),
                rub=fm.pbr(n + "crub", "rubber", (0.016, 0.016, 0.017), rough=0.82, wear=0.0, grime=0.25, edge=0.0006),
                metal=fm.pbr(n + "cmetal", "metal", (0.690, 0.690, 0.685), rough=0.20, wear=0.10, grime=0.25, edge=0.0004),
                paint=fm.pbr(n + "cpaint", "painted", color, color2=color2, rough=0.26, wear=0.08, grime=0.2, edge=0.0006),
                glass=bpy.data.materials["P_Tel_lens"])


def cable(name, pts, r, mat, n=7):
    return tube(name, smooth_path(pts, n if LITE >= 1.0 else 4), r, mat, 2 if LITE >= 1.0 else 1)


def sender(tag, M, C, w=0.040, h=0.018, d=0.028, ant=0.046):
    """영상을 보내는 무선 송신기. 바닥 가운데가 원점, +Y가 위"""
    out = [box(f"{tag}b", (-w / 2, 0, -d / 2), (w / 2, h, d / 2), C["shell"], 0.0025, 2), box(f"{tag}t", (-w * 0.36, h - 0.0006, -d * 0.34), (w * 0.36, h + 0.0008, d * 0.34), C["paint"], 0.0006),
           cyl(f"{tag}l", 0.0016, 0.0016, 0.0012, (w * 0.34, h * 0.62, d / 2 + 0.0004), C["metal"], "Z", 12)]

    for s in (-1, 1):                                    #접히는 안테나 둘
        A = T((s * w * 0.40, h * 0.55, -d / 2 - 0.003)) @ RZ(-12 * s)
        out += [place(cyl(f"{tag}h{s}", 0.0036, 0.0036, 0.007, (0, 0, 0), C["metal"], "Z", 16, 0.0006), A), place(cyl(f"{tag}a{s}", 0.0022, 0.0030, ant, (0, ant / 2, 0), C["rub"], "Y", 14, 0.0008), A)]

    return [place(o, M) for o in out]


def mirrorless(tag, z, C):
    """렌즈를 뺀 미러리스 카메라. z는 렌즈 마운트 앞면"""
    s, r, m, p = C["shell"], C["rub"], C["metal"], C["paint"]
    out = [slab(f"{tag}body", 0.116, 0.066, z + 0.002, z + 0.034, 0.010, s, 0.0025, 3, 6), slab(f"{tag}skin", 0.1172, 0.042, z + 0.0030, z + 0.0328, 0.006, r, 0.0015, 2, 4),
           turn(f"{tag}mnt", [(0, z), (0.0290, z), (0.0305, z + 0.0015), (0.0305, z + 0.0040), (0, z + 0.0040)], m, None, 48),
           #손잡이, 윗판, 뷰파인더 머리
           box(f"{tag}grip", (0.0335, -0.0325, z - 0.018), (0.0600, 0.0290, z + 0.010), r, 0.0085, 4), box(f"{tag}top", (-0.0565, 0.0300, z + 0.0035), (0.0565, 0.0362, z + 0.0325), p, 0.0025, 2),
           box(f"{tag}hump", (-0.0185, 0.0300, z - 0.002), (0.0185, 0.0525, z + 0.036), s, 0.0060, 3), box(f"{tag}shoe", (-0.0100, 0.0520, z + 0.006), (0.0100, 0.0540, z + 0.027), m, 0.0005),
           box(f"{tag}eye", (-0.0150, 0.0345, z + 0.035), (0.0150, 0.0510, z + 0.043), r, 0.0035, 3), box(f"{tag}eyel", (-0.0095, 0.0385, z + 0.0425), (0.0095, 0.0470, z + 0.0434), C["glass"], 0.0003),
           #다이얼과 셔터
           ring_teeth(f"{tag}d0", 0.0102, 0.0068, 22, 0.0005, s, T((0.0330, 0.0360, z + 0.018)) @ RX(-90)), cyl(f"{tag}d0c", 0.0080, 0.0080, 0.0006, (0.0330, 0.0430, z + 0.018), m, "Y", 28),
           ring_teeth(f"{tag}d1", 0.0072, 0.0050, 18, 0.0005, s, T((0.0500, 0.0360, z + 0.025)) @ RX(-90)), ring_teeth(f"{tag}d2", 0.0088, 0.0055, 20, 0.0005, s, T((-0.0420, 0.0360, z + 0.018)) @ RX(-90)),
           cyl(f"{tag}sh0", 0.0075, 0.0070, 0.0040, (0.0470, 0.0300, z - 0.008), s, "Y", 24, 0.0006), cyl(f"{tag}sh1", 0.0046, 0.0046, 0.0050, (0.0470, 0.0310, z - 0.008), m, "Y", 20, 0.0006),
           #뒷면: 화면, 엄지 받침, 버튼
           box(f"{tag}lcd", (-0.0480, -0.0275, z + 0.033), (0.0240, 0.0260, z + 0.0382), s, 0.0018, 2), box(f"{tag}lcdg", (-0.0440, -0.0235, z + 0.0380), (0.0200, 0.0220, z + 0.0386), C["glass"], 0.0003),
           box(f"{tag}thumb", (0.0330, 0.0110, z + 0.032), (0.0555, 0.0270, z + 0.0370), r, 0.0020, 2), cyl(f"{tag}pad", 0.0105, 0.0105, 0.0030, (0.0405, -0.0060, z + 0.0350), s, "Z", 32, 0.0007), cyl(f"{tag}padc", 0.0042, 0.0042, 0.0036, (0.0405, -0.0060, z + 0.0354), m, "Z", 20, 0.0005)]
    out += [cyl(f"{tag}bt{i}", 0.0026, 0.0026, 0.0026, (x, y, z + 0.0348), s, "Z", 14, 0.0004) for i, (x, y) in enumerate(((0.0300, 0.0065), (0.0510, 0.0055), (0.0300, -0.0215), (0.0510, -0.0215)))]

    for q in (-1, 1):                                    #끈 고리
        out.append(turn(f"{tag}lug{q}", [(0.0024, -0.0008), (0.0040, -0.0008), (0.0040, 0.0008), (0.0024, 0.0008)], m, T((q * 0.0605, 0.0255, z + 0.017)) @ RX(90), 18, 60))

    return out


def cooled(tag, z, R, L, C, ports=(0.0, -1.0)):
    """냉각식 천체 카메라. z는 앞면(기울기 조절판)이 놓이는 자리, L은 뒤 덮개까지의 길이. 뒤에 냉각 팬"""
    s, m, p, r = C["shell"], C["metal"], C["paint"], C["rub"]
    e = z + L
    f0, f1 = z + 0.36 * L, z + 0.72 * L                  #방열 골 구간
    n = 8
    fins = []

    for i in range(n):
        a = f0 + (f1 - f0) * i / n
        w = (f1 - f0) / n
        fins += [(R, a), (R, a + w * 0.55), (R - 0.0045, a + w * 0.55), (R - 0.0045, a + w)]

    out = [turn(f"{tag}tilt", [(0, z), (R * 0.80, z), (R * 0.82, z + 0.001), (R * 0.82, z + 0.0055), (0, z + 0.0055)], m, None, 48),
           turn(f"{tag}body", [(0, z + 0.0065), (R * 0.84, z + 0.0065), (R - 0.0015, z + 0.0125), (R, z + 0.0145)] + fins + [(R, f1), (R, e - 0.003), (R - 0.003, e), (R * 0.72, e), (R * 0.72, e - 0.007), (0, e - 0.007)], p, None, 48, 30),
           turn(f"{tag}band", [(R - 0.001, z + 0.018), (R + 0.0008, z + 0.0185), (R + 0.0008, z + 0.0225), (R - 0.001, z + 0.023)], m, None, 48),
           turn(f"{tag}rear", [(R - 0.0005, e - 0.016), (R + 0.0009, e - 0.0155), (R + 0.0009, e - 0.0045), (R - 0.0005, e - 0.004)], s, None, 48),
           cyl(f"{tag}hub", R * 0.22, R * 0.22, 0.005, (0, 0, e - 0.0045), s, "Z", 28, 0.0008)]
    out += [place(cyl(f"{tag}ts{i}", 0.0024, 0.0024, 0.008, (R * 0.70, 0, z - 0.0005), m, "Z", 14, 0.0004), RZ(120 * i + 30)) for i in range(3)]

    for i in range(7):                                   #팬 날개
        out.append(place(box(f"{tag}bl{i}", (R * 0.19, -0.0065, -0.0004), (R * 0.69, 0.0065, 0.0004), s), RZ(360 / 7 * i) @ T((0, 0, e - 0.0046)) @ RX(24)))

    for i, q in enumerate((0.34, 0.50, 0.66)):           #팬 망
        out.append(turn(f"{tag}g{i}", [(R * q - 0.0009, e - 0.0012), (R * q + 0.0009, e - 0.0012), (R * q + 0.0009, e + 0.0004), (R * q - 0.0009, e + 0.0004)], m, None, 32, 60))

    out += [place(box(f"{tag}gs{i}", (0, -0.0009, e - 0.0016), (R * 0.74, 0.0009, e), m), RZ(120 * i + 90)) for i in range(3)]
    out += [place(cyl(f"{tag}rs{i}", 0.0019, 0.0019, 0.0016, (R * 0.84, 0, e + 0.0002), m, "Z", 12), RZ(90 * i + 45)) for i in range(4)]
    return out


def plug(tag, P, a, C, w=0.011, h=0.0065, L=0.017):
    """카메라 옆면(각도 a, 도)에 꽂힌 플러그. P는 옆면의 (반지름, z). 전선이 시작되는 점도 돌려줌"""
    A = RZ(a) @ T((P[0], 0, P[1]))
    out = [place(box(f"{tag}s", (-0.0025, -w * 0.62, -h * 0.80), (0.0015, w * 0.62, h * 0.80), C["shell"], 0.0006), A), place(box(f"{tag}p", (0.0010, -w / 2, -h / 2), (L, w / 2, h / 2), C["rub"], 0.0015, 2), A),
           place(cyl(f"{tag}n", 0.0030, 0.0024, 0.006, (L + 0.002, 0, 0), C["rub"], "X", 14), A)]
    return out, [A @ Vector((L + q, 0, 0)) for q in (0.002, 0.012)]


def live_panel(name, M, size, text, mat):
    """글자 판. M의 +Z가 앞면, +Y가 위. UV는 가운데가 0이고 글자 높이가 1 (M_CamLive가 이 좌표로 글자를 그림)"""
    w, h = size[0] / 2, size[1] / 2
    corners = [(-w, -h), (w, -h), (w, h), (-w, h)]
    me = bpy.data.meshes.new(name)
    me.from_pydata([M @ Vector((x, y, 0)) for x, y in corners], [], [(0, 1, 2, 3)])
    uv = me.uv_layers.new(name="UVMap").data

    for i, (x, y) in enumerate(corners):
        uv[i].uv = (x / text, y / text)

    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    return k.assign(o, mat)


def live_sign(M, w, h, d, text, red, live):
    """앞뒤에 LIVE 글자가 있는 등. 바닥 가운데가 원점, +Y가 위"""
    size, mid = (w - 0.005, h - 0.004), T((0, h / 2, 0))
    return [place(box("ts", (-w / 2, 0, -d / 2), (w / 2, h, d / 2), red, 0.0018, 2), M),
            live_panel("tsb", M @ mid @ T((0, 0, d / 2 + 0.0003)), size, text, live), live_panel("tsf", M @ mid @ RY(180) @ T((0, 0, d / 2 + 0.0003)), size, text, live)]


def tally_parts(tag):
    """방송 중에 켜지는 부품과 표시등 가운데. 자리는 make_t1~t3의 카메라 치수에서 옴"""
    red = k.flat("M_CamTally", (0.35, 0.02, 0.01), 0.4, emit=(1.0, 0.04, 0.01), emit_strength=2)
    live = k.flat("M_CamLive", (0.35, 0.02, 0.01), 0.4, emit=(1.0, 0.02, 0.01), emit_strength=1)

    #실제 장비에는 없는 LIVE 등은 방송 중에만 보임 (꺼지면 사라지는 재질)
    sred = k.flat("M_CamSign", (0.35, 0.02, 0.01), 0.4, emit=(1.0, 0.04, 0.01), emit_strength=2)
    slive = k.flat("M_CamSignLive", (0.35, 0.02, 0.01), 0.4, emit=(1.0, 0.02, 0.01), emit_strength=1)

    if tag == "T1":                                      #미러리스: 뒤 화면과 송신기 위의 작은 등
        z = 0.0518
        return [box("tl", (-0.0120, 0.0698, 0.0605), (0.0120, 0.0765, 0.0765), red, 0.0018, 2), live_panel("scr", T((-0.0120, -0.00075, z + 0.0389)), (0.0620, 0.0435), 0.0160, live)], (0, 0.0732, 0.0685)

    R, z, L = CAM_BODY[tag]
    e = z + L
    ring = turn("tr", [(R - 0.0045, e - 0.0010), (R - 0.0045, e + 0.0012), (R + 0.0010, e + 0.0012), (R + 0.0024, e - 0.0002), (R + 0.0024, e - 0.0060), (R - 0.0010, e - 0.0060)], red, None, 48)

    #LIVE 등: 2단계는 경통 위 송신기
    S, neck = SENDER_T2 @ T((0, 0.0225, 0)), []

    if tag == "T3":
        #가이드 카메라 끝의 짧은 목 위. 카메라의 위가 경통 앞쪽이라 고도 45도에서 글자가 가로가 되게 기울임
        S = T((0, 0.1165, 0.0362)) @ RZ(-45) @ T((0, -0.01075, 0))
        neck = [cyl("tn", 0.0045, 0.0045, 0.030, (0, 0.1005, 0.0362), sred, "Y", 16)]

    return [ring] + neck + live_sign(S, 0.0600, 0.0215, 0.0100, 0.0125, sred, slive), S @ Vector((0, 0.0108, 0))


def make_tally(tag, export):
    """SM_Telescope_Tn_Tally. 표시등 가운데(mount 기준, m)도 돌려줌"""
    parts, at = tally_parts(tag)
    o = k.join([place(p, OUT) for p in parts], f"SM_Telescope_{tag}_Tally")
    k.finalize(o, origin="keep")

    if export:
        ck.export_loose(f"Telescope_{tag}", [o])

    return o, OUT @ Vector(at)


def onair_only(tag):
    """Tally만 다시 만들고, 이미 내보낸 카메라 조각에 얹어 찍음"""
    o, at = make_tally(tag, True)
    old = json.load(open(KIT, encoding="utf-8"))[tag]
    pc.save_json(KIT, **{tag: dict(old, sign=k.ue_transform(T(at))["loc"])})
    before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=f"{k.EXPORT_DIR}/Telescope_{tag}/SM_Telescope_{tag}_Camera.fbx")
    cam = [x for x in bpy.data.objects if x not in before and x.type == "MESH"]
    print("ONAIR", tag, "삼각형", sum(len(p.vertices) - 2 for p in o.data.polygons), "카메라", [tuple(round(v * 100, 1) for v in x.dimensions) for x in cam], "등", k.ue_transform(T(at))["loc"])

    for x in cam:
        x.data.materials.clear()
        x.data.materials.append(k.flat("_M_camgray", (0.05, 0.05, 0.055), 0.5))

    for i, d in enumerate(((-0.55, 1.0, 0.45), (0.9, 0.35, 0.35), (0.5, -1.0, 0.4))):
        ck.shot(cam + [o], f"{SHOTS}/{tag.lower()}_onair{i}.png", direction=d, pad=1.15, size=(1100, 850))


def clearance(tag, base, yaw, pieces, zy, H, floor=0.10):
    """장착품을 단 채 고도를 1도씩 올리며 받침과의 최소 거리(m)를 잼. 좌우로 어디를 봐도 닿지 않는 고도만 통과.
    floor보다 먼 것은 재지 않음. pieces: {이름: (메시, 장착 행렬)}"""
    from mathutils.bvhtree import BVHTree
    dg = bpy.context.evaluated_depsgraph_get()
    tree = lambda o: BVHTree.FromObject(o, dg)
    B, Y = tree(base), tree(yaw)
    out = {}

    for name, (o, m) in pieces.items():
        #정점만 보면 넓은 면의 가운데가 빠지므로 면을 1 cm 간격으로 채워 점을 찍음
        pts = [m @ v.co for v in o.data.vertices]

        for f in o.data.polygons:
            v = [m @ o.data.vertices[i].co for i in f.vertices]

            for i in range(1, len(v) - 1):
                a, b, c = v[0], v[i], v[i + 1]
                n = int(max((b - a).length, (c - a).length, (b - c).length) / 0.010)
                pts += [a + (b - a) * (p / n) + (c - a) * (q / n) for p in range(n + 1) for q in range(n + 1 - p)] if n > 1 else []

        row = {}

        for alt in range(-10, 91):
            R = T((0, 0, H)) @ RX(-alt)
            P = [R @ p for p in pts]
            near = min((h[3] for h in (Y.find_nearest(p, floor) for p in P) if h[0] is not None), default=floor)
            low = min(p.z for p in P) + zy

            #Base는 좌우로 도는 동안 스치는 것까지 봄 (삼각대가 120도 대칭)
            if near > 0.004 and low > 0.02:
                for a in range(0, 120, 5):
                    S = T((0, 0, zy)) @ RZ(a)
                    near = min(near, min((h[3] for h in (B.find_nearest(S @ p, floor) for p in P[::3]) if h[0] is not None), default=floor))

            row[alt] = min(near, low)

        out[name] = row

    for name, row in out.items():
        print(f"CLEAR {tag} {name}: " + " ".join(f"{a}:{row[a] * 100:.1f}" for a in range(-10, 91, 5)))
        ok = [a for a in row if row[a] >= 0.012]
        print(f"CLEAR {tag} {name} 1.2cm 이상: {min(ok) if ok else None}..{max(ok) if ok else None}, 막힌 각도 {[a for a in row if a not in ok and ok and min(ok) < a < max(ok)]}")

    return out


def finish(tag, base, yaw, tube_, eye, cam, mount, zy, zp, alt, size, do_bake, info):
    """eye는 경통 좌표(+Z가 앞), cam은 카메라 좌표(+Z가 뒤)로 만든 부품. mount는 Tube 조각 기준 장착 자리"""
    name = f"Telescope_{tag}"
    eye = [place(o, mount.inverted() @ UP) for o in eye]
    cam = [place(o, OUT) for o in cam]
    out = ck.make_kit(name, [(f"{name}_Base", base), (f"{name}_Yaw", yaw), (f"{name}_Tube", tube_), (f"{name}_Eyepiece", eye), (f"{name}_Camera", cam)], "hero", size, do_bake, gap=3.0)
    tally, sign = make_tally(tag, do_bake)
    pc.save_json(KIT, **{tag: dict(sign=k.ue_transform(T(sign))["loc"], yaw=k.ue_transform(T((0, 0, zy)))["loc"], pitch=k.ue_transform(T((0, 0, zp - zy)))["loc"], pitch_axis="Yaw 조각의 X축", mount=k.ue_transform(mount), **info)})

    if "--clear" in sys.argv:
        rows = clearance(tag, out[0], out[1], {"접안부": (out[3], mount), "카메라": (out[4], mount), "방송 중 표시": (tally, mount), "경통 뒤": (out[2], Matrix())}, zy, zp - zy)

        #손으로 적은 고도 한계가 실제로 비는 범위를 넘으면 멈춤. 경통은 축에서 가대와 맞닿아 있어 보지 않음
        for key, part in (("pitch_limit", "카메라"), ("pitch_limit", "방송 중 표시"), ("pitch_limit_eyepiece", "접안부")):
            lo, hi = info[key]
            bad = [a for a in range(lo, hi + 1) if rows[part][a] < 0.012]

            if bad:
                raise SystemExit(f"{tag} {key} {info[key]} {part}: {bad}도에서 받침과 1.2 cm보다 가까움")

            print(f"CLEAR {tag} {key} {info[key]} {part} 통과")

    TM = T((0, 0, zy)) @ RZ(-24) @ T((0, 0, zp - zy)) @ RX(-alt)
    M = [T((0, 0, 0)), T((0, 0, zy)) @ RZ(-24), TM, TM @ mount, TM @ mount, TM @ mount]
    out = list(out) + [tally]
    old = [o.matrix_world.copy() for o in out]

    for o, m in zip(out, M):
        o.matrix_world = m

    out[3].hide_render = True                            #방송 상태: 카메라를 단 모습
    on = [out[i] for i in (0, 1, 2, 4, 5)]
    man = box("_h175", (-1.05, -0.15, 0.0), (-0.75, 0.15, 1.75), k.flat("_M_man", (0.22, 0.24, 0.28), 0.8), 0.05)
    bpy.context.view_layer.update()
    S = f"{SHOTS}/{tag.lower()}"
    ck.shot(on + [man], f"{S}_size.png", direction=(0.75, -1.0, 0.28), pad=1.0, size=(1200, 1200))
    bpy.data.objects.remove(man, do_unlink=True)
    ck.shot(on, f"{S}_back.png", direction=(-0.9, 0.85, 0.45), pad=0.95, size=(1200, 1200))
    ck.shot([out[2]], f"{S}_tube.png", direction=(0.8, -0.5, 0.45), pad=0.9, size=(1400, 1000))
    ck.shot([out[1]], f"{S}_near.png", direction=(1.0, -0.45, 0.30), pad=0.55, size=(1400, 1000))

    #카메라 가까이: 관측자 쪽 두 방향
    R = (TM @ mount).to_3x3()

    for i, d in enumerate(((-0.55, 1.0, 0.45), (0.9, 0.35, 0.35))):
        ck.shot([out[4], tally], f"{S}_cam{i}.png", direction=tuple(R @ Vector(d)), pad=1.25, size=(1400, 1000))

    out[3].hide_render = False
    out[4].hide_render = tally.hide_render = True
    ck.shot([out[3]], f"{S}_eye.png", direction=tuple(R @ Vector((-0.8, 0.7, 0.45))), pad=1.8, size=(1200, 900))
    out[4].hide_render = tally.hide_render = False

    for o, m in zip(out, old):
        o.matrix_world = m


# ------------------------------------------------------------------ 1단계
def make_t1(do_bake):
    M = mats("1", cream=(("painted", (0.360, 0.325, 0.250)), dict(color2=(0.35, 0.33, 0.30), rough=0.28, wear=0.10, grime=0.3, edge=0.0008)),
             alu=(("metal", (0.560, 0.565, 0.575)), dict(rough=0.32, wear=0.15, grime=0.35, edge=0.0008)))
    HUB, FOOT, ZP = 1.000, 0.470, 1.235
    #삼각대: 두 줄기 윗다리 + 뽑아 쓰는 아랫다리
    base = [turn("hub", [(0, HUB - 0.050), (0.030, HUB - 0.050), (0.046, HUB - 0.040), (0.052, HUB - 0.012), (0.052, HUB), (0, HUB)], M["black"]),
            cyl("post", 0.0135, 0.0135, 0.320, (0, 0, HUB - 0.200), M["alu"], "Z", 28)]

    for i in range(3):
        R = RZ(120 * i + 90)
        A = lambda v: R @ Vector(v)
        top, foot = Vector((0.050, 0, HUB - 0.022)), Vector((FOOT, 0, 0.012))
        d = (foot - top)
        at = lambda t: top + d * t
        side = Vector((0, 0.0165, 0))
        base.append(place(box(f"ear{i}", (0.030, -0.028, HUB - 0.046), (0.064, 0.028, HUB - 0.004), M["black"], 0.004, 2), R))
        base.append(place(cyl(f"earb{i}", 0.0045, 0.0045, 0.068, (0.053, 0, HUB - 0.022), M["chrome"], "Y", 16, 0.001), R))

        for s in (-1, 1):
            base.append(rod(f"up{i}{s}", A(at(0.005) + side * s), A(at(0.56) + side * s), 0.0085, M["alu"], 18))

        base.append(rod(f"low{i}", A(at(0.40)), A(at(0.985)), 0.0095, M["alu"], 18))
        q = d.normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()

        for t, h in ((0.555, 0.050), (0.385, 0.026)):    #다리를 조이는 뭉치
            base.append(place(box(f"cl{i}{t}", (-0.0135, -0.0290, -h / 2), (0.0135, 0.0290, h / 2), M["black"], 0.004, 2), R @ T(at(t)) @ q))

        base.append(place(cyl(f"wing{i}", 0.0100, 0.0085, 0.020, (0.0235, 0, 0), M["black"], "X", 20, 0.002), R @ T(at(0.555)) @ q))
        base.append(turn(f"foot{i}", [(0, 0), (0.0125, 0), (0.0150, 0.004), (0.0140, 0.030), (0.0110, 0.040), (0, 0.040)], M["rubber"], T(A((FOOT, 0, 0)))))
        base.append(rod(f"br{i}", A((0.020, 0, 0.640)), A(at(0.420) + Vector((-0.010, 0, 0))), 0.0045, M["alu"], 12))

    #접안렌즈 쟁반
    ZT = 0.640
    base.append(turn("tray", [(0, ZT), (0.095, ZT), (0.102, ZT + 0.004), (0.104, ZT + 0.014), (0.1015, ZT + 0.014), (0.0990, ZT + 0.0060), (0.094, ZT + 0.0035), (0, ZT + 0.0035)], M["black"]))
    base += eyepiece("spare0", T((0.052, 0.022, ZT + 0.0216)), M["black"], M["chrome"], M["rubber"], 0.92)
    base += eyepiece("spare1", T((-0.045, 0.040, ZT + 0.0192)), M["black"], M["chrome"], M["rubber"], 0.80)
    #가대: 도는 머리와 U자 팔
    zy = HUB + 0.001
    yaw = [turn("azi", [(0, 0), (0.040, 0), (0.044, 0.004), (0.044, 0.018), (0.034, 0.026), (0, 0.026)], M["black"]),
           turn("azic", [(0.0435, 0.008), (0.0455, 0.009), (0.0455, 0.013), (0.0435, 0.014)], M["alu"])]
    H = ZP - zy
    AX = 0.056
    prof = [(-AX - 0.008, H + 0.022), (-AX - 0.008, 0.060), (-0.040, 0.022), (0.040, 0.022), (AX + 0.008, 0.060), (AX + 0.008, H + 0.022), (AX - 0.003, H + 0.022), (AX - 0.003, 0.068), (0.034, 0.036), (-0.034, 0.036), (-AX + 0.003, 0.068), (-AX + 0.003, H + 0.022)]
    bm = bmesh.new()
    a, b = [[bm.verts.new((x, y, z)) for x, z in prof] for y in (-0.018, 0.018)]
    bm.faces.new(a)
    bm.faces.new(b[::-1])

    for i in range(len(prof)):
        j = (i + 1) % len(prof)
        bm.faces.new((a[i], b[i], b[j], a[j]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj("yoke", bm)
    k.assign(o, M["black"])
    k.bevel(o, 0.004, 3)
    yaw.append(o)

    for s in (-1, 1):                                    #고도 조임 손잡이
        yaw.append(ring_teeth(f"kn{s}", 0.0165, 0.016, 12, 0.0014, M["black"], T((s * (AX + 0.0080), 0, H)) @ RY(90 * s)))
        yaw.append(cyl(f"knc{s}", 0.0100, 0.0100, 0.002, (s * (AX + 0.0247), 0, H), M["alu"], "X", 24, 0.0006))

    #방위 미세 조절 손잡이. 경통이 올라가면 뒤쪽이 내려오므로 옆으로 뺌
    yaw += [rod("slow", (0.036, 0.0, 0.0125), (0.104, 0.0, 0.0125), 0.0032, M["chrome"], 12), ring_teeth("slowk", 0.0105, 0.026, 12, 0.001, M["black"], T((0.100, 0.0, 0.0125)) @ RY(90))]
    #경통 (+Z가 앞)
    R = 0.0385
    t = [turn("tube", [(0, -0.300), (R, -0.300), (R, 0.300), (0, 0.300)], M["cream"], None, 64),
         turn("dew", [(R - 0.002, 0.285), (0.0470, 0.285), (0.0485, 0.288), (0.0485, 0.402), (0.0470, 0.405), (0.0445, 0.405), (0.0445, 0.312), (R - 0.002, 0.312)], M["cream"], None, 64),
         turn("dewr", [(0.0470, 0.384), (0.0497, 0.385), (0.0497, 0.407), (0.0440, 0.407), (0.0440, 0.385)], M["black"], None, 64),
         turn("cell", [(0.0350, 0.308), (0.0446, 0.308), (0.0446, 0.324), (0.0372, 0.324), (0.0350, 0.318)], M["black"], None, 56),
         turn("obj", [(0, 0.3080), (0.0360, 0.3080), (0.0360, 0.3150), (0.0240, 0.3192), (0.0120, 0.3212), (0, 0.3218)], M["lens"], None, 56),
         turn("trim", [(R - 0.001, 0.274), (R + 0.0022, 0.275), (R + 0.0022, 0.284), (R - 0.001, 0.285)], M["alu"], None, 64),
         turn("back", [(0, -0.345), (0.0270, -0.345), (0.0290, -0.340), (0.0320, -0.322), (0.0405, -0.312), (0.0405, -0.294), (R - 0.001, -0.292), (0, -0.292)], M["black"], None, 56),
         turn("draw", [(0, -0.392), (0.0205, -0.392), (0.0205, -0.340), (0, -0.340)], M["chrome"], None, 40),
         turn("clampr", [(0, -0.408), (0.0215, -0.408), (0.0240, -0.405), (0.0240, -0.392), (0.0215, -0.388), (0, -0.388)], M["black"], None, 40)]
    t.append(box("fbody", (-0.017, -0.046, -0.338), (0.017, -0.020, -0.302), M["black"], 0.004, 2))
    t.append(cyl("faxle", 0.0030, 0.0030, 0.086, (0, -0.036, -0.320), M["chrome"], "X", 12))

    for s in (-1, 1):
        t.append(ring_teeth(f"fk{s}", 0.0150, 0.013, 16, 0.0010, M["black"], T((s * 0.0290, -0.036, -0.320)) @ RY(90 * s)))

    #접안부 조각: 대각 프리즘과 접안렌즈. 접안렌즈는 위(모델 +Y)를 봄
    Z0 = -0.434
    e = [turn("dgin", [(0, -0.018), (0.0150, -0.018), (0.0150, 0.032), (0, 0.032)], M["chrome"], T((0, 0, Z0 + 0.018)), 32)]
    bm = bmesh.new()
    pr = [(0.021, 0.022), (-0.017, 0.022), (-0.020, 0.018), (-0.020, 0.008), (0.010, -0.022), (0.018, -0.022), (0.021, -0.019)]  #(y, z)
    a, b = [[bm.verts.new((x, y, Z0 + z)) for y, z in pr] for x in (-0.0175, 0.0175)]
    bm.faces.new(a)
    bm.faces.new(b[::-1])

    for i in range(len(pr)):
        j = (i + 1) % len(pr)
        bm.faces.new((a[i], b[i], b[j], a[j]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj("prism", bm)
    k.assign(o, M["black"])
    k.bevel(o, 0.002, 2)
    e.append(o)
    e.append(turn("dgout", [(0, 0), (0.0195, 0), (0.0195, 0.014), (0.0180, 0.016), (0, 0.016)], M["black"], T((0, 0.020, Z0)) @ RX(-90), 32))
    e += eyepiece("ep", T((0, 0.050, Z0)) @ RX(-90), M["black"], M["chrome"], M["rubber"], 0.95)
    #레드닷 파인더
    t += [box("rdb", (-0.012, R - 0.001, -0.215), (0.012, R + 0.012, -0.135), M["black"], 0.002, 2), box("rdc", (-0.0145, R + 0.010, -0.222), (0.0145, R + 0.030, -0.172), M["black"], 0.004, 2),
          box("rdf0", (-0.0165, R + 0.010, -0.146), (-0.0140, R + 0.043, -0.140), M["black"], 0.0008), box("rdf1", (0.0140, R + 0.010, -0.146), (0.0165, R + 0.043, -0.140), M["black"], 0.0008),
          box("rdf2", (-0.0165, R + 0.0405, -0.146), (0.0165, R + 0.0435, -0.140), M["black"], 0.0008), box("rdl", (-0.0145, R + 0.010, -0.1440), (0.0145, R + 0.041, -0.1420), M["lens"], 0.0002)]
    #경통 밴드와 고도축
    for z in (-0.060, 0.060):
        t += [turn(f"band{z}", [(R - 0.001, z - 0.010), (R + 0.0050, z - 0.010), (R + 0.0062, z - 0.008), (R + 0.0062, z + 0.008), (R + 0.0050, z + 0.010), (R - 0.001, z + 0.010)], M["black"], None, 56),
              box(f"bandk{z}", (-0.007, R + 0.004, z - 0.006), (0.007, R + 0.016, z + 0.006), M["black"], 0.0015), cyl(f"bands{z}", 0.0050, 0.0050, 0.016, (0.0135, R + 0.0105, z), M["chrome"], "X", 14, 0.001)]

    for s in (-1, 1):
        t += [box(f"rail{s}", (min(s * (R - 0.004), s * (R + 0.011)), -0.011, -0.070), (max(s * (R - 0.004), s * (R + 0.011)), 0.011, 0.070), M["black"], 0.002, 2), cyl(f"piv{s}", 0.012, 0.012, 0.006, (s * (R + 0.0125), 0, 0), M["chrome"], "X", 24)]

    t = [place(o, UP) for o in t]
    #카메라 조각: 접안렌즈 자리에 꽂는 통, 연장통, T링, 렌즈를 뺀 미러리스 카메라
    lite(CAM_LITE)
    C = cam_mats("1", (0.300, 0.300, 0.305), (0.60, 0.60, 0.60))
    c = [turn("cnose", [(0, -0.022), (0.0148, -0.022), (0.0155, -0.021), (0.0155, 0.001), (0, 0.001)], C["metal"], None, 36), ring_teeth("cgrip", 0.0225, 0.0100, 30, 0.0006, C["shell"], T((0, 0, 0.0004))),
         turn("cext", [(0, 0.0102), (0.0205, 0.0102), (0.0205, 0.0125), (0.0185, 0.0140), (0.0185, 0.0360), (0.0215, 0.0375), (0.0215, 0.0410), (0, 0.0410)], C["shell"], None, 40),
         turn("cextr", [(0.0180, 0.0185), (0.0192, 0.0190), (0.0192, 0.0215), (0.0180, 0.0220)], C["metal"], None, 40),
         turn("ctr", [(0, 0.0408), (0.0225, 0.0408), (0.0285, 0.0465), (0.0298, 0.0475), (0.0298, 0.0520), (0, 0.0520)], C["metal"], None, 48)]
    c += mirrorless("mc", 0.0518, C) + sender("ms", T((0, 0.0538, 0.0685)), C, 0.036, 0.016, 0.026, 0.040)
    c += [box("cplug", (-0.0660, 0.0010, 0.0640), (-0.0570, 0.0120, 0.0705), C["rub"], 0.0015, 2),
          cable("ccab", [(-0.0650, 0.0065, 0.0672), (-0.0770, 0.0080, 0.0672), (-0.0830, 0.0260, 0.0660), (-0.0700, 0.0560, 0.0655), (-0.0420, 0.0680, 0.0670), (-0.0170, 0.0620, 0.0685)], 0.0017, C["rub"])]
    mount = T((0, 0.408, 0))
    lite(1.0)
    finish("T1", base, yaw, t, e, c, mount, zy, ZP, 38, 2048, do_bake,
           dict(aperture_mm=70, pitch_limit=[-5, 62], pitch_limit_eyepiece=[-5, 62], eyepiece=k.ue_transform(UP @ T((0, 0.098, Z0)))["loc"], lens=k.ue_transform(UP @ T((0, 0, 0.408)))["loc"]))


# ------------------------------------------------------------------ 2단계
def make_t2(do_bake):
    M = mats("2", navy=(("painted", (0.012, 0.026, 0.060)), dict(color2=(0.30, 0.31, 0.33), rough=0.24, wear=0.08, grime=0.25, edge=0.0010)),
             steel=(("metal", (0.600, 0.600, 0.605)), dict(rough=0.22, wear=0.12, grime=0.35, edge=0.0008)))
    HUB, FOOT, ZP = 0.900, 0.440, 1.330
    base = [turn("plate", [(0, HUB - 0.030), (0.090, HUB - 0.030), (0.112, HUB - 0.022), (0.118, HUB - 0.012), (0.118, HUB - 0.003), (0.115, HUB), (0, HUB)], M["dark"], None, 64),
            cyl("rodc", 0.0085, 0.0085, 0.420, (0, 0, HUB - 0.230), M["steel"], "Z", 20)]

    for i in range(3):
        R = RZ(120 * i + 90)
        A = lambda v: R @ Vector(v)
        top, foot = Vector((0.098, 0, HUB - 0.030)), Vector((FOOT, 0, 0.020))
        d = foot - top
        at = lambda t: top + d * t
        q = d.normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
        base += [place(box(f"ear{i}", (0.068, -0.032, HUB - 0.064), (0.116, 0.032, HUB - 0.018), M["dark"], 0.006, 3), R), place(cyl(f"earb{i}", 0.0070, 0.0070, 0.078, (0.098, 0, HUB - 0.040), M["steel"], "Y", 6, 0.001), R),
                 rod(f"up{i}", A(at(0.0)), A(at(0.56)), 0.0255, M["steel"], 32), rod(f"low{i}", A(at(0.50)), A(at(0.98)), 0.0205, M["steel"], 28),
                 place(turn(f"cl{i}", [(0.0200, -0.030), (0.0300, -0.030), (0.0320, -0.026), (0.0320, 0.026), (0.0300, 0.030), (0.0200, 0.030)], M["dark"], None, 32), R @ T(at(0.555)) @ q),
                 place(cyl(f"clk{i}", 0.0060, 0.0060, 0.030, (0, 0.042, 0), M["steel"], "Y", 14), R @ T(at(0.555)) @ q),
                 place(ring_teeth(f"clw{i}", 0.0155, 0.014, 10, 0.0016, M["black"], T((0, 0.050, 0)) @ RX(-90)), R @ T(at(0.555)) @ q),
                 turn(f"foot{i}", [(0, 0), (0.0200, 0), (0.0260, 0.006), (0.0260, 0.022), (0.0235, 0.046), (0, 0.046)], M["rubber"], T(A((FOOT, 0, 0))), 32),
                 #벌림 고정판의 팔
                 place(box(f"spr{i}", (0.020, -0.018, 0.548), (0.205, 0.018, 0.556), M["dark"], 0.003, 2), R)]

        for j in range(2):                               #접안렌즈를 꽂는 구멍 테
            base.append(turn(f"hole{i}{j}", [(0.0105, 0.5555), (0.0150, 0.5555), (0.0150, 0.5600), (0.0105, 0.5600)], M["steel"], R @ T((0.080 + 0.055 * j, 0, 0)), 24))

    base += [turn("spk", [(0, 0.520), (0.012, 0.520), (0.034, 0.528), (0.036, 0.546), (0.030, 0.552), (0, 0.552)], M["black"], None, 28), *eyepiece("spare", T((A := RZ(90) @ Vector((0.080, 0, 0)))) @ T((0, 0, 0.578)), M["black"], M["chrome"], M["rubber"], 1.0)]
    zy = HUB + 0.001
    #구동부: 눈금환을 두른 원통과 위의 납작한 받침
    yaw = [turn("drive", [(0, 0), (0.112, 0), (0.116, 0.004), (0.116, 0.026), (0.128, 0.034), (0.132, 0.042), (0.132, 0.088), (0.126, 0.098), (0.108, 0.104), (0, 0.104)], M["dark"], None, 72),
           turn("scale", [(0.1150, 0.0060), (0.1185, 0.0070), (0.1185, 0.0230), (0.1150, 0.0240)], M["steel"], None, 72),
           turn("stripe", [(0.1315, 0.0600), (0.1332, 0.0610), (0.1332, 0.0660), (0.1315, 0.0670)], M["steel"], None, 72)]

    for i in range(72):                                  #방위 눈금
        h = 0.0095 if i % 6 == 0 else 0.0055
        yaw.append(place(box(f"tk{i}", (0.1182, -0.0005, 0.0070), (0.1189, 0.0005, 0.0070 + h), M["black"]), RZ(5 * i)))

    #제어 단자판
    yaw += [box("panel", (-0.045, 0.1245, 0.046), (0.045, 0.1345, 0.084), M["black"], 0.003, 2)]
    yaw += [cyl(f"port{i}", 0.0055, 0.0055, 0.004, (-0.030 + 0.020 * i, 0.1355, 0.065), M["steel"] if i % 2 else M["rubber"], "Y", 18, 0.0006) for i in range(4)]
    H, AX = ZP - zy, 0.160    #뒤쪽 셀(반지름 0.1255)이 팔 사이로 지나감

    def arm(s):
        """포크 팔: 아래가 넓고 위로 좁아지는 둥근 판"""
        prof = [(-0.070, 0.088), (0.070, 0.088), (0.074, 0.130), (0.064, 0.240), (0.055, H - 0.030)]
        prof += [(0.055 * math.cos(math.radians(a)), H + 0.055 * math.sin(math.radians(a))) for a in range(0, 181, 15)] + [(-0.055, H - 0.030), (-0.064, 0.240), (-0.074, 0.130)]
        bm = bmesh.new()
        off = lambda z: 0.040 * max(0.0, 1 - (z - 0.088) / 0.08) ** 2
        a, b = [[bm.verts.new((s * (x - off(z)), y, z)) for y, z in prof] for x in (AX - 0.020, AX + 0.026)]

        for row in ([0, 1, 2, 20], [20, 2, 3, 19], [19, 3, 4, 18], list(range(4, 19))):    #통째로 삼각분할하면 안쪽 면이 비스듬해져 경통과 닿음
            bm.faces.new([a[i] for i in row])
            bm.faces.new([b[i] for i in row[::-1]])

        for i in range(len(prof)):
            j = (i + 1) % len(prof)
            bm.faces.new((a[i], b[i], b[j], a[j]))

        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) > 4])
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        o = new_obj(f"arm{s}", bm)
        k.assign(o, M["dark"])
        k.bevel(o, 0.007, 3, angle=35)
        return o

    for s in (-1, 1):
        S = T((s * (AX + 0.0258), 0, H)) @ RY(90 * s)
        yaw += [arm(s), turn(f"cap{s}", [(0, 0), (0.046, 0), (0.046, 0.004), (0.042, 0.007), (0, 0.007)], M["steel"], S, 48), turn(f"capi{s}", [(0, 0.006), (0.032, 0.006), (0.032, 0.0085), (0, 0.0085)], M["dark"], S, 40)]

    yaw.append(ring_teeth("altk", 0.0240, 0.018, 14, 0.0018, M["black"], T((AX + 0.0340, 0, H)) @ RY(90)))
    #손잡이와 핸드 컨트롤러
    x = -(AX + 0.026)
    yaw.append(tube("grip", smooth_path([(x + 0.004, -0.004, 0.190), (x - 0.034, -0.004, 0.200), (x - 0.038, -0.004, 0.250), (x - 0.034, -0.004, 0.300), (x + 0.004, -0.004, 0.310)], 6), 0.0085, M["rubber"], 4))
    hc = [slab("hc", 0.062, 0.024, -0.080, 0.080, 0.010, M["black"], 0.003, 3, 6), box("lcd", (-0.022, -0.0135, 0.030), (0.022, -0.0110, 0.062), M["lens"], 0.0008)]
    hc += [box(f"key{i}{j}", (-0.0205 + 0.0155 * i, -0.0142, -0.062 + 0.0165 * j), (-0.0105 + 0.0155 * i, -0.0110, -0.0515 + 0.0165 * j), M["white"] if (i, j) != (1, 4) else M["steel"], 0.001) for i in range(3) for j in range(5)]
    HM = T((AX + 0.050, -0.052, 0.250)) @ RZ(78) @ RX(-8)
    yaw += [place(o, HM) for o in hc] + [place(box("hold", (-0.035, 0.010, -0.040), (0.035, 0.020, 0.030), M["dark"], 0.003, 2), HM)]
    coil = [(AX + 0.052, -0.050, 0.165)]
    line = smooth_path([(AX + 0.052, -0.050, 0.168), (AX + 0.056, -0.030, 0.110), (AX + 0.050, 0.040, 0.050), (0.120, 0.110, 0.050), (0.030, 0.142, 0.065)], 26)

    for i, p in enumerate(line):                         #꼬인 전선
        t = (line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)]).normalized()
        u = t.orthogonal().normalized()
        w = t.cross(u)
        a = i * 1.15
        r = 0.0062 * min(1.0, i / 8, (len(line) - 1 - i) / 8)
        coil.append(p + u * r * math.cos(a) + w * r * math.sin(a))

    coil.append((0.030, 0.136, 0.065))
    yaw.append(tube("coil", coil, 0.0020, M["rubber"], 2))
    #경통
    R = TUBE_R2
    t = [turn("tube", [(0, -0.165), (R, -0.165), (R, 0.165), (0, 0.165)], M["navy"], None, 96),
         turn("ringf", [(R - 0.004, 0.158), (R + 0.0085, 0.160), (R + 0.0105, 0.165), (R + 0.0105, 0.192), (R + 0.0070, 0.198), (R - 0.0120, 0.198), (R - 0.0120, 0.186), (R - 0.004, 0.184)], M["dark"], None, 96),
         turn("corr", [(0, 0.1850), (R - 0.0115, 0.1850), (R - 0.0115, 0.1885), (0.050, 0.1900), (0, 0.1900)], M["lens"], None, 72),
         turn("sec", [(0, 0.188), (0.0360, 0.188), (0.0360, 0.203), (0.0320, 0.208), (0, 0.208)], M["dark"], None, 48),
         turn("seck", [(0, 0.2075), (0.0200, 0.2075), (0.0200, 0.2110), (0, 0.2110)], M["steel"], None, 36),
         turn("ringb", [(R - 0.004, -0.158), (R + 0.0085, -0.160), (R + 0.0105, -0.165), (R + 0.0105, -0.190), (R + 0.0020, -0.205), (0.070, -0.222), (0.044, -0.226), (0, -0.226), (0, -0.160)], M["dark"], None, 96),
         #이슬막이
         turn("dew", [(R + 0.0085, 0.178), (R + 0.0125, 0.178), (R + 0.0125, 0.385), (R + 0.0085, 0.385)], M["black"], None, 96),
         turn("dewt", [(R + 0.0070, 0.379), (R + 0.0145, 0.380), (R + 0.0145, 0.389), (R + 0.0070, 0.389)], M["steel"], None, 96),
         #뒤쪽 접속 고리와 초점 손잡이
         turn("vb", [(0, -0.262), (0.0240, -0.262), (0.0250, -0.260), (0.0250, -0.240), (0.0285, -0.238), (0.0285, -0.224), (0, -0.224)], M["steel"], None, 40),
         cyl("fk", 0.0125, 0.0115, 0.034, (0.062, -0.032, -0.232), M["rubber"], "Z", 28, 0.0015)]

    for a in range(8):
        t.append(place(cyl(f"scr{a}", 0.0034, 0.0034, 0.003, (0.0950, 0, -0.2125), M["steel"], "Z", 12), RZ(22.5 + 45 * a)))

    #접안부 조각: 대각 거울과 접안렌즈. 거울 몸통은 45도로 깎인 상자
    Z0 = -0.300
    bm = bmesh.new()
    pr = [(0.030, 0.034), (-0.026, 0.034), (-0.031, 0.028), (-0.031, 0.012), (0.012, -0.034), (0.026, -0.034), (0.030, -0.030)]
    a, b = [[bm.verts.new((x, y, Z0 + z)) for y, z in pr] for x in (-0.0275, 0.0275)]
    bm.faces.new(a)
    bm.faces.new(b[::-1])

    for i in range(len(pr)):
        j = (i + 1) % len(pr)
        bm.faces.new((a[i], b[i], b[j], a[j]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj("diag", bm)
    k.assign(o, M["black"])
    k.bevel(o, 0.003, 3)
    e = [o, turn("dgin", [(0, -0.271), (0.0150, -0.271), (0.0150, -0.254), (0, -0.254)], M["chrome"], None, 32),    #경통 뒤판에 꽂히는 통
         turn("dgout", [(0, 0), (0.0280, 0), (0.0280, 0.018), (0.0255, 0.021), (0, 0.021)], M["steel"], T((0, 0.028, Z0)) @ RX(-90), 36)]
    e += eyepiece("ep", T((0, 0.074, Z0)) @ RX(-90), M["black"], M["chrome"], M["rubber"], 1.45)
    #위 손잡이 봉과 아래 레일
    t += [box("dove", (-0.022, -R - 0.016, -0.170), (0.022, -R + 0.004, 0.170), M["steel"], 0.002, 2)]
    t += [box(f"dv{z}", (-0.017, -R - 0.008, z - 0.012), (0.017, -R + 0.010, z + 0.012), M["dark"], 0.002) for z in (-0.172, 0.172)]
    #파인더 9x50: 왼쪽 위
    FM = RZ(38) @ T((0, R + 0.046, -0.080))
    t += finder("fin", FM, 0.029, 0.230, M["navy"], M["chrome"])
    t += [place(box("finb", (-0.013, R - 0.004, -0.150), (0.013, R + 0.024, -0.058), M["dark"], 0.003, 2), RZ(38))]
    #고도축
    for s in (-1, 1):
        t += [box(f"side{s}", (min(s * (R - 0.012), s * (R + 0.012)), -0.040, -0.075), (max(s * (R - 0.012), s * (R + 0.012)), 0.040, 0.075), M["dark"], 0.005, 3), cyl(f"piv{s}", 0.036, 0.036, 0.022, (s * (R + 0.0205), 0, 0), M["steel"], "X", 40, 0.001)]

    t = [place(o, UP) for o in t]
    #카메라 조각: 접속 고리, 짧은 연장통, 냉각 카메라, 경통 위의 송신기까지 가는 전선
    lite(CAM_LITE)
    C = cam_mats("2", (0.014, 0.034, 0.085), (0.45, 0.46, 0.48))
    RC, ZC, LC = CAM_BODY["T2"]
    c = [ring_teeth("cring", 0.0290, 0.0095, 36, 0.0007, C["metal"], T((0, 0, 0.0002))), turn("cext", [(0, 0.0096), (0.0265, 0.0096), (0.0265, 0.0115), (0.0245, 0.0130), (0.0245, 0.0215), (0.0300, 0.0228), (0.0300, 0.0252), (0, 0.0252)], C["shell"], None, 44)]
    c += cooled("cc", ZC, RC, LC, C)
    HM = SENDER_T2
    c += [place(box("cfoot", (-0.018, -0.0030, -0.012), (0.018, 0.0022, 0.012), C["rub"], 0.001), HM)] + sender("cs", HM @ T((0, 0.0020, 0)), C, 0.052, 0.020, 0.040, 0.050)

    for i, (a, x, r) in enumerate(((118, -0.012, 0.0024), (142, 0.010, 0.0019))):    #전원과 USB
        P, (p0, p1) = plug(f"cp{i}", (RC, ZC + LC * 0.86), a, C)
        q = lambda v: HM @ Vector(v)
        c += P + [cable(f"ccab{i}", [p0, p1, RZ(a - 6) @ Vector((0.078 + 0.006 * i, 0, 0.068)), RZ(112 + 8 * i) @ Vector((0.108, 0, 0.004)), RZ(113 + 3 * i) @ Vector((0.133, 0, -0.060)), RZ(113 + 3 * i) @ Vector((0.133, 0, -0.112)), q((x, 0.012, 0.046)), q((x, 0.012, 0.018))], r, C["rub"])]

    mount = T((0, 0.262, 0))
    lite(1.0)
    finish("T2", base, yaw, t, e, c, mount, zy, ZP, 42, 2048, do_bake,
           dict(aperture_mm=203, pitch_limit=[-5, 59], pitch_limit_eyepiece=[-5, 72], eyepiece=k.ue_transform(UP @ T((0, 0.150, Z0)))["loc"], lens=k.ue_transform(UP @ T((0, 0, 0.392)))["loc"]))


# ------------------------------------------------------------------ 3단계
def make_t3(do_bake):
    M = mats("3", wood=(("wood", (0.092, 0.041, 0.019)), dict(color2=(0.046, 0.019, 0.009), rough=0.26, wear=0.10, grime=0.3, edge=0.0025, axis="Z")),
             woodx=(("wood", (0.092, 0.041, 0.019)), dict(color2=(0.046, 0.019, 0.009), rough=0.26, wear=0.10, grime=0.3, edge=0.0025, axis="X")),
             woody=(("wood", (0.092, 0.041, 0.019)), dict(color2=(0.046, 0.019, 0.009), rough=0.26, wear=0.10, grime=0.3, edge=0.0025, axis="Y")),    #눕힌 경통 쪽 부품의 결
             brass=(("metal", (0.660, 0.440, 0.170)), dict(rough=0.22, wear=0.12, grime=0.5, edge=0.0008)),
             flock=(("rubber", (0.010, 0.010, 0.011)), dict(rough=0.92, wear=0.0, grime=0.0, edge=0.001)),
             mirror=(("metal", (0.86, 0.87, 0.88)), dict(rough=0.03, wear=0.0, grime=0.0, edge=0.0002)))
    ZP, BR = 0.640, 0.285                                #고도축 높이, 반원 베어링 반지름
    #바닥판과 발
    base = [turn("ground", [(0, 0.045), (0.335, 0.045), (0.345, 0.049), (0.345, 0.069), (0.340, 0.073), (0, 0.073)], M["woodx"], None, 72), turn("edge", [(0.3435, 0.053), (0.3480, 0.054), (0.3480, 0.064), (0.3435, 0.065)], M["brass"], None, 72)]

    for i in range(3):
        base.append(turn(f"foot{i}", [(0, 0), (0.030, 0), (0.036, 0.005), (0.036, 0.016), (0.022, 0.026), (0.020, 0.046), (0, 0.046)], M["brass"], RZ(120 * i + 30) @ T((0.260, 0, 0)), 36))

    zy = 0.076
    H = ZP - zy
    #로커 상자: 옆판 윗변은 반원 베어링이 얹히는 오목한 곡선
    IN, TH = 0.262, 0.024
    yaw = [turn("rbase", [(0, 0), (0.322, 0), (0.328, 0.004), (0.328, 0.022), (0.324, 0.026), (0, 0.026)], M["woodx"], None, 72), turn("razi", [(0.3265, 0.0060), (0.3310, 0.0070), (0.3310, 0.0170), (0.3265, 0.0180)], M["brass"], None, 72)]

    for i in range(72):
        h = 0.0080 if i % 6 == 0 else 0.0045
        yaw.append(place(box(f"tk{i}", (0.3306, -0.0007, 0.0080), (0.3314, 0.0007, 0.0080 + h), M["flock"]), RZ(5 * i)))

    def side(s):
        n = 26
        a0 = 48                                          #베어링에 닿는 각도 폭
        arc = [((BR + 0.004) * math.sin(math.radians(a)), H - (BR + 0.004) * math.cos(math.radians(a))) for a in [a0 - 2 * a0 * i / n for i in range(n + 1)]]
        top = arc[0][1] + 0.014
        prof = [(-0.215, 0.024), (0.215, 0.024), (0.232, 0.100), (0.248, top - 0.020), (0.242, top), (arc[0][0] + 0.004, top)] + arc + [(-arc[0][0] - 0.004, top), (-0.242, top), (-0.248, top - 0.020), (-0.232, 0.100)]
        bm = bmesh.new()
        a, b = [[bm.verts.new((s * x, y, z)) for y, z in prof] for x in (IN, IN + TH)]
        bm.faces.new(a)
        bm.faces.new(b[::-1])

        for i in range(len(prof)):
            j = (i + 1) % len(prof)
            bm.faces.new((a[i], b[i], b[j], a[j]))

        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        o = new_obj(f"rside{s}", bm)
        k.assign(o, M["wood"])
        k.bevel(o, 0.003, 2, angle=35)
        return o, top

    for s in (-1, 1):
        o, top = side(s)
        yaw.append(o)
        cx = s * (IN + TH / 2)

        for a in (-40, 40):                              #베어링이 구르는 흰 받침
            yaw.append(place(box(f"pad{s}{a}", (cx - 0.011, -0.020, -0.004), (cx + 0.011, 0.020, 0.0030), M["white"], 0.001), T((0, 0, H)) @ RX(a) @ T((0, 0, -BR - 0.0035))))

        sx = s * (IN + TH)
        yaw.append(place(turn(f"medal{s}", [(0, 0), (0.052, 0), (0.055, 0.0025), (0.055, 0.005), (0.048, 0.008), (0.044, 0.006), (0, 0.006)], M["brass"], None, 56), T((sx, 0, 0.150)) @ RY(90 * s)))

        for i in range(8):                               #별 장식: 여덟 갈래
            L = 0.036 if i % 2 == 0 else 0.022
            bm = bmesh.new()
            v = [bm.verts.new(p) for p in ((0.0055, 0, 0.006), (0, 0.0075 if i % 2 == 0 else 0.005, 0.006), (0, -0.0075 if i % 2 == 0 else -0.005, 0.006), (L, 0, 0.0062), (0.004, 0, 0.0105))]

            for f in ((1, 4, 3), (4, 2, 3), (1, 0, 4), (0, 2, 4)):
                bm.faces.new([v[q] for q in f])

            bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
            o = new_obj(f"star{s}{i}", bm)
            k.assign(o, M["brass"])
            yaw.append(place(o, T((sx, 0, 0.150)) @ RY(90 * s) @ RZ(45 * i)))

    yaw.append(box("rfront", (-IN - 0.002, -0.232, 0.024), (IN + 0.002, -0.210, 0.215), M["woodx"], 0.003, 2))
    yaw.append(box("rback", (-IN - 0.002, 0.210, 0.024), (IN + 0.002, 0.232, 0.130), M["woodx"], 0.003, 2))
    yaw += [box(f"trimf{i}", (-IN + 0.030, -0.2350, z), (IN - 0.030, -0.2310, z + 0.006), M["brass"], 0.001) for i, z in enumerate((0.050, 0.186))]
    #경통 뒤쪽: 거울 상자. +Z가 앞, 고도축이 원점
    B0, B1, BW = -0.330, 0.085, 0.245
    t = []

    for s in (-1, 1):
        t += [box(f"mbx{s}", (min(s * BW, s * (BW - 0.020)), -BW, B0), (max(s * BW, s * (BW - 0.020)), BW, B1), M["woody"], 0.003, 2), box(f"mby{s}", (-BW + 0.019, min(s * BW, s * (BW - 0.020)), B0), (BW - 0.019, max(s * BW, s * (BW - 0.020)), B1), M["woody"], 0.003, 2)]

        for z in (B0 + 0.012, B1 - 0.018):               #상자를 두르는 황동 띠
            t += [box(f"bbx{s}{z}", (min(s * (BW - 0.002), s * (BW + 0.003)), -BW - 0.003, z), (max(s * (BW - 0.002), s * (BW + 0.003)), BW + 0.003, z + 0.008), M["brass"], 0.0008),
                  box(f"bby{s}{z}", (-BW - 0.003, min(s * (BW - 0.002), s * (BW + 0.003)), z), (BW + 0.003, max(s * (BW - 0.002), s * (BW + 0.003)), z + 0.008), M["brass"], 0.0008)]

    t += [box("mback", (-BW + 0.018, -BW + 0.018, B0 + 0.004), (BW - 0.018, BW - 0.018, B0 + 0.020), M["flock"], 0.002),
          turn("cellr", [(0, B0 + 0.018), (0.2100, B0 + 0.018), (0.2100, B0 + 0.040), (0, B0 + 0.040)], M["flock"], None, 72),
          #주경: 살짝 오목한 거울
          turn("mirror", [(0, B0 + 0.0560), (0.080, B0 + 0.0575), (0.140, B0 + 0.0605), (0.2032, B0 + 0.0660), (0.2032, B0 + 0.0380), (0, B0 + 0.0380)], M["mirror"], None, 96),
          turn("mfan", [(0, B0 - 0.006), (0.050, B0 - 0.006), (0.056, B0), (0.056, B0 + 0.006), (0, B0 + 0.006)], M["flock"], None, 40),
          turn("mspot", [(0.0045, B0 + 0.0562), (0.0070, B0 + 0.0562), (0.0070, B0 + 0.0566), (0.0045, B0 + 0.0566)], M["flock"], None, 20)]

    for s in (-1, 1):                                    #고도 베어링. 0°와 90°에서도 받침에 닿도록 반원보다 양 끝을 12° 늘림
        n = 46
        arc = [(BR * math.cos(math.radians(a)), BR * math.sin(math.radians(a))) for a in [-192 + 204 * i / n for i in range(n + 1)]]
        inner = [((BR - 0.050) * math.cos(math.radians(a)), (BR - 0.050) * math.sin(math.radians(a))) for a in [-192 + 204 * i / n for i in range(n + 1)]]
        bm = bmesh.new()
        #(y, z) 평면. 고도를 올려도 로커에 닿도록 반원은 뒤쪽 아래를 향해 기울임
        rot = Matrix.Rotation(math.radians(-45), 2)

        def vv(x, p):
            q = rot @ Vector((p[0], p[1]))
            return bm.verts.new((s * x, q.y, q.x))

        X = (BW + 0.0005, BW + 0.0255)
        O = [[vv(x, p) for p in arc] for x in X]
        I = [[vv(x, p) for p in inner] for x in X]

        for i in range(n):
            bm.faces.new((O[0][i], O[0][i + 1], O[1][i + 1], O[1][i]))
            bm.faces.new((I[0][i + 1], I[0][i], I[1][i], I[1][i + 1]))
            bm.faces.new((O[1][i], O[1][i + 1], I[1][i + 1], I[1][i]))
            bm.faces.new((O[0][i + 1], O[0][i], I[0][i], I[0][i + 1]))

        for e in (0, n):
            bm.faces.new((O[0][e], O[1][e], I[1][e], I[0][e]))

        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        o = new_obj(f"bear{s}", bm)
        k.assign(o, M["woody"])
        k.bevel(o, 0.002, 2, angle=40)
        t.append(o)
        #반원의 지름을 잇는 팔과 가운데 축 장식
        a, b = [Vector((s * (BW + 0.013), 0, 0)) + Vector((0, (rot @ Vector(p)).y, (rot @ Vector(p)).x)) for p in ((-BR + 0.025, 0), (BR - 0.025, 0))]
        t.append(beam(f"barm{s}", a, b, 0.024, 0.046, M["woody"], 0.002))
        t.append(turn(f"bhub{s}", [(0, 0), (0.040, 0), (0.043, 0.003), (0.043, 0.008), (0.030, 0.013), (0.012, 0.016), (0, 0.016)], M["brass"], T((s * (BW + 0.0245), 0, 0)) @ RY(90 * s), 44))

    #트러스 봉 8개
    U0, U1, UR = 1.120, 1.300, 0.246                     #위 케이지
    ends = [((sx * (BW - 0.036), sy * (BW - 0.030)), a) for sx in (-1, 1) for sy in (-1, 1) for a in ((0 if sx > 0 else 180), (90 if sy > 0 else -90))]

    for i, ((x, y), a) in enumerate(ends):
        lo = Vector((x + (0.022 if abs(a) == 90 else 0) * (-1 if x > 0 else 1), y + (0.022 if abs(a) != 90 else 0) * (-1 if y > 0 else 1), B1 - 0.090))
        r = math.radians(a)
        hi = Vector((math.cos(r) * (UR - 0.020), math.sin(r) * (UR - 0.020), U0 + 0.012))
        off = Vector((-math.sin(r), math.cos(r), 0)) * 0.017
        hi += off * (1 if (lo - hi).dot(off) > 0 else -1)
        t.append(rod(f"truss{i}", lo, hi, 0.0125, M["dark"], 20))
        q = (hi - lo).normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
        L = (hi - lo).length
        t += [turn(f"tca{i}", [(0, 0), (0.0160, 0), (0.0160, 0.030), (0.0130, 0.034), (0, 0.034)], M["brass"], T(hi) @ q @ T((0, 0, -0.034)), 24), turn(f"tcb{i}", [(0.0120, 0), (0.0165, 0), (0.0165, 0.014), (0.0120, 0.014)], M["brass"], T(lo) @ q @ T((0, 0, 0.100)), 24)]

    for sx in (-1, 1):                                   #봉을 잡는 나무 블록
        for sy in (-1, 1):
            t.append(box(f"blk{sx}{sy}", (min(sx * (BW - 0.064), sx * (BW - 0.018)), min(sy * (BW - 0.064), sy * (BW - 0.018)), B1 - 0.110), (max(sx * (BW - 0.064), sx * (BW - 0.018)), max(sy * (BW - 0.064), sy * (BW - 0.018)), B1 + 0.010), M["woody"], 0.003, 2))
            t.append(cyl(f"blkk{sx}{sy}", 0.0130, 0.0110, 0.020, (sx * (BW + 0.010), sy * (BW - 0.052), B1 - 0.050), M["brass"], "X", 24, 0.002))

    #위 케이지: 고리 둘, 기둥 넷, 안쪽 검은 막
    for z in (U0, U1 - 0.022):
        t.append(turn(f"cage{z}", [(UR - 0.032, z), (UR - 0.002, z), (UR, z + 0.002), (UR, z + 0.020), (UR - 0.002, z + 0.022), (UR - 0.032, z + 0.022)], M["woodx"], None, 80))
        t.append(turn(f"cageb{z}", [(UR - 0.001, z + 0.0070), (UR + 0.0026, z + 0.0080), (UR + 0.0026, z + 0.0140), (UR - 0.001, z + 0.0150)], M["brass"], None, 80))

    t.append(turn("baffle", [(UR - 0.0240, U0 + 0.018), (UR - 0.0215, U0 + 0.018), (UR - 0.0215, U1 - 0.018), (UR - 0.0240, U1 - 0.018)], M["flock"], None, 80))
    t += [place(cyl(f"cpost{a}", 0.0085, 0.0085, U1 - U0 - 0.040, (UR - 0.011, 0, (U0 + U1) / 2), M["brass"], "Z", 20), RZ(a)) for a in (45, 135, 225, 315)]
    #부경과 네 갈래 날개
    ZS = U0 + 0.075
    t += [place(box(f"vane{a}", (0.022, -0.0008, ZS + 0.050), (UR - 0.023, 0.0008, ZS + 0.082), M["flock"]), RZ(a)) for a in (45, 135, 225, 315)]
    t += [turn("spid", [(0, ZS + 0.022), (0.030, ZS + 0.022), (0.030, ZS + 0.092), (0.024, ZS + 0.100), (0, ZS + 0.100)], M["flock"], None, 36), turn("spidk", [(0, ZS + 0.099), (0.010, ZS + 0.099), (0.010, ZS + 0.108), (0, ZS + 0.108)], M["brass"], None, 20)]
    #포커서는 관측자 쪽인 위 옆(+Y에서 오른쪽으로 60도)
    FA = -62
    sec = cyl("sec", 0.0390, 0.0390, 0.012, (0, 0, 0), M["mirror"], "Z", 48, 0.001)
    t.append(place(sec, RZ(FA + 90) @ T((0, 0, ZS)) @ RY(45) @ Matrix.Diagonal((1.41, 1, 1, 1))))
    t.append(place(cyl("secb", 0.0330, 0.0330, 0.028, (0, 0, 0), M["flock"], "Z", 40), RZ(FA + 90) @ T((-0.012, 0, ZS + 0.016)) @ RY(45)))
    F = RZ(FA + 90) @ T((0, 0, ZS)) @ RY(90)             #+Z가 바깥
    t += [place(box("fplate", (-0.048, -0.048, UR - 0.026), (0.048, 0.048, UR - 0.010), M["woodx"], 0.003, 2), F), place(box("fbase", (-0.036, -0.036, UR - 0.012), (0.036, 0.036, UR - 0.002), M["dark"], 0.003, 2), F),
          turn("fbody", [(0, UR - 0.004), (0.0360, UR - 0.004), (0.0360, UR + 0.030), (0.0330, UR + 0.034), (0, UR + 0.034)], M["dark"], F, 44), turn("fdraw", [(0, UR + 0.030), (0.0275, UR + 0.030), (0.0275, UR + 0.066), (0, UR + 0.066)], M["chrome"], F, 40),
          turn("fcol", [(0, UR + 0.064), (0.0310, UR + 0.064), (0.0320, UR + 0.067), (0.0320, UR + 0.080), (0.0300, UR + 0.083), (0, UR + 0.083)], M["brass"], F, 40), place(cyl("fax", 0.0040, 0.0040, 0.116, (0.030, 0, UR + 0.016), M["chrome"], "Y", 14), F)]
    t += [ring_teeth(f"fkn{s}", 0.0180, 0.015, 18, 0.0012, M["brass"], F @ T((0.030, s * 0.044, UR + 0.016)) @ RX(-90 * s)) for s in (-1, 1)]
    e = eyepiece("ep", F @ T((0, 0, UR + 0.104)), M["black"], M["chrome"], M["rubber"], 1.55)    #접안부 조각
    #파인더 (직각 접안) 와 별지시 원형 조준기
    FM = RZ(FA + 128) @ T((UR + 0.052, 0, U0 + 0.080))
    t += finder("fin", FM, 0.030, 0.260, M["dark"], M["chrome"]) + [place(box("finb", (UR - 0.008, -0.013, U0 + 0.010), (UR + 0.024, 0.013, U0 + 0.112), M["brass"], 0.003, 2), RZ(FA + 128))]
    #나무 손잡이 (상자 윗면)
    t += [tube("hand", smooth_path([(-0.080, BW - 0.002, -0.140), (-0.080, BW + 0.034, -0.140), (-0.060, BW + 0.044, -0.140), (0.060, BW + 0.044, -0.140), (0.080, BW + 0.034, -0.140), (0.080, BW - 0.002, -0.140)], 5), 0.0085, M["brass"], 4)]
    t = [place(o, UP) for o in t]
    eye = UP @ F @ T((0, 0, UR + 0.190))
    #카메라 조각: 2인치 통, 필터휠, 가이드 카메라, 큰 냉각 카메라. 카메라의 위(+Y)는 경통 앞쪽이라 필터휠은 거울 쪽으로 늘어짐
    lite(CAM_LITE)
    C = cam_mats("3", (0.020, 0.020, 0.023), (0.42, 0.33, 0.18))
    C["brass"] = M["brass"]
    (RC, ZC, LC), YW = CAM_BODY["T3"], -0.0430
    c = [turn("cnose", [(0, -0.030), (0.0245, -0.030), (0.0254, -0.029), (0.0254, 0.001), (0, 0.001)], C["metal"], None, 44), ring_teeth("cring", 0.0320, 0.0080, 36, 0.0008, C["brass"], T((0, 0, 0.0002)))]
    W = T((0, YW, 0))
    c += [turn("cwh", [(0, 0.0084), (0.0745, 0.0084), (0.0765, 0.0104), (0.0765, 0.0264), (0.0745, 0.0284), (0, 0.0284)], C["paint"], W, 72), turn("cwb", [(0.0760, 0.0170), (0.0774, 0.0174), (0.0774, 0.0194), (0.0760, 0.0198)], C["brass"], W, 72),
          turn("cwd", [(0, 0.0280), (0.0140, 0.0280), (0.0150, 0.0288), (0.0150, 0.0300), (0.0110, 0.0308), (0, 0.0308)], C["brass"], T((0, -0.0660, 0)), 36)]
    c += [place(cyl(f"cws{i}", 0.0024, 0.0024, 0.0016, (0.0700, 0, 0.0288), C["metal"], "Z", 12), W @ RZ(45 * i + 22.5)) for i in range(8)]
    #필터휠 뒤 연결통에서 가이드 카메라가 위로 갈라져 나옴
    c += [turn("cspc", [(0, 0.0282), (0.0300, 0.0282), (0.0310, 0.0292), (0.0310, 0.0432), (0.0300, 0.0442), (0, 0.0442)], C["shell"], None, 48), box("coag", (-0.0125, 0.0250, 0.0295), (0.0125, 0.0480, 0.0430), C["shell"], 0.0020, 2)]
    G = T((0, 0.0470, 0.0362)) @ RX(-90)
    c += [turn("cga", [(0, 0), (0.0062, 0), (0.0062, 0.0060), (0.0090, 0.0070), (0.0160, 0.0085), (0.0168, 0.0095), (0.0168, 0.0380), (0.0155, 0.0400), (0, 0.0400)], C["paint"], G, 36), turn("cgb", [(0.0163, 0.0120), (0.0174, 0.0123), (0.0174, 0.0147), (0.0163, 0.0150)], C["brass"], G, 36)]
    CB = dict(C, metal=C["brass"])
    c += cooled("cc", ZC, RC, LC, CB)
    HM = T((0, YW - 0.0752, 0.0184)) @ RZ(180)           #필터휠 아래쪽 테두리
    c += sender("cs", HM, CB, 0.054, 0.020, 0.030, 0.044)

    for i, (a, x, r) in enumerate(((236, -0.014, 0.0025), (304, 0.014, 0.0020))):    #전원과 USB
        P, (p0, p1) = plug(f"cp{i}", (RC, ZC + LC * 0.86), a, C)
        s = -1 if i == 0 else 1
        c += P + [cable(f"ccab{i}", [p0, p1, (s * 0.052, -0.092, 0.112), (s * 0.046, -0.118, 0.075), (s * 0.024, -0.130, 0.050), (s * 0.014, -0.128, 0.032)], r, C["rub"])]

    P, (p0, p1) = plug("cpg", (0.0160, 0.026), 90, C, 0.009, 0.005, 0.012)
    c += [place(o, G @ RZ(180)) for o in P]
    g0, g1 = G @ RZ(180) @ p0, G @ RZ(180) @ p1
    P, (h0, h1) = plug("cph", (RC, ZC + LC * 0.86), 52, C, 0.009, 0.005, 0.012)
    c += P + [cable("ccabg", [g0, g1, (0.024, 0.086, 0.092), h1 + Vector((-0.004, 0.012, -0.012)), h1, h0], 0.0016, C["rub"])]
    #경통 좌표의 포커서 끝에서 바깥이 카메라의 뒤, 경통 앞쪽이 카메라의 위
    mount = UP @ F @ T((0, 0, UR + 0.083)) @ Matrix(((0, 0, -1, 0), (-1, 0, 0, 0), (0, 1, 0, 0), (0, 0, 0, 1)))
    lite(1.0)
    finish("T3", base, yaw, t, e, c, mount, zy, ZP, 58, 2048, do_bake,
           dict(aperture_mm=406, pitch_limit=[0, 90], pitch_limit_eyepiece=[0, 90], eyepiece=k.ue_transform(eye)["loc"], lens=k.ue_transform(UP @ T((0, 0, U1)))["loc"]))


MAKE = dict(t1=make_t1, t2=make_t2, t3=make_t3)

if __name__ == "__main__":
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []

    if "--nobake" in args and "--onair" in args:
        raise SystemExit("--nobake와 --onair는 함께 쓰지 않음 (--onair는 원래 굽지 않음)")

    if "--nobake" in args:                               #메시를 내보내지 않으니 자리 값도 바꾸지 않음
        KIT = f"{SHOTS}/_preview_kit.json"

    for name in [a for a in args if not a.startswith("--")] or list(MAKE):
        fl.reset()
        k.setup_scene()

        if "--onair" in args:
            onair_only(name.upper())
        else:
            MAKE[name]("--nobake" not in args)

        print("DONE", name)
