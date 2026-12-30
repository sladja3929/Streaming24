"""그래픽·최적화 작업용 도구 모음 (에디터 execute_python에서 exec로 불러 씀).

    import unreal, json
    k = {}
    exec(compile(open('D:/unreal/Streaming24/.claude/skills/graphics-optimization/scripts/gfx_kit.py', encoding='utf-8').read(), 'gfx_kit', 'exec'), k)

PIE 안에서 (내가 띄운 PIE에서만. 끝나면 k['restore']() 뒤 StopPIE)
    started = await k['ensure_pie'](call_tool)             #False면 남의 PIE다. 아래를 실행하지 않는다(StopPIE도)
    k['clear_day']()                                      #13:00 맑음, 시계 정지
    r = await k['measure'](call_tool, shots_dir='D:/unreal/Streaming24/WorkData/Environment/shots/', prefix='perf9')
    k['look']((x, y, z), (pitch, yaw, roll)); await k['shot'](call_tool, 경로)
    k['cmd']('foliage.ForceLOD 0')                         #폴리지 LOD 강제. 끝나면 -1
    f = k['find_instance']('SM_Hemlock_A', 820, -2240)     #폴리지 인스턴스 하나 찾기
    r = await k['instance_cost'](f, k['VIEWS']['campcam3']) #그 인스턴스를 넣었다 뺐다 하며 단계별 GPU 시간

PIE 밖에서 (에셋 로드·수정은 PIE 중에 되지 않는다)
    k['audit'](['/Game/Environment/Nature/Meshes/SM_Hemlock_A'], lods=(0, 1))
    await k['set_lods'](['/Game/.../SM_NewTree'], chain=k['TREE_CHAIN'])   #LOD 체인 생성·저장. 이름이 CHAINS의 말(Hemlock, Bush, Fern, DeadTree)과 맞지 않으면 chain을 꼭 준다
    k['nanite_masked_report']()                           #레벨의 Nanite 메시 중 마스크 재질이 든 것

결과는 값으로 돌려준다. 큰 결과는 호출한 스크립트에서 json 파일로 저장하고 요약만 반환한다.
"""
import asyncio
import base64
import csv
import glob
import math
import os

import unreal

PROJECT = 'D:/unreal/Streaming24/'
CSV_DIR = PROJECT + 'Saved/Profiling/CSV/'

#측정 시점 (위치 cm, (pitch, yaw, roll)). 시점을 바꾸면 이전 수치와 비교할 수 없으니 이름을 새로 붙인다
VIEWS = {
    'front': ((600, 1900, 170), (0, -90, 0)),
    'campcam3': ((1060, -1690, 32), (18, 217, 0)),      #모닥불 방송 카메라 자리 (BP_ChannelStation_Campfire의 BroadcastCamera와 같은 위치·방향)
    'campcam2': ((1060, -1890, 32), (18, 217, 0)),      #모닥불을 옮기기 전 자리. campcam과 함께 이전 측정값과 비교할 때만 쓴다
    'campcam': ((1060, -1890, 110), (-12, 215, 0)),     #더 옛날 방송 카메라 자리
    'meadow': ((2000, -300, 170), (0, 25, 0)),
    'forest': ((-300, -1700, 170), (0, 200, 0)),
    'east': ((1350, -890, 170), (0, 0, 0)),
}
GROUPS = ['view_distance', 'anti_aliasing', 'shadow', 'global_illumination', 'reflection', 'post_processing', 'texture', 'visual_effect', 'foliage', 'shading', 'landscape']
SG = {'view_distance': 'sg.ViewDistanceQuality', 'anti_aliasing': 'sg.AntiAliasingQuality', 'shadow': 'sg.ShadowQuality',
      'global_illumination': 'sg.GlobalIlluminationQuality', 'reflection': 'sg.ReflectionQuality', 'post_processing': 'sg.PostProcessQuality',
      'texture': 'sg.TextureQuality', 'visual_effect': 'sg.EffectsQuality', 'foliage': 'sg.FoliageQuality', 'shading': 'sg.ShadingQuality',
      'landscape': 'sg.LandscapeQuality'}
NAMES = {0: 'low', 1: 'medium', 2: 'high', 3: 'cine'}
COLS = {'FrameTime': 'frame', 'GameThreadTime': 'game', 'GPUTime': 'gpu', 'GPUMem/LocalUsedMB': 'vram'}
WATCH = ['r.Nanite', 'r.Nanite.AllowMaskedMaterials', 'r.RayTracing', 'r.Lumen.HardwareRayTracing', 'r.DynamicGlobalIlluminationMethod', 'r.ShadowQuality', 'r.grass.DensityQualityLevel']
WATCH_F = ['foliage.DensityScale', 'r.ViewDistanceScale']

#(이름에 들어가는 말, [(화면 크기, 폴백 대비 삼각형 비율), ...]) LOD1부터. docs/ArtGuide.md "메시"의 기준과 같게 유지
#화면 크기 = 1.78 x 반지름 / 거리 (가로 시야 90도, 16:9). 반지름 10 m인 나무: 0.6은 29 m, 0.07은 245 m
CHAINS = [
    ('Hemlock', [(0.6, 0.5), (0.3, 0.25), (0.15, 0.12), (0.07, 0.05)]),
    ('Bush', [(0.25, 0.5), (0.1, 0.22), (0.04, 0.08)]),
    ('Fern', [(0.12, 0.45), (0.05, 0.18), (0.025, 0.07)]),
    ('DeadTree', [(0.3, 0.5), (0.1, 0.2)]),
    #작고 둥글고 밝아서 방 안 거리에서 줄이면 외곽이 각져 보인다. 방 밖에서만 줄인다
    ('CeilingLight', [(0.06, 0.5), (0.03, 0.25), (0.015, 0.12)]),
    ('PendantLight', [(0.06, 0.5), (0.03, 0.25), (0.015, 0.1)]),
]
TREE_CHAIN = CHAINS[0][1]
#가구는 이름으로 고르지 않으므로 set_lods(paths, chain=FURNITURE_CHAIN)으로 직접 준다. 조명은 위의 CHAINS를 쓴다
FURNITURE_CHAIN = [(0.25, 0.5), (0.1, 0.25), (0.04, 0.1)]

_home = {}


#--- PIE 보조
def world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()


def cmd(c):
    w = world()
    unreal.SystemLibrary.execute_console_command(w, c, unreal.GameplayStatics.get_player_controller(w, 0))


def clear_day():
    #측정·비교 촬영의 기본 조건
    #Stream.PauseClock은 토글이라 두 번 부르면 다시 돈다. 시계는 서브시스템에 직접 정지를 건다
    cmd('Stream.Weather Clear')
    cmd('Stream.SkipTo 13:00')
    unreal.get_world_subsystem(world(), unreal.GameClockSubsystem).set_clock_paused(True)


def look(loc, rot):
    #플레이어 폰을 날려서 옮김. 처음 부를 때의 위치를 기억했다가 restore()가 되돌린다
    w = world()
    pc = unreal.GameplayStatics.get_player_controller(w, 0)
    pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
    cm = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    cc = pawn.get_component_by_class(unreal.CameraComponent)
    dz = cc.get_world_location().z - pawn.get_actor_location().z if cc else 64.0

    if 'loc' not in _home:
        _home['loc'] = pawn.get_actor_location()
        _home['rot'] = pc.get_control_rotation()

    if cm:
        cm.set_movement_mode(unreal.MovementMode.MOVE_FLYING)
        cm.set_editor_property('velocity', unreal.Vector(0, 0, 0))

    pawn.set_actor_enable_collision(False)
    pawn.set_actor_location(unreal.Vector(loc[0], loc[1], loc[2] - dz), False, True)
    pc.set_control_rotation(unreal.Rotator(roll=rot[2], pitch=rot[0], yaw=rot[1]))


def restore():
    if 'loc' not in _home:
        return

    w = world()
    pc = unreal.GameplayStatics.get_player_controller(w, 0)
    pawn = unreal.GameplayStatics.get_player_pawn(w, 0)
    cm = pawn.get_component_by_class(unreal.CharacterMovementComponent)
    pawn.set_actor_location(_home['loc'], False, True)
    pc.set_control_rotation(_home['rot'])
    pawn.set_actor_enable_collision(True)

    if cm:
        cm.set_movement_mode(unreal.MovementMode.MOVE_WALKING)

    _home.clear()


def viewport_size():
    v = unreal.WidgetLayoutLibrary.get_viewport_size(world())
    return [round(v.x), round(v.y)]


async def shot(call_tool, path, res=None):
    #PIE 화면을 UMG 포함해 PNG로 저장. path는 확장자까지 쓴 전체 경로. res를 주지 않으면 화면 폭 그대로(축소하지 않음)
    res = res or max(viewport_size())
    r = await call_tool('SceneCaptureToolset.SceneCaptureToolset.CaptureGameViewport', world={'refPath': world().get_path_name()}, maxResolution=res)
    open(path, 'wb').write(base64.b64decode(r['image']['data']))
    return path


async def ensure_pie(call_tool, wait=15.0):
    #이미 돌고 있으면 건드리지 않고 False (사용자가 띄운 PIE일 수 있으니 그때는 끄지도 않는다)
    if await call_tool('EditorToolset.EditorAppToolset.IsPIERunning'):
        return False

    await call_tool('EditorToolset.EditorAppToolset.StartPIE')
    await asyncio.sleep(wait)
    return True


#--- 측정
async def profile(span=4.0):
    #CSV 프로파일러로 span초를 기록해 프레임·게임 스레드·GPU 시간(ms)과 VRAM 사용량(MB) 평균을 낸다
    #이번에 새로 생긴 파일만 읽고 읽은 뒤 그 파일만 지운다 (원래 있던 프로파일은 건드리지 않음)
    old = set(glob.glob(CSV_DIR + '*.csv'))
    cmd('CsvProfile Start')
    await asyncio.sleep(span)
    cmd('CsvProfile Stop')
    files = []

    for _ in range(20):
        await asyncio.sleep(0.5)
        files = [f for f in glob.glob(CSV_DIR + '*.csv') if f not in old]

        if files:
            break

    if not files:
        raise RuntimeError('CsvProfile 결과 파일이 생기지 않음: ' + CSV_DIR)

    await asyncio.sleep(1.0)
    rows = list(csv.reader(open(files[0], encoding='utf-8', errors='ignore')))

    for f in files:
        os.remove(f)

    head = rows[0]
    out = {}

    for col, key in COLS.items():
        if col not in head:
            continue

        i = head.index(col)
        vals = []

        for r in rows[1:]:
            try:
                vals.append(float(r[i]))
            except (ValueError, IndexError):
                pass

        out[key] = round(sum(vals) / max(len(vals), 1), 1)

    return out


def read_levels(gus=None):
    #지금 적용 중인 단계. GameUserSettings의 get_*_quality는 저장해 둔 값이라 F9 패널·에디터 품질 메뉴·sg.*로 바꾼 상태와 다를 수 있어 sg.* 변수에서 읽는다
    return {g: unreal.SystemLibrary.get_console_variable_int_value(c) for g, c in SG.items()}


def read_scale():
    #적용 중인 해상도 배율 (0~1)
    return unreal.SystemLibrary.get_console_variable_float_value('sg.ResolutionQuality') / 100.0


def read_max_fps():
    #적용 중인 프레임 제한 (0은 무제한)
    return unreal.SystemLibrary.get_console_variable_float_value('t.MaxFPS')


def apply_settings(gus, max_fps):
    #게임 설정을 적용하면 프레임 제한도 저장된 값으로 덮이므로 원하는 값을 잠깐 넣어 적용하고 설정값은 되돌린다
    stored = gus.get_frame_rate_limit()
    gus.set_frame_rate_limit(max_fps)
    gus.apply_non_resolution_settings()
    gus.set_frame_rate_limit(stored)


def write_levels(gus, levels, max_fps=None):
    #max_fps를 주지 않으면 지금 프레임 제한을 유지
    for g, v in levels.items():
        getattr(gus, 'set_' + g + '_quality')(v)

    apply_settings(gus, read_max_fps() if max_fps is None else max_fps)


def read_cvars():
    out = {n: unreal.SystemLibrary.get_console_variable_int_value(n) for n in WATCH}
    out.update({n: round(unreal.SystemLibrary.get_console_variable_float_value(n), 2) for n in WATCH_F})
    return out


async def measure(call_tool, levels=(0, 1, 2), views=None, shots_dir=None, prefix=None, shots=('campcam3', 'forest'), settle=5.0, span=4.0,
                  force=None, restore_cvars=None, res=None):
    """그래픽 단계를 있는 그대로 적용해 시점별 [GPU ms, VRAM MB]와 그 단계의 콘솔 변수 값을 잰다 (PIE 안에서).

    해상도 배율은 100%로 고정하고 프레임 제한은 푼다. 끝나면 원래 단계·배율·프레임 제한·폰 위치로 되돌리고 설정 파일에는 저장하지 않는다.
    views: {이름: (위치, 회전)}. None이면 VIEWS 전부. res: 캡처 폭(None이면 화면 폭 그대로).
    force: {'r.Nanite': 0}처럼 콘솔로 강제할 값. 콘솔로 넣은 변수는 그 에디터 세션에서 그래픽 단계가 다시 바꾸지 못하므로
           자연 상태 측정을 먼저 하고, force를 쓴 뒤에는 에디터를 다시 띄운다 (restore_cvars로 값은 되돌려 둔다).
    """
    gus = unreal.GameUserSettings.get_game_user_settings()
    before = read_levels(gus)
    scale_before = read_scale()
    fps_before = read_max_fps()
    views = views or VIEWS
    out = {'viewport': viewport_size(), 'rows': []}

    try:
        for lv in levels:
            gus.set_overall_scalability_level(lv)
            gus.set_resolution_scale_normalized(1.0)
            apply_settings(gus, 0.0)

            for name, value in (force or {}).items():
                cmd('%s %s' % (name, value))

            await asyncio.sleep(1.0)
            row = {'level': NAMES[lv], 'cvars': read_cvars()}

            for name, (loc, rot) in views.items():
                look(loc, rot)
                await asyncio.sleep(settle)
                m = await profile(span)
                row[name] = [m.get('gpu'), m.get('vram')]

                if shots_dir and prefix and name in shots:
                    await shot(call_tool, '%s%s_%s_%s.png' % (shots_dir, prefix, NAMES[lv], name), res)

            out['rows'].append(row)
    finally:
        #단계 복원이 먼저다 (PIE가 도중에 꺼지면 아래 명령들이 예외를 내므로)
        gus.set_resolution_scale_normalized(scale_before)
        write_levels(gus, before, fps_before)

        for name, value in (restore_cvars or {}).items():
            cmd('%s %s' % (name, value))

        restore()

    return out


def find_instance(mesh_name, x, y, radius=50.0):
    #PIE 월드의 폴리지에서 (x, y) 가까이 있는 인스턴스를 찾는다 → (컴포넌트, 번호, 변환) 또는 None
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world(), unreal.InstancedFoliageActor):
        for comp in actor.get_components_by_class(unreal.InstancedStaticMeshComponent):
            if not comp.static_mesh or comp.static_mesh.get_name() != mesh_name:
                continue

            for i in range(comp.get_instance_count()):
                t = comp.get_instance_transform(i, True)

                if math.hypot(t.translation.x - x, t.translation.y - y) < radius:
                    return comp, i, t

    return None


async def instance_cost(found, view, levels=(0, 2), rounds=4, settle=3.0, span=4.0):
    """폴리지 인스턴스 하나의 GPU 비용 (PIE 안에서). found는 find_instance의 결과.

    단계를 고정한 채 인스턴스를 넣었다 뺐다 하며 rounds번씩 잰다. 레벨은 바뀌지 않는다(PIE 월드의 인스턴스만 건드린다).
    → {단계: {'with': [...], 'without': [...]}} (GPU ms). 같은 조건의 값끼리 흩어진 폭보다 두 묶음의 차이가 작으면 차이를 말하지 않는다.
    """
    comp, index, transform = found
    gus = unreal.GameUserSettings.get_game_user_settings()
    before = read_levels(gus)
    scale_before = read_scale()
    fps_before = read_max_fps()
    out = {}
    present = True

    try:
        for lv in levels:
            gus.set_overall_scalability_level(lv)
            gus.set_resolution_scale_normalized(1.0)
            apply_settings(gus, 0.0)
            look(*view)
            await asyncio.sleep(settle + 2.0)
            row = {'with': [], 'without': []}

            for _ in range(rounds):
                row['with'].append((await profile(span)).get('gpu'))
                comp.remove_instance(index)
                present = False
                await asyncio.sleep(settle)
                row['without'].append((await profile(span)).get('gpu'))
                index = comp.add_instance(transform, True)
                present = True
                await asyncio.sleep(settle)

            out[NAMES[lv]] = row
    finally:
        gus.set_resolution_scale_normalized(scale_before)
        write_levels(gus, before, fps_before)

        if not present:
            comp.add_instance(transform, True)

        restore()

    return out


#--- 메시 점검 (PIE 밖에서)
def audit_section(mesh, lod, section):
    #렌더 삼각형을 읽어 수·면적·뒤집힌 법선과 가장 긴 변을 가진 면 4개(변 길이, 면적, 중심)를 낸다
    verts, tris, normals, uvs, tangents = unreal.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, lod, section)
    pos = [(v.x, v.y, v.z) for v in verts]
    nor = [(n.x, n.y, n.z) for n in normals]
    areas = []
    flipped = 0
    big = []

    for i in range(0, len(tris), 3):
        a, b, c = pos[tris[i]], pos[tris[i + 1]], pos[tris[i + 2]]
        e1 = (b[0] - a[0], b[1] - a[1], b[2] - a[2])
        e2 = (c[0] - a[0], c[1] - a[1], c[2] - a[2])
        cx = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
        area = 0.5 * math.sqrt(cx[0] * cx[0] + cx[1] * cx[1] + cx[2] * cx[2])
        areas.append(area)
        ns = [nor[tris[i + j]] for j in range(3)]
        avg = (ns[0][0] + ns[1][0] + ns[2][0], ns[0][1] + ns[1][1] + ns[2][1], ns[0][2] + ns[1][2] + ns[2][2])

        #UE 렌더 삼각형은 시계 방향이라 기하 법선은 -cross
        if area > 1.0 and -(cx[0] * avg[0] + cx[1] * avg[1] + cx[2] * avg[2]) < 0.0:
            flipped += 1

        edge = max(math.dist(a, b), math.dist(b, c), math.dist(c, a))
        big.append((edge, area, (round((a[0] + b[0] + c[0]) / 3), round((a[1] + b[1] + c[1]) / 3), round((a[2] + b[2] + c[2]) / 3))))

    areas.sort()
    big.sort(reverse=True)
    n = len(areas)
    return {'tris': n, 'area_total': round(sum(areas)), 'area_median': round(areas[n // 2], 1) if n else 0,
            'area_max': round(areas[-1]) if n else 0, 'flipped': flipped,
            'longest': [[round(e), round(ar), c] for e, ar, c in big[:4]]}


def mesh_info(mesh):
    #mesh: 스태틱 메시 또는 그 에셋 경로
    if isinstance(mesh, str):
        mesh = unreal.load_asset(mesh)

    ns = mesh.get_editor_property('nanite_settings')
    sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    slots = []

    for s in mesh.static_materials:
        m = s.material_interface
        slots.append([str(s.material_slot_name), m.get_name() if m else None, str(m.get_blend_mode()).split('.')[-1].split(':')[0] if m else None])

    return {'mesh': mesh.get_name(), 'nanite': ns.get_editor_property('enabled'),
            'shape_preservation': str(ns.get_editor_property('shape_preservation')).split('.')[-1].split(':')[0],
            'lod_tris': [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())],
            'lod_screen': [round(x, 3) for x in sub.get_lod_screen_sizes(mesh)], 'slots': slots}


def audit(paths, lods=(0, 1)):
    #폴백(LOD0)과 LOD를 바꾼 뒤 재질 칸별 삼각형 수·면적이 어떻게 달라졌는지 볼 때 쓴다. 수치로 이상이 없어도 화면 확인은 따로 한다
    out = []

    for p in paths:
        mesh = unreal.load_asset(p)

        if mesh is None:
            out.append({'path': p, 'error': 'not found'})
            continue

        item = mesh_info(mesh)
        item['lods'] = {lod: [audit_section(mesh, lod, s) for s in range(mesh.get_num_sections(lod))] for lod in lods if lod < mesh.get_num_lods()}
        out.append(item)

    return out


def chain_for(name):
    for key, chain in CHAINS:
        if key in name:
            return chain

    return None


async def set_lods(paths, chain=None, save=True):
    """LOD 체인을 만들고 저장한다. chain을 주지 않으면 메시 이름으로 CHAINS에서 고른다 (없으면 건너뜀).

    Nanite가 켜진 메시는 LOD0이 폴백 메시이고 LOD1부터의 비율은 폴백 삼각형 수 기준이다.
    Nanite 설정(Shape Preservation 등)을 바꿔 폴백을 다시 만들면 LOD도 같은 비율로 다시 만들어진다.
    """
    sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    out = []

    for p in paths:
        mesh = unreal.load_asset(p)
        use = chain or (chain_for(mesh.get_name()) if mesh else None)

        if mesh is None or use is None:
            out.append({'path': p, 'error': 'not found' if mesh is None else 'no chain'})
            continue

        before = [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
        settings = [unreal.EditorScriptingMeshReductionSettings(percent_triangles=1.0, screen_size=1.0)]

        for screen, ratio in use:
            settings.append(unreal.EditorScriptingMeshReductionSettings(percent_triangles=ratio, screen_size=screen))

        options = unreal.EditorScriptingMeshReductionOptions(auto_compute_lod_screen_size=False, reduction_settings=settings)
        sub.set_lods_with_notification(mesh, options, True)
        await asyncio.sleep(0)
        item = mesh_info(mesh)
        item['before'] = before
        item['saved'] = unreal.EditorAssetLibrary.save_loaded_asset(mesh, False) if save else False
        out.append(item)
        await asyncio.sleep(0)

    return out


def nanite_masked_report():
    """열린 레벨의 스태틱 메시 컴포넌트(폴리지 포함)가 쓰는 Nanite 메시 중 마스크 재질이 든 것과 레벨 설정을 낸다.

    allow_masked가 False면 여기 나온 메시는 Force Nanite For Masked를 켠 컴포넌트에서만 Nanite로 그려진다.
    lod_tris가 하나뿐인 항목은 LOD 체인이 없어 폴백 하나로 끝까지 그려지니 set_lods로 만든다.
    """
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    ws = w.get_world_settings()
    out = {'allow_masked': ws.get_editor_property('nanite_settings').get_editor_property('allow_masked_materials'), 'meshes': {}}

    for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
            mesh = comp.static_mesh

            if mesh is None or mesh.get_name() in out['meshes'] and not comp.get_editor_property('force_nanite_for_masked'):
                continue

            info = mesh_info(mesh)

            if not info['nanite'] or not any(s[2] == 'BLEND_MASKED' for s in info['slots']):
                continue

            item = out['meshes'].setdefault(mesh.get_name(), info)

            if comp.get_editor_property('force_nanite_for_masked'):
                item.setdefault('forced_on', []).append(actor.get_actor_label())

    return out
