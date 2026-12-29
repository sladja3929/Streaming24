"""Streaming24 house - procedural build (single-storey L-shaped cottage, about 90 m2).

Run headless (textures first: house_textures.py):
    blender -b --python ArtSource/Blender/scripts/house_build.py -- [--render] [--export]

Coordinates: metres, +X east, +Y north (back yard), Z up, ground at z = 0.
Origin = outer south-west corner of the main block. Front (porch) faces -Y.
All surfaces use world-scale tiling UVs (uv = metres / tile size), so any tiling material fits.
"""
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Vector

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")).replace("\\", "/")
KIT = f"{ROOT}/.claude/skills/blender-asset/scripts"
if KIT not in sys.path:
    sys.path.insert(0, KIT)
import ue5kit as k  # noqa: E402

ASSET = "House"
EXPORT = f"{k.EXPORT_DIR}/{ASSET}"
PREVIEW = f"{ROOT}/WorkData/House"

# ------------------------------------------------------------------ dimensions
ZF = 0.30            # finished floor
ZC = ZF + 2.50       # ceiling
ZW = 2.95            # exterior wall top (buried in the roof slab)
MX, MY = 11.0, 6.8   # main block
WX0, WX1, WY1 = 0.8, 6.8, 11.0   # north wing: bedroom + extra work room
WXC = (WX0 + WX1) / 2
PITCH = 7.0 / 12.0
ZR = 3.08            # roof top surface height above the wall line
GZ_MAIN = ZR + PITCH * MY / 2 - 0.10            # gable apex heights (just inside the roof slab)
GZ_WING = ZR + PITCH * (WX1 - WX0) / 2 - 0.10
FD, SL = (6.0, 6.96), (7.4, 9.2)                # front door and back sliding door openings (x range)
OH, RK, RTH = 0.45, 0.35, 0.17   # eave overhang, rake overhang, roof slab depth
PPITCH = 2.5 / 12.0  # porch roof

TILE = {"Siding": (2.0, 2.0), "Roof": (2.4, 2.24), "Floor": (2.0, 2.0), "Deck": (2.24, 2.24), "Wall": (2.0, 2.0),
        "Trim": (1.0, 1.0), "Door": (1.0, 1.0), "Concrete": (2.0, 2.0), "Tile": (0.8, 0.8), "Metal": (1.0, 1.0),
        "Glass": (1.0, 1.0), "GlassStudy": (1.0, 1.0)}
GLASS = ("Glass", "GlassStudy")                  # GlassStudy = the panes the record camera films, with a richer UE material
STUDY = 3.4                                      # the study is the corner room x, y < 3.4
MAT_ORDER = list(TILE)
MATS = {}


def r4(x):
    return round(x, 4)


# ------------------------------------------------------------------ mesh accumulator
def _normal(pts):
    n = Vector((0.0, 0.0, 0.0))
    for i in range(len(pts)):
        a, b = Vector(pts[i]), Vector(pts[(i + 1) % len(pts)])
        n.x += (a.y - b.y) * (a.z + b.z)
        n.y += (a.z - b.z) * (a.x + b.x)
        n.z += (a.x - b.x) * (a.y + b.y)
    return n.normalized()


class Part:
    def __init__(self, name):
        self.name, self.v, self.f, self.fm, self.fuv, self.fs, self.fx = name, [], [], [], [], [], []

    def face(self, pts, mat, uv="auto", smooth=False, facing=None, extra=None):
        """extra = one (u, v) per further UV layer, the same on the whole face (per-pane values for the glass material)."""
        pts = [tuple(p) for p in pts]
        if facing is not None and _normal(pts).dot(Vector(facing)) < 0:
            pts = pts[::-1]
            uv = uv[::-1] if isinstance(uv, list) else uv    # a list holds one (u, v) in metres per point
        i = len(self.v)
        self.v.extend(pts)
        self.f.append(list(range(i, i + len(pts))))
        self.fm.append(mat)
        self.fuv.append(uv)
        self.fs.append(smooth)
        self.fx.append(extra)

    def box(self, lo, hi, mat, uv="auto", skip=(), mats=None):
        x0, x1 = sorted((lo[0], hi[0]))
        y0, y1 = sorted((lo[1], hi[1]))
        z0, z1 = sorted((lo[2], hi[2]))
        faces = {
            "-x": [(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)],
            "+x": [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)],
            "-y": [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)],
            "+y": [(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)],
            "-z": [(x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0)],
            "+z": [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],
        }
        for key, pts in faces.items():
            if key in skip:
                continue
            m = (mats or {}).get(key, mat)
            self.face(pts, m[0] if isinstance(m, tuple) else m, uv=m[1] if isinstance(m, tuple) else uv)


def uv_axes(n, pts, mode):
    if abs(n.z) > 0.95:
        u = Vector((1.0, 0.0, 0.0))
    else:
        u = Vector((0.0, 0.0, 1.0)).cross(n).normalized()
    if mode == "up":                                         # upright grain, for boards cut into short pieces; "side" keeps it level
        u = Vector((0.0, 0.0, 1.0))
    if mode == "len":
        best = max(((pts[(i + 1) % len(pts)] - pts[i]) for i in range(len(pts))), key=lambda e: e.length)
        u = best.normalized()
    v = n.cross(u).normalized()
    if mode == "rot":
        u, v = v, -u
    return u, v


def build(part, collection=ASSET):
    me = bpy.data.meshes.new(part.name)
    me.from_pydata(part.v, [], part.f)
    me.update()
    used = set(part.fm)
    names = [m for m in MAT_ORDER if m in used]
    for m in names:
        me.materials.append(MATS[m])
    uvl = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:
        mat = part.fm[poly.index]
        poly.material_index = names.index(mat)
        poly.use_smooth = part.fs[poly.index]
        tu, tv = TILE[mat]
        if isinstance(part.fuv[poly.index], list):
            for li, (a, b) in zip(poly.loop_indices, part.fuv[poly.index]):
                uvl.data[li].uv = (a / tu, b / tv)
            continue
        pts = [me.vertices[i].co for i in poly.vertices]
        u, v = uv_axes(poly.normal, pts, part.fuv[poly.index])
        for li in poly.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            uvl.data[li].uv = (co.dot(u) / tu, co.dot(v) / tv)
    for n in range(max((len(x) for x in part.fx if x), default=0)):
        layer = me.uv_layers.new(name=f"UVPane{n + 1}")
        for poly in me.polygons:
            x = part.fx[poly.index]
            for li in poly.loop_indices:
                layer.data[li].uv = x[n] if x else (0.0, 0.0)
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    for e in bm.edges:                                       # a rounded face next to a flat one keeps its own normals
        if len({f.smooth for f in e.link_faces}) > 1:
            e.smooth = False
    ngons = [f for f in bm.faces if len(f.verts) > 4]
    if ngons:
        bmesh.ops.triangulate(bm, faces=ngons)
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new(part.name, me)
    k.coll(collection).objects.link(obj)
    return obj


# ------------------------------------------------------------------ primitives
def cyl(P, a, b, r0, r1, seg, mat, cap0=False, cap1=False):
    a, b = Vector(a), Vector(b)
    ax = (b - a).normalized()
    ref = Vector((0, 0, 1)) if abs(ax.z) < 0.9 else Vector((1, 0, 0))
    e1 = ax.cross(ref).normalized()
    e2 = ax.cross(e1)
    rad = [e1 * math.cos(2 * math.pi * i / seg) + e2 * math.sin(2 * math.pi * i / seg) for i in range(seg)]
    ring0, ring1 = [a + d * r0 for d in rad], [b + d * r1 for d in rad]
    for i in range(seg):
        j = (i + 1) % seg
        P.face([ring0[i], ring0[j], ring1[j], ring1[i]], mat, smooth=True, facing=rad[i] + rad[j])
    if cap0:
        P.face(ring0, mat, facing=-ax)
    if cap1:
        P.face(ring1, mat, facing=ax)


def beam(P, a, b, w, h, mat, up=(0, 0, 1), uv="len", caps=True):
    a, b, up = Vector(a), Vector(b), Vector(up)
    d = (b - a).normalized()
    if abs(d.dot(up)) > 0.95:
        up = Vector((1, 0, 0))
    s = d.cross(up).normalized()
    u2 = s.cross(d).normalized()
    off = [s * w / 2 + u2 * h / 2, -s * w / 2 + u2 * h / 2, -s * w / 2 - u2 * h / 2, s * w / 2 - u2 * h / 2]
    for i in range(4):
        j = (i + 1) % 4
        P.face([a + off[i], a + off[j], b + off[j], b + off[i]], mat, uv=uv, facing=off[i] + off[j])
    if caps:
        P.face([a + o for o in off], mat, facing=-d)
        P.face([b + o for o in off], mat, facing=d)


def slab(P, poly, zf, th, m_top, m_bot, edges, uv_top="auto"):
    """Roof plane: poly = CCW (x, y) outline, zf(x, y) = top height, plumb-cut edges."""
    area = sum(poly[i][0] * poly[(i + 1) % len(poly)][1] - poly[(i + 1) % len(poly)][0] * poly[i][1] for i in range(len(poly)))
    assert area > 0, "slab outline must be CCW"
    top = [(x, y, zf(x, y)) for x, y in poly]
    bot = [(x, y, z - th) for x, y, z in top]
    P.face(top, m_top, uv=uv_top)
    if m_bot:
        P.face(bot[::-1], m_bot)
    for i, m in enumerate(edges):
        j = (i + 1) % len(poly)
        if m:
            P.face([bot[i], bot[j], top[j], top[i]], m, uv="len")


class Fr:
    """Wall-local frame: u along the wall, d = depth from the outside face inwards (negative = outside), z."""

    def __init__(self, ax, p0, p1, ext):
        self.ax, self.p0, self.p1, self.ext = ax, p0, p1, ext or "neg"

    def dd(self, d):
        return self.p0 + d if self.ext == "neg" else self.p1 - d

    def box(self, P, u0, u1, d0, d1, z0, z1, mat="Trim", uv="len"):
        a, b = self.dd(d0), self.dd(d1)
        if self.ax == "x":
            P.box((u0, a, z0), (u1, b, z1), mat, uv=uv)
        else:
            P.box((a, u0, z0), (b, u1, z1), mat, uv=uv)

    def out(self):
        s = -1.0 if self.ext == "neg" else 1.0
        return Vector((0, s, 0)) if self.ax == "x" else Vector((s, 0, 0))

    def glass(self, P, u0, u1, d, z0, z1):
        c = self.dd(d)
        if self.ax == "x":
            pts = [(u0, c, z0), (u1, c, z0), (u1, c, z1), (u0, c, z1)]
        else:
            pts = [(c, u0, z0), (c, u1, z0), (c, u1, z1), (c, u0, z1)]
        if max(pts[1][0], pts[1][1]) > STUDY:
            P.face(pts, "Glass", facing=self.out())
            return
        # UV0 = metres from the lower corner, layer 1 = pane size (m), layer 2 = two random numbers of the pane
        w, h = u1 - u0, z1 - z0
        rnd = random.Random(f"{self.ax}{u0:.3f}{z0:.3f}")
        P.face(pts, "GlassStudy", uv=[(0.0, 0.0), (w, 0.0), (w, h), (0.0, h)], facing=self.out(), extra=[(w, h), (rnd.random(), rnd.random())])

    def pt(self, u, d, z):
        c = self.dd(d)
        return (u, c, z) if self.ax == "x" else (c, u, z)

    def _dir(self, u, d, z):
        """Local direction -> world."""
        return Vector(self.pt(u, d, z)) - Vector(self.pt(0.0, 0.0, 0.0))

    def sweep(self, P, axis, a, b, sec, mat="Trim", caps=True, open_ends=(), smooth=(), splits=()):
        """Extrude a closed section along "u" (section = (z, d)) or "z" (section = (u, d)). open_ends = segment indexes left out (against
        the wall or another member), splits = extra stations, so neighbours that end there share the vertices."""
        def at(s, p):
            return self.pt(s, p[1], p[0]) if axis == "u" else self.pt(p[0], p[1], s)

        n = len(sec)
        area = sum(sec[i][0] * sec[(i + 1) % n][1] - sec[(i + 1) % n][0] * sec[i][1] for i in range(n))
        run = [sec[0][0] + sec[0][1]]                        # unrolled UV: the paint runs on round the section
        for i in range(n):
            run.append(run[-1] + math.dist(sec[i], sec[(i + 1) % n]))
        st = [a, *sorted(s for s in splits if a + 1e-4 < s < b - 1e-4), b]
        for i in range(n):
            if i in open_ends:
                continue
            p, q = sec[i], sec[(i + 1) % n]
            nx, nd = (q[1] - p[1], p[0] - q[0]) if area > 0 else (p[1] - q[1], q[0] - p[0])
            f = self._dir(0.0, nd, nx) if axis == "u" else self._dir(nx, nd, 0.0)
            for s0, s1 in zip(st, st[1:]):
                P.face([at(s0, p), at(s1, p), at(s1, q), at(s0, q)], mat, uv=[(s0, run[i]), (s1, run[i]), (s1, run[i + 1]), (s0, run[i + 1])],
                       smooth=i in smooth, facing=f)
        if caps:
            for s, sg in ((a, -1.0), (b, 1.0)):
                P.face([at(s, p) for p in sec], mat, facing=self._dir(sg, 0, 0) if axis == "u" else self._dir(0, 0, sg))

    def ring(self, P, rect, sec, sides="lrbt", smooth=(), butt=(), extra=None, close=""):
        """Run a section round an opening. sec = (offset into the opening, depth), from the room side to the outside; corners are mitred,
        segments in `butt` run the stiles through like real joinery. extra = {side: more width from the first butt segment on},
        close = sides whose outer edge is seen. -> clear rectangle (u0, u1, z0, z1)."""
        ex = {s: (extra or {}).get(s, 0.0) for s in "lrbt"}
        first = butt[0] if butt else len(sec)
        last = max((i for i in range(len(sec)) if sec[i][0] > 0.0), default=0)

        def corner(i):
            o = sec[i][0]
            w = {s: 0.0 if s not in sides else o + ex[s] if first < i <= last else o for s in "lrbt"}
            return rect[0] + w["l"], rect[1] - w["r"], rect[2] + w["b"], rect[3] - w["t"]

        run = [0.0]
        for p, q in zip(sec, sec[1:]):
            run.append(run[-1] + math.dist(p, q))
        inward = dict(l=(1, 0), r=(-1, 0), b=(0, 1), t=(0, -1))

        def quad(s, A, B, i, sm=False):
            (al, ar, ab, at), (bl, br, bb, bt), da, db = A, B, sec[i][1], sec[i + 1][1]
            pts = dict(l=[(al, da, ab), (al, da, at), (bl, db, bt), (bl, db, bb)], r=[(ar, da, ab), (ar, da, at), (br, db, bt), (br, db, bb)],
                       b=[(al, da, ab), (ar, da, ab), (br, db, bb), (bl, db, bb)], t=[(al, da, at), (ar, da, at), (br, db, bt), (bl, db, bt)])[s]
            do, dd = sec[i + 1][0] - sec[i][0], db - da
            iu, iz = inward[s]
            va = dict(l=rect[0], r=rect[1], b=rect[2], t=rect[3])[s] + run[i]
            vs = (va, va, va + run[i + 1] - run[i], va + run[i + 1] - run[i])
            P.face([self.pt(*p) for p in pts], "Trim", uv=[(p[2] if s in "lr" else p[0], v) for p, v in zip(pts, vs)], smooth=sm,
                   facing=self._dir(iu * -dd, do, iz * -dd))

        for i in range(len(sec) - 1):
            A, B = corner(i), corner(i + 1)
            if i in butt:                                    # stiles full height, rails between them
                d, f = sec[i][1], self._dir(0, 1, 0)
                for x0, x1 in ((A[0], B[0]), (B[1], A[1])):
                    zs = [A[2], B[2], B[3], A[3]]
                    for za, zz in zip(zs, zs[1:]):
                        P.face([self.pt(x0, d, za), self.pt(x1, d, za), self.pt(x1, d, zz), self.pt(x0, d, zz)], "Trim", uv="up", facing=f)
                for za, zz in ((A[2], B[2]), (B[3], A[3])):
                    P.face([self.pt(B[0], d, za), self.pt(B[1], d, za), self.pt(B[1], d, zz), self.pt(B[0], d, zz)], "Trim", uv="side", facing=f)
                continue
            for s in sides:
                quad(s, A, B, i, i in smooth)
        for s in close:
            z = rect[2] if s == "b" else rect[3]
            P.face([self.pt(rect[0], sec[0][1], z), self.pt(rect[1], sec[0][1], z), self.pt(rect[1], sec[-1][1], z), self.pt(rect[0], sec[-1][1], z)],
                   "Trim", uv="side", facing=(0, 0, 1 if s == "t" else -1))
        return corner(max(range(len(sec)), key=lambda i: sec[i][0]))


# ------------------------------------------------------------------ walls
def hung(u0, u1, sill=0.9, cols=2):
    return (u0, u1, ZF + sill, ZF + 2.1, "win", dict(cols=cols, hung=True))


WALLS = [
    # exterior - main block
    dict(n="S", ax="x", p0=0.0, p1=0.2, a0=0.0, a1=MX, ext="neg", caps="-u+u", ops=[
        (0.95, 2.65, ZF + 0.9, ZF + 2.1, "win", dict(cols=3)),      # record desk window
        (4.4, 5.2, ZF + 1.15, ZF + 2.1, "win", dict(cols=2)),       # kitchen
        (FD[0], FD[1], ZF, ZF + 2.12, "front"),
        (7.5, 9.0, ZF + 0.65, ZF + 2.1, "win", dict(cols=3))]),
    dict(n="E", ax="y", p0=MX - 0.2, p1=MX, a0=0.2, a1=MY - 0.2, ext="pos", ops=[(2.45, 4.45, ZF + 0.9, ZF + 2.1, "win", dict(cols=3))]),
    dict(n="N1", ax="x", p0=MY - 0.2, p1=MY, a0=0.0, a1=WX0, ext="pos", caps="-u", ops=[]),
    dict(n="N2", ax="x", p0=MY - 0.2, p1=MY, a0=WX0, a1=WX1, ext=None, ops=[
        (2.8, 3.66, ZF, ZF + 2.08, "door"), (4.0, 4.86, ZF, ZF + 2.08, "door")]),
    dict(n="N3", ax="x", p0=MY - 0.2, p1=MY, a0=WX1, a1=MX, ext="pos", caps="+u", ops=[(SL[0], SL[1], ZF, ZF + 2.12, "slider")]),
    dict(n="W", ax="y", p0=0.0, p1=0.2, a0=0.2, a1=MY - 0.2, ext="neg", ops=[
        hung(1.2, 2.3), (4.7, 5.3, ZF + 1.4, ZF + 2.1, "win", dict(cols=1))]),
    # exterior - north wing
    dict(n="WW", ax="y", p0=WX0, p1=WX0 + 0.2, a0=MY, a1=WY1 - 0.2, ext="neg", ops=[hung(8.2, 9.4)]),
    dict(n="WN", ax="x", p0=WY1 - 0.2, p1=WY1, a0=WX0, a1=WX1, ext="pos", caps="-u+u", ops=[
        hung(1.8, 3.0), (4.5, 5.9, ZF + 0.9, ZF + 2.1, "win", dict(cols=3))]),
    dict(n="WE", ax="y", p0=WX1 - 0.2, p1=WX1, a0=MY, a1=WY1 - 0.2, ext="pos", ops=[hung(8.5, 9.7)]),
    # partitions (the hall has no wall towards the living room: it is an open 2.6 m wide alcove)
    dict(n="P2", ax="x", p0=3.3, p1=3.4, a0=0.2, a1=3.5, ext=None, z1=ZC, ops=[(2.5, 3.36, ZF, ZF + 2.08, "door")]),
    dict(n="P3", ax="y", p0=3.5, p1=3.6, a0=0.2, a1=3.4, ext=None, z1=ZC, caps="+u", capm="Wall", ops=[]),
    dict(n="P4", ax="y", p0=2.2, p1=2.3, a0=3.4, a1=MY - 0.2, ext=None, z1=ZC, ops=[(3.8, 4.66, ZF, ZF + 2.08, "door")]),
    dict(n="P5", ax="y", p0=3.8, p1=3.9, a0=MY, a1=WY1 - 0.2, ext=None, z1=ZC, ops=[]),
]


def wall(P, w):
    ax, p0, p1, a0, a1 = w["ax"], w["p0"], w["p1"], w["a0"], w["a1"]
    z0, z1, ext = ZF, w.get("z1", ZW), w.get("ext")
    m_neg = "Siding" if ext == "neg" else "Wall"
    m_pos = "Siding" if ext == "pos" else "Wall"
    ops = [tuple(r4(x) for x in o[:4]) for o in w["ops"]]
    us = sorted({r4(a0), r4(a1), *[o[0] for o in ops], *[o[1] for o in ops]})
    zs = sorted({r4(z0), r4(z1), *[o[2] for o in ops], *[o[3] for o in ops]})

    def pt(u, d, z):
        return (u, d, z) if ax == "x" else (d, u, z)

    def quad(pts, mat):
        P.face(pts if ax == "x" else pts[::-1], mat)

    def solid(i, j):
        uc, zc = (us[i] + us[i + 1]) / 2, (zs[j] + zs[j + 1]) / 2
        return not any(o[0] < uc < o[1] and o[2] < zc < o[3] for o in ops)

    for i in range(len(us) - 1):
        for j in range(len(zs) - 1):
            if not solid(i, j):
                continue
            ua, ub, za, zb = us[i], us[i + 1], zs[j], zs[j + 1]
            quad([pt(ua, p0, za), pt(ub, p0, za), pt(ub, p0, zb), pt(ua, p0, zb)], m_neg)
            quad([pt(ub, p1, za), pt(ua, p1, za), pt(ua, p1, zb), pt(ub, p1, zb)], m_pos)
    caps, cm = w.get("caps", ""), w.get("capm", "Siding")
    if "-u" in caps:
        quad([pt(a0, p1, z0), pt(a0, p0, z0), pt(a0, p0, z1), pt(a0, p1, z1)], cm)
    if "+u" in caps:
        quad([pt(a1, p0, z0), pt(a1, p1, z0), pt(a1, p1, z1), pt(a1, p0, z1)], cm)
    # baseboards on interior sides
    runs, cur = [], None
    for i in range(len(us) - 1):
        if solid(i, 0):
            cur = [us[i], us[i + 1]] if cur is None else [cur[0], us[i + 1]]
        elif cur:
            runs.append(cur)
            cur = None
    if cur:
        runs.append(cur)
    for side in ("neg", "pos"):
        if ext == side:
            continue
        d0, d1 = (p0 - 0.012, p0) if side == "neg" else (p1, p1 + 0.012)
        for ua, ub in runs:
            P.box(pt(ua, d0, z0), pt(ub, d1, z0 + 0.09), "Trim", uv="len")


# window sections, metres. Lists run round the wood from the room side to the outside.
def arc(x0, d0, x1, d1, n, first="x"):
    """Quarter ellipse from (x0, d0) to (x1, d1), both ends included. first = axis it sets off along."""
    out = []
    for i in range(n + 1):
        t = math.pi / 2 * i / n
        a, b = math.sin(t), 1.0 - math.cos(t)
        out.append((x0 + (x1 - x0) * (a if first == "x" else b), d0 + (d1 - d0) * (b if first == "x" else a)))
    return out


def sash_section(face, back, flat):
    """Sash member from its outer edge towards the glass: eased edge, flat, sloped quirk, ovolo; putty slope outside. -> points, smooth flags."""
    m = [(0.0, face - 0.012), (0.0, face - 0.003), (0.003, face), (flat, face), (flat + 0.0035, face - 0.0035)]   # a square quirk aliases into dots on the broadcast
    ov = arc(flat + 0.0035, face - 0.0035, flat + 0.013, face - 0.014, 4)
    end = flat + 0.017
    m += ov[1:] + [(end, face - 0.014), (end, back + 0.014), (flat + 0.002, back), (0.0, back)]
    return m, [4, 5, 6, 7], 2                                # smooth segments, index of the butt-jointed flat


STILE, MEET = 0.030, 0.028      # flat width of a perimeter stile and of a stile next to a mullion bead
RAIL = 0.014                    # a bottom rail is this much taller


def window(P, fr, T, u0, u1, zb, zt, cols=1, hung=False):
    """Painted wood window in real members. Casements: one sash per column, a bead over each joint, lever latches and hinges.
    hung: two sashes on their own tracks with `cols` lites each, a sash lock and lifts. (u0, u1, zb, zt) = rough opening."""
    L = 0.022
    a0, a1, c0, c1 = u0 + L, u1 - L, zb + L, zt - L          # clear opening; the stool top is at c0

    # jamb liner. Its room edge is eased: the 7 mm left of it beside the casing reads as a line
    e = 0.003
    jamb = [(-L, T), (-e, T), (0.0, T - e), (0.0, 0.0), (-L, 0.0)]
    fr.sweep(P, "z", c0 - 0.02, zt, [(a0 + o, d) for o, d in jamb], open_ends=(4,))
    fr.sweep(P, "z", c0 - 0.02, zt, [(a1 - o, d) for o, d in jamb], open_ends=(4,))
    fr.sweep(P, "u", a0, a1, [(c1 - o, d) for o, d in jamb], open_ends=(4,), caps=False)

    # exterior: casings, head with a sloped drip cap, sloped sill with a drip edge
    cw, ct = 0.085, 0.022
    ext = [(-cw, 0.0), (-cw, 0.004 - ct), (0.004 - cw, -ct), (-0.004, -ct), (0.0, 0.004 - ct), (0.0, 0.0)]
    fr.sweep(P, "z", zb, c1, [(a0 + o, d) for o, d in ext], caps=False, open_ends=(5,))
    fr.sweep(P, "z", zb, c1, [(a1 - o, d) for o, d in ext], caps=False, open_ends=(5,))
    h1 = zt + 0.09
    fr.sweep(P, "u", a0 - cw - 0.012, a1 + cw + 0.012,
             [(c1, 0.0), (c1, 0.003 - ct - 0.004), (c1 + 0.003, -ct - 0.004), (h1, -ct - 0.004), (h1, 0.0)], open_ends=(4,))
    fr.sweep(P, "u", a0 - cw - 0.030, a1 + cw + 0.030,
             [(h1, 0.0), (h1, -0.040), (h1 + 0.004, -0.044), (h1 + 0.014, -0.044), (h1 + 0.024, 0.0)], open_ends=(4,))
    s0, s1 = a0 - cw - 0.025, a1 + cw + 0.025
    zn, zw = zb + 0.004, zb + 0.013                          # sill top at the nose and at the wall face
    fr.sweep(P, "u", s0, s1, [(zw, 0.0), (zn, -0.056), (zn - 0.004, -0.060), (zb - 0.034, -0.060), (zb - 0.034, -0.050),
                              (zb - 0.026, -0.046), (zb - 0.034, -0.042), (zb - 0.040, 0.0)], open_ends=(7,), splits=(a0, a1))
    P.face([fr.pt(a0, 0.0, zw), fr.pt(a1, 0.0, zw), fr.pt(a1, 0.056, c0), fr.pt(a0, 0.056, c0)], "Trim", uv="len", facing=(0, 0, 1))

    # room side: stool with a round nose and horns, cove, apron
    st, nose = 0.028, T + 0.052
    iw, it, rv = 0.070, 0.019, 0.007                         # casing width and thickness, reveal
    k0, k1 = a0 - rv - iw, a1 + rv + iw
    r = st / 2
    round_ = [(c0 - r + r * math.cos(math.pi * i / 8), nose - r + r * math.sin(math.pi * i / 8)) for i in range(9)]
    fr.sweep(P, "u", k0 - 0.026, k1 + 0.026, [(c0, T)] + round_ + [(c0 - st, T)], open_ends=(10,), smooth=range(1, 9), splits=(a0, a1))
    P.face([fr.pt(a0, 0.056, c0), fr.pt(a1, 0.056, c0), fr.pt(a1, T, c0), fr.pt(a0, T, c0)], "Trim", uv="len", facing=(0, 0, 1))
    zc = c0 - st
    cove = [(zc - 0.014 + 0.014 * math.cos(math.pi * i / 6), T + 0.030 - 0.014 * math.sin(math.pi * i / 6)) for i in range(4)]
    fr.sweep(P, "u", k0 + 0.004, k1 - 0.004, [(zc, T)] + cove + [(zb - 0.092, T + 0.016), (zb - 0.098, T + 0.010), (zb - 0.098, T)],
             open_ends=(0, 7), smooth=(1, 2, 3))

    # room side: flat casings with eased edges, then fillet, frieze and cap
    cas = [(0.0, T), (0.0, T + it - 0.004), (0.004, T + it), (iw - 0.004, T + it), (iw, T + it - 0.004), (iw, T)]
    z1 = c1 + rv
    fr.sweep(P, "z", c0, z1, [(a0 - rv - o, d) for o, d in cas], caps=False, open_ends=(5,))
    fr.sweep(P, "z", c0, z1, [(a1 + rv + o, d) for o, d in cas], caps=False, open_ends=(5,))
    fil = [(z1 + 0.008 - 0.008 * math.cos(math.pi * i / 6), T + 0.023 + 0.008 * math.sin(math.pi * i / 6)) for i in range(7)]
    fr.sweep(P, "u", k0 - 0.010, k1 + 0.010, [(z1, T)] + fil + [(z1 + 0.016, T)], open_ends=(8,), smooth=range(1, 7), splits=(k0, k0 + iw, k1 - iw, k1))
    z2 = z1 + 0.016 + 0.072
    fr.sweep(P, "u", k0, k1, [(z1 + 0.016, T), (z1 + 0.016, T + it), (z2, T + it), (z2, T)], caps=True, open_ends=(3,))
    cap = arc(z2 - 0.012, T + it, z2, T + it + 0.014, 3, first="x")
    fr.sweep(P, "u", k0 - 0.024, k1 + 0.024, [(z2 - 0.012, T)] + cap + [(z2, T + it + 0.021), (z2 + 0.016, T + it + 0.021), (z2 + 0.021, T + it + 0.016),
                                                                       (z2 + 0.021, T)], open_ends=(8,), smooth=(1, 2, 3))

    if hung:
        # stop on three sides; the upper sash runs 36 mm further out than the lower one
        lo, up = (0.096, 0.062), (0.060, 0.026)
        stop = [(0.0, 0.118), (0.008, 0.118), (0.013, 0.113), (0.013, 0.097), (0.0, 0.097)]
        fr.ring(P, (a0, a1, c0, c1), stop, sides="lrt")
        zm = (c0 + c1) / 2 + 0.01
        w = STILE + 0.008
        for face, back, za, zz, bottom, close in ((*lo, c0, zm + 0.020, 0.022, "t"), (*up, zm - 0.020, c1, 0.0, "b")):
            sec, sm, fl = sash_section(face, back, w)
            ex = dict(b=bottom if close == "t" else -0.012, t=-0.012 if close == "t" else 0.0)
            in_ = fr.ring(P, (a0, a1, za, zz), sec, smooth=sm, butt=(fl,), extra=ex, close=close)
            for c in range(1, cols):
                muntin(P, fr, in_[0] + (in_[1] - in_[0]) * c / cols, in_[2] - 0.016, in_[3] + 0.016, face - 0.005, back + 0.003)
            fr.glass(P, in_[0] - 0.005, in_[1] + 0.005, back + 0.017, in_[2] - 0.005, in_[3] + 0.005)
        um = (a0 + a1) / 2
        sash_lock(P, fr, um, zm + 0.020, lo[0])
        for s in (-1, 1):
            sash_lift(P, fr, um + s * (a1 - a0) * 0.27, c0 + 0.032, lo[0])
        return

    face, back, ledge = 0.090, 0.050, 0.010
    # stop filling the ledge around the sashes, solid so that nothing shows through from outside
    fr.ring(P, (a0, a1, c0, c1), [(0.0, 0.078), (ledge, 0.078), (ledge, back), (0.0, back)], sides="lrt")
    us = [a0 + ledge] + [a0 + (a1 - a0) * c / cols for c in range(1, cols)] + [a1 - ledge]
    zh = c0 + 0.32 * (c1 - c0)
    for i in range(cols):
        ua, ub = us[i], us[i + 1]
        sec, sm, fl = sash_section(face, back, STILE)
        ex = dict(b=RAIL, l=0.0 if i == 0 else MEET - STILE, r=0.0 if i == cols - 1 else MEET - STILE)
        in_ = fr.ring(P, (ua, ub, c0, c1 - ledge), sec, smooth=sm, butt=(fl,), extra=ex)
        fr.glass(P, in_[0] - 0.005, in_[1] + 0.005, 0.070, in_[2] - 0.005, in_[3] + 0.005)
        if i:                                                # half-round bead over the joint, inside and out
            for d, s, h in ((face, 1, 0.009), (back, -1, 0.007)):
                bead = [(ua - 0.008 * math.cos(math.pi * j / 6), d + s * (0.002 + (h - 0.002) * math.sin(math.pi * j / 6))) for j in range(7)]
                fr.sweep(P, "z", c0, c1 - ledge, [(ua - 0.008, d)] + bead + [(ua + 0.008, d)], open_ends=(8,), smooth=range(1, 7))
        # the outer sashes open: hinges on the jamb, latch on the other stile. A middle light is fixed
        if cols == 1 or i == 0:
            hinges, latch, s = ua, ub, -1
        elif i == cols - 1:
            hinges, latch, s = ub, ua, 1
        else:
            continue
        for z in (c0 + 0.13 * (c1 - c0), c0 + 0.87 * (c1 - c0)):
            hinge(P, fr, hinges, z, 0.086)
        latch_lever(P, fr, latch + s * 0.018, zh, face)


def muntin(P, fr, u, z0, z1, face, back):
    """Glazing bar 22 mm wide: ovolo to a flat nose inside, putty slope outside."""
    o = arc(0.004, face, 0.011, face - 0.010, 3)
    half = [*o, (0.011, back + 0.011), (0.004, back)]
    pts = [(u + x, d) for x, d in half] + [(u - x, d) for x, d in half[::-1]]
    fr.sweep(P, "z", z0, z1, pts, caps=False, smooth=(0, 1, 2, 8, 9, 10))


def hinge(P, fr, u, z, d):
    for a, b, r in ((-0.036, -0.0125, 0.0052), (-0.0115, 0.0115, 0.0052), (0.0125, 0.036, 0.0052)):
        cyl(P, fr.pt(u, d, z + a), fr.pt(u, d, z + b), r, r, 8, "Metal", cap0=True, cap1=True)
    cyl(P, fr.pt(u, d, z - 0.036), fr.pt(u, d, z - 0.042), 0.0042, 0.0022, 8, "Metal", cap1=True)
    cyl(P, fr.pt(u, d, z + 0.036), fr.pt(u, d, z + 0.042), 0.0042, 0.0022, 8, "Metal", cap1=True)


def latch_lever(P, fr, u, z, d):
    """Lever latch: oblong plate, neck, lever hanging straight down when shut."""
    n, hw, hh = 5, 0.009, 0.034
    out = [(u + hw * math.cos(math.pi * i / n), z + hh - hw + hw * math.sin(math.pi * i / n)) for i in range(n + 1)]
    out += [(u - hw * math.cos(math.pi * i / n), z - hh + hw - hw * math.sin(math.pi * i / n)) for i in range(n + 1)]
    inn = [(u + (x - u) * 0.82, z + (y - z) * 0.94) for x, y in out]
    m = len(out)
    for i in range(m):
        j = (i + 1) % m
        mid = Vector(fr.pt((out[i][0] + out[j][0]) / 2, 0, (out[i][1] + out[j][1]) / 2)) - Vector(fr.pt(u, 0, z))
        P.face([fr.pt(out[i][0], d, out[i][1]), fr.pt(out[j][0], d, out[j][1]), fr.pt(inn[j][0], d + 0.003, inn[j][1]),
                fr.pt(inn[i][0], d + 0.003, inn[i][1])], "Metal", facing=mid - fr.out() * 0.02)
    P.face([fr.pt(x, d + 0.003, y) for x, y in inn], "Metal", facing=-fr.out())
    cyl(P, fr.pt(u, d + 0.002, z), fr.pt(u, d + 0.022, z), 0.0075, 0.0060, 10, "Metal")
    cyl(P, fr.pt(u, d + 0.018, z), fr.pt(u, d + 0.030, z), 0.0095, 0.0085, 10, "Metal", cap0=True, cap1=True)
    path = [(0.002, 0.024, 0.0070), (-0.030, 0.026, 0.0052), (-0.066, 0.027, 0.0056), (-0.088, 0.025, 0.0074), (-0.096, 0.024, 0.0040)]
    rings = [[fr.pt(u + r * math.cos(math.pi * j / 4), d + dd + r * math.sin(math.pi * j / 4), z + dz) for j in range(8)] for dz, dd, r in path]
    for A, B in zip(rings, rings[1:]):
        for j in range(8):
            t = math.pi * (j + 0.5) / 4
            P.face([A[j], A[(j + 1) % 8], B[(j + 1) % 8], B[j]], "Metal", smooth=True, facing=Vector(fr.pt(math.cos(t), math.sin(t), 0)) - Vector(fr.pt(0, 0, 0)))
    P.face(rings[-1], "Metal", facing=(0, 0, -1))


def sash_lock(P, fr, u, z, d):
    """Cam lock on top of the lower meeting rail."""
    fr.box(P, u - 0.027, u + 0.027, d - 0.027, d - 0.005, z, z + 0.004, mat="Metal")
    cyl(P, fr.pt(u, d - 0.016, z + 0.004), fr.pt(u, d - 0.016, z + 0.015), 0.0105, 0.0085, 10, "Metal", cap1=True)
    cyl(P, fr.pt(u - 0.004, d - 0.015, z + 0.011), fr.pt(u + 0.034, d - 0.004, z + 0.012), 0.0050, 0.0036, 8, "Metal", cap0=True, cap1=True)


def sash_lift(P, fr, u, z, d):
    """Hook lift on the bottom rail: plate with a lip curling into the room."""
    fr.box(P, u - 0.021, u + 0.021, d, d + 0.0025, z - 0.014, z + 0.016, mat="Metal")
    lip = [(z - 0.012, d + 0.0025), (z - 0.013, d + 0.012), (z - 0.007, d + 0.020), (z + 0.001, d + 0.022), (z + 0.001, d + 0.019),
           (z - 0.005, d + 0.017), (z - 0.009, d + 0.011), (z - 0.008, d + 0.0025)]
    fr.sweep(P, "u", u - 0.017, u + 0.017, lip, mat="Metal", open_ends=(7,))


def door_frame(P, fr, T, u0, u1, zb, zt, ext=False, L=0.02):
    def B(*a, **kw):
        fr.box(P, *a, **kw)

    B(u0, u0 + L, 0, T, zb, zt)
    B(u1 - L, u1, 0, T, zb, zt)
    B(u0 + L, u1 - L, 0, T, zt - L, zt)
    iw, it = 0.07, 0.016                                     # casings flush with the liner, as in window()
    B(u0 - iw, u0 + L, T, T + it, zb, zt - L)
    B(u1 - L, u1 + iw, T, T + it, zb, zt - L)
    B(u0 - iw, u1 + iw, T, T + it, zt - L, zt + iw)
    if ext:
        cw, ct = 0.085, 0.022
        B(u0 - cw, u0 + L, -ct, 0, zb, zt - L)
        B(u1 - L, u1 + cw, -ct, 0, zb, zt - L)
        B(u0 - cw - 0.02, u1 + cw + 0.02, -ct - 0.01, 0, zt - L, zt + 0.11)
        B(u0, u1, -0.035, T + 0.012, zb - 0.03, zb + 0.012, mat="Deck")
    else:
        B(u0 - iw, u0 + L, -it, 0, zb, zt - L)
        B(u1 - L, u1 + iw, -it, 0, zb, zt - L)
        B(u0 - iw, u1 + iw, -it, 0, zt - L, zt + iw)


def glazed_panel(P, box, glass, u0, u1, z0, z1, st=0.055, bottom=0.07):
    """Sliding-door style panel: frame + one pane. box(u0,u1,z0,z1), glass(u0,u1,z0,z1) are callbacks."""
    box(u0, u0 + st, z0, z1)
    box(u1 - st, u1, z0, z1)
    box(u0 + st, u1 - st, z1 - st, z1)
    box(u0 + st, u1 - st, z0, z0 + bottom)
    glass(u0 + st, u1 - st, z0 + bottom, z1 - st)


def slider(P, fr, T, u0, u1, zb, zt):
    door_frame(P, fr, T, u0, u1, zb, zt, ext=True, L=0.03)
    um = (u0 + u1) / 2
    glazed_panel(P,
                 lambda a, b, c, d: fr.box(P, a, b, 0.045, 0.08, c, d),
                 lambda a, b, c, d: fr.glass(P, a, b, 0.0625, c, d),
                 um - 0.03, u1 - 0.03, zb + 0.02, zt - 0.03)


def build_walls():
    P = Part("SM_House_Walls")
    for w in WALLS:
        wall(P, w)
        T = w["p1"] - w["p0"]
        fr = Fr(w["ax"], w["p0"], w["p1"], w.get("ext"))
        for o in w["ops"]:
            u0, u1, zb, zt, kind = o[:5]
            if kind == "win":
                window(P, fr, T, u0, u1, zb, zt, **o[5])
            elif kind == "slider":
                slider(P, fr, T, u0, u1, zb, zt)
            else:
                door_frame(P, fr, T, u0, u1, zb, zt, ext=(kind == "front"))
    # gable ends
    P.face([(MX, 0, ZW), (MX, MY, ZW), (MX, MY / 2, GZ_MAIN)], "Siding", facing=(1, 0, 0))
    P.face([(0, 0, ZW), (0, MY, ZW), (0, MY / 2, GZ_MAIN)], "Siding", facing=(-1, 0, 0))
    P.face([(WX0, WY1, ZW), (WX1, WY1, ZW), (WXC, WY1, GZ_WING)], "Siding", facing=(0, 1, 0))
    P.box((3.5, 3.4, ZF), (3.6, 3.412, ZF + 0.09), "Trim", uv="len")     # baseboard on the free end of P3
    zv = GZ_MAIN - 1.03
    for fr, c, z, w_, h_ in ((Fr("y", MX - 0.2, MX, "pos"), MY / 2, zv, 0.36, 0.46), (Fr("y", 0.0, 0.2, "neg"), MY / 2, zv, 0.36, 0.46),
                             (Fr("x", WY1 - 0.2, WY1, "pos"), WXC, GZ_WING - 1.03, 0.36, 0.46)):
        fr.box(P, c - w_ / 2 - 0.04, c + w_ / 2 + 0.04, -0.012, 0, z - 0.04, z + h_ + 0.04, mat="Metal")
        fr.box(P, c - w_ / 2 - 0.04, c - w_ / 2, -0.028, 0, z - 0.04, z + h_ + 0.04)
        fr.box(P, c + w_ / 2, c + w_ / 2 + 0.04, -0.028, 0, z - 0.04, z + h_ + 0.04)
        fr.box(P, c - w_ / 2, c + w_ / 2, -0.028, 0, z + h_, z + h_ + 0.04)
        fr.box(P, c - w_ / 2 - 0.06, c + w_ / 2 + 0.06, -0.04, 0, z - 0.065, z)
        n = int(h_ / 0.065)
        for i in range(n):
            zz = z + (i + 0.5) * h_ / n
            fr.box(P, c - w_ / 2, c + w_ / 2, -0.024, 0, zz - 0.02, zz + 0.012)
    # wall lanterns beside the front door and the back sliding door
    for fr, u in ((Fr("x", 0.0, 0.2, "neg"), FD[1] + 0.22), (Fr("x", MY - 0.2, MY, "pos"), SL[1] + 0.22)):
        z = ZF + 1.78
        fr.box(P, u - 0.05, u + 0.05, -0.015, 0, z - 0.02, z + 0.16, mat="Metal")
        fr.box(P, u - 0.02, u + 0.02, -0.09, -0.015, z + 0.10, z + 0.13, mat="Metal")
        fr.box(P, u - 0.065, u + 0.065, -0.155, -0.025, z + 0.07, z + 0.10, mat="Metal")
        fr.box(P, u - 0.045, u + 0.045, -0.135, -0.045, z - 0.09, z + 0.07, mat="Glass")
        fr.box(P, u - 0.055, u + 0.055, -0.145, -0.035, z - 0.11, z - 0.09, mat="Metal")
    # foundation
    P.box((0.03, 0.03, 0), (MX - 0.03, MY - 0.03, ZF), "Concrete", skip=("+z", "-z"))
    P.box((WX0 + 0.03, MY - 0.03, 0), (WX1 - 0.03, WY1 - 0.03, ZF), "Concrete", skip=("+z", "-z", "-y"))
    # skirt board (outline edges with door gaps)
    th, z0, z1 = 0.022, 0.25, 0.40
    for (xa, ya, xb, yb, nx, ny, gaps) in (
            (0, 0, MX, 0, 0, -1, [(FD[0] - 0.1, FD[1] + 0.1)]), (MX, 0, MX, MY, 1, 0, []),
            (WX1, MY, MX, MY, 0, 1, [(SL[0] - 0.1, SL[1] + 0.1)]),
            (WX1, MY, WX1, WY1, 1, 0, []), (WX0, WY1, WX1, WY1, 0, 1, []), (WX0, MY, WX0, WY1, -1, 0, []),
            (0, MY, WX0, MY, 0, 1, []), (0, 0, 0, MY, -1, 0, [])):
        horiz = ny != 0
        a, b = (xa - th, xb + th) if horiz else (ya - th, yb + th)
        cuts = [a] + [c for g in gaps for c in g] + [b]
        for i in range(0, len(cuts), 2):
            if horiz:
                P.box((cuts[i], ya, z0), (cuts[i + 1], ya + ny * th, z1), "Trim", uv="len")
            else:
                P.box((xa, cuts[i], z0), (xa + nx * th, cuts[i + 1], z1), "Trim", uv="len")
    # corner boards
    for cx, cy, sx, sy in ((0, 0, -1, -1), (MX, 0, 1, -1), (MX, MY, 1, 1), (WX1, WY1, 1, 1), (WX0, WY1, -1, 1), (0, MY, -1, 1)):
        P.box((cx - sx * 0.09, cy - sy * 0.09, z1), (cx + sx * 0.024, cy + sy * 0.024, ZW), "Trim", uv="len")
    P.box((WX1, MY, z1), (WX1 + 0.03, MY + 0.03, ZW), "Trim", uv="len")
    P.box((WX0 - 0.03, MY, z1), (WX0, MY + 0.03, ZW), "Trim", uv="len")
    return P


# ------------------------------------------------------------------ floors
def build_floor():
    P = Part("SM_House_Floor")
    # bathroom tile is cut out of the wood floor (seams sit under partitions P2 / P4)
    bx, by, yn = 2.25, 3.35, MY - 0.1
    for x0, y0, x1, y1, mat in ((0.1, 0.1, MX - 0.1, by, "Floor"), (bx, by, MX - 0.1, yn, "Floor"),
                                (0.1, by, bx, yn, "Tile"), (WX0 + 0.1, yn, WX1 - 0.1, WY1 - 0.1, "Floor")):
        P.face([(x0, y0, ZF), (x1, y0, ZF), (x1, y1, ZF), (x0, y1, ZF)], mat)
    return P


# ------------------------------------------------------------------ roof
def zs(x, y):
    return ZR + PITCH * y


def zn(x, y):
    return ZR + PITCH * (MY - y)


def zww(x, y):
    return ZR + PITCH * (x - WX0)


def zwe(x, y):
    return ZR + PITCH * (WX1 - x)


def gutter(P, x0, y0, x1, y1, out, ztop):
    z1 = ztop - 0.035
    if out[1]:
        P.box((x0, y0, z1 - 0.09), (x1, y0 + out[1] * 0.10, z1), "Metal", uv="len")
    else:
        P.box((x0, y0, z1 - 0.09), (x0 + out[0] * 0.10, y1, z1), "Metal", uv="len")
    return z1 - 0.09


def downspout(P, g, wl, zg, out, zb=0.0):
    pts = [(g[0], g[1], zg), (wl[0], wl[1], zg - 0.32), (wl[0], wl[1], zb + 0.30),
           (wl[0] + out[0] * 0.2, wl[1] + out[1] * 0.2, zb + 0.07)]
    for a, b in zip(pts, pts[1:]):
        beam(P, a, b, 0.065, 0.05, "Metal", up=(out[0], out[1], 0) if a[0] == b[0] and a[1] == b[1] else (0, 0, 1))


def build_roof():
    P = Part("SM_House_Roof")
    x0, x1, ye0, ye1, yr = -RK, MX + RK, -OH, MY + OH, MY / 2
    vx0, vx1, vy = WX0 - OH, WX1 + OH, WY1 + RK
    yv = MY - (WXC - WX0)   # where the wing ridge dies into the main roof
    slab(P, [(x0, ye0), (x1, ye0), (x1, yr), (x0, yr)], zs, RTH, "Roof", "Trim", ["Trim", "Trim", None, "Trim"])
    slab(P, [(x0, yr), (x1, yr), (x1, ye1), (vx1, ye1), (WXC, yv), (vx0, ye1), (x0, ye1)], zn, RTH, "Roof", "Trim",
         [None, "Trim", "Trim", None, None, "Trim", "Trim"])
    slab(P, [(vx0, ye1), (WXC, yv), (WXC, vy), (vx0, vy)], zww, RTH, "Roof", "Trim", [None, None, "Trim", "Trim"])
    slab(P, [(vx1, ye1), (vx1, vy), (WXC, vy), (WXC, yv)], zwe, RTH, "Roof", "Trim", ["Trim", "Trim", None, None])
    # ridge caps
    e, rw = 0.012, 0.14
    zr = zs(0, yr) + e
    P.face([(x0, yr - rw, zs(0, yr - rw) + e), (x1, yr - rw, zs(0, yr - rw) + e), (x1, yr, zr + 0.01), (x0, yr, zr + 0.01)], "Roof")
    P.face([(x1, yr + rw, zn(0, yr + rw) + e), (x0, yr + rw, zn(0, yr + rw) + e), (x0, yr, zr + 0.01), (x1, yr, zr + 0.01)], "Roof")
    zr = zww(WXC, 0) + e
    ya = yv + rw
    P.face([(WXC - rw, vy, zww(WXC - rw, 0) + e), (WXC - rw, ya, zww(WXC - rw, 0) + e), (WXC, ya - rw, zr + 0.01), (WXC, vy, zr + 0.01)],
           "Roof", facing=(0, 0, 1))
    P.face([(WXC + rw, ya, zwe(WXC + rw, 0) + e), (WXC + rw, vy, zwe(WXC + rw, 0) + e), (WXC, vy, zr + 0.01), (WXC, ya - rw, zr + 0.01)],
           "Roof", facing=(0, 0, 1))
    # gutters + downspouts
    ze = zs(0, ye0)
    zg = gutter(P, x0, ye0, PCX0, ye0, (0, -1), ze)
    downspout(P, (0.2, ye0 - 0.05), (0.2, -0.06), zg, (0, -1))
    zg = gutter(P, vx1, ye1, x1, ye1, (0, 1), ze)
    downspout(P, (MX - 0.18, ye1 + 0.05), (MX - 0.18, MY + 0.06), zg, (0, 1), zb=0.28)
    yd = WY1 - 0.18
    zg = gutter(P, vx0, ye1, vx0, vy, (-1, 0), ze)
    downspout(P, (vx0 - 0.05, yd), (WX0 - 0.06, yd), zg, (-1, 0))
    zg = gutter(P, vx1, ye1, vx1, vy, (1, 0), ze)
    downspout(P, (vx1 + 0.05, yd), (WX1 + 0.06, yd), zg, (1, 0))
    # stove pipe (stove sits against the living room east wall)
    px, py = 10.42, 6.17
    zroof = zn(px, py)
    fl = 0.24                                           # flashing plate lying on the slope
    P.face([(px - fl, py - fl, zn(0, py - fl) + 0.008), (px + fl, py - fl, zn(0, py - fl) + 0.008),
            (px + fl, py + fl, zn(0, py + fl) + 0.008), (px - fl, py + fl, zn(0, py + fl) + 0.008)], "Metal", facing=(0, 0, 1))
    cyl(P, (px, py, zroof - 0.09), (px, py, zroof + 0.14), 0.135, 0.095, 12, "Metal")
    zt = zroof + 0.89
    cyl(P, (px, py, zroof - 0.05), (px, py, zt), 0.085, 0.085, 12, "Metal")
    cyl(P, (px, py, zroof + 0.37), (px, py, zroof + 0.40), 0.11, 0.11, 12, "Metal", cap0=True, cap1=True)
    cyl(P, (px, py, zt), (px, py, zt + 0.04), 0.085, 0.14, 12, "Metal", cap0=True)
    cyl(P, (px, py, zt + 0.04), (px, py, zt + 0.12), 0.14, 0.03, 12, "Metal", cap1=True)
    return P


def build_ceiling():
    """Interior ceilings + exposed beams over the living room (own mesh so the roof can be hidden separately)."""
    P = Part("SM_House_Ceiling")
    yn = MY - 0.1
    for bx in (5.0, 6.45, 7.9, 9.35):
        P.box((bx - 0.06, 0.2, ZC - 0.15), (bx + 0.06, MY - 0.2, ZC), "Floor", uv="len", skip=("+z", "-y", "+y"))
    P.face([(0.1, 0.1, ZC), (0.1, yn, ZC), (MX - 0.1, yn, ZC), (MX - 0.1, 0.1, ZC)], "Wall", facing=(0, 0, -1))
    P.face([(WX0 + 0.1, yn, ZC), (WX0 + 0.1, WY1 - 0.1, ZC), (WX1 - 0.1, WY1 - 0.1, ZC), (WX1 - 0.1, yn, ZC)], "Wall", facing=(0, 0, -1))
    return P


# ------------------------------------------------------------------ porch / deck
PZ = 0.28                          # porch and deck floor height
PX0, PX1, PY0 = 5.4, MX + 0.2, -2.0
POSTS = (5.46, 7.5, 9.3, MX + 0.14)
PYP = PY0 + 0.06
PCX0, PCY0 = PX0 - 0.1, PY0 - 0.35  # porch roof outline (west edge, front edge)
STEP = (5.52, 7.44)                 # front steps (x range), in the door bay
DY1 = MY + 3.2                      # back deck north edge
DSTEP_N, DSTEP_E = (8.0, 9.8), (7.8, 9.2)   # deck steps: north side (x range), east side (y range)


def railing(P, a, b, zf):
    (ax, ay), (bx, by) = a, b
    ln = math.hypot(bx - ax, by - ay)
    beam(P, (ax, ay, zf + 0.90), (bx, by, zf + 0.90), 0.07, 0.04, "Trim")
    beam(P, (ax, ay, zf + 0.10), (bx, by, zf + 0.10), 0.05, 0.035, "Trim")
    n = int(ln / 0.115)
    for i in range(1, n + 1):
        t = i / (n + 1)
        x, y = ax + (bx - ax) * t, ay + (by - ay) * t
        P.box((x - 0.015, y - 0.015, zf + 0.1175), (x + 0.015, y + 0.015, zf + 0.88), "Trim", uv="len", skip=("+z", "-z"))


def build_porch():
    P = Part("SM_House_Porch")
    rot = ("Deck", "rot")
    P.box((PX0, PY0, 0), (PX1, 0, PZ), "Deck", skip=("-z", "+y"), mats={"+z": rot})
    P.box((STEP[0], PY0 - 0.32, 0), (STEP[1], PY0, PZ / 2), "Deck", skip=("-z", "+y"), mats={"+z": rot})
    zb0, zb1 = 2.42, 2.62
    for x in POSTS:
        P.box((x - 0.06, PYP - 0.06, PZ), (x + 0.06, PYP + 0.06, zb0), "Trim", uv="len", skip=("-z", "+z"))
        P.box((x - 0.085, PYP - 0.085, PZ), (x + 0.085, PYP + 0.085, PZ + 0.09), "Trim", uv="len", skip=("-z",))
        P.box((x - 0.085, PYP - 0.085, zb0 - 0.07), (x + 0.085, PYP + 0.085, zb0), "Trim", uv="len", skip=("+z",))
    P.box((POSTS[0] - 0.08, PYP - 0.08, zb0), (POSTS[-1] + 0.08, PYP + 0.08, zb1), "Trim", uv="len", skip=("+z",))
    for x in (POSTS[0], POSTS[-1]):
        P.box((x - 0.06, PYP + 0.08, zb0), (x + 0.06, 0, zb1), "Trim", uv="len", skip=("+z", "+y", "-y"))
    # ceiling, roof, fascia, cheeks
    cx0, cx1, cy0, cy1 = PCX0, MX + RK, PCY0, 0.45
    P.face([(cx0, cy0, zb1), (cx0, 0, zb1), (cx1, 0, zb1), (cx1, cy0, zb1)], ("Trim"), uv="rot", facing=(0, 0, -1))
    ztop = ZR + PITCH * cy1 + 0.03

    def zp(x, y):
        return ztop - (cy1 - y) * PPITCH

    slab(P, [(cx0, cy0), (cx1, cy0), (cx1, cy1), (cx0, cy1)], zp, 0.12, "Roof", None, ["Trim", "Trim", None, "Trim"])
    P.box((cx0, cy0, zb1 - 0.02), (cx1, cy0 + 0.02, zp(0, cy0) - 0.11), "Trim", uv="len", skip=("+z", "+y"))
    prof = [(cy0, zb1 - 0.02), (-OH, zb1 - 0.02), (cy1, 3.20), (cy1, zp(0, cy1) - 0.11), (cy0, zp(0, cy0) - 0.11)]
    P.face([(cx1 - 0.005, y, z) for y, z in prof], "Siding", facing=(1, 0, 0))
    P.face([(cx0 + 0.005, y, z) for y, z in prof], "Siding", facing=(-1, 0, 0))
    P.face([(MX, 0.001, zb1 - 0.02), (cx1, 0.001, zb1 - 0.02), (cx1, 0.001, 3.1), (MX, 0.001, 3.1)], "Trim", facing=(0, 1, 0))
    zg = gutter(P, cx0, cy0, cx1, cy0, (0, -1), zp(0, cy0))
    downspout(P, (MX + 0.12, cy0 - 0.05), (POSTS[-1], PYP - 0.09), zg, (0, -1))
    # railings: bays east of the door bay + east end (west side and the door bay stay open)
    for a, b in zip(POSTS[1:], POSTS[2:]):
        railing(P, (a + 0.06, PYP), (b - 0.06, PYP), PZ)
    railing(P, (POSTS[-1], PYP + 0.06), (POSTS[-1], -0.022), PZ)
    return P


def build_deck():
    P = Part("SM_House_Deck")
    P.box((WX1, MY, 0), (MX, DY1, PZ), "Deck", skip=("-z", "-y", "-x"))
    P.box((DSTEP_N[0], DY1, 0), (DSTEP_N[1], DY1 + 0.32, PZ / 2), "Deck", skip=("-z", "-y"))
    P.box((MX, DSTEP_E[0], 0), (MX + 0.32, DSTEP_E[1], PZ / 2), "Deck", skip=("-z", "-x"), mats={"+z": ("Deck", "rot")})
    return P


# ------------------------------------------------------------------ door leaves (own assets, pivot = hinge bottom)
def handle(P, x, z, t, lever=-1.0):
    for s in (1.0, -1.0):
        cyl(P, (x, s * t, z), (x, s * (t + 0.008), z), 0.026, 0.026, 12, "Metal", cap1=True)
        cyl(P, (x, s * (t + 0.008), z), (x, s * (t + 0.045), z), 0.009, 0.009, 8, "Metal")
        P.box((x + lever * 0.11, s * (t + 0.038), z - 0.009), (x + 0.012, s * (t + 0.052), z + 0.009), "Metal")


def leaf_interior(name="SM_House_Door_Interior", W=0.81, H=2.045):
    P, t, st = Part(name), 0.02, 0.11
    P.box((0, -t, 0), (st, t, H), "Trim", uv="len")
    P.box((W - st, -t, 0), (W, t, H), "Trim", uv="len")
    for z0, z1 in ((0, 0.2), (0.94, 1.06), (H - 0.11, H)):
        P.box((st, -t, z0), (W - st, t, z1), "Trim", uv="len", skip=("-x", "+x"))
    P.box((st, -0.008, 0.2), (W - st, 0.008, H - 0.11), "Trim", skip=("-x", "+x", "-z", "+z"))
    handle(P, W - 0.06, 1.0, t)
    return P


def leaf_front(name="SM_House_Door_Front", W=0.91, H=2.08):
    P, t, st, M = Part(name), 0.022, 0.12, "Door"
    P.box((0, -t, 0), (st, t, H), M, uv="len")
    P.box((W - st, -t, 0), (W, t, H), M, uv="len")
    for z0, z1 in ((0, 0.24), (1.02, 1.16), (H - 0.12, H)):
        P.box((st, -t, z0), (W - st, t, z1), M, uv="len", skip=("-x", "+x"))
    P.box((st, -0.009, 0.24), (W - st, 0.009, 1.02), M, uv="len", skip=("-x", "+x", "-z", "+z"))
    P.box((W / 2 - 0.05, -t, 0.24), (W / 2 + 0.05, t, 1.02), M, uv="len", skip=("-z", "+z"))
    g0, g1, h0, h1 = st, W - st, 1.16, H - 0.12
    P.face([(g0, 0, h0), (g1, 0, h0), (g1, 0, h1), (g0, 0, h1)], "Glass", facing=(0, -1, 0))
    for c in (1, 2):
        x = g0 + (g1 - g0) * c / 3
        P.box((x - 0.012, -0.014, h0), (x + 0.012, 0.014, h1), M, uv="len", skip=("-z", "+z"))
    zm = (h0 + h1) / 2
    P.box((g0, -0.014, zm - 0.012), (g1, 0.014, zm + 0.012), M, uv="len", skip=("-x", "+x"))
    handle(P, W - 0.06, 1.0, t)
    for s in (1.0, -1.0):
        cyl(P, (W - 0.06, s * t, 1.22), (W - 0.06, s * (t + 0.012), 1.22), 0.024, 0.024, 12, "Metal", cap1=True)
    return P


def leaf_slider(name="SM_House_Door_Slider", W=0.90, H=2.065):
    P, t = Part(name), 0.0175
    glazed_panel(P,
                 lambda a, b, c, d: P.box((a, -t, c), (b, t, d), "Trim", uv="len"),
                 lambda a, b, c, d: P.face([(a, 0, c), (b, 0, c), (b, 0, d), (a, 0, d)], "Glass", facing=(0, 1, 0)),
                 0.0, W, 0.0, H)
    for s in (1.0, -1.0):
        P.box((0.016, s * t, 0.92), (0.040, s * (t + 0.03), 1.16), "Metal")
    return P


# label, asset, hinge position (x, y, z), closed yaw in degrees (leaf runs along local +X), swing sign (+1 = CCW opens)
DOORS = [
    ("Front", "SM_House_Door_Front", (FD[0] + 0.025, 0.10, ZF + 0.015), 0.0, 1),
    ("Study", "SM_House_Door_Interior", (3.335, 3.35, ZF + 0.008), 180.0, 1),
    ("Bath", "SM_House_Door_Interior", (2.25, 4.635, ZF + 0.008), -90.0, -1),
    ("Bedroom", "SM_House_Door_Interior", (3.635, MY - 0.10, ZF + 0.008), 180.0, -1),
    ("Extra", "SM_House_Door_Interior", (4.025, MY - 0.10, ZF + 0.008), 0.0, 1),
    ("Slider", "SM_House_Door_Slider", (SL[0] + 0.03, MY - 0.1125, ZF + 0.02), 0.0, 0),
]

# layout placeholders (not exported): name, lo, hi, kind
LAYOUT = [
    # living room: PC, aquarium with the sofa facing it, stove, kitchen
    ("PC_Desk", (9.2, 0.25, ZF), (10.75, 0.95, ZF + 0.75), "pc"),
    ("PC_Monitor", (9.65, 0.3, ZF + 0.75), (10.3, 0.38, ZF + 1.15), "pc"),
    ("PC_Chair", (9.7, 1.1, ZF), (10.2, 1.6, ZF + 0.45), "furn"),
    ("Aquarium_Stand", (10.1, 2.65, ZF), (10.75, 4.25, ZF + 0.75), "channel"),
    ("Aquarium_Tank", (10.115, 2.68, ZF + 0.75), (10.735, 4.22, ZF + 1.25), "water"),
    ("Sofa", (7.6, 2.55, ZF), (8.45, 4.35, ZF + 0.8), "furn"),
    ("Stove", (10.15, 5.9, ZF), (10.7, 6.45, ZF + 0.75), "furn"),
    ("Kitchen_Counter", (3.65, 0.25, ZF), (5.6, 0.85, ZF + 0.9), "furn"),
    ("Kitchen_Counter_W", (3.65, 0.85, ZF), (4.25, 3.1, ZF + 0.9), "furn"),
    # record study: wide desk under the south window, armchair to listen from, bookshelf
    ("Record_Desk", (0.7, 0.25, ZF), (2.9, 1.0, ZF + 0.75), "channel"),
    ("Turntable", (1.55, 0.4, ZF + 0.75), (2.05, 0.85, ZF + 0.87), "channel"),
    ("Study_Armchair", (0.35, 2.3, ZF), (1.15, 3.1, ZF + 0.8), "seat"),
    ("Bookshelf", (3.15, 0.3, ZF), (3.5, 2.3, ZF + 1.9), "furn"),
    # north wing
    ("Bed", (1.15, 8.75, ZF), (2.65, 10.75, ZF + 0.5), "furn"),
    ("Extra_Workbench", (4.3, 10.1, ZF), (6.2, 10.75, ZF + 0.75), "channel"),
    # yards: each outdoor channel has a seat to watch it from
    ("Campfire", (8.3, 13.0, 0), (9.5, 14.2, 0.3), "channel"),
    ("Campfire_Bench", (8.0, 11.5, 0), (9.8, 12.0, 0.45), "seat"),
    ("BirdFeeder_Pole", (12.45, -4.55, 0), (12.55, -4.45, 1.6), "channel"),
    ("BirdFeeder_Tray", (12.2, -4.8, 1.6), (12.8, -4.2, 1.9), "channel"),
    ("Bird_Bench", (9.6, -5.3, 0), (10.1, -3.7, 0.45), "seat"),
    ("Telescope", (13.2, 8.6, 0), (13.8, 9.2, 1.5), "channel"),
]


# ------------------------------------------------------------------ materials / scene
def _in(node, ident):
    return next(s for s in node.inputs if s.identifier == ident)


def make_materials():
    for name in MAT_ORDER:
        m = bpy.data.materials.new(f"M_House_{name}")
        m.use_nodes = True
        nt = m.node_tree
        bsdf = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
        if name in GLASS:
            _in(bsdf, "Base Color").default_value = (0.55, 0.70, 0.75, 1)
            _in(bsdf, "Roughness").default_value = 0.05
            _in(bsdf, "Alpha").default_value = 0.22
            try:
                m.surface_render_method = "BLENDED"
            except Exception:
                pass
        else:
            m.use_backface_culling = True

            def tex(suffix, data):
                n = nt.nodes.new("ShaderNodeTexImage")
                n.image = bpy.data.images.load(f"{EXPORT}/T_House_{name}_{suffix}.png", check_existing=True)
                if data:
                    n.image.colorspace_settings.name = "Non-Color"
                return n

            bc, nm, orm = tex("BC", False), tex("N", True), tex("ORM", True)
            nt.links.new(bc.outputs[0], _in(bsdf, "Base Color"))
            sep = nt.nodes.new("ShaderNodeSeparateColor")
            nt.links.new(orm.outputs[0], sep.inputs[0])
            nt.links.new(sep.outputs[1], _in(bsdf, "Roughness"))
            nt.links.new(sep.outputs[2], _in(bsdf, "Metallic"))
            sn = nt.nodes.new("ShaderNodeSeparateColor")       # DirectX -> OpenGL green for Blender preview
            inv = nt.nodes.new("ShaderNodeMath")
            inv.operation = "SUBTRACT"
            inv.inputs[0].default_value = 1.0
            cn = nt.nodes.new("ShaderNodeCombineColor")
            nmap = nt.nodes.new("ShaderNodeNormalMap")
            nt.links.new(nm.outputs[0], sn.inputs[0])
            nt.links.new(sn.outputs[1], inv.inputs[1])
            nt.links.new(sn.outputs[0], cn.inputs[0])
            nt.links.new(inv.outputs[0], cn.inputs[1])
            nt.links.new(sn.outputs[2], cn.inputs[2])
            nt.links.new(cn.outputs[0], _in(nmap, "Color"))
            nt.links.new(nmap.outputs[0], _in(bsdf, "Normal"))
        MATS[name] = m


def flat_mat(name, color, alpha=1.0, rough=0.7):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    _in(bsdf, "Base Color").default_value = (*color, 1)
    _in(bsdf, "Roughness").default_value = rough
    _in(bsdf, "Alpha").default_value = alpha
    return m


def simple_box(name, lo, hi, mat, collection):
    me = bpy.data.meshes.new(name)
    P = Part(name)
    P.box(lo, hi, "x")
    me.from_pydata(P.v, [], P.f)
    me.materials.append(mat)
    o = bpy.data.objects.new(name, me)
    k.coll(collection).objects.link(o)
    return o


def build_preview_scene():
    kinds = {"pc": flat_mat("_M_L_PC", (0.15, 0.35, 0.8)), "channel": flat_mat("_M_L_Channel", (0.9, 0.45, 0.1)),
             "furn": flat_mat("_M_L_Furn", (0.55, 0.55, 0.58)), "water": flat_mat("_M_L_Water", (0.2, 0.6, 0.8), 0.6),
             "seat": flat_mat("_M_L_Seat", (0.35, 0.65, 0.4))}
    for name, lo, hi, kind in LAYOUT:
        simple_box(f"_L_{name}", lo, hi, kinds[kind], "_layout")
    g = simple_box("_ground", (-40, -40, -0.05), (50, 50, -0.002), flat_mat("_M_Ground", (0.16, 0.22, 0.09), rough=0.95), "_preview")
    g.hide_select = True
    for label, asset, loc, yaw, swing in DOORS:
        o = bpy.data.objects.new(f"_Door_{label}", bpy.data.objects[asset].data)
        o.location = loc
        o.rotation_euler = (0, 0, math.radians(yaw + (28 * swing if label == "Front" else 0)))
        k.coll("_preview").objects.link(o)
    sun = bpy.data.objects.new("_Sun", bpy.data.lights.new("_Sun", "SUN"))
    sun.data.energy, sun.data.angle = 4.0, math.radians(1.5)
    sun.rotation_euler = (math.radians(52), 0, math.radians(-38))
    k.coll("_preview").objects.link(sun)
    for name, loc, e in (("Living", (8.6, 3.0, 2.6), 260), ("Kitchen", (5.6, 2.6, 2.6), 200), ("Study", (1.85, 1.9, 2.6), 110),
                         ("Hall", (3.0, 5.0, 2.6), 70), ("Bed", (2.4, 8.8, 2.6), 110), ("Extra", (5.25, 8.8, 2.6), 110),
                         ("Bath", (1.2, 5.0, 2.6), 60)):
        ld = bpy.data.lights.new(f"_Lamp_{name}", "POINT")
        ld.energy, ld.color, ld.shadow_soft_size = e, (1.0, 0.86, 0.68), 0.12
        o = bpy.data.objects.new(f"_Lamp_{name}", ld)
        o.location = loc
        k.coll("_preview").objects.link(o)
    world = bpy.data.worlds.new("_World")
    world.use_nodes = True
    bg = next(n for n in world.node_tree.nodes if n.type == "BACKGROUND")
    bg.inputs[0].default_value = (0.50, 0.66, 0.92, 1)
    bg.inputs[1].default_value = 1.0
    bpy.context.scene.world = world


def render(name, loc, target, lens=32, ortho=None, clip_start=0.05, res=(1280, 720), layout=False):
    sc = bpy.context.scene
    cam = sc.camera
    if not cam:
        cam = bpy.data.objects.new("_Camera", bpy.data.cameras.new("_Camera"))
        k.coll("_preview").objects.link(cam)
        sc.camera = cam
    cam.data.type = "ORTHO" if ortho else "PERSP"
    if ortho:
        cam.data.ortho_scale = ortho
    cam.data.lens, cam.data.clip_start, cam.data.clip_end = lens, clip_start, 300
    cam.location = loc
    cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat("-Z", "Y").to_euler()
    for o in bpy.data.objects:
        if o.name.startswith("_L_"):
            o.hide_render = not layout
    sc.render.resolution_x, sc.render.resolution_y = res
    sc.render.filepath = f"{PREVIEW}/{name}.png"
    bpy.ops.render.render(write_still=True)
    print(f"render {name}")


VIEWS = {
    "front": dict(loc=(17.5, -13.5, 3.6), target=(5.8, 2.5, 1.8)),
    "front_west": dict(loc=(-8.5, -10.5, 2.4), target=(5.0, 3.0, 1.9)),
    "back": dict(loc=(18.5, 20.5, 4.5), target=(6.0, 6.6, 1.6)),
    "back_west": dict(loc=(-7.5, 18.5, 3.2), target=(4.5, 6.6, 1.7)),
    "porch": dict(loc=(10.7, -4.6, 1.75), target=(7.4, 0.0, 1.45), lens=24),
    "living": dict(loc=(4.8, 6.0, 1.9), target=(10.2, 2.6, 1.2), lens=16, layout=True),
    "living_back": dict(loc=(10.4, 5.6, 1.9), target=(4.5, 1.8, 1.4), lens=16),
    "hall": dict(loc=(6.4, 4.7, 1.7), target=(2.3, 4.7, 1.35), lens=18),
    "study": dict(loc=(2.9, 3.1, 1.9), target=(1.3, 0.4, 1.15), lens=15, layout=True),
    "bedroom": dict(loc=(3.6, 7.0, 1.9), target=(1.6, 10.4, 1.2), lens=15),
    "extra": dict(loc=(4.1, 7.0, 1.9), target=(6.0, 10.4, 1.2), lens=15),
    "plan": dict(loc=(6.0, 4.6, 22.0), target=(6.0, 4.6, 0.0), ortho=25.0, clip_start=22.0 - (ZF + 1.9), res=(1100, 1100), layout=True),
}


# ------------------------------------------------------------------ plan drawing
KO = {"PC_Desk": "PC", "Extra_Workbench": "추가 작업", "Bed": "침대", "Record_Desk": "레코드 책상", "Aquarium_Stand": "어항",
      "Stove": "난로", "Sofa": "소파", "Kitchen_Counter": "주방", "Campfire": "모닥불", "BirdFeeder_Tray": "새 모이",
      "Telescope": "망원경", "Study_Armchair": "의자", "Bookshelf": "책장", "Campfire_Bench": "벤치", "Bird_Bench": "벤치"}
ROOMS = [("거실 · 주방", "7.2 x 6.4 m", 6.3, 4.0), ("레코드 서재", "3.3 x 3.1 m", 1.9, 2.0), ("욕실", "2.0 x 3.2 m", 1.2, 5.2),
         ("통로", "폭 3.2 m", 3.2, 5.2), ("침실", "2.8 x 4.0 m", 2.4, 7.8), ("추가 작업실", "2.7 x 4.0 m", 5.25, 8.6),
         ("포치", "", 8.4, -1.0), ("뒷데크", "4.2 x 3.2 m", 8.9, 8.5)]


def svg_plan(path):
    S, X0, X1, Y0, Y1 = 44.0, -2.5, 15.5, -7.0, 15.5
    out = []

    def X(x):
        return (x - X0) * S

    def Y(y):
        return (Y1 - y) * S

    def rect(x0, y0, x1, y1, fill, stroke="none", extra=""):
        out.append(f'<rect x="{X(min(x0, x1)):.1f}" y="{Y(max(y0, y1)):.1f}" width="{abs(x1 - x0) * S:.1f}" '
                   f'height="{abs(y1 - y0) * S:.1f}" fill="{fill}" stroke="{stroke}" {extra}/>')

    def text(x, y, s, size=13, fill="#222", weight="normal"):
        out.append(f'<text x="{X(x):.1f}" y="{Y(y):.1f}" font-size="{size}" fill="{fill}" font-weight="{weight}" '
                   f'text-anchor="middle">{s}</text>')

    out.append(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {X(X1):.0f} {Y(Y0):.0f}" font-family="sans-serif">')
    rect(X0, Y0, X1, Y1, "#d5ddc6")
    dash = 'stroke-dasharray="6 4" stroke-width="1"'
    for a in ((-RK, -OH, MX + RK, MY + OH), (WX0 - OH, MY + OH, WX1 + OH, WY1 + RK), (PCX0, PCY0, MX + RK, -OH)):
        rect(*a, "none", "#8a8f80", dash)
    for a in ((WX1, MY, MX, DY1), (DSTEP_N[0], DY1, DSTEP_N[1], DY1 + 0.32), (MX, DSTEP_E[0], MX + 0.32, DSTEP_E[1]),
              (PX0, PY0, PX1, 0), (STEP[0], PY0 - 0.32, STEP[1], PY0)):
        rect(*a, "#b89470", "#7a5c3e")
    rect(0.2, 0.2, MX - 0.2, MY - 0.2, "#f4e8d3")
    rect(WX0 + 0.2, MY - 0.2, WX1 - 0.2, WY1 - 0.2, "#f4e8d3")
    rect(0.2, 3.4, 2.2, MY - 0.2, "#dde6ea")
    kind_fill = {"pc": "#7fa8e6", "channel": "#f2a558", "furn": "#cfcfd4", "water": "#8fd0ea", "seat": "#9ccf9f"}
    for name, lo, hi, kind in LAYOUT:
        rect(lo[0], lo[1], hi[0], hi[1], kind_fill[kind], "#666", 'stroke-width="0.8"')
    cut = ZF + 1.5
    for w in WALLS:
        ax, p0, p1 = w["ax"], w["p0"], w["p1"]
        holes = sorted((o[0], o[1], o[4]) for o in w["ops"] if o[2] < cut < o[3])
        edges = [w["a0"]] + [e for h in holes for e in h[:2]] + [w["a1"]]
        for i in range(0, len(edges), 2):
            a, b = edges[i], edges[i + 1]
            rect(*((a, p0, b, p1) if ax == "x" else (p0, a, p1, b)), "#34363a")
        for a, b, kind in holes:
            if kind in ("win", "slider"):
                rect(*((a, p0, b, p1) if ax == "x" else (p0, a, p1, b)), "#a9d3ee", "#34363a", 'stroke-width="1"')
    widths = {"SM_House_Door_Front": 0.91, "SM_House_Door_Interior": 0.81}
    for label, asset, loc, yaw, swing in DOORS:
        if not swing:
            continue
        wd = widths[asset]
        a0, a1 = math.radians(yaw), math.radians(yaw + 90 * swing)
        cx, cy = loc[0] + wd * math.cos(a0), loc[1] + wd * math.sin(a0)
        ox, oy = loc[0] + wd * math.cos(a1), loc[1] + wd * math.sin(a1)
        out.append(f'<path d="M {X(loc[0]):.1f} {Y(loc[1]):.1f} L {X(ox):.1f} {Y(oy):.1f}" stroke="#34363a" stroke-width="2" fill="none"/>')
        out.append(f'<path d="M {X(cx):.1f} {Y(cy):.1f} A {wd * S:.1f} {wd * S:.1f} 0 0 {0 if swing > 0 else 1} {X(ox):.1f} {Y(oy):.1f}" '
                   f'stroke="#34363a" stroke-width="0.8" stroke-dasharray="3 3" fill="none"/>')
    for name, lo, hi, kind in LAYOUT:
        if name in KO:
            yy = (lo[1] + hi[1]) / 2 - 0.08 if hi[1] - lo[1] > 0.4 else hi[1] + 0.12
            text((lo[0] + hi[0]) / 2, yy, KO[name], 11, "#3a2a10" if kind == "channel" else "#333", "bold" if kind == "channel" else "normal")
    for name, size, x, y in ROOMS:
        text(x, y, name, 14, "#222", "bold")
        if size:
            text(x, y - 0.32, size, 11, "#555")
    text(4.0, -6.3, "앞마당 (남쪽, 진입로)", 14, "#4a5a3a", "bold")
    text(4.5, 14.7, "뒷마당 (북쪽, 숲)", 14, "#4a5a3a", "bold")
    text(2.5, -1.0, f"{MX:.1f} m", 12, "#555")
    text(-1.2, MY / 2, f"{MY:.1f} m", 12, "#555")
    text(-0.3, (MY + WY1) / 2, f"{WY1 - MY:.1f} m", 12, "#555")
    out.append(f'<path d="M {X(14.5):.1f} {Y(13.0):.1f} L {X(14.5):.1f} {Y(14.4):.1f} M {X(14.3):.1f} {Y(14.05):.1f} L {X(14.5):.1f} {Y(14.4):.1f} '
               f'L {X(14.7):.1f} {Y(14.05):.1f}" stroke="#333" stroke-width="2" fill="none"/>')
    text(14.5, 12.65, "N", 14, "#333", "bold")
    rect(12.8, -6.5, 14.8, -6.42, "#333")
    text(13.8, -6.3, "2 m", 11, "#333")
    out.append("</svg>")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(out))
    print(f"plan {path}")


# ------------------------------------------------------------------ export
def export_fbx(path, objs):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.hide_set(False)
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
        use_mesh_modifiers=True, mesh_smooth_type="FACE", use_tspace=True,
        add_leaf_bones=False, bake_anim=False, axis_forward="-Y", axis_up="Z", path_mode="STRIP")
    print(f"exported {path} | {[o.name for o in objs]}")


def tris(o):
    return sum(len(p.vertices) - 2 for p in o.data.polygons)


def split_part(P, mats, name):
    """Move the faces using one of `mats` into a new Part (glass gets its own mesh: translucent, no Nanite)."""
    rest, picked = Part(P.name), Part(name)
    for f, m, uv, s, x in zip(P.f, P.fm, P.fuv, P.fs, P.fx):
        (picked if m in mats else rest).face([P.v[i] for i in f], m, uv=uv, smooth=s, extra=x)
    return rest, picked


def ucx_box(name, lo, hi, collection=ASSET):
    """Convex collision box with its origin at the asset origin (UE matches UCX_<MeshName>_NN by name)."""
    me = bpy.data.meshes.new(name)
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector([lo[i] if v.co[i] < 0 else hi[i] for i in range(3)])
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    k.coll(collection).objects.link(o)
    o.display_type = "WIRE"
    o.hide_render = True
    return o


DOORLIKE = ("front", "door", "slider")


def build_collision():
    """Simple collision for the shell: wall runs split at door openings (windows stay solid), slabs, steps, posts, rails."""
    out, count = [], {}

    def add(mesh, lo, hi):
        if min(hi[i] - lo[i] for i in range(3)) < 1e-4:
            return
        n = count.get(mesh, 0)
        count[mesh] = n + 1
        out.append(ucx_box(f"UCX_{mesh}_{n:02d}", lo, hi))

    for w in WALLS:
        ax, top = w["ax"], w.get("z1", ZW)

        def run(u0, u1, z0, z1, d0=w["p0"], d1=w["p1"], ax=ax):
            add("SM_House_Walls", (u0, d0, z0) if ax == "x" else (d0, u0, z0), (u1, d1, z1) if ax == "x" else (d1, u1, z1))

        u = w["a0"]
        for o in sorted((o for o in w["ops"] if o[4] in DOORLIKE), key=lambda o: o[0]):
            run(u, o[0], ZF, top)
            run(o[0], o[1], o[3], top)
            if o[4] == "slider":   # fixed glass half on the outer track
                run((o[0] + o[1]) / 2 - 0.03, o[1], ZF, o[3], w["p1"] - 0.085, w["p1"] - 0.04)
            u = o[1]
        run(u, w["a1"], ZF, top)
    add("SM_House_Floor", (0, 0, 0), (MX, MY, ZF))
    add("SM_House_Floor", (WX0, MY, 0), (WX1, WY1, ZF))
    add("SM_House_Porch", (PX0, PY0, 0), (PX1, 0, PZ))
    add("SM_House_Porch", (STEP[0], PY0 - 0.32, 0), (STEP[1], PY0, PZ / 2))
    for x in POSTS:
        add("SM_House_Porch", (x - 0.06, PYP - 0.06, PZ), (x + 0.06, PYP + 0.06, 2.42))
    for a, b in zip(POSTS[1:], POSTS[2:]):
        add("SM_House_Porch", (a, PYP - 0.035, PZ), (b, PYP + 0.035, PZ + 0.92))
    add("SM_House_Porch", (POSTS[-1] - 0.035, PYP, PZ), (POSTS[-1] + 0.035, 0, PZ + 0.92))
    add("SM_House_Deck", (WX1, MY, 0), (MX, DY1, PZ))
    add("SM_House_Deck", (DSTEP_N[0], DY1, 0), (DSTEP_N[1], DY1 + 0.32, PZ / 2))
    add("SM_House_Deck", (MX, DSTEP_E[0], 0), (MX + 0.32, DSTEP_E[1], PZ / 2))
    print(f"stat collision: {', '.join(f'{m} x{n}' for m, n in count.items())}")
    return out


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    bpy.ops.wm.read_factory_settings(use_empty=True)
    k.setup_scene()
    os.makedirs(PREVIEW, exist_ok=True)
    make_materials()
    walls, glass = split_part(build_walls(), GLASS, "SM_House_Glass")
    shell = [build(p) for p in (walls, glass, build_floor(), build_roof(), build_ceiling(), build_porch(), build_deck())]
    doors = [build(p, "House_Doors") for p in (leaf_front(), leaf_interior(), leaf_slider())]
    for o in doors:
        o.hide_render = True
    build_preview_scene()
    total = 0
    for o in shell + doors:
        total += tris(o)
        d = o.dimensions
        print(f"stat {o.name}: {tris(o)} tris, {len(o.data.materials)} mats, {d.x:.2f} x {d.y:.2f} x {d.z:.2f} m")
    print(f"stat total: {total} tris")
    svg_plan(f"{PREVIEW}/House_plan.svg")
    only = [a.split("=", 1)[1].split(",") for a in argv if a.startswith("--views=")]
    if "--render" in argv or only:
        for name, v in VIEWS.items():
            if not only or name in only[0]:
                render(name, **v)
    if "--walls" in argv:                                    # walls and glass only: reimport without touching the rest of the shell
        folder = argv[argv.index("--walls") + 1]
        os.makedirs(folder, exist_ok=True)
        for o in shell[:2]:                                  # walls and the panes that sit in them
            export_fbx(f"{folder}/{o.name}.fbx", [o])

    if "--export" in argv:
        for o in doors:
            bb = [Vector(c) for c in o.bound_box]
            ucx = ucx_box(f"UCX_{o.name}_00", [min(c[i] for c in bb) for i in range(3)],
                          [max(c[i] for c in bb) for i in range(3)], "House_Doors")
            export_fbx(f"{EXPORT}/{o.name}.fbx", [o, ucx])
            ucx.hide_set(True)
            o.hide_set(True)
        k.export(ASSET, objs=shell + build_collision())


if __name__ == "__main__":
    main()
