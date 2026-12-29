"""새 모이·별 관측·어항 채널 장비가 함께 쓰는 형태·재질 도구 (Blender 4.5 헤드리스).

- 외곽선을 따라 만드는 것: outline(둥근 모서리와 휜 앞면), prism(받침·지붕 테), shell(유리벽), ground(바닥재)
- 자연물: limb(가지·유목), Rocks(스캔 바위), Leaves(수초·분재 잎을 한 메시로 모음)
- 재질: src_mat(UV 층 src로 입히는 스캔·알갱이), glass·water·glow(굽지 않는 것의 미리보기)
- make_kit: record_props.make_kit에 src 층 정리와 조각 간격을 더한 것
정면은 -Y, 단위 m.
"""
import math, os, random, sys

import bmesh, bpy
from mathutils import Matrix, Vector, noise

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_living as fl
import furniture_mats as fm
import prop_common as pc
import record_props as rp
from channel_textures import GRAINS, LEAF, TEX
from furniture_living import T, box, cyl, k, new_obj, tube
from record_machines import smooth_path
from record_props import RX, RZ, place, slab

mk = fm.mk
RY = lambda deg: Matrix.Rotation(math.radians(deg), 4, "Y")
CPU = "--cpu" in sys.argv


# ------------------------------------------------------------------ 외곽선
def outline(w, d, r=0.0, bow=0.0, n=8, m=20):
    """위에서 본 외곽선(반시계). d는 옆면 깊이, 앞면(-Y)은 가운데가 bow만큼 튀어나옴. y 중심은 옆면 깊이의 가운데"""
    P = []
    corners = [(1, 1), (-1, 1), (-1, -1), (1, -1)]

    for i, (sx, sy) in enumerate(corners):
        if r <= 0:
            P.append((sx * w / 2, sy * d / 2))
        else:
            for j in range(n + 1):
                a = math.radians(90.0 * i + 90.0 * j / n)
                P.append((sx * (w / 2 - r) + r * math.cos(a), sy * (d / 2 - r) + r * math.sin(a)))

        if i == 2 and bow > 0:                           #앞면을 잘게 나눠 휨
            x0 = -w / 2 + r
            P += [(x0 + (w - 2 * r) * j / m, -d / 2) for j in range(1, m)]

    if bow > 0:
        out = []

        for x, y in P:
            t = max(0.0, 1.0 - (x / (w / 2)) ** 2)
            out.append((x, y - bow * t * min(1.0, max(0.0, (d / 2 - y) / d))))

        P = out

    return P


def inset(P, t):
    """외곽선을 안쪽으로 t만큼 들임 (음수면 밖으로)"""
    out, n = [], len(P)

    for i in range(n):
        a, b, c = Vector(P[i - 1]), Vector(P[i]), Vector(P[(i + 1) % n])
        u, v = (b - a).normalized(), (c - b).normalized()
        nu, nv = Vector((-u.y, u.x)), Vector((-v.y, v.x))
        h = (nu + nv).normalized()
        out.append(tuple(b + h * (t / max(0.35, h.dot(nu)))))

    return out


def prism(name, P, z0, z1, mat, bev=0.0, seg=3):
    bm = bmesh.new()
    lo, hi = [bm.verts.new((x, y, z0)) for x, y in P], [bm.verts.new((x, y, z1)) for x, y in P]
    bm.faces.new(hi)
    bm.faces.new(lo[::-1])

    for i in range(len(P)):
        j = (i + 1) % len(P)
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))

    o = new_obj(name, bm)
    k.assign(o, mat)

    if bev:
        k.bevel(o, bev, seg, angle=40)
    else:
        k.shade(o)

    return o


def molding(name, P, prof, mat, angle=35):
    """외곽선을 따라 단면 [(안쪽으로 들어간 거리, z)...]을 두름. 닫힌 단면
    P는 점 목록 또는 들인 거리 → 점 목록 함수(모서리 반지름보다 깊이 들일 때)"""
    bm = bmesh.new()
    rings = [[bm.verts.new((x, y, z)) for x, y in (P(t) if callable(P) else inset(P, t))] for t, z in prof]
    n, m = len(rings[0]), len(prof)

    for a in range(m):
        b = (a + 1) % m

        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((rings[a][i], rings[a][j], rings[b][j], rings[b][i]))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, angle)
    return o


def box_uv(o):
    """면이 향하는 축으로 편 UV (m 단위). 수평면은 (x, y)"""
    me = o.data
    uv = (me.uv_layers.get("UVMap") or me.uv_layers.new(name="UVMap")).data

    for f in me.polygons:
        n = f.normal
        a = max(range(3), key=lambda i: abs(n[i]))
        u, v = ((1, 2), (0, 2), (0, 1))[a]

        for li in f.loop_indices:
            c = me.vertices[me.loops[li].vertex_index].co
            uv[li].uv = (c[u], c[v])


def shell(name, P, t, z0, z1, pane, edge, corner=False):
    """유리벽. 밖을 보는 한 겹과 두께가 보이는 윗면만 둠(반투명이 겹치면 비쌈). corner: 모서리의 두께도 그림"""
    bm = bmesh.new()
    n = len(P)
    lo, hi = [bm.verts.new((x, y, z0)) for x, y in P], [bm.verts.new((x, y, z1)) for x, y in P]
    inn = [bm.verts.new((x, y, z1)) for x, y in inset(P, t)]
    low = [bm.verts.new((x, y, z1 - 0.004)) for x, y in inset(P, t)]

    for i in range(n):
        j = (i + 1) % n
        bm.faces.new((lo[i], lo[j], hi[j], hi[i]))

        for f in (bm.faces.new((hi[i], hi[j], inn[j], inn[i])), bm.faces.new((inn[i], inn[j], low[j], low[i]))):
            f.material_index = 1

    if corner:
        for i in range(n):
            a, b, c = Vector(P[i]), Vector(P[i - 1]), Vector(P[(i + 1) % n])
            q = [a + (b - a).normalized() * t * 0.7, a, a + (c - a).normalized() * t * 0.7]
            off = -((b - a).normalized() + (c - a).normalized()).normalized() * 0.0002
            v = [[bm.verts.new((*(p + off), z)) for z in (z0, z1)] for p in q]

            for s in range(2):
                f = bm.faces.new((v[s][0], v[s + 1][0], v[s + 1][1], v[s][1]))
                f.material_index = 1

    o = new_obj(name, bm)
    o.data.materials.append(pane)
    o.data.materials.append(edge)
    k.shade(o, 40)
    box_uv(o)
    return o


def water_body(name, P, z0, z1, surface, body, rings=10):
    """물. 칸 0 수면(잔물결을 줄 수 있게 나눔), 칸 1 옆면"""
    bm = bmesh.new()
    n = len(P)
    lo = [bm.verts.new((x, y, z0)) for x, y in P]
    #유리에 닿는 물은 가장자리가 살짝 올라감
    rows = [[bm.verts.new((x, y, z1 + 0.0016)) for x, y in P]]
    rows += [[bm.verts.new((x * s, y * s, z1)) for x, y in P] for s in [0.985 - 0.985 * i / rings for i in range(rings)]]
    mid = bm.verts.new((0, 0, z1))

    for i in range(n):
        j = (i + 1) % n
        f = bm.faces.new((lo[i], lo[j], rows[0][j], rows[0][i]))
        f.material_index = 1

        for a, b in zip(rows, rows[1:]):
            bm.faces.new((a[i], a[j], b[j], b[i]))

        bm.faces.new((rows[-1][i], rows[-1][j], mid))

    o = new_obj(name, bm)
    o.data.materials.append(surface)
    o.data.materials.append(body)
    k.shade(o, 50)
    box_uv(o)                                            #수면의 잔물결이 m 단위 좌표를 읽음
    return o


def ground(name, P, z0, height, mat, grain, rings=26):
    """바닥재. height(x, y) → z. 옆면은 유리에 비치는 단면. UV 층 src는 알갱이 타일 단위"""
    bm = bmesh.new()
    lay = bm.loops.layers.uv.new("src")
    tile = GRAINS[grain][0]
    n = len(P)
    #짧은 변이 잘게, 긴 변도 충분히 나뉘게 외곽선을 고르게 다시 자름
    Q = []
    P = inset(P, 0.0008)

    for i in range(n):
        a, b = Vector(P[i]), Vector(P[(i + 1) % n])
        c = max(1, math.ceil((b - a).length / 0.025))
        Q += [a.lerp(b, j / c) for j in range(c)]

    n = len(Q)
    rows = [[bm.verts.new((*(p * (1 - i / rings)), height(*(p * (1 - i / rings))))) for p in Q] for i in range(rings)]
    mid = bm.verts.new((0, 0, height(0, 0)))
    lo = [bm.verts.new((*p, z0)) for p in Q]
    run = 0.0

    for i in range(n):
        j = (i + 1) % n
        step = (Q[j] - Q[i]).length
        f = bm.faces.new((lo[i], lo[j], rows[0][j], rows[0][i]))

        for lp, u in zip(f.loops, (run, run + step, run + step, run)):
            lp[lay].uv = (u / tile, lp.vert.co.z / tile)

        run += step
        fs = [bm.faces.new((a[i], a[j], b[j], b[i])) for a, b in zip(rows, rows[1:])] + [bm.faces.new((rows[-1][i], rows[-1][j], mid))]

        for f in fs:
            for lp in f.loops:
                lp[lay].uv = (lp.vert.co.x / tile, lp.vert.co.y / tile)

    o = new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 50)
    return o


# ------------------------------------------------------------------ 가지와 바위
def limb(name, pts, radii, mat, segs=10, seed=1, lump=0.16, n=6, tile=0.35, tip=True):
    """굵기가 변하고 울퉁불퉁한 가지. 반환: (오브젝트, 중심선 [(점, 반지름)])"""
    path = smooth_path(pts, n)
    rad = [radii[min(len(radii) - 1, int(i / n))] * (1 - (i / n) % 1) + radii[min(len(radii) - 1, int(i / n) + 1)] * ((i / n) % 1) for i in range(len(path))]
    bm = bmesh.new()
    lay = bm.loops.layers.uv.new("src")
    t = (path[1] - path[0]).normalized()
    side = t.orthogonal().normalized()
    rows, run, L = [], 0.0, []

    for i, (p, r) in enumerate(zip(path, rad)):
        t = (path[min(i + 1, len(path) - 1)] - path[max(i - 1, 0)]).normalized()
        side = (side - t * side.dot(t)).normalized()
        up = t.cross(side)
        run += (path[i] - path[i - 1]).length if i else 0.0
        L.append(run)
        row = []

        for j in range(segs):
            a = math.tau * j / segs
            d = side * math.cos(a) + up * math.sin(a)
            q = p + d * r
            f = 1 + lump * (noise.noise(q * 22 + Vector((seed * 7.1, 0, 0))) + 0.7 * noise.noise(Vector((a * 1.3, run * 9, seed * 3.3))))
            row.append(bm.verts.new(p + d * r * f))

        rows.append(row)

    girth = max(1, round(math.tau * max(rad) / tile * 2)) / 2

    for i, (a, b) in enumerate(zip(rows, rows[1:])):
        for j in range(segs):
            q = (j + 1) % segs
            f = bm.faces.new((a[j], a[q], b[q], b[j]))

            for lp, uv in zip(f.loops, ((j, i), (j + 1, i), (j + 1, i + 1), (j, i + 1))):
                lp[lay].uv = (uv[0] / segs * girth, L[uv[1]] / tile)

    for row, p, d in ((rows[0], path[0], path[0] - path[1]), (rows[-1], path[-1], path[-1] - path[-2])):
        c = bm.verts.new(p + d.normalized() * (rad[-1] * 1.2 if tip else 0.0))

        for j in range(segs):
            bm.faces.new((row[j], row[(j + 1) % segs], c))

    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    o = new_obj(name, bm)
    k.assign(o, mat)
    k.shade(o, 70)
    return o, list(zip(path, rad))


class Rocks:
    """스캔 바위(rock_moss_set_02)를 크기·회전만 바꿔 놓음"""

    def __init__(self):
        self.src = k.import_scan_mesh(f"{mk.SCAN_DIR}/rock_moss_set_02", uv="src")

    def add(self, i, loc, size, rot, mat, tris=1400, stretch=(1, 1, 1), sink=None, keep=None):
        """size: 가장 긴 변(m). sink(x, y) → 바닥 높이. 그보다 1.5 cm 넘게 묻힌 면은 지움. keep: 정점을 유리 안으로 미는 함수"""
        s = self.src[i % len(self.src)]
        o = s.copy()
        o.data = s.data.copy()
        bpy.context.scene.collection.objects.link(o)
        lo, hi = [[f(v.co[a] for v in o.data.vertices) for a in range(3)] for f in (min, max)]
        mid = (Vector(lo) + Vector(hi)) / 2
        big = max(h - q for q, h in zip(lo, hi))
        n = sum(len(f.vertices) - 2 for f in o.data.polygons)
        md = o.modifiers.new("dec", "DECIMATE")
        md.ratio = min(1.0, tris / n)
        md.use_collapse_triangulate = True
        S = Matrix.Diagonal((*[size / big * q for q in stretch], 1))
        place(o, T(loc) @ RZ(rot[2]) @ RY(rot[1]) @ RX(rot[0]) @ S @ T(-mid))

        if keep:
            for v in o.data.vertices:
                v.co = keep(v.co)

        o.data.update()

        if sink:
            bm = bmesh.new()
            bm.from_mesh(o.data)
            kill = [f for f in bm.faces if all(v.co.z < sink(v.co.x, v.co.y) - 0.015 for v in f.verts)]
            bmesh.ops.delete(bm, geom=kill, context="FACES")
            bm.to_mesh(o.data)
            bm.free()

        k.assign(o, mat)
        k.shade(o, 180)
        return o

    def drop(self):
        for o in self.src:
            bpy.data.objects.remove(o, do_unlink=True)


# ------------------------------------------------------------------ 잎
#잎 모양: 자루에서 끝까지의 폭 비율
SHAPE = dict(ribbon=(0.75, 1.0, 1.0, 0.95, 0.85, 0.0), carpet=(0.6, 1.0, 0.8, 0.0), stem=(0.25, 0.95, 0.75, 0.0), red=(0.25, 0.95, 0.75, 0.0),
             broad=(0.12, 0.75, 1.0, 0.92, 0.62, 0.0), sword=(0.14, 0.30, 0.85, 1.0, 0.70, 0.0), moss=(0.5, 1.0, 0.0), bonsai=(0.25, 1.0, 0.0))


class Leaves:
    """잎을 한 메시로 모음. UV0은 T_AquaPlants의 칸, UV1은 (흔들리는 정도 0~1, 잎마다 다른 무작위 값)"""

    def __init__(self, seed=3, clip=None):
        self.V, self.F, self.U, self.W = [], [], [], []
        self.rng, self.clip = random.Random(seed), clip

    def leaf(self, kind, base, d, length, width, droop=0.0, sway=(0.0, 0.5), wave=0.0, fold=0.18, up=None, segs=None, rnd=None):
        """d 방향으로 시작해 droop만큼 아래로 휘는 잎. wave: 옆으로 물결치는 폭(m)"""
        R, sh, cell = self.rng, SHAPE[kind], LEAF.index(kind)
        n = segs or len(sh) - 1
        p, d = Vector(base), Vector(d).normalized()
        ref = Vector(up) if up else Vector((0, 0, 1))
        side = d.cross(ref)
        side = (side if side.length > 0.05 else d.orthogonal()).normalized()
        rnd = R.random() if rnd is None else rnd
        ph, start = R.random() * 6.28, len(self.V)

        for i in range(n + 1):
            t = i / n
            q = t * (len(sh) - 1)
            a = min(len(sh) - 2, int(q))
            w = (sh[a] + (sh[a + 1] - sh[a]) * (q - a)) * width / 2
            nrm = side.cross(d).normalized()
            c = p + side * (wave * math.sin(ph + t * 7.0) * t)
            row = [c - side * w + nrm * fold * w, c, c + side * w + nrm * fold * w]
            self.V += [self.clip(v) if self.clip else v for v in row]
            self.U += [((cell + 0.5 + s * 0.46) / len(LEAF), 0.01 + 0.98 * t) for s in (-1, 0, 1)]
            self.W += [(sway[0] + (sway[1] - sway[0]) * t * t, rnd)] * 3
            d = (d + Vector((0, 0, -droop / n)) * (0.4 + 1.2 * t)).normalized()
            p = p + d * (length / n)

        for i in range(n):
            a = start + i * 3
            self.F += [(a, a + 1, a + 4, a + 3), (a + 1, a + 2, a + 5, a + 4)]

    def tuft(self, kind, base, n, length, width, lean=0.35, droop=0.3, **kw):
        """한 뿌리에서 둘러 난 잎"""
        a0 = self.rng.random() * 6.28

        for i in range(n):
            a = a0 + math.tau * i / n + self.rng.uniform(-0.35, 0.35)
            q = lean * self.rng.uniform(0.35, 1.25)
            self.leaf(kind, base, (math.cos(a) * q, math.sin(a) * q, 1.0), length * self.rng.uniform(0.65, 1.1), width * self.rng.uniform(0.8, 1.1), droop, **kw)

    def ribbon(self, base, h, n=6, width=0.007):
        for _ in range(n):
            a = self.rng.random() * 6.28
            q = self.rng.uniform(0.02, 0.16)
            self.leaf("ribbon", Vector(base) + Vector((math.cos(a), math.sin(a), 0)) * 0.006, (math.cos(a) * q, math.sin(a) * q, 1), h * self.rng.uniform(0.6, 1.15),
                      width * self.rng.uniform(0.7, 1.15), 0.12, sway=(0.0, 1.0), wave=0.012, segs=9)

    def stem(self, base, h, red=0.0, leaf=0.015, gap=0.0105, whorl=4):
        """줄기에 돌려나는 잎. red: 위쪽 이만큼이 붉은 잎"""
        R = self.rng
        a, p, rnd = R.random() * 6.28, Vector(base), R.random()
        d = Vector((R.uniform(-0.12, 0.12), R.uniform(-0.12, 0.12), 1)).normalized()
        n = int(h / gap)
        self.leaf("stem", p, d, h, 0.0032, 0.0, sway=(0.0, 0.6), segs=3, rnd=rnd)

        for i in range(2, n + 1):
            t = i / n
            q = p + d * (gap * i)
            a += 0.8
            size = leaf * (1.0 if t < 0.75 else 1.0 - (t - 0.75) * 2.0) * R.uniform(0.85, 1.1)
            kind = "red" if t > 1.0 - red else "stem"

            for j in range(whorl):
                b = a + math.tau * j / whorl
                self.leaf(kind, q, (math.cos(b), math.sin(b), 0.35 + 1.4 * max(0.0, t - 0.7)), size, size * 0.46, 0.45, sway=(0.6 * t * t, 0.6 * t * t + 0.05), segs=2, rnd=rnd)

    def carpet(self, spots, h=0.022, blades=5, width=0.0022):
        for p in spots:
            self.tuft("carpet", p, blades, h, width, lean=0.55, droop=0.35, sway=(0.0, 0.12), segs=2)

    def moss(self, c, r, n, nrm=(0, 0, 1), size=0.008, kind="moss", squash=0.55, sway=(0.0, 0.06), aspect=0.45):
        """작은 잎이 빽빽한 덩어리. nrm 쪽 반구에 납작하게"""
        nrm, R = Vector(nrm).normalized(), self.rng

        for _ in range(n):
            v = Vector((R.gauss(0, 1), R.gauss(0, 1), R.gauss(0, 1))).normalized()

            if v.dot(nrm) < -0.1:
                v = v - 2 * v.dot(nrm) * nrm

            q = v - nrm * v.dot(nrm) * (1 - squash)
            d = v + Vector((R.gauss(0, 0.45), R.gauss(0, 0.45), R.gauss(0, 0.45) + 0.25))
            self.leaf(kind, Vector(c) + q * r * R.uniform(0.72, 1.0), d, size * R.uniform(0.7, 1.25), size * aspect, 0.3, sway=sway, segs=2)

    def pad(self, c, rx, ry, rz, n, size=0.011):
        """분재의 잎 뭉치. 속은 어두운 덩어리로 막고 겉에 잎을 심음"""
        R = self.rng
        start, seg, rings = len(self.V), 10, 5
        cell = LEAF.index("bonsai")

        for i in range(rings + 1):
            b = math.pi * i / rings

            for j in range(seg):
                a = math.tau * j / seg
                self.V.append(Vector(c) + Vector((math.cos(a) * math.sin(b) * rx * 0.52, math.sin(a) * math.sin(b) * ry * 0.52, math.cos(b) * rz * 0.38)))
                self.U.append(((cell + 0.5) / len(LEAF), 0.03))
                self.W.append((0.05, 0.1))

        for i in range(rings):
            for j in range(seg):
                a, b = start + i * seg + j, start + i * seg + (j + 1) % seg
                self.F.append((a, a + seg, b + seg, b))

        for _ in range(n):
            v = Vector((R.gauss(0, 1), R.gauss(0, 1), R.gauss(0.25, 1))).normalized()
            p = Vector(c) + Vector((v.x * rx, v.y * ry, v.z * rz)) * R.uniform(0.80, 1.0)
            d = Vector((v.x, v.y, v.z * 0.8 + 0.35)) + Vector((R.gauss(0, 0.4), R.gauss(0, 0.4), R.gauss(0, 0.3)))
            self.leaf("bonsai", p, d, size * R.uniform(0.75, 1.2), size * 0.55, 0.25, sway=(0.05, 0.12), segs=2)

    def build(self, name, mat):
        me = bpy.data.meshes.new(name)
        me.from_pydata([tuple(v) for v in self.V], [], self.F)

        for lname, data in (("UVMap", self.U), ("Sway", self.W)):
            uv = me.uv_layers.new(name=lname).data

            for lp in me.loops:
                uv[lp.index].uv = data[lp.vertex_index]

        o = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(o)
        k.assign(o, mat)
        k.shade(o, 180)
        #끝에서 폭이 0이 되는 자리의 겹친 정점과 넓이 없는 면 정리
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.dissolve_degenerate(bm, edges=bm.edges[:], dist=1e-5)
        bm.to_mesh(me)
        bm.free()
        return o


# ------------------------------------------------------------------ 재질
def uv_node(N, layer="src"):
    u = N.n("ShaderNodeUVMap")
    u.uv_map = layer
    return u.outputs["UV"]


def nmap(N, col, strength=1.0, layer="src"):
    n = N.n("ShaderNodeNormalMap")
    n.uv_map = layer
    n.inputs["Strength"].default_value = strength
    N.l(col, n.inputs["Color"])
    return n.outputs["Normal"]


def image(path, color=False):
    im = bpy.data.images.load(path, check_existing=True)
    im.colorspace_settings.name = "sRGB" if color else "Non-Color"
    return im


def grain_mat(name, grain, gain=1.0):
    m, N, b, vec = mk.new_mat(name)
    uv = uv_node(N)
    big = N.noise(9.0, 4, vec).outputs["Fac"]
    col = N.mix(1.0, mk.tex(N, image(f"{TEX}/grain_{grain}_color.png", True), uv), fm.grey(N, N.maprange(big, 0.3, 0.7, 0, 1), 0.78 * gain, 1.05 * gain), "MULTIPLY")
    N.l(col, b.inputs["Base Color"])
    N.l(mk.channels(N, mk.tex(N, image(f"{TEX}/grain_{grain}_rough.png"), uv))[0], b.inputs["Roughness"])
    N.l(nmap(N, mk.tex(N, image(f"{TEX}/grain_{grain}_normal.png"), uv), 0.9), b.inputs["Normal"])
    return m


def scan_mat(name, asset, tint, contrast=1.1, rough=0.0, moss=0.0, moss_col=(0.055, 0.085, 0.020), scale=1.0):
    """스캔을 src 층으로 입힘. moss: 위를 보는 면에 이끼가 끼는 정도"""
    m, N, b, vec = mk.new_mat(name)
    uv = mk.mapping(N, uv_node(N), (scale,) * 3)
    col = mk.tint_scan(N, mk.tex(N, mk.load_scan(asset, "color"), uv), mk.scan_mean(asset), tint, contrast)
    r = N.math("ADD", mk.channels(N, mk.tex(N, mk.load_scan(asset, "rough"), uv))[0], rough)
    nrm = nmap(N, mk.tex(N, mk.load_scan(asset, "normal"), uv), 1.1)

    if moss:
        fine = N.noise(260.0, 5, vec, 0.7).outputs["Fac"]
        spot = N.maprange(N.noise(16.0, 6, vec, 0.6).outputs["Fac"], 0.62 - 0.35 * moss, 0.70 - 0.25 * moss, 0.0, 1.0)
        fac = mk.mul(N, spot, N.maprange(mk.normal_z(N), 0.15, 0.65, 0.0, 1.0))
        col = N.mix(fac, col, N.ramp(fine, mk.scale_col(moss_col, 0.45), mk.scale_col(moss_col, 1.6), 0.3, 0.7))
        r = mk.mix1(N, fac, r, 0.92)
        nrm = fm.bump(N, mk.mul(N, fine, fac), 0.0022, nrm)

    N.l(mk.ao_mul(N, col, 0.03, 0.4), b.inputs["Base Color"])
    N.l(r, b.inputs["Roughness"])
    N.l(nrm, b.inputs["Normal"])
    return m


def leaf_mat():
    """수초 미리보기. UE에서는 양면 잎 재질로 따로 만듦"""
    m, N, b, _ = mk.new_mat("M_AquaPlants")
    uv = uv_node(N, "UVMap")
    d = f"{k.EXPORT_DIR}/AquaPlants/T_AquaPlants"
    rnd = N.n("ShaderNodeSeparateXYZ")
    N.l(uv_node(N, "Sway"), rnd.inputs[0])
    col = N.mix(1.0, mk.tex(N, image(f"{d}_BC.png", True), uv), fm.grey(N, rnd.outputs[1], 0.70, 1.25), "MULTIPLY")
    N.l(col, b.inputs["Base Color"])
    b.inputs["Roughness"].default_value = 0.5
    b.inputs["Subsurface Weight"].default_value = 0.0
    return m


def clear(name, tint, gloss=1.0, rough=0.02, ior=1.45, back=False):
    """한 겹짜리 유리·물: 투명 + 비스듬할수록 센 반사"""
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    out, mix = nt.nodes.new("ShaderNodeOutputMaterial"), nt.nodes.new("ShaderNodeMixShader")
    tr, gl, fr = nt.nodes.new("ShaderNodeBsdfTransparent"), nt.nodes.new("ShaderNodeBsdfGlossy"), nt.nodes.new("ShaderNodeFresnel")
    tr.inputs["Color"].default_value = (*tint, 1)
    gl.inputs["Roughness"].default_value = rough
    #뒷면에서 볼 때 전반사로 거울이 되지 않게 굴절률을 뒤집음
    geo, sw = nt.nodes.new("ShaderNodeNewGeometry"), nt.nodes.new("ShaderNodeMix")
    sw.inputs["A"].default_value, sw.inputs["B"].default_value = ior, 1 / ior
    nt.links.new(geo.outputs["Backfacing"], sw.inputs["Factor"])
    nt.links.new(sw.outputs["Result"], fr.inputs["IOR"])
    mu = nt.nodes.new("ShaderNodeMath")
    mu.operation, mu.inputs[1].default_value = "MULTIPLY", gloss
    nt.links.new(fr.outputs[0], mu.inputs[0])
    nt.links.new(mu.outputs[0], mix.inputs[0])
    nt.links.new(tr.outputs[0], mix.inputs[1])
    nt.links.new(gl.outputs[0], mix.inputs[2])
    nt.links.new(mix.outputs[0], out.inputs["Surface"])
    m.diffuse_color = (*tint, 0.3)
    return m


def clear_mats():
    return dict(glass=clear("M_AquaGlass", (0.96, 0.985, 0.975)), tube=clear("M_AquaTube", (0.90, 0.97, 0.96)), edge=clear("M_AquaGlassEdge", (0.45, 0.80, 0.70), 1.6),
                fall=k.flat("M_AquaFall", (0.80, 0.88, 0.90), 0.15, alpha=0.45), surface=clear("M_AquaWater", (0.90, 0.97, 0.96), 1.0, 0.04, 1.33), body=clear("M_AquaWaterBody", (0.93, 0.975, 0.972), 0.0))


# ------------------------------------------------------------------ 묶기·내보내기
def make_kit(name, pieces, budget, size, do_bake, weights=None, gap=1.0, cut=False):
    """pieces: [(조각 이름, 부품 목록)]. 한 텍스처로 구워 SM_<조각>.fbx로 나눔"""
    old, rp.GAP = rp.GAP, gap

    try:
        out = rp.make_kit(name, pieces, budget, size, do_bake, weights=weights, cut=cut)
    finally:
        rp.GAP = old

    return out


def export_loose(asset, objs):
    """굽지 않는 메시(유리·물·잎·발광)를 SM_ 이름 그대로 내보냄"""
    for o in objs:
        k.export_objs([o], f"{k.EXPORT_DIR}/{asset}/{o.name}.fbx")


def shot(objs, path, samples=48, **kw):
    """Cycles 미리보기. --cpu면 CPU로 찍음"""
    if CPU:
        return pc.shot(objs, path, samples, **kw)

    sc = bpy.context.scene
    k._cycles(samples)
    sc.cycles.use_denoising, sc.cycles.transparent_max_bounces = True, 32
    k.shot(objs, path, **kw)
