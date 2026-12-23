"""비·눈 표시용 사각형 묶음 (Blender 4.5 헤드리스).

    blender.exe -b --python ArtSource/Blender/scripts/precipitation_quads.py

작은 사각형 COUNT개를 메시 하나로 묶는다. 실제 위치와 크기는 머티리얼의 World Position Offset이 정하므로
메시에는 사각형마다 무작위 값만 담는다.
- UV0: 사각형 안의 좌표 (0~1)
- UV1: 무작위 X, Y (비·눈 상자 안의 가로 위치)
- UV2: 무작위 Z(세로 위치), 순번 0~1 (세기·그래픽 단계에 따라 그릴지 정하는 값)
정점 위치는 사각형마다 떨어뜨려 둔다. 겹치면 임포트할 때 정점이 합쳐지거나 지워진다.
"""
import os, random

import bpy

COUNT = 3000
OUT = "D:/unreal/Streaming24/ArtSource/Export/Precipitation/SM_PrecipitationQuads.fbx"

bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(24)

verts, faces, uv0, uv1, uv2 = [], [], [], [], []
corners = ((0, 0), (1, 0), (1, 1), (0, 1))

for i in range(COUNT):
    ox, oy = (i % 60) * 0.02, (i // 60) * 0.02
    rx, ry, rz, order = random.random(), random.random(), random.random(), (i + 0.5) / COUNT
    base = len(verts)

    for cx, cy in corners:
        verts.append((ox + cx * 0.01, oy + cy * 0.01, 0.0))
        uv0.append((cx, cy))
        uv1.append((rx, ry))
        uv2.append((rz, order))

    faces.append((base, base + 1, base + 2, base + 3))

mesh = bpy.data.meshes.new("SM_PrecipitationQuads")
mesh.from_pydata(verts, [], faces)

for name, values in (("UV0", uv0), ("UV1", uv1), ("UV2", uv2)):
    layer = mesh.uv_layers.new(name=name)

    for loop in mesh.loops:
        layer.data[loop.index].uv = values[loop.vertex_index]

mesh.materials.append(bpy.data.materials.new("Precipitation"))
obj = bpy.data.objects.new("SM_PrecipitationQuads", mesh)
bpy.context.scene.collection.objects.link(obj)
obj.select_set(True)
bpy.context.view_layer.objects.active = obj
os.makedirs(os.path.dirname(OUT), exist_ok=True)
bpy.ops.export_scene.fbx(filepath=OUT, use_selection=True, object_types={"MESH"}, axis_forward="-Y", axis_up="Z", mesh_smooth_type="FACE", add_leaf_bones=False)
print("DONE", len(mesh.polygons), OUT)
