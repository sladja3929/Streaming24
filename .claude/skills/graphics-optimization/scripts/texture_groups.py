#배경 텍스처를 단계별 제한 그룹에 넣음. 크기는 Config/DefaultDeviceProfiles.ini
#기준은 docs/ArtGuide.md "텍스처 그룹". Nature 텍스처는 git에 없으므로 팩을 다시 들였으면 다시 실행
#실행: PIE 밖에서 make_camera_trees() → apply(). 레코드 책상과 어항 받침은 채널 장비를 받치는 물건이라 넣지 않음
#T_Keyboard·T_Mouse는 원본이 작아(57~336KB) 줄일 것이 없어 넣지 않음
import unreal

N = '/Game/Environment/Nature/Textures/'
H = '/Game/Environment/House/Textures/T_House_'
F = '/Game/Props/Furniture/Textures/T_'
Y = '/Game/Environment/Yard/Textures/'
CAMERA = [N + x for x in ('T_Ground_Basecolor', 'T_Ground_Normal', 'T_GroundGrass_Basecolor', 'T_GroundGrass_Normal')] + [H + 'Wall' + b for b in ('_BC', '_N')]
NEAR = [H + a + b for a in ('Floor', 'Deck') for b in ('_BC', '_N')] + [F + a + b for a in ('PCDesk', 'Monitor') for b in ('_BC', '_N', '_ORM')]
BACK = [N + x for x in ('T_HemlockLeaves_Basecolor', 'T_HemlockLeaves_ORSSA', 'T_VegAtlas_Basecolor', 'T_VegAtlas_ORSSA', 'T_HemlockLeaves_Normal', 'T_VegAtlas_Normal', 'T_HemlockBark_Basecolor', 'T_HemlockBark_Normal',
                        'T_Rocks_Basecolor', 'T_Rocks_Normal', 'T_Snow_BaseColor', 'T_Snow_Normal', 'T_Moss_Basecolor', 'T_Moss_Normal')]
BACK += [H + a + '_ORM' for a in ('Floor', 'Deck', 'Wall')] + [H + a + b for a in ('Beam', 'Concrete', 'Roof', 'Siding') for b in ('_BC', '_N', '_ORM')]
BACK += [Y + 'T_YardPole' + b for b in ('_BC', '_N', '_ORM')]
BACK += [F + a + b for a in ('Armchair', 'Bathtub', 'Bed', 'Bookshelf', 'CeilingLight', 'Fridge', 'GardenBench', 'KitchenCounter', 'KitchenIsland', 'Nightstand', 'PCChair', 'PCTower', 'PendantLight', 'Shelf', 'Sofa', 'Stool', 'Toilet', 'Vanity', 'Wardrobe', 'WoodStove', 'Workbench')
         for b in ('_BC', '_N', '_ORM')]
DATA = [N + x for x in ('T_Ground_ORM', 'T_GroundGrass_ORM', 'T_HemlockBark_ORM', 'T_Rocks_ORM', 'T_Snow_ORM', 'T_VariationVoronoi', 'T_WindNoise')]
#방송 카메라 앞의 나무 한 그루(폴리지 타입의 인스턴스가 그 나무뿐)는 텍스처와 머티리얼을 따로 가짐. 다른 나무는 원래 텍스처를 쓰므로 함께 풀리지 않음
#{폴리지 타입: (머티리얼 폴더의 MI 이름들. 메시 재질 칸 순서)}
CAMERA_TREES = {'/Game/Environment/Foliage/FT_Hemlock_A_Yard': ('MI_Hemlock_A_Leaves', 'MI_Hemlock_A_Bark', 'MI_Hemlock_A_Snow')}
TREE_TEXTURES = ('T_HemlockLeaves_Basecolor', 'T_HemlockLeaves_Normal', 'T_HemlockLeaves_ORSSA', 'T_HemlockBark_Basecolor', 'T_HemlockBark_Normal')
CAMERA += [N + x + '_Cam' for x in TREE_TEXTURES]
GROUPS = {unreal.TextureGroup.TEXTUREGROUP_PROJECT04: CAMERA, unreal.TextureGroup.TEXTUREGROUP_PROJECT01: NEAR, unreal.TextureGroup.TEXTUREGROUP_PROJECT02: BACK, unreal.TextureGroup.TEXTUREGROUP_PROJECT03: DATA}


def make_camera_trees():
    #전용 텍스처 사본과, 원래 머티리얼의 자식 인스턴스를 만들어 폴리지 타입의 Override Materials에 넣음. 이미 있으면 다시 맞춤. 저장까지 함
    #자식이라 원래 머티리얼의 값을 고치면 따라옴
    eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    mats, saved = '/Game/Environment/Nature/Materials/', []

    def copy(path):
        if not eal.does_asset_exist(path + '_Cam') and not eal.duplicate_asset(path, path + '_Cam'):
            raise RuntimeError('복제 실패 ' + path)
        return unreal.load_asset(path + '_Cam')

    copies = {x: copy(N + x) for x in TREE_TEXTURES}

    for ft_path, names in CAMERA_TREES.items():
        over = []

        for name in names:
            source = unreal.load_asset(mats + name)
            swaps = {}

            for param in mel.get_texture_parameter_names(source):
                tex = mel.get_material_instance_texture_parameter_value(source, param)

                if tex and tex.get_name() in copies:
                    swaps[param] = copies[tex.get_name()]

            if swaps:
                mi = copy(mats + name)
                mel.set_material_instance_parent(mi, source)
                mel.clear_all_material_instance_parameters(mi)

                for param, tex in swaps.items():
                    mel.set_material_instance_texture_parameter_value(mi, param, tex)

                    if mel.get_material_instance_texture_parameter_value(mi, param) != tex:
                        raise RuntimeError('텍스처 교체 실패 %s %s' % (name, param))

                mel.update_material_instance(mi)
                saved.append(eal.save_loaded_asset(mi))
                over.append(mi)
            else:
                over.append(source)

        ft = unreal.load_asset(ft_path)
        ft.modify()
        ft.set_editor_property('override_materials', over)
        saved.append(eal.save_loaded_asset(ft))

    return saved


def check():
    #지금 그룹과 원본 크기, 빠진 에셋
    out = {}
    for g, paths in GROUPS.items():
        for p in paths:
            t = unreal.load_asset(p)
            out[p.rsplit('/', 1)[1]] = [str(t.get_editor_property('lod_group')).split('.')[-1].split(':')[0], t.blueprint_get_size_x(), str(t.get_editor_property('mip_gen_settings')).split('.')[-1].split(':')[0]] if t else None
    return out


def apply():
    changed, failed = [], []
    for g, paths in GROUPS.items():
        for p in paths:
            t = unreal.load_asset(p)
            if not t:
                failed.append(p)
            elif t.get_editor_property('lod_group') != g:
                t.modify()
                t.set_editor_property('lod_group', g)
                (changed if unreal.EditorAssetLibrary.save_loaded_asset(t) else failed).append(p)
    return {'changed': len(changed), 'failed': failed}
