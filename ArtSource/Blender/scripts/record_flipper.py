"""레코드판 채널의 2단계 기계: 자동 뒤집기 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/record_flipper.py -- [--nobake | --values]

구조는 1930년대 실물 자동 뒤집기 장치의 원리를 따름: 플래터를 판보다 조금 작게 만들어 판 가장자리를 드러내고,
펠트를 댄 집게가 가장자리만 물어 들어 올린 뒤 가로축으로 반 바퀴 돌려 내려놓음.

SM_RecordFlipper_Body    본체, 기둥, 톤암 받침
SM_RecordFlipper_Lift    기둥을 오르내리는 뭉치. 피벗은 뒤집는 축 위(판 중심)
SM_RecordFlipper_Ring    판을 두르는 고리. 피벗은 판 중심, 좌우(X)축으로 반 바퀴 돎. 틀 때는 플래터 둘레에 내려와 있음
SM_RecordFlipper_Grip    고리에 달린 집게 하나. 바깥으로 STROKE만큼 물러나면 열림. 반대쪽은 Z축으로 180도 돌려 하나 더 놓음
SM_RecordFlipper_Platter / _Arm

플래터·판·톤암의 자리와 각도는 1단계(record_props.py)와 같은 데크 좌표를 씀. 정면은 -Y, 원점은 바닥 가운데.
"""
import math, os, sys

import bmesh
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_living as fl
import furniture_mats as fm
import prop_common as pc
import record_machines as rm
import record_props as rp
from furniture_living import T, box, cyl, k, new_obj, tube
from record_props import DISC_H, DISC_Z, PIVOT, PLATTER_H, PLATTER_Z, RX, RZ, SPIN, place, slab

W, D, TOP = 0.57, 0.40, 0.092
LIFT = TOP - rp.TOP                                      #1단계보다 높은 만큼 데크를 올림
AXIS = T((SPIN.x, SPIN.y, DISC_Z + DISC_H / 2 + LIFT))   #뒤집는 축. 틀고 있는 판의 두께 가운데
RISE = 0.195                                             #고리를 돌리기 전에 들어 올리는 높이
STROKE = 0.0075                                          #집게가 열릴 때 바깥으로 물러나는 거리
RING_IN, RING_OUT, RING_H = 0.1630, 0.1720, 0.0042       #고리 안팎 반지름, 두께의 절반
COL = -0.250                                             #기둥 자리 (x)
COL_TOP = AXIS.translation.z + RISE + 0.040
JAW = 0.1455                                             #집게가 무는 안쪽 끝. 소리골 바깥 테두리만 묾


def mats():
    M = rm.changer_mats()
    #고리와 집게는 방송 화면 한가운데서 도니 텍스처를 더 넓게 씀
    M["ring"] = fm.pbr("P_RC_ring", "metal", (0.660, 0.440, 0.170), rough=0.22, wear=0.08, grime=0.30, edge=0.0005)
    return M


def hollow(o, top=None, bottom=None):
    """겹쳐 쌓은 판의 가려진 윗면·밑면을 테두리 폭만 남기고 도려냄. 0이면 전부 지움, None이면 그대로"""
    place(o, T((0, 0, 0)))
    bm = bmesh.new()
    bm.from_mesh(o.data)
    big = max(f.calc_area() for f in bm.faces) * 0.5

    for keep, up in ((top, 1), (bottom, -1)):
        if keep is None:
            continue

        F = [f for f in bm.faces if f.normal.z * up > 0.99 and f.calc_area() > big]
        assert len(F) == 1

        if keep:
            bmesh.ops.inset_region(bm, faces=F, thickness=keep, use_even_offset=True)

        bmesh.ops.delete(bm, geom=F, context="FACES")

    bm.to_mesh(o.data)
    bm.free()
    return o


def drop_faces(o, hidden):
    """다른 부품에 가려진 면을 지움. hidden(가운데, 노멀)"""
    bm = bmesh.new()
    bm.from_mesh(o.data)
    bm.normal_update()
    bmesh.ops.delete(bm, geom=[f for f in bm.faces if hidden(f.calc_center_median(), f.normal)], context="FACES")
    bm.to_mesh(o.data)
    bm.free()
    return o


def body(M):
    z = TOP
    P = [slab("plinth", W, D, 0.034, z - 0.0075, 0.115, M["wood"], 0.0020, 3, 24),
         slab("skirt", W + 0.012, D + 0.012, 0.016, 0.031, 0.121, M["wood"], 0.0050, 4, 24),
         slab("lid", W + 0.006, D + 0.006, z - 0.0055, z, 0.118, M["wood"], 0.0022, 3, 24),
         slab("band0", W + 0.0030, D + 0.0030, 0.0305, 0.0345, 0.1165, M["brass"], 0.0008, 2, 24),
         slab("band1", W + 0.0014, D + 0.0014, z - 0.0078, z - 0.0052, 0.1157, M["brass"], 0.0005, 1, 24)]

    for o, top, bottom in zip(P, (0, 0.010, None, 0.004, 0.004), (0, 0.030, 0.006, 0.004, 0.004)):
        hollow(o, top, bottom)

    for i, (sx, sy) in enumerate(((1, 1), (-1, 1), (-1, -1), (1, -1))):
        P.append(place(k.lathe(f"foot{i}", [(0, 0), (0.016, 0), (0.021, 0.0035), (0.0225, 0.0090), (0.019, 0.0145), (0.015, 0.0185), (0, 0.0185)], M["brass"], 32),
                       T((sx * (W / 2 - 0.070), sy * (D / 2 - 0.060), 0))))

    P.append(place(k.lathe("bearing", [(0, z - 0.001), (0.080, z - 0.001), (0.080, z + 0.003), (0, z + 0.003)], M["black"], 48), T((*SPIN, 0))))

    #톤암 받침과 거치대
    x, y, pz = PIVOT.x, PIVOT.y, PIVOT.z + LIFT
    top = pz - 0.0165
    P.append(place(k.lathe("armbase", [(0, z - 0.001), (0.0300, z - 0.001), (0.0300, z + 0.0022), (0.0285, z + 0.0036), (0.0225, z + 0.0050),
                                       (0.0190, z + 0.0090), (0.0180, top - 0.0060), (0.0205, top - 0.0030), (0.0205, top), (0, top)], M["brass"], 56), T((x, y, 0))))
    rx, ry = rp.arm_line(0.105)
    rx, ry = rx + x, ry + y
    P.append(place(k.lathe("rest", [(0, z - 0.001), (0.0105, z - 0.001), (0.0105, z + 0.0014), (0.0060, z + 0.0034), (0.0036, z + 0.0070), (0.0036, pz - 0.0125), (0.0058, pz - 0.0105),
                                    (0.0058, pz - 0.0085), (0, pz - 0.0085)], M["brass"], 28), T((rx, ry, 0))))
    clip = [(rx + 0.0076 * math.cos(math.radians(a)), ry, pz + 0.0002 + 0.0076 * math.sin(math.radians(a))) for a in range(-200, 21, 20)]
    P.append(tube("restclip", clip, 0.0017, M["ivory"]))

    #기둥: 받침, 안내봉 둘, 가운데 나사봉, 머리
    P.append(place(slab("colfoot", 0.052, 0.104, z - 0.001, z + 0.0050, 0.012, M["brass"], 0.0012, 2, 8), T((COL, 0, 0))))
    P.append(place(slab("colhead", 0.044, 0.096, COL_TOP - 0.012, COL_TOP, 0.012, M["wood"], 0.0025, 3, 8), T((COL, 0, 0))))
    P.append(place(slab("colcap", 0.047, 0.099, COL_TOP - 0.0145, COL_TOP - 0.0115, 0.013, M["brass"], 0.0008, 1, 8), T((COL, 0, 0))))

    for s in (-1, 1):
        P.append(cyl(f"rod{s}", 0.0052, 0.0052, COL_TOP - z - 0.008, (COL, s * 0.034, (COL_TOP + z - 0.010) / 2), M["brass"], "Z", 28))
        P.append(place(k.lathe(f"finial{s}", [(0, 0), (0.0080, 0), (0.0085, 0.0015), (0.0060, 0.0030), (0.0075, 0.0060), (0.0055, 0.0100), (0, 0.0115)], M["brass"], 28), T((COL, s * 0.034, COL_TOP - 0.0003))))

    P.append(cyl("screw", 0.0042, 0.0042, COL_TOP - z - 0.008, (COL, 0, (COL_TOP + z - 0.010) / 2), M["dull"], "Z", 20))
    z0, z1, pitch = z + 0.006, COL_TOP - 0.016, 0.0060
    n = int((z1 - z0) / pitch * 14)
    P.append(tube("thread", [(COL + 0.0045 * math.cos(2 * math.pi * i / 14), 0.0045 * math.sin(2 * math.pi * i / 14), z0 + pitch * i / 14) for i in range(n + 1)], 0.0011, M["dull"], 1))

    #앞면: 손잡이 하나와 면 표시등 둘 (앞면, 뒷면)
    F = lambda x0, z0: T((x0, -D / 2, z0)) @ RX(90)
    zc = 0.0600
    P.append(place(k.lathe("rose", [(0, -0.001), (0.0215, -0.001), (0.0215, 0.0012), (0.0200, 0.0022), (0, 0.0022)], M["dull"], 48), F(0.140, zc)))
    P.append(place(k.lathe("knob", [(0, 0.002), (0.0150, 0.002), (0.0168, 0.0040), (0.0168, 0.0130), (0.0155, 0.0150), (0.0110, 0.0160), (0.0095, 0.0150), (0, 0.0145)], M["brass"], 48), F(0.140, zc)))

    for j in range(22):
        a = 2 * math.pi * j / 22
        P.append(place(cyl(f"rib{j}", 0.0009, 0.0009, 0.0085, (0.0168 * math.cos(a), 0.0168 * math.sin(a), 0.0085), M["brass"], "Z", 6), F(0.140, zc)))

    for i in range(2):
        x0 = -0.140 + i * 0.026
        P.append(place(k.lathe(f"bezel{i}", [(0.0048, 0.0010), (0.0052, 0.0028), (0.0066, 0.0030), (0.0078, 0.0018), (0.0080, -0.001)][::-1], M["brass"], 32), F(x0, zc)))
        P.append(place(k.lathe(f"gem{i}", [(0, -0.001), (0.0052, -0.001), (0.0052, 0.0014), (0.0044, 0.0034), (0.0026, 0.0046), (0, 0.0050)], M["jewel"], 24), F(x0, zc)))

    return P


def platter(M):
    """판이 가장자리 8 mm를 내밀도록 위쪽을 한 단 줄임. 그 밑으로 집게가 들어감"""
    H, m1 = PLATTER_H, PLATTER_H + rp.MAT_H
    s = H - 0.0060
    rim = [(0, 0), (0.1420, 0), (0.1470, 0.0022), (0.1500, 0.0040), (0.1512, 0.0062), (0.1512, s - 0.0020), (0.1500, s), (0.1432, s), (0.1424, s + 0.0010), (0.1424, H - 0.0006), (0, H - 0.0006)]
    mat = [(0, H - 0.0006), (0.1424, H - 0.0006), (0.1424, m1 - 0.0010), (0.1410, m1), (0.0560, m1), (0.0545, m1 - 0.0010), (0, m1 - 0.0010)]
    pin = [(0, H), (0.0120, H), (0.0120, m1 - 0.0006), (0.0036, m1 - 0.0002), (0.0036, m1 + 0.0090), (0.0024, m1 + 0.0120), (0, m1 + 0.0130)]
    dish = rp.strip_uv(k.lathe("platter", rim, M["brass"], 96), rim, 0.13)
    return [drop_faces(dish, lambda c, n: abs(n.z) > 0.99 and c.length < 0.13), drop_faces(k.lathe("mat", mat, M["felt"], 72), lambda c, n: n.z < -0.99), k.lathe("pin", pin, M["brass"], 24)]


def lift(M):
    """원점은 뒤집는 축 위의 판 중심"""
    c = COL - SPIN.x
    P = [box("block", (c - 0.019, -0.044, -0.017), (c + 0.019, 0.044, 0.017), M["wood"], 0.0035, 3)]

    for s in (-1, 1):
        P.append(place(k.lathe(f"bush{s}", [(0.0054, -0.0195), (0.0098, -0.0195), (0.0098, 0.0195), (0.0054, 0.0195)], M["brass"], 32), T((c, s * 0.034, 0))))

    P.append(place(k.lathe("nut", [(0.0058, -0.0185), (0.0095, -0.0185), (0.0095, 0.0185), (0.0058, 0.0185)], M["brass"], 6), T((c, 0, 0))))
    P.append(place(k.lathe("flange", [(0, 0), (0.0155, 0), (0.0155, 0.0022), (0.0125, 0.0035), (0.0105, 0.0070), (0, 0.0070)], M["brass"], 40), T((c + 0.0185, 0, 0)) @ rm.SY))
    return P


def torus(name, r0, r1, h, mat, segs=128):
    b = 0.0016
    prof = [(r0, 0.0), (r0, -h + b), (r0 + b, -h), (r1 - b, -h), (r1, -h + b), (r1, -0.0008), (r1 - 0.0008, 0.0), (r1, 0.0008), (r1, h - b), (r1 - b, h), (r0 + b, h), (r0, h - b), (r0, 0.0)]
    return rp.strip_uv(k.lathe(name, prof[:-1], mat, segs), prof)


def ring(M):
    """앞뒤로 뒤집어도 같은 모양이라 반 바퀴 돈 뒤 각도를 0으로 되돌려도 티가 나지 않음"""
    P = [torus("ring", RING_IN, RING_OUT, RING_H, M["ring"])]
    c = COL - SPIN.x + 0.0245
    P.append(cyl("shaft", 0.0062, 0.0062, -RING_OUT + 0.002 - c, ((c - RING_OUT + 0.002) / 2, 0, 0), M["brass"], "X", 28))

    for s in (-1, 1):                                    #집게가 드나드는 자리
        P.append(place(slab(f"guide{s}", 0.0135, 0.046, -0.0062, 0.0062, 0.0035, M["wood"], 0.0012, 2, 5), T((s * (RING_IN + 0.0052), 0, 0))))

    for i in range(24):                                  #둘레의 눈금 못
        a = 2 * math.pi * i / 24

        if abs(math.sin(a)) > 0.2:
            for s in (-1, 1):
                P.append(cyl(f"tick{i}{s}", 0.0013, 0.0013, 0.0010, ((RING_IN + RING_OUT) / 2 * math.cos(a), (RING_IN + RING_OUT) / 2 * math.sin(a), s * RING_H), M["ivory"], "Z", 10))

    return P


def arc_sweep(name, section, half, mat, n=10, bev=0.0004):
    """단면 (r, z)를 Z축 둘레로 -half~half도만큼 돌린 토막"""
    bm = bmesh.new()
    rows = []

    for i in range(n + 1):
        a = math.radians(-half + 2 * half * i / n)
        rows.append([bm.verts.new((r * math.cos(a), r * math.sin(a), z)) for r, z in section])

    for a, b in zip(rows, rows[1:]):
        for i in range(len(section)):
            j = (i + 1) % len(section)
            bm.faces.new((a[i], a[j], b[j], b[i]))

    bm.faces.new(rows[0][::-1])
    bm.faces.new(rows[-1])
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj(name, bm)
    k.assign(o, mat)
    k.bevel(o, bev, 1)
    return o


def grip(M, half=9.0):
    """오른쪽(+X) 집게. 원점은 판 중심이고 이 자리가 문 상태"""
    h, a, b, back = DISC_H / 2, 0.0009, 0.0032, 0.1546
    clamp = [(JAW, h + a), (0.1516, h + a), (0.1516, -h - a), (JAW, -h - a), (JAW, -h - b), (back, -h - b), (back, h + b), (JAW, h + b)]
    P = [arc_sweep("clamp", clamp, half, M["ring"])]

    for s in (-1, 1):
        lo, hi = sorted((s * h, s * (h + a + 0.0002)))
        P.append(arc_sweep(f"felt{s}", [(JAW + 0.0004, lo), (0.1513, lo), (0.1513, hi), (JAW + 0.0004, hi)], half - 0.3, M["felt"], bev=0.0002))

    return P


def grip_at(side, opened):
    """고리 기준 집게 자리"""
    return (RZ(180) if side < 0 else T((0, 0, 0))) @ T((STROKE * opened, 0, 0))


def pieces(M):
    return [("Body", body(M)), ("Platter", platter(M)), ("Arm", rm.s_arm(M, "brass", "wood", "ivory", "black")), ("Lift", lift(M)), ("Ring", ring(M)), ("Grip", grip(M))]


def pose(O, base, rise=0.0, turn=0.0, opened=1.0, arm_r=0.115, disc_held=False):
    """base: 기계 자리. rise 0~1, turn 도, opened 1이면 집게가 열림, arm_r None이면 톤암이 거치대에 있음"""
    deck = base @ T((0, 0, LIFT))
    ax = base @ AXIS @ T((0, 0, RISE * rise))
    spun = ax @ RX(turn)
    O["body"].matrix_world = base
    O["platter"].matrix_world = deck @ T((*SPIN, PLATTER_Z))
    O["arm"].matrix_world = deck @ T(PIVOT) @ RZ(rp.arm_yaw(arm_r) if arm_r else 0.0)
    O["lift"].matrix_world = ax
    O["disc"].matrix_world = (spun if disc_held else base @ AXIS) @ T((0, 0, -DISC_H / 2))
    O["ring"].matrix_world = spun
    O["grip0"].matrix_world, O["grip1"].matrix_world = spun @ grip_at(1, opened), spun @ grip_at(-1, opened)


#움직임 순서: (이름, 권장 시간(초), 내용). C++ 연출이 그대로 따름
STEPS = [("arm_home", 1.6, "톤암을 3도 이상 든 채로 거치대(Yaw 0)로. 들지 않으면 고리에 닿음"), ("grip_close", 0.4, "양쪽 집게가 grip_stroke만큼 안쪽으로 들어와 판 테두리를 묾. 플래터는 이미 멈춰 있어야 함"),
         ("rise", 1.4, "승강 뭉치·고리·집게·판이 rise만큼 위로"), ("turn", 1.8, "고리·집게·판이 axis를 지나는 X축으로 180도"),
         ("lower", 1.4, "제자리로 내려옴"), ("grip_open", 0.4, "집게가 바깥으로 물러남. 고리 각도를 0으로 되돌려도 모양이 같음"), ("arm_play", 1.6, "톤암을 든 채로 바깥 골 위까지 간 뒤 내림")]


def save_values():
    """기계 메시 원점 기준 UE 값(cm). 데크 기준 자리(플래터·판·톤암)는 세 단계 공용 값에 deck을 더하면 나옴"""
    loc = lambda M: k.ue_transform(M)["loc"]
    ax = loc(AXIS)
    pc.save_json(rm.KIT, flipper=dict(
        deck=k.ue_transform(T((0, 0, LIFT))), axis=ax, turn_axis="X", turn_degrees=180.0, rise=round(RISE * 100, 2), grip_stroke=round(STROKE * 100, 3),
        parts=dict(lift=ax, ring=ax, grips=[dict(loc=ax, yaw=0.0, open_offset=[round(STROKE * 100, 3), 0.0, 0.0]), dict(loc=ax, yaw=180.0, open_offset=[round(-STROKE * 100, 3), 0.0, 0.0])]),
        disc_from_axis=[0.0, 0.0, round(-DISC_H * 50, 3)], steps=[dict(name=n, seconds=t, note=x) for n, t, x in STEPS],
        disc_away=dict(loc=[45.0, 35.0, 30.0], rise=6.0, note="손으로 판을 꺼낼 때의 DiscAway·DiscRise(데크 기준). FRecordMachine 기본값 그대로 써도 닿는 것이 없음"),
        note="axis와 parts는 기계 메시 원점 기준이라 deck을 더하지 않음(데크 밑에 붙이면 deck만큼 빼야 함). parts의 자리는 rise 0일 때. 틀 때 고리는 플래터 둘레에 내려와 있고 집게는 open_offset만큼 열려 있음. 판의 피벗은 밑면이라 도는 중심은 axis"))


def make_flipper(do_bake):
    M = mats()
    names = pieces(M)
    out = rp.make_kit("RecordFlipper", [(f"RecordFlipper_{n}", P) for n, P in names], "hero", 2048, do_bake, weights={"wood": 0.85, "black": 0.6, "jewel": 1.4, "ring": 1.35},
                      wrap=("P_RC_wood", W, D), cut=True, glow=lambda co, mat: (mat == "jewel").astype(np.float32))
    save_values()
    O = {n.lower(): o for (n, _), o in zip(names, out)}
    O["grip0"], O["grip1"] = O.pop("grip"), None
    O["grip1"] = k.dup(O["grip0"], "grip1", "Pieces")
    O["disc"] = rm.preview_disc(T((0, 0, 0)))
    show = list(O.values())
    I = T((0, 0, 0))
    pose(O, I)
    pc.shot(show, f"{rm.SHOTS}/flipper_front.png", direction=(0.0, -1.0, 0.21), pad=0.9, size=(1000, 700))
    pose(O, I, 1.0, 55.0, 0.0, None, True)
    pc.shot(show, f"{rm.SHOTS}/flipper_turn.png", direction=(-0.55, -1.0, 0.45), pad=0.9, size=(1000, 800))
    pc.shot([O["ring"], O["grip0"], O["grip1"], O["lift"], O["disc"]], f"{rm.SHOTS}/flipper_ring.png", direction=(-0.9, -1.0, 0.7), pad=0.75, size=(1000, 800))


if __name__ == "__main__":
    fl.reset()
    k.setup_scene()

    if "--values" in sys.argv:
        save_values()                                    #굽지 않고 machine_kit.json 값만 다시 적음
    else:
        make_flipper("--nobake" not in sys.argv)

    print("DONE flipper")
