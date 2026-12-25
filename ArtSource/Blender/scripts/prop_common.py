"""소품 스크립트가 함께 쓰는 미리보기 렌더와 발광 마스크 (Blender 4.5 헤드리스)."""
import json, os, sys

import numpy as np

from furniture_living import bpy, k

sys.path.insert(0, "D:/unreal/Streaming24/.claude/skills/texture-material/scripts")
import matkit as mk

THREADS = 5                                              #에디터가 함께 떠 있어도 버벅이지 않을 만큼만 씀


def _cycles_cpu(samples):
    sc = bpy.context.scene
    sc.render.engine, sc.cycles.device, sc.cycles.samples = "CYCLES", "CPU", samples
    sc.render.threads_mode, sc.render.threads = "FIXED", THREADS
    return "CPU"


#PROP_CPU=1이면 굽기도 CPU로 함. 에디터가 GPU를 쓰는 동안 구울 때 켬
if os.environ.get("PROP_CPU"):
    k._cycles = _cycles_cpu


def shot(objs, path, samples=24, **kw):
    """CPU Cycles로 찍음. GPU를 다른 작업이 쓰는 동안에도 형태와 절차 재질(Bevel·AO 노드 포함)을 볼 수 있음"""
    sc = bpy.context.scene
    old = sc.render.engine, sc.cycles.device
    sc.render.engine, sc.cycles.device = "CYCLES", "CPU"
    sc.cycles.samples, sc.cycles.use_denoising, sc.cycles.denoiser = samples, True, "OPENIMAGEDENOISE"
    sc.render.threads_mode, sc.render.threads = "FIXED", THREADS
    k.shot(objs, path, **kw)
    sc.render.engine, sc.cycles.device = old


def save_json(path, **kw):
    data = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
    data.update(kw)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    json.dump(data, open(path, "w", encoding="utf-8"), indent=1, ensure_ascii=False)


def keep_uvmap(obj):
    """회전체를 만들 때 생긴 UV 층을 지움. 앞에 남아 있으면 UE가 그것을 첫 UV로 읽어 텍스처 자리가 틀어짐"""
    uv = obj.data.uv_layers

    for n in [q.name for q in uv if q.name != "UVMap"]:
        uv.remove(uv[n])


def glow_layer(obj, value):
    """스스로 빛나는 정도(0~1)를 정점 색으로 넣음. 굽기 전에 부름. value(모서리마다의 좌표, 재질 이름 끝) → 배열"""
    me = obj.data
    vi = np.empty(len(me.loops), np.int32)
    me.loops.foreach_get("vertex_index", vi)
    co = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get("co", co)
    names = np.array([m.name.rsplit("_", 1)[-1] for m in me.materials])
    slot = np.repeat([f.material_index for f in me.polygons], [f.loop_total for f in me.polygons])
    data = np.zeros((len(me.loops), 4), np.float32)
    data[:, 0] = value(co.reshape(-1, 3)[vi], names[slot])
    me.color_attributes.new("glow", "FLOAT_COLOR", "CORNER")
    me.color_attributes["glow"].data.foreach_set("color", data.ravel())


def bake_glow(obj, name, size):
    """glow 층을 T_<이름>_Mask의 R로 구움. k.bake 뒤에 부름"""
    m, N, b, _ = mk.new_mat("P_GlowMask")
    vc = N.n("ShaderNodeVertexColor")
    vc.layer_name = "glow"
    N.l(vc.outputs["Color"], b.inputs["Base Color"])
    mk.bake_mask(obj, m, f"{k.EXPORT_DIR}/{name}/T_{name}_Mask.png", size)
    obj.data.color_attributes.remove(obj.data.color_attributes["glow"])
