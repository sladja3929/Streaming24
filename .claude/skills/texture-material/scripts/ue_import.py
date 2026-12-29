"""ue_import - 구운 텍스처·FBX를 UE로 들이고 머티리얼을 만드는 에디터 도구 (unreal-mcp의 execute_python에서 씀, PIE를 끈 상태).

    u = {}
    exec(compile(open('D:/unreal/Streaming24/.claude/skills/texture-material/scripts/ue_import.py', encoding='utf-8').read(), 'ue_import', 'exec'), u)
    DIR = '/Game/Channels/Vinyl'
    u['import_textures']([u['EXPORT'] + '/Turntable_T1/T_Turntable_T1_%s.png' % t for t in ('BC', 'N', 'ORM')], DIR + '/Textures')
    u['prop_instance'](DIR + '/Materials/MI_Turntable_T1', DIR + '/Textures/T_Turntable_T1')
    u['import_mesh'](u['EXPORT'] + '/Turntable_T1/SM_Turntable_T1.fbx', DIR + '/Meshes', [DIR + '/Materials/MI_Turntable_T1'],
                     lods=[(0.35, 0.5), (0.12, 0.2)], collision='CONVEX')

직접 만드는 머티리얼은 material() → sample/scalar/custom → link/to_property → finish_material 순서.
쓰는 예: WorkData/Campfire/tools/campfire_ue.py (M_BurnableWood).
다시 돌려도 같은 결과가 되도록 있는 에셋은 덮어쓰고, 머티리얼은 그래프를 비우고 새로 만든다.
텍스처 이름 끝(_BC _N _ORM _Mask)으로 압축과 색 공간을 정한다. 기준은 docs/ArtGuide.md "UE5 임포트".
"""
import os

import unreal

EXPORT = 'D:/unreal/Streaming24/ArtSource/Export'
MASTER = '/Game/Materials/M_PropMaster'

lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def load(path):
    asset = lib.load_asset(path)

    if asset is None:
        raise RuntimeError('missing asset ' + path + ' (PIE 중에는 로드되지 않음)')

    return asset


def import_files(files, dest, options=None):
    tasks = []

    for path in files:
        if not os.path.exists(path):
            raise RuntimeError('missing ' + path)

        task = unreal.AssetImportTask()
        task.filename = path
        task.destination_path = dest
        task.automated = True
        task.replace_existing = True
        task.save = False

        if options:
            task.options = options

        tasks.append(task)

    tools.import_asset_tasks(tasks)
    return {os.path.basename(t.filename): [str(p) for p in t.imported_object_paths] for t in tasks}


#--- 텍스처
def import_textures(files, dest, group=None):
    """반환: {이름: [가로 크기, 압축 형식, sRGB]}. 들어오지 않은 것이 있으면 예외.
    group: 배경이면 'PROJECT01'~'PROJECT04' (docs/ArtGuide.md "텍스처 그룹"). 비우면 이미 배경 그룹인 텍스처는 그대로 두고 나머지는 기본 그룹"""
    known = ('BC', 'N', 'ORM', 'Mask')
    names = [os.path.splitext(os.path.basename(f))[0] for f in files]
    bad = [n for n in names if n.rsplit('_', 1)[-1] not in known]

    if bad:
        raise RuntimeError('이름 끝이 ' + '/'.join(known) + '가 아님: ' + ', '.join(bad))

    imported = import_files(files, dest)
    empty = [f for f, paths in imported.items() if not paths]

    if empty:
        raise RuntimeError('임포트 실패: ' + ', '.join(empty))

    result = {}

    for name in names:
        tag = name.rsplit('_', 1)[-1]
        tex = load(f'{dest}/{name}')

        if tag == 'N':
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property('srgb', False)
        elif tag in ('ORM', 'Mask'):
            tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property('srgb', False)
        else:
            tex.set_editor_property('srgb', True)

        tex.set_editor_property('never_stream', False)

        if group:
            tex.set_editor_property('lod_group', getattr(unreal.TextureGroup, 'TEXTUREGROUP_' + group))
        elif 'PROJECT' not in tex.get_editor_property('lod_group').name:
            tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if tag == 'N'
                                    else unreal.TextureGroup.TEXTUREGROUP_WORLD)

        lib.save_loaded_asset(tex, only_if_is_dirty=False)
        result[name] = [tex.blueprint_get_size_x(), tex.get_editor_property('compression_settings').name,
                        bool(tex.get_editor_property('srgb'))]

    return result


#--- 머티리얼
def material(path):
    """빈 머티리얼. 이미 있으면 그래프를 비움 (참조하는 MI와 메시는 그대로)"""
    folder, name = path.rsplit('/', 1)

    if lib.does_asset_exist(path):
        mat = load(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())

    return mat


def allow_nanite(mat):
    """Nanite 사용 플래그. 없으면 Nanite를 켠 메시도 폴백으로 그려진다 (로그 "missing usage flag Nanite")"""
    if not mel.has_material_usage(mat, unreal.MaterialUsage.MATUSAGE_NANITE):
        mel.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_NANITE)

    if not mel.has_material_usage(mat, unreal.MaterialUsage.MATUSAGE_NANITE):
        raise RuntimeError('no nanite usage ' + mat.get_name())


def finish_material(mat, checks, nanite=True):
    """컴파일·저장. 연결이 하나라도 실패했으면 저장하지 않고 예외 (핀 이름이 틀려도 엔진은 False만 돌려줌).
    Custom 노드의 HLSL 오류는 여기서 잡지 못함: 저장 뒤 로그의 LogMaterial 오류를 확인"""
    if not all(checks):
        raise RuntimeError(f'{mat.get_name()}: 연결 실패 {[i for i, ok in enumerate(checks) if not ok]}번째 / {len(checks)}')

    if nanite:
        allow_nanite(mat)

    mel.layout_material_expressions(mat)
    mel.recompile_material(mat)
    lib.save_loaded_asset(mat, only_if_is_dirty=False)
    return {'links': len(checks), 'failed': 0}


SAMPLER = {'BC': unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, 'N': unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
           'ORM': unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, 'Mask': unreal.MaterialSamplerType.SAMPLERTYPE_MASKS}


def sample(mat, param, tex_path, x, y):
    """텍스처 파라미터. 샘플러 종류는 텍스처 이름 끝으로 정함 (압축 형식과 다르면 컴파일 오류)"""
    node = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    node.set_editor_property('parameter_name', param)
    node.set_editor_property('texture', load(tex_path))
    node.set_editor_property('sampler_type', SAMPLER[tex_path.rsplit('_', 1)[-1]])
    return node


def scalar(mat, param, value, x, y, data_index=None):
    """data_index: Custom Primitive Data 칸 번호. C++가 컴포넌트마다 넣는 값(장작이 탄 정도 등)을 받을 때"""
    node = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    node.set_editor_property('parameter_name', param)
    node.set_editor_property('default_value', value)

    if data_index is not None:
        node.set_editor_property('use_custom_primitive_data', True)
        node.set_editor_property('primitive_data_index', data_index)

    return node


def custom(mat, x, y, code, out_type, inputs, desc):
    """Custom(HLSL) 노드. out_type: 'float1'~'float4'"""
    node = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, x, y)
    ins = []

    for name in inputs:
        item = unreal.CustomInput()
        item.set_editor_property('input_name', name)
        ins.append(item)

    node.set_editor_property('inputs', ins)
    node.set_editor_property('code', code)
    node.set_editor_property('output_type', getattr(unreal.CustomMaterialOutputType, 'CMOT_' + out_type.upper()))
    node.set_editor_property('description', desc)
    return node


def link(checks, a, out, b, pin):
    checks.append(bool(mel.connect_material_expressions(a, out, b, pin)))


def to_property(checks, a, out, prop):
    checks.append(bool(mel.connect_material_property(a, out, prop)))


def split_orm(mat, checks, orm, x, y):
    """ORM의 R·G·B를 AO·Roughness·Metallic 핀에 연결"""
    props = (unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, unreal.MaterialProperty.MP_ROUGHNESS, unreal.MaterialProperty.MP_METALLIC)

    for index, prop in enumerate(props):
        mask = mel.create_material_expression(mat, unreal.MaterialExpressionComponentMask, x, y + index * 120)
        mask.set_editor_property('r', index == 0)
        mask.set_editor_property('g', index == 1)
        mask.set_editor_property('b', index == 2)
        mask.set_editor_property('a', False)
        link(checks, orm, '', mask, '')
        to_property(checks, mask, '', prop)


def position_space(name):
    """TransformPosition 노드의 좌표계 값('WORLD', 'LOCAL' 등). 엔진 판에 따라 열거형 이름이 달라 있는 것을 찾음"""
    enum = unreal.MaterialPositionTransformSource

    for key in ('TRANSFORMPOSSOURCE_' + name, name):

        if hasattr(enum, key):
            return getattr(enum, key)

    raise RuntimeError('no position transform source ' + name + ': ' + ', '.join(k for k in dir(enum) if k.isupper()))


def instance(path, parent_path, textures):
    """머티리얼 인스턴스. textures: {파라미터 이름: 텍스처 경로}"""
    folder, name = path.rsplit('/', 1)
    parent = load(parent_path)
    known = {str(n) for n in mel.get_texture_parameter_names(parent)}
    unknown = [p for p in textures if p not in known]

    if unknown:
        raise RuntimeError(f'{parent_path}에 없는 파라미터 {unknown}. 있는 것: {sorted(known)}')

    mi = load(path) if lib.does_asset_exist(path) else \
        tools.create_asset(name, folder, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, parent)

    for param, tex in textures.items():
        mel.set_material_instance_texture_parameter_value(mi, param, load(tex))

    mel.update_material_instance(mi)
    lib.save_loaded_asset(mi, only_if_is_dirty=False)
    return mi.get_path_name()


def prop_instance(path, tex_prefix, parent_path=MASTER):
    """BC·N·ORM 한 벌을 쓰는 소품의 MI. tex_prefix 예: '/Game/Channels/Campfire/Textures/T_FirePit_T1'"""
    return instance(path, parent_path, {'BaseColor': tex_prefix + '_BC', 'Normal': tex_prefix + '_N', 'ORM': tex_prefix + '_ORM'})


#--- 메시
def mesh_options():
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = False
    ui.import_materials = False
    ui.import_textures = False
    ui.import_animations = False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = ui.static_mesh_import_data
    data.combine_meshes = False
    data.auto_generate_collision = False
    data.generate_lightmap_u_vs = False
    data.remove_degenerates = True
    data.normal_import_method = unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS
    return ui


def set_collision(mesh, kind):
    """단순 충돌을 kind 하나로 바꿈. 'CONVEX'(전체를 감싸는 볼록 형태 하나) 또는
    unreal.ScriptCollisionShapeType의 이름('BOX' 'SPHERE' 'CAPSULE' 'NDOP10_Z' 등). 반환: 충돌 수"""
    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    sms.remove_collisions(mesh)

    if kind == 'CONVEX':
        sms.set_convex_decomposition_collisions(mesh, 1, 16, 100000)
    else:
        sms.add_simple_collisions(mesh, getattr(unreal.ScriptCollisionShapeType, kind))

    count = sms.get_simple_collision_count(mesh) + sms.get_convex_collision_count(mesh)

    if not count:
        raise RuntimeError(f'{mesh.get_name()}: {kind} 충돌이 만들어지지 않음')

    return count


def import_mesh(file, dest, materials, lods=((0.3, 0.5), (0.1, 0.2)), nanite=True, collision=None):
    """불투명 소품 메시 임포트. materials: 재질 칸 순서대로 경로.
    lods: LOD1부터 (화면 크기, LOD0 대비 삼각형 비율). Nanite를 쓰지 않는 낮음·중간 단계에서 그려지므로 Nanite를 켜도 넣는다.
    반투명·마스크 재질이 든 메시는 nanite=False (graphics-optimization 스킬).
    collision: set_collision의 종류. FBX에 든 UCX_ 충돌은 이 경로로 들어오지 않아 여기서 넣는다. None이면 건드리지 않음"""
    sms = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    name = os.path.splitext(os.path.basename(file))[0]
    mats = [load(m) for m in materials]
    imported = [p.split('.')[0] for p in import_files([file], dest, mesh_options())[os.path.basename(file)]]

    #옛 에셋이 남아 있으면 load만으로는 실패를 알 수 없어 이번에 들어온 목록으로 확인
    if imported != [f'{dest}/{name}']:
        raise RuntimeError(f'{name}: FBX 하나에 이름이 같은 메시 하나여야 함. 들어온 것 {imported}')

    mesh = load(f'{dest}/{name}')

    slot_count = len(mesh.get_editor_property('static_materials'))

    if slot_count != len(mats):
        raise RuntimeError(f'{name}: 재질 칸 {slot_count}개, 넘긴 재질 {len(mats)}개')

    for index, mat in enumerate(mats):
        mesh.set_material(index, mat)

    #가까이서 보는 소품이라 폴백은 원본 그대로
    settings = mesh.get_editor_property('nanite_settings')
    settings.set_editor_property('enabled', nanite)
    settings.set_editor_property('fallback_target', unreal.NaniteFallbackTarget.RELATIVE_ERROR)
    settings.set_editor_property('fallback_relative_error', 0.0)
    sms.set_nanite_settings(mesh, settings, True)

    #UV를 16비트로 줄이면 2K 텍스처에서 1 px까지 어긋나 조각 이음매가 보임
    build = sms.get_lod_build_settings(mesh, 0)
    build.set_editor_property('use_full_precision_u_vs', True)
    sms.set_lod_build_settings(mesh, 0, build)

    #LOD1을 화면보다 크게 보일 때(1 초과)부터 쓰면 LOD0의 값도 그보다 커야 함
    first = max(1.0, lods[0][0] * 1.25) if lods else 1.0
    steps = [unreal.EditorScriptingMeshReductionSettings(percent_triangles=1.0, screen_size=first)]
    steps += [unreal.EditorScriptingMeshReductionSettings(percent_triangles=pct, screen_size=size) for size, pct in lods]
    sms.set_lods_with_notification(mesh, unreal.EditorScriptingMeshReductionOptions(
        auto_compute_lod_screen_size=False, reduction_settings=steps), True)

    if collision:
        set_collision(mesh, collision)

    lib.save_loaded_asset(mesh, only_if_is_dirty=False)
    return mesh_info(mesh)


def mesh_info(mesh):
    """들어온 결과 확인용: LOD별 삼각형, 크기(cm), 단순 충돌 수, Nanite, 재질"""
    bounds = mesh.get_bounding_box()
    agg = mesh.get_editor_property('body_setup').get_editor_property('agg_geom')
    return {
        'tris': [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())],
        'min': [round(v, 1) for v in bounds.min.to_tuple()], 'max': [round(v, 1) for v in bounds.max.to_tuple()],
        'collision': sum(len(agg.get_editor_property(k + '_elems')) for k in ('box', 'convex', 'sphere', 'sphyl')),
        'nanite': bool(mesh.get_editor_property('nanite_settings').enabled),
        'materials': [m.material_interface.get_name() if m.material_interface else None for m in mesh.get_editor_property('static_materials')],
    }
