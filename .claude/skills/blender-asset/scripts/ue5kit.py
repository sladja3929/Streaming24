"""ue5kit - Blender helpers for UE5 game assets (indie-quality PBR, baked textures).

Load once per Blender session (MCP execute_blender_code):
    import sys; p="D:/unreal/Streaming24/.claude/skills/blender-asset/scripts"
    sys.path.insert(0,p) if p not in sys.path else None
    import importlib, ue5kit as k; importlib.reload(k); k.setup_scene()

All functions print compact one-line reports. 1 Blender unit = 1 m (FBX -> UE cm automatic).
"""
import bmesh, bpy, math, os
from mathutils import Matrix, Vector

ROOT = "D:/unreal/Streaming24/ArtSource"
EXPORT_DIR = ROOT + "/Export"      # Export/<Asset>/SM_<Asset>.fbx + T_<Asset>_*.png
BLEND_DIR = ROOT + "/Blender"      # <Asset>.blend (procedural source kept in collection _src)

# Triangle budgets (min, max) - see docs/ArtGuide.md
BUDGET = {
    "hero": (8000, 40000),        # channel equipment seen on stream / up close
    "interact": (500, 6000),      # held/handled items: record, log, battery, feed bag
    "prop": (1500, 15000),        # furniture, decoration
    "small": (200, 2500),         # clutter
    "module": (500, 8000),        # architecture kit piece
}
TEX = {"hero": 2048, "prop": 2048, "interact": 1024, "small": 512, "module": 1024}


def _o(x):
    return bpy.data.objects[x] if isinstance(x, str) else x


def _objmode():
    if bpy.context.object and bpy.context.object.mode != "OBJECT":
        bpy.ops.object.mode_set(mode="OBJECT")


def _activate(obj):
    _objmode()
    bpy.ops.object.select_all(action="DESELECT")
    obj.hide_set(False)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj


# =================================================================== scene
def setup_scene(clear=False):
    sc = bpy.context.scene
    if clear:
        for o in list(bpy.data.objects):
            if o.type == "MESH":
                bpy.data.objects.remove(o, do_unlink=True)
    us = sc.unit_settings
    us.system, us.scale_length, us.length_unit = "METRIC", 1.0, "METERS"
    try:
        sc.render.engine = "BLENDER_EEVEE_NEXT"
    except TypeError:
        pass
    try:
        sc.eevee.taa_render_samples = 16
    except AttributeError:
        pass
    sc.render.resolution_x, sc.render.resolution_y = 1280, 720
    sc.view_settings.view_transform = "AgX" if "AgX" in [
        i.identifier for i in bpy.types.ColorManagedViewSettings.bl_rna.properties["view_transform"].enum_items] else sc.view_settings.view_transform
    os.makedirs(EXPORT_DIR, exist_ok=True)
    os.makedirs(BLEND_DIR, exist_ok=True)
    print(f"setup ok | engine={sc.render.engine}")


def coll(name):
    c = bpy.data.collections.get(name)
    if not c:
        c = bpy.data.collections.new(name)
        bpy.context.scene.collection.children.link(c)
    return c


def link(obj, collection_name):
    obj = _o(obj)
    c = coll(collection_name)
    for uc in list(obj.users_collection):
        uc.objects.unlink(obj)
    c.objects.link(obj)
    return obj


# =================================================================== geometry
def bevel(obj, width=0.004, segments=3, angle=30, harden=True):
    """Angle-limited bevel + weighted normals. Real geometry bevel for silhouette edges;
    tiny edges are better left to the material 'edge' (baked normal)."""
    obj = _o(obj)
    md = obj.modifiers.get("UE_Bevel") or obj.modifiers.new("UE_Bevel", "BEVEL")
    md.width, md.segments, md.limit_method = width, segments, "ANGLE"
    md.angle_limit = math.radians(angle)
    md.harden_normals = harden
    md.miter_outer = "MITER_ARC"
    md.use_clamp_overlap = True
    weighted(obj)
    return obj


def subd(obj, levels=1):
    """Subdivision for organic/soft parts (put before bevel-free shapes)."""
    obj = _o(obj)
    md = obj.modifiers.get("UE_Subd") or obj.modifiers.new("UE_Subd", "SUBSURF")
    md.levels = md.render_levels = levels
    shade(obj, 180)
    return obj


def weighted(obj):
    obj = _o(obj)
    for m in [m for m in obj.modifiers if m.type == "WEIGHTED_NORMAL"]:
        obj.modifiers.remove(m)
    w = obj.modifiers.new("UE_WNormal", "WEIGHTED_NORMAL")
    w.keep_sharp = True
    shade(obj)
    return obj


def shade(obj, angle=30):
    obj = _o(obj)
    for p in obj.data.polygons:
        p.use_smooth = True
    try:
        obj.data.set_sharp_from_angle(angle=math.radians(angle))
    except AttributeError:
        pass
    return obj


def lathe(name, profile, mat=None, segs=48, angle=40):
    """Solid of revolution: closed (r, z) profile spun around Z (rings, rims, liners, platters).
    Profile points with r=0 are welded on the axis (solid discs)."""
    bm = bmesh.new()
    rings = [[bm.verts.new((r * math.cos(math.tau * i / segs), r * math.sin(math.tau * i / segs), z)) for r, z in profile]
             for i in range(segs)]
    n = len(profile)
    for i in range(segs):
        a, c = rings[i], rings[(i + 1) % segs]
        for j in range(n):
            j2 = (j + 1) % n
            bm.faces.new((a[j], c[j], c[j2], a[j2]))
    on_axis = [ring[j] for ring in rings for j, (r, _) in enumerate(profile) if abs(r) < 1e-6]
    if on_axis:
        bmesh.ops.remove_doubles(bm, verts=on_axis, dist=1e-6)
        bmesh.ops.delete(bm, geom=[e for e in bm.edges if not e.link_faces], context="EDGES")
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    o = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(o)
    if mat:
        assign(o, mat)
    shade(o, angle)
    return o


def dup(obj, name, collection):
    """Independent copy (own mesh data) linked to a collection."""
    c = obj.copy()
    c.data = obj.data.copy()
    c.name = c.data.name = name
    coll(collection).objects.link(c)
    return c


def import_scan_mesh(folder, uv="scan"):
    """Import the glTF scan in folder, apply transforms, rename its UV layer to uv.
    bake() unwraps into its own UVMap layer and drops this one afterwards.
    Returns mesh objects sorted by name; copy them, then remove the originals before joining.
    glTF splits vertices along UV seams: without welding, decimate opens the seams into black hairline cracks."""
    before = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=next(f"{folder}/{f}" for f in sorted(os.listdir(folder)) if f.endswith(".gltf")))
    out = []
    for o in sorted(set(bpy.data.objects) - before, key=lambda o: o.name):
        if o.type != "MESH":
            continue
        o.data.transform(o.matrix_world)
        o.matrix_world = Matrix()
        o.data.uv_layers[0].name = uv
        bm = bmesh.new()
        bm.from_mesh(o.data)
        bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
        bm.to_mesh(o.data)
        bm.free()
        out.append(o)
    return out


def join(objs, name):
    """Apply modifiers on each part, join into one mesh named name."""
    objs = [_o(o) for o in objs]
    _objmode()
    for o in objs:
        _activate(o)
        for m in list(o.modifiers):
            bpy.ops.object.modifier_apply(modifier=m.name)
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    bpy.ops.object.join()
    objs[0].name = objs[0].data.name = name
    return objs[0]


def cull(obj, dist=0.002, ground=True, step=0.002):
    """Delete faces nobody sees: faces pressed against another surface (ray along normal hits
    within dist) and, if ground, downward faces on the floor (z~min). Saves texture space."""
    import bmesh
    from mathutils.bvhtree import BVHTree
    obj = _o(obj)
    _objmode()
    bm = bmesh.new(); bm.from_mesh(obj.data)
    bm.faces.ensure_lookup_table(); bm.verts.index_update(); bm.faces.index_update()
    zmin = min(v.co.z for v in bm.verts)
    # loose-part id per face (hidden faces press against a *different* part)
    part, pid = {}, 0
    for f0 in bm.faces:
        if f0.index in part:
            continue
        stack = [f0]; part[f0.index] = pid
        while stack:
            f = stack.pop()
            for v in f.verts:
                for g in v.link_faces:
                    if g.index not in part:
                        part[g.index] = pid; stack.append(g)
        pid += 1

    verts = [v.co.copy() for v in bm.verts]
    excl = {}
    for i in range(pid):  # BVH of every *other* part
        polys = [[v.index for v in f.verts] for f in bm.faces if part[f.index] != i]
        excl[i] = BVHTree.FromPolygons(verts, polys) if polys else None

    def covered(p, n, me):
        t = excl[me]
        return t is not None and t.ray_cast(p - n * 2e-4, n, dist + 2e-4)[0] is not None

    kill = []
    for f in bm.faces:
        c, n = f.calc_center_median(), f.normal
        if ground and n.z < -0.99 and abs(c.z - zmin) < 1e-4:
            kill.append(f); continue
        pts = [c] + [c.lerp(v.co, 0.9) for v in f.verts]   # all samples must be covered
        me = part[f.index]

        if not all(covered(p, n, me) for p in pts):
            continue

        # dense pass: a big face stays if any gap wider than `step` shows it (door/drawer seams)
        vs = [v.co for v in f.verts]
        hidden = True

        for i in range(len(vs)):
            a, b = vs[i], vs[(i + 1) % len(vs)]
            m = max(1, math.ceil(max((a - c).length, (b - c).length, (b - a).length) / step))

            for s in range(m + 1):
                for t in range(m + 1 - s):
                    p = c + (a - c) * (s / m) + (b - c) * (t / m)

                    if not covered(c.lerp(p, 0.999), n, me):
                        hidden = False
                        break

                if not hidden:
                    break

            if not hidden:
                break

        if hidden:
            kill.append(f)
    bmesh.ops.delete(bm, geom=kill, context="FACES")
    bm.to_mesh(obj.data); bm.free()
    print(f"cull {obj.name}: removed {len(kill)} faces")
    return obj


def unbake(name):
    """Bring back the procedural source (from _src) to edit/re-bake. Returns the object."""
    src = bpy.data.objects.get(name + "_src")
    cur = bpy.data.objects.get(name)
    if not src:
        print("no source"); return cur
    cols = list(cur.users_collection) if cur else [coll(name)]
    if cur:
        bpy.data.objects.remove(cur, do_unlink=True)
    for c in list(src.users_collection):
        c.objects.unlink(src)
    for c in cols:
        c.objects.link(src)
    src.name = src.data.name = name
    src.hide_render = False
    print(f"unbaked {name}")
    return src


# =================================================================== materials
def _sock(node, ident):
    return next(s for s in node.inputs if s.identifier == ident)


def _osock(node, ident):
    return next(s for s in node.outputs if s.identifier == ident)


class _NT:
    def __init__(self, m):
        self.nt = m.node_tree
        self.x = -1400

    def n(self, typ, **inp):
        node = self.nt.nodes.new(typ)
        node.location = (self.x, len(self.nt.nodes) * -60)
        self.x += 120
        for k_, v in inp.items():
            node.inputs[k_].default_value = v
        return node

    def l(self, a, b):
        self.nt.links.new(a, b)

    def ramp(self, fac, c1, c2, p1=0.0, p2=1.0):
        r = self.n("ShaderNodeValToRGB")
        e = r.color_ramp.elements
        e[0].position, e[0].color = p1, (*c1[:3], 1)
        e[1].position, e[1].color = p2, (*c2[:3], 1)
        self.l(fac, r.inputs["Fac"])
        return r.outputs["Color"]

    def maprange(self, val, fmin, fmax, tmin, tmax):
        m = self.n("ShaderNodeMapRange")
        m.inputs["From Min"].default_value, m.inputs["From Max"].default_value = fmin, fmax
        m.inputs["To Min"].default_value, m.inputs["To Max"].default_value = tmin, tmax
        self.l(val, m.inputs["Value"])
        return m.outputs["Result"]

    def math(self, op, a, b):
        m = self.n("ShaderNodeMath")
        m.operation = op
        for i, v in enumerate((a, b)):
            if isinstance(v, (int, float)):
                m.inputs[i].default_value = v
            else:
                self.l(v, m.inputs[i])
        return m.outputs[0]

    def mix(self, fac, a, b, blend="MIX"):
        m = self.n("ShaderNodeMix")
        m.data_type, m.blend_type = "RGBA", blend
        for ident, v in (("Factor_Float", fac), ("A_Color", a), ("B_Color", b)):
            s = _sock(m, ident)
            if isinstance(v, (int, float)):
                s.default_value = v
            elif isinstance(v, tuple):
                s.default_value = (*v[:3], 1)
            else:
                self.l(v, s)
        return _osock(m, "Result_Color")

    def noise(self, scale, detail=6.0, vec=None, rough=0.55):
        t = self.n("ShaderNodeTexNoise", Scale=scale, Detail=detail, Roughness=rough)
        if vec is not None:
            self.l(vec, t.inputs["Vector"])
        return t


def _scale_col(c, f):
    return tuple(min(1.0, v * f) for v in c[:3])


def pbr(name, kind="painted", color=(0.6, 0.6, 0.6), color2=None, rough=None, scale=1.0,
        wear=0.4, grime=0.4, edge=0.003, bump=0.3, axis="X"):
    """Procedural PBR material (Cycles; baked to textures with bake()).
    kind: wood | metal | painted | plastic | fabric | ceramic | rubber | stone
    color: main linear RGB. color2: secondary (wood dark ring / metal under paint).
    scale: texture scale multiplier (bigger = finer). wear: edge wear 0-1 (painted/metal/wood).
    grime: cavity darkening 0-1. edge: rounded-edge radius in m (baked into normal map).
    axis: wood grain direction X|Y|Z."""
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    nt = m.node_tree
    nt.nodes.clear()
    T = _NT(m)
    out = nt.nodes.new("ShaderNodeOutputMaterial"); out.location = (900, 0)
    b = nt.nodes.new("ShaderNodeBsdfPrincipled"); b.location = (600, 0)
    T.l(b.outputs[0], out.inputs["Surface"])
    tc = T.n("ShaderNodeTexCoord")
    obj_vec = tc.outputs["Object"]

    defaults = {"wood": 0.6, "metal": 0.35, "painted": 0.45, "plastic": 0.4, "fabric": 0.9,
                "ceramic": 0.12, "rubber": 0.8, "stone": 0.75}
    r0 = rough if rough is not None else defaults.get(kind, 0.5)
    metal = 1.0 if kind == "metal" else 0.0

    # edge mask from bevel normal vs true normal
    bev = T.n("ShaderNodeBevel", Radius=max(edge, 0.0005)); bev.samples = 8
    geo = T.n("ShaderNodeNewGeometry")
    dot = T.n("ShaderNodeVectorMath"); dot.operation = "DOT_PRODUCT"
    T.l(bev.outputs["Normal"], dot.inputs[0]); T.l(geo.outputs["Normal"], dot.inputs[1])
    edge_mask = T.maprange(dot.outputs["Value"], 0.995, 0.8, 0.0, 1.0)

    # large + fine variation
    big = T.noise(3.0 * scale, 4, obj_vec)
    fine = T.noise(60.0 * scale, 8, obj_vec, 0.65)

    height = fine.outputs["Fac"]
    if kind == "wood":
        mp = T.n("ShaderNodeMapping")
        stretch = {"X": (0.08, 6, 6), "Y": (6, 0.08, 6), "Z": (6, 6, 0.08)}[axis]
        mp.inputs["Scale"].default_value = tuple(s * scale for s in stretch)
        mp.inputs["Location"].default_value = (3.1, 2.7, 1.9)   # ring centre far from the object
        T.l(obj_vec, mp.inputs["Vector"])
        ring = T.n("ShaderNodeTexWave", Scale=3.0, Distortion=3.0, Detail=4.0, **{"Detail Scale": 2.0})
        ring.wave_type = "RINGS"
        grain = T.noise(25.0, 12, mp.outputs["Vector"], 0.75)
        T.l(mp.outputs["Vector"], ring.inputs["Vector"])
        g = T.math("MULTIPLY", ring.outputs["Fac"], 0.6)
        g = T.math("ADD", g, T.math("MULTIPLY", grain.outputs["Fac"], 0.4))
        dark = color2 or _scale_col(color, 0.55)
        col = T.ramp(g, dark, _scale_col(color, 1.1), 0.25, 0.75)
        height = g
        rough_s = T.maprange(g, 0, 1, r0 + 0.08, r0 - 0.08)
    else:
        col = T.ramp(big.outputs["Fac"], _scale_col(color, 0.9), _scale_col(color, 1.06), 0.3, 0.7)
        rough_s = T.maprange(fine.outputs["Fac"], 0.3, 0.7, r0 - 0.07, r0 + 0.07)
        if kind == "fabric":
            w = T.n("ShaderNodeTexWave", Scale=150.0 * scale, Distortion=0.5)
            T.l(obj_vec, w.inputs["Vector"])
            height = w.outputs["Fac"]
        elif kind == "stone":
            v = T.n("ShaderNodeTexVoronoi", Scale=6.0 * scale)
            T.l(obj_vec, v.inputs["Vector"])
            height = T.math("ADD", v.outputs["Distance"], fine.outputs["Fac"])
            col = T.mix(T.maprange(v.outputs["Distance"], 0, 0.6, 0.0, 1.0), _scale_col(color, 0.75), col)
        elif kind == "metal":
            scr = T.n("ShaderNodeMapping"); scr.inputs["Scale"].default_value = (300 * scale, 3 * scale, 3 * scale)
            T.l(obj_vec, scr.inputs["Vector"])
            brushed = T.noise(1.0, 2, scr.outputs["Vector"])
            rough_s = T.maprange(brushed.outputs["Fac"], 0.3, 0.7, r0 - 0.1, r0 + 0.1)
            height = T.math("MULTIPLY", brushed.outputs["Fac"], 0.3)

    metal_s = metal
    if wear > 0 and kind in ("painted", "wood", "metal", "plastic"):
        breakup = T.noise(12.0 * scale, 8, obj_vec, 0.7)
        wm = T.math("MULTIPLY", edge_mask, T.maprange(breakup.outputs["Fac"], 0.35, 0.65, 0.0, 2.0 * wear))
        wm = T.maprange(wm, 0.35, 0.6, 0.0, 1.0)
        if kind == "painted":
            under = color2 or (0.55, 0.55, 0.56)
            col = T.mix(wm, col, under)
            rough_s = T.math("ADD", rough_s, T.math("MULTIPLY", wm, -0.15))
            metal_s = wm
        else:  # lighten worn edges
            col = T.mix(T.math("MULTIPLY", wm, 0.5), col, _scale_col(color, 1.35))
            rough_s = T.math("ADD", rough_s, T.math("MULTIPLY", wm, -0.1))

    if grime > 0:
        ao = T.n("ShaderNodeAmbientOcclusion", Distance=0.05); ao.only_local = True; ao.samples = 8
        gn = T.noise(8.0 * scale, 4, obj_vec)
        cav = T.maprange(ao.outputs["AO"], 0.2, 1.0, 1.0 - grime, 1.0)
        cav = T.math("MINIMUM", cav, T.maprange(gn.outputs["Fac"], 0.4, 0.7, 1.0 - grime * 0.25, 1.0))
        col = T.mix(1.0, col, cav, "MULTIPLY")
        rough_s = T.math("ADD", rough_s, T.math("MULTIPLY", T.math("SUBTRACT", 1.0, cav), 0.3))

    T.l(col, b.inputs["Base Color"])
    T.l(rough_s, b.inputs["Roughness"])
    if isinstance(metal_s, float):
        b.inputs["Metallic"].default_value = metal_s
    else:
        T.l(metal_s, b.inputs["Metallic"])
    if kind == "ceramic":
        b.inputs["Coat Weight"].default_value = 0.3

    bp = T.n("ShaderNodeBump", Strength=bump, Distance=0.002)
    T.l(height, bp.inputs["Height"])
    T.l(bev.outputs["Normal"], bp.inputs["Normal"])
    T.l(bp.outputs["Normal"], b.inputs["Normal"])
    m.diffuse_color = (*color[:3], 1)
    return m


def flat(name, color=(0.8, 0.8, 0.8), rough=0.5, metal=0.0, emit=None, emit_strength=0.0, alpha=1.0):
    """Plain Principled (glass, emissive screens, or parts UE will override)."""
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    b.inputs["Base Color"].default_value = (*color[:3], 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    b.inputs["Alpha"].default_value = alpha
    if emit:
        b.inputs["Emission Color"].default_value = (*emit[:3], 1)
        b.inputs["Emission Strength"].default_value = emit_strength
    m.diffuse_color = (*color[:3], 1)
    return m


def assign(obj, *mats):
    obj = _o(obj)
    obj.data.materials.clear()
    for m in mats:
        obj.data.materials.append(m if isinstance(m, bpy.types.Material) else bpy.data.materials[m])
    return obj


# =================================================================== inspection
def tris(obj):
    dg = bpy.context.evaluated_depsgraph_get()
    ev = _o(obj).evaluated_get(dg)
    me = ev.to_mesh()
    n = sum(len(p.vertices) - 2 for p in me.polygons)
    ev.to_mesh_clear()
    return n


def stats(objs=None, budget=None):
    objs = objs or [o for o in bpy.context.scene.objects if o.type == "MESH"
                    and not o.name.startswith(("UCX_", "_")) and o.visible_get()]
    objs = [_o(o) for o in objs]
    total = 0
    for o in objs:
        t = tris(o); total += t
        d = o.dimensions
        f = []
        if any(abs(s - 1) > 1e-4 for s in o.scale): f.append("SCALE!")
        if any(abs(r) > 1e-4 for r in o.rotation_euler): f.append("ROT")
        if not o.data.uv_layers: f.append("NO_UV")
        if not o.data.materials: f.append("NO_MAT")
        bz = min((o.matrix_world @ Vector(c)).z for c in o.bound_box)
        print(f"{o.name}: {t} tris | {d.x:.3f}x{d.y:.3f}x{d.z:.3f}m | mats {len(o.data.materials)} | minZ {bz:.3f} {' '.join(f)}")
    msg = f"TOTAL {total} tris"
    if budget:
        lo, hi = BUDGET[budget]
        msg += f" | {budget} {lo}-{hi} -> " + ("OK" if lo <= total <= hi else ("UNDER" if total < lo else "OVER"))
    print(msg)
    return total


# =================================================================== finalize / bake / export
def finalize(obj, origin="bottom"):
    """Apply rot/scale, origin: bottom (centre of base) | center | keep. Moves asset to world origin."""
    obj = _o(obj)
    _activate(obj)
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    if origin != "keep":
        ws = [obj.matrix_world @ v.co for v in obj.data.vertices]
        mn = Vector((min(v.x for v in ws), min(v.y for v in ws), min(v.z for v in ws)))
        mx = Vector((max(v.x for v in ws), max(v.y for v in ws), max(v.z for v in ws)))
        c = (mn + mx) / 2
        if origin == "bottom":
            c.z = mn.z
        bpy.context.scene.cursor.location = c
        bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
        bpy.context.scene.cursor.location = (0, 0, 0)
        obj.location = (0, 0, 0)
    print(f"finalized {obj.name} | origin {origin}")
    return obj


def unwrap(obj, angle=66, margin=0.01):
    """Non-overlapping UVs for baking (smart project + pack)."""
    obj = _o(obj)
    _activate(obj)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(angle), island_margin=margin, scale_to_bounds=False)
    try:
        bpy.ops.uv.pack_islands(margin=margin, rotate=True)
    except TypeError:
        bpy.ops.uv.pack_islands(margin=margin)
    bpy.ops.object.mode_set(mode="OBJECT")
    return obj


def _cycles(samples):
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.samples = samples
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        for dt in ("OPTIX", "CUDA", "HIP", "ONEAPI", "METAL"):
            try:
                prefs.compute_device_type = dt
                prefs.get_devices()
                devs = [d for d in prefs.devices if d.type == dt]
                if devs:
                    for d in devs:
                        d.use = True
                    sc.cycles.device = "GPU"
                    return dt
            except TypeError:
                continue
    except Exception:
        pass
    sc.cycles.device = "CPU"
    return "CPU"


def _emit_bake(obj, mats, socket_name, img, margin):
    """Bake any Principled input by routing it to emission."""
    temps = []
    for m in mats:
        nt = m.node_tree
        b = next(n for n in nt.nodes if n.type == "BSDF_PRINCIPLED")
        out = next(n for n in nt.nodes if n.type == "OUTPUT_MATERIAL" and n.is_active_output)
        orig = out.inputs["Surface"].links[0].from_socket if out.inputs["Surface"].links else None
        em = nt.nodes.new("ShaderNodeEmission")
        s = b.inputs[socket_name]
        if s.links:
            nt.links.new(s.links[0].from_socket, em.inputs["Color"])
        else:
            v = s.default_value
            em.inputs["Color"].default_value = (v, v, v, 1) if isinstance(v, float) else tuple(v)
        nt.links.new(em.outputs[0], out.inputs["Surface"])
        temps.append((nt, em, out, orig))
    _target(mats, img)
    bpy.ops.object.bake(type="EMIT", margin=margin, use_clear=True)
    for nt, em, out, orig in temps:
        nt.nodes.remove(em)
        if orig:
            nt.links.new(orig, out.inputs["Surface"])


def _target(mats, img):
    for m in mats:
        nt = m.node_tree
        n = nt.nodes.get("_bake") or nt.nodes.new("ShaderNodeTexImage")
        n.name = "_bake"
        n.image = img
        for x in nt.nodes:
            x.select = False
        n.select = True
        nt.nodes.active = n


def bake(obj, size=None, cat="prop", samples=24, margin=16, keep_uv=False):
    """Bake the object's procedural materials into one texture set:
    T_<Name>_BC (sRGB), T_<Name>_N (DirectX normal), T_<Name>_ORM (AO/Rough/Metal).
    Keeps a procedural copy in hidden collection _src, replaces materials with M_<Name>."""
    import numpy as np
    obj = _o(obj)
    name = obj.name
    size = size or TEX.get(cat, 1024)
    sc = bpy.context.scene
    prev_engine, prev_samples = sc.render.engine, None
    folder = f"{EXPORT_DIR}/{name}"
    os.makedirs(folder, exist_ok=True)

    # keep procedural source
    old = bpy.data.objects.get(name + "_src")
    if old:
        bpy.data.objects.remove(old, do_unlink=True)
    src = obj.copy(); src.data = obj.data.copy(); src.name = name + "_src"
    coll("_src").objects.link(src)
    lc = bpy.context.view_layer.layer_collection.children.get("_src")

    # triangulate before baking so the normal map matches UE's tangent space exactly
    _activate(obj)
    for m in list(obj.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)
    tm = obj.modifiers.new("UE_Tri", "TRIANGULATE")
    tm.keep_custom_normals = True
    tm.quad_method, tm.ngon_method = "BEAUTY", "BEAUTY"
    bpy.ops.object.modifier_apply(modifier=tm.name)
    uvs = obj.data.uv_layers
    if not keep_uv:
        if uvs.get("scan"):              # materials read this layer: never unwrap over it
            uvs.active = uvs.get("UVMap") or uvs.new(name="UVMap")
            uvs["UVMap"].active_render = True
        unwrap(obj)
    mats = [m for m in obj.data.materials if m and m.use_nodes]
    dev = _cycles(samples)
    others = [o for o in sc.objects if o != obj and not o.hide_render]
    for o in others:
        o.hide_render = True
    _activate(obj)
    bk = sc.render.bake
    bk.use_selected_to_active = False

    def img(tag, noncolor):
        n = f"T_{name}_{tag}"
        im = bpy.data.images.get(n)
        if im:
            bpy.data.images.remove(im)
        im = bpy.data.images.new(n, size, size, alpha=False)
        if noncolor:
            im.colorspace_settings.name = "Non-Color"
        return im

    bc, r, mt, ao, nm = img("BC", False), img("R", True), img("M", True), img("AO", True), img("N", True)
    _emit_bake(obj, mats, "Base Color", bc, margin)
    _emit_bake(obj, mats, "Roughness", r, margin)
    _emit_bake(obj, mats, "Metallic", mt, margin)
    _target(mats, nm)
    bpy.ops.object.bake(type="NORMAL", normal_space="TANGENT", margin=margin, use_clear=True)
    sc.cycles.samples = max(samples, 64)
    _target(mats, ao)
    bpy.ops.object.bake(type="AO", margin=margin, use_clear=True)

    def px(im):
        a = np.empty(size * size * 4, dtype=np.float32)
        im.pixels.foreach_get(a)
        return a.reshape(-1, 4)

    orm = img("ORM", True)
    o_px = np.ones((size * size, 4), dtype=np.float32)
    o_px[:, 0] = px(ao)[:, 0]
    o_px[:, 1] = px(r)[:, 0]
    o_px[:, 2] = px(mt)[:, 0]
    orm.pixels.foreach_set(o_px.ravel())
    n_px = px(nm)
    n_px[:, 1] = 1.0 - n_px[:, 1]          # OpenGL -> DirectX (UE)
    nm.pixels.foreach_set(n_px.ravel())

    paths = {}
    for tag, im in (("BC", bc), ("N", nm), ("ORM", orm)):
        p = f"{folder}/T_{name}_{tag}.png"
        im.filepath_raw = p
        im.file_format = "PNG"
        im.save()
        paths[tag] = p
    for im in (r, mt, ao):
        bpy.data.images.remove(im)
    for m in mats:
        n = m.node_tree.nodes.get("_bake")
        if n:
            m.node_tree.nodes.remove(n)

    # baked preview material (what UE will get)
    bm = bpy.data.materials.get("M_" + name) or bpy.data.materials.new("M_" + name)
    bm.use_nodes = True
    nt = bm.node_tree; nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial"); out.location = (600, 0)
    b = nt.nodes.new("ShaderNodeBsdfPrincipled"); b.location = (300, 0)
    nt.links.new(b.outputs[0], out.inputs["Surface"])
    t_bc = nt.nodes.new("ShaderNodeTexImage"); t_bc.image = bc; t_bc.location = (-400, 300)
    t_orm = nt.nodes.new("ShaderNodeTexImage"); t_orm.image = orm; t_orm.location = (-400, 0)
    t_n = nt.nodes.new("ShaderNodeTexImage"); t_n.image = nm; t_n.location = (-600, -300)
    sep = nt.nodes.new("ShaderNodeSeparateColor"); sep.location = (-100, 0)
    nt.links.new(t_bc.outputs["Color"], b.inputs["Base Color"])
    nt.links.new(t_orm.outputs["Color"], sep.inputs["Color"])
    nt.links.new(sep.outputs[1], b.inputs["Roughness"])
    nt.links.new(sep.outputs[2], b.inputs["Metallic"])
    sn = nt.nodes.new("ShaderNodeSeparateColor"); sn.location = (-350, -300)
    inv = nt.nodes.new("ShaderNodeMath"); inv.operation = "SUBTRACT"; inv.inputs[0].default_value = 1.0
    cn = nt.nodes.new("ShaderNodeCombineColor"); cn.location = (-150, -300)
    nmap = nt.nodes.new("ShaderNodeNormalMap"); nmap.location = (50, -300)
    nt.links.new(t_n.outputs["Color"], sn.inputs["Color"])
    nt.links.new(sn.outputs[0], cn.inputs[0])
    nt.links.new(sn.outputs[1], inv.inputs[1]); nt.links.new(inv.outputs[0], cn.inputs[1])
    nt.links.new(sn.outputs[2], cn.inputs[2])
    nt.links.new(cn.outputs[0], nmap.inputs["Color"])
    nt.links.new(nmap.outputs[0], b.inputs["Normal"])
    assign(obj, bm)
    if not keep_uv and uvs.get("scan"):
        uvs.remove(uvs["scan"])          # UE needs the baked UV as channel 0; _src keeps it

    for o in others:
        o.hide_render = False
    src.hide_render = True
    if lc:
        lc.exclude = True
    try:
        sc.render.engine = prev_engine
    except TypeError:
        pass
    print(f"baked {name} {size}px on {dev} -> {folder} (BC,N,ORM) | source kept as {src.name}")
    return paths


def collision_box(obj, name=None):
    """UCX_ box from bounds. Exported, but the current UE import path ignores UCX_: set collision with
    ue_import.import_mesh(collision=) instead. For complex shapes call per part with name UCX_SM_<Asset>_01..."""
    obj = _o(obj)
    ws = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
    mn = Vector((min(v.x for v in ws), min(v.y for v in ws), min(v.z for v in ws)))
    mx = Vector((max(v.x for v in ws), max(v.y for v in ws), max(v.z for v in ws)))
    bpy.ops.mesh.primitive_cube_add(size=1, location=(mn + mx) / 2)
    b = bpy.context.object
    b.scale = mx - mn
    bpy.ops.object.transform_apply(scale=True)
    base = obj.name.split("_src")[0]
    b.name = name or f"UCX_SM_{base}_00"
    b.display_type = "WIRE"
    b.hide_render = True
    b.data.materials.clear()
    for c in list(b.users_collection):
        c.objects.unlink(b)
    for c in obj.users_collection:
        c.objects.link(b)
    return b


def export(asset, objs=None, save_blend=True):
    """Export Export/<asset>/SM_<asset>.fbx (UE5 static mesh settings) + save .blend."""
    if objs is None:
        c = bpy.data.collections.get(asset)
        objs = [o for o in (c.objects if c else [bpy.data.objects[asset]]) if o.type == "MESH"]
    objs = [_o(o) for o in objs]
    _objmode()
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.hide_set(False); o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    folder = f"{EXPORT_DIR}/{asset}"
    os.makedirs(folder, exist_ok=True)
    path = f"{folder}/SM_{asset}.fbx"
    # render meshes go out as SM_<name>: import names the asset after the mesh node
    renamed = [(o, o.name) for o in objs if not o.name.startswith(("UCX_", "SM_"))]
    for o, n in renamed:
        o.name = "SM_" + n
    try:
        _export_fbx(path)
    finally:
        for o, n in renamed:
            o.name = n
    if save_blend:
        target = f"{BLEND_DIR}/{asset}.blend"
        if os.path.normpath(bpy.data.filepath) != os.path.normpath(target):
            bpy.ops.wm.save_as_mainfile(filepath=target)
        else:
            bpy.ops.wm.save_mainfile()
    print(f"exported {path} | objs {[o.name for o in objs]}")
    return path


def export_objs(objs, path):
    """Export these objects as they are named to one FBX. Use when several meshes share a texture set (export() is one asset).
    Does not save a .blend."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    _objmode()
    bpy.ops.object.select_all(action="DESELECT")
    for o in objs:
        o.hide_set(False)
        o.select_set(True)
    bpy.context.view_layer.objects.active = objs[0]
    _export_fbx(path)


def ue_transform(M):
    """Blender matrix (m) -> UE location (cm) and quaternion (x, y, z, w). FBX import flips Y, so mirror Y on both sides."""
    flip = Matrix.Diagonal((1.0, -1.0, 1.0, 1.0))
    U = flip @ M @ flip
    q = U.to_quaternion()
    return dict(loc=[round(v * 100.0, 2) for v in U.to_translation()], quat=[round(v, 5) for v in (q.x, q.y, q.z, q.w)])


def _export_fbx(path):
    bpy.ops.export_scene.fbx(
        filepath=path, use_selection=True, object_types={"MESH"},
        apply_unit_scale=True, apply_scale_options="FBX_SCALE_UNITS",
        use_mesh_modifiers=True, mesh_smooth_type="FACE", use_tspace=True,
        add_leaf_bones=False, bake_anim=False, axis_forward="-Y", axis_up="Z", path_mode="STRIP",
    )


# =================================================================== preview
def studio():
    """Neutral preview: floor + 3 area lights + framed camera, in collection _studio."""
    c = coll("_studio")
    if not bpy.data.objects.get("_floor"):
        bpy.ops.mesh.primitive_plane_add(size=50)
        f = bpy.context.object; f.name = "_floor"; link(f, "_studio")
        assign(f, flat("_M_floor", (0.3, 0.3, 0.31), 0.8))
    for n, loc, e in (("_key", (4, -4, 6), 500), ("_fill", (-5, -2, 3), 150), ("_rim", (0, 6, 5), 350)):
        if not bpy.data.objects.get(n):
            l = bpy.data.lights.new(n, "AREA"); l.energy = e; l.size = 3
            o = bpy.data.objects.new(n, l); o.location = loc; c.objects.link(o)
            o.rotation_euler = (Vector((0, 0, 0.5)) - o.location).to_track_quat("-Z", "Y").to_euler()
    frame()
    print("studio ready")


def frame(objs=None, pad=1.9, direction=(0.75, -1.0, 0.55)):
    """Aim the scene camera at objs (default: visible asset meshes)."""
    sc = bpy.context.scene
    objs = [_o(o) for o in objs] if objs else [o for o in sc.objects if o.type == "MESH"
                                                and not o.name.startswith(("_", "UCX_")) and o.visible_get()]
    if not objs:
        return
    ws = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
    mn = Vector((min(v.x for v in ws), min(v.y for v in ws), min(v.z for v in ws)))
    mx = Vector((max(v.x for v in ws), max(v.y for v in ws), max(v.z for v in ws)))
    ctr, rad = (mn + mx) / 2, (mx - mn).length / 2
    cam = sc.camera
    if not cam:
        cam = bpy.data.objects.new("Camera", bpy.data.cameras.new("Camera"))
        sc.collection.objects.link(cam); sc.camera = cam
    cam.data.lens = 50
    cam.data.clip_start = 0.01
    dist = rad * pad / math.tan(cam.data.angle / 2)
    cam.location = ctr + Vector(direction).normalized() * dist
    cam.rotation_euler = (ctr - cam.location).to_track_quat("-Z", "Y").to_euler()


def shot(objs, path, direction=(0.75, -1.0, 0.55), pad=1.6, size=(1280, 800)):
    """Studio render of objs to a PNG (headless scripts; in a live session use look instead)."""
    studio()
    frame(objs, direction=direction, pad=pad)
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = size
    os.makedirs(os.path.dirname(path), exist_ok=True)
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
