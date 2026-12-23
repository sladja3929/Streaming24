#달 앞면 디스크 텍스처 굽기 (Fab "Moon" by Nestaeric 원본 FBX·텍스처 → 정사영 디스크 PNG)
#실행: blender -b --python moon_disc_bake.py -- <moon.fbx> <moon_color.png> <out_dir> [yaw_deg pitch_deg roll_deg size]
import bpy, sys, math, os
from mathutils import Euler, Vector

argv = sys.argv[sys.argv.index('--') + 1:]
fbx, tex, out_dir = argv[0], argv[1], argv[2]
final = len(argv) >= 7
os.makedirs(out_dir, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=fbx)
meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
obj = max(meshes, key=lambda o: len(o.data.vertices))

for o in list(bpy.context.scene.objects):
    if o is not obj:
        bpy.data.objects.remove(o, do_unlink=True)

obj.parent = None
obj.modifiers.clear()
obj.animation_data_clear()
bpy.context.view_layer.objects.active = obj
obj.select_set(True)
bpy.ops.object.origin_set(type='ORIGIN_GEOMETRY', center='BOUNDS')
obj.location = (0, 0, 0)
obj.rotation_mode = 'XYZ'
obj.rotation_euler = (0, 0, 0)
radius = max(obj.dimensions) / 2
obj.scale = [s / radius for s in obj.scale]

mat = bpy.data.materials.new('MoonBake')
mat.use_nodes = True
nt = mat.node_tree
nt.nodes.clear()
img = nt.nodes.new('ShaderNodeTexImage')
img.image = bpy.data.images.load(tex)
em = nt.nodes.new('ShaderNodeEmission')
outn = nt.nodes.new('ShaderNodeOutputMaterial')
nt.links.new(img.outputs['Color'], em.inputs['Color'])
nt.links.new(em.outputs['Emission'], outn.inputs['Surface'])
obj.data.materials.clear()
obj.data.materials.append(mat)

for p in obj.data.polygons:
    p.use_smooth = True

scene = bpy.context.scene
engines = [i.identifier for i in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]
scene.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in engines else 'CYCLES'
scene.render.film_transparent = True
scene.view_settings.view_transform = 'Standard'
scene.render.image_settings.file_format = 'PNG'
scene.render.image_settings.color_mode = 'RGBA'

cam_data = bpy.data.cameras.new('Cam')
cam_data.type = 'ORTHO'
cam = bpy.data.objects.new('Cam', cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
cam.location = (0, -10, 0)
cam.rotation_euler = (math.radians(90), 0, 0)

def render(name, rot, size, margin):
    obj.rotation_euler = Euler([math.radians(a) for a in rot], 'XYZ')
    cam_data.ortho_scale = 2.0 * margin
    scene.render.resolution_x = size
    scene.render.resolution_y = size
    scene.render.filepath = os.path.join(out_dir, name)
    bpy.ops.render.render(write_still=True)

if final:
    yaw, pitch, roll, size = float(argv[3]), float(argv[4]), float(argv[5]), int(argv[6])
    #디스크가 텍스처의 86%를 차지 (가장자리 여백은 필터링·밉용)
    render('T_MoonDisc.png', (pitch, roll, yaw), size, 1.0 / 0.86)
else:
    views = {'yaw000': (0, 0, 0), 'yaw090': (0, 0, 90), 'yaw180': (0, 0, 180), 'yaw270': (0, 0, 270), 'top': (90, 0, 0), 'bottom': (-90, 0, 0)}
    for name, rot in views.items():
        render('probe_' + name + '.png', rot, 256, 1.05)
print('MOON_BAKE_DONE', obj.name, len(obj.data.vertices), 'radius', radius)
