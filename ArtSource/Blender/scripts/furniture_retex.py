"""가구와 마당 울타리(YardPole), 주크박스(RecordJukebox)의 메시와 UV는 두고 텍스처만 다시 굽기 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/furniture_retex.py -- [에셋 이름...] [--size=1024] [--preview]

UE의 메시·충돌·배치를 건드리지 않으려고 쓴다. ArtSource/Blender/<Name>.blend의 원본(<Name>_src)에 새 재질을 입히고,
이미 내보낸 메시(<Name>)와 삼각형이 하나씩 맞는지 확인한 뒤 그 UV에 굽는다. 맞지 않으면 굽지 않고 멈춘다.
산출물: ArtSource/Export/<Name>/T_<Name>_BC/_N/_ORM.png, 미리보기 WorkData/House/furniture/<Name>.png, 갱신한 .blend
--preview: 해상도를 반으로 구워 빨리 보고 .blend와 Export는 바꾸지 않음
"""
import os, sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import furniture_rest                                    #BUILDERS에 나머지 가구를 등록
import furniture_living as fl
import furniture_mats as fm
import record_machines
import yard_props
from furniture_living import k

#마당 울타리도 같은 방법으로. 형태는 두고 재질만 부름
fl.BUILDERS["YardPole"] = (yard_props.mats, (0.5, -1.0, 0.3))
#주크박스도 같음. 발광 마스크(_Mask)는 재질과 무관해 다시 굽지 않음
fl.BUILDERS["RecordJukebox"] = (record_machines.jukebox_mats, (-0.5, -1.0, 0.45))
#scan_layers 뒤에 scan 층을 고치는 함수 (만들 때와 같은 것)
WRAP = {"RecordJukebox": record_machines.wrap_arch}


def matched(src, old):
    """src를 굽는 때와 같은 설정으로 삼각형화하고 old의 UV를 옮긴 새 메시. 삼각형이 다르면 예외"""
    o = src.copy()
    o.data = src.data.copy()
    bpy.context.scene.collection.objects.link(o)
    o.hide_viewport = o.hide_render = False
    k._activate(o)

    for m in list(o.modifiers):
        bpy.ops.object.modifier_apply(modifier=m.name)

    tm = o.modifiers.new("UE_Tri", "TRIANGULATE")
    tm.keep_custom_normals = True
    tm.quad_method, tm.ngon_method = "BEAUTY", "BEAUTY"
    bpy.ops.object.modifier_apply(modifier=tm.name)
    a, b = o.data, old.data
    #전등·모니터는 굽지 않는 발광 파트가 old의 뒤쪽에 붙어 있음
    assert len(a.polygons) <= len(b.polygons), f"삼각형 수가 다름 {len(a.polygons)} / {len(b.polygons)}"
    uv_old = b.uv_layers[0].data
    pairs, worst = [], 0.0

    for fa, fb in zip(a.polygons, b.polygons):
        la, lb = list(fa.loop_indices), list(fb.loop_indices)
        va = [a.vertices[a.loops[i].vertex_index].co for i in la]
        vb = [b.vertices[b.loops[i].vertex_index].co for i in lb]
        assert len(va) == len(vb) == 3
        #같은 삼각형이라도 시작 모서리가 다를 수 있음
        err, r = min((max((va[i] - vb[(i + s) % 3]).length for i in range(3)), s) for s in range(3))
        worst = max(worst, err)
        pairs += [(la[i], lb[(i + r) % 3]) for i in range(3)]

    assert worst < 1e-4, f"정점 위치가 다름 (최대 {worst * 1000:.2f} mm)"
    name = old.data.uv_layers[0].name
    a.uv_layers.active = a.uv_layers.get(name) or a.uv_layers.new(name=name)
    a.uv_layers[name].active_render = True

    for i, j in pairs:
        a.uv_layers[name].data[i].uv = uv_old[j].uv

    print(f"MATCH {old.name}: {len(a.polygons)}/{len(b.polygons)} 삼각형, 최대 오차 {worst * 1000:.4f} mm")
    return o


def retex(name, size, preview):
    bpy.ops.wm.open_mainfile(filepath=f"{k.BLEND_DIR}/{name}.blend")
    export = k.EXPORT_DIR
    old, src = bpy.data.objects[name], bpy.data.objects[name + "_src"]
    lc = bpy.context.view_layer.layer_collection.children.get("_src")
    was = {o: o.hide_render for o in bpy.data.objects}                            #나눠 내보낸 조각(SM_*)과 함께 든 .blend는 본래 상태로 되돌려 저장

    if lc:
        lc.exclude = False

    #빌더를 돌려 같은 이름의 재질을 새 노드로 바꾸고, 딸려 나온 형태는 버림
    before = set(bpy.data.objects)
    fl.BUILDERS[name][0]()

    for o in set(bpy.data.objects) - before:
        bpy.data.objects.remove(o, do_unlink=True)

    fm.scan_layers(src)

    if name in WRAP:
        WRAP[name](src)

    tri = matched(src, old)
    src.name, old.name = name + "_keep", name + "_old"
    old.hide_render = True
    tri.name = name

    if preview:
        k.EXPORT_DIR = "D:/unreal/Streaming24/WorkData/House/retex/preview"

    k.bake(tri, size=size // 2 if preview else size, keep_uv=True)
    k.EXPORT_DIR = export

    #k.bake가 만든 삼각형 사본 대신 사각형 원본을 _src로 되돌림
    bpy.data.objects.remove(bpy.data.objects[name + "_src"], do_unlink=True)
    bpy.data.objects.remove(tri, do_unlink=True)
    src.name, old.name = name + "_src", name
    if lc:
        lc.exclude = True

    #미리보기 조명과 바닥이 .blend에 남지 않게 먼저 저장
    if not preview:
        for img in bpy.data.images:
            if img.packed_file and img.filepath:
                img.unpack(method="REMOVE")

        for o, hidden in was.items():
            o.hide_render = hidden

        bpy.ops.wm.save_mainfile()

    old.hide_render, src.hide_render = False, True

    for o in list(bpy.data.objects):
        if o.name.startswith(("UCX_", "SM_")):
            o.hide_render = True

    k.studio()
    k.frame([old], direction=fl.BUILDERS[name][1])
    sc = bpy.context.scene
    sc.render.resolution_x, sc.render.resolution_y = 1280, 960
    sc.render.filepath = f"{'D:/unreal/Streaming24/WorkData/House/retex/preview' if preview else fl.PREVIEW_DIR}/{name}.png"
    bpy.ops.render.render(write_still=True)
    print(f"DONE {name} {size}")


if __name__ == "__main__":
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    names = [a for a in argv if not a.startswith("--")] or list(fl.BUILDERS)
    force = next((int(a[7:]) for a in argv if a.startswith("--size=")), 0)

    for n in names:
        retex(n, force or fl.SIZE.get(n, 2048), "--preview" in argv)
