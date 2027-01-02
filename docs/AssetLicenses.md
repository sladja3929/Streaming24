# 외부 에셋과 라이선스

프로젝트에 들어 있는 외부(직접 만들지 않은) 에셋의 출처·라이선스·쓰는 범위를 적는다. 외부 에셋을 새로 들이거나 빼면 같은 작업에서 이 문서를 고친다.

- 조사일: 2026-12-24. 가격·세일은 그날 리스팅 화면에 표시된 값이다
- 약관 원문: [Fab EULA](https://www.fab.com/eula) (화면 표시 "최종 업데이트: 2024년 10월 1일"). 아래 조항 번호는 이 문서 기준이다
- 이 문서는 약관을 읽고 정리한 것이지 법률 자문이 아니다. 출시 전에 약관 원문을 다시 확인한다

## 먼저 처리할 것

1. **팩 에셋 원본은 git에 올리지 않는다.** `origin`(GitHub)은 공개 저장소이고, Fab 표준 라이선스는 에셋을 단독으로 제3자에게 배포하는 것을 금지하며 협업자와의 **비공개** 저장소 공유만 예외로 허용한다(EULA 5a, 요약문 "사설 저장소를 통하거나"). 제외 목록과 새 작업 폴더에 채워 넣는 방법은 아래 "git에서 뺀 에셋"에 있다
   - 올라가 있던 184개(에셋 179개, 달 원반 원본과 하늘 곡선 CSV 5개)는 추적에서 뺐다. 그 전에 지운 것까지 215개 경로를 이력에서도 지우고 원격을 덮어썼다(2026-12-24)
2. **각 에셋을 어느 등급으로 언제 받았는지는 Fab "내 라이브러리"에서만 확인할 수 있다.** 아래 표의 등급은 리스팅에 지금 표시된 것이고, 실제 취득 내역은 확인하지 못했다. 취득 당시 조건이 계속 적용된다(EULA 7a)
3. Frostscape는 조사일 기준 세일로 무료이고 세일은 2026-12-29 23:59에 끝난다고 표시돼 있었다. 라이브러리에 이미 들어 있는지 확인한다

## 외부 에셋 목록

모두 Fab에서 받았고, 리스팅의 라이선스 조건은 모두 "스탠다드 라이선스"(Fab 표준 라이선스), "AI 사용 허용: 아니요"로 표시돼 있었다. CC BY나 UE 전용 표시가 붙은 것은 없었다.

| 이름 / 판매자 | 리스팅 | 표시 가격 (Personal / Professional) | 프로젝트에서 쓰는 것 | 위치 |
|---|---|---|---|---|
| Frostscape / CropCraft Studios | [링크](https://www.fab.com/listings/d998e898-995e-4287-a765-7f60df233438) | 25,729원 / 51,474원 (조사일에는 세일로 둘 다 무료) | 나무·덤불·고사리·바위·풀 메시와 머티리얼·텍스처 약 150개, `MPC_Season`·`MPC_GlobalWind`(같은 폴더의 `MF_Wetness`는 직접 만든 것), 지형 재질 `M_YardLandscape`·`MI_YardLandscape`(팩의 `M_Landscape`·`MI_Landscape`를 복제해 고친 것). 일부는 수정함(젖음·눈·LOD·Nanite 설정) | `Content/Environment/Nature/`, `Content/Environment/Materials/`, `Content/Environment/Landscape/` |
| Good SKY (V3) / Uneasy Game Dev | [링크](https://www.fab.com/listings/6eb8de95-710e-45cf-a029-e48e709aef03) | 무료 (등급 선택 없음) | 하늘 머티리얼·함수·텍스처·돔 메시·곡선 19개. 하늘 구동은 C++(`AStreamSkyDome`)로 옮기고 팩의 블루프린트는 지움, 머티리얼은 수정함 | `Content/Environment/Sky/GoodSky/` |
| Clouds & Skies / Leeyo Atelier | [링크](https://www.fab.com/listings/f0d9a8bc-9f01-477e-a547-e4bc25075191) | 36,760원 / 51,470원 | 지금은 쓰지 않음. 별 파노라마 텍스처 1장이 옛 밤하늘 재질(`M_GoodSky_Sun_Stars_Moon`)용으로 디스크에만 남아 있다 | `Content/Environment/Sky/Textures/T_Sky_Stars_01` |
| Moon / Nestaeric | [링크](https://www.fab.com/listings/31816bdd-afa5-4031-ba0e-795ab7b70838) | 무료 / 2,920원 | 원본 메시는 넣지 않고, 그 메시를 렌더해 구운 달 원반 텍스처 1장만 | `Content/Environment/Sky/Textures/T_MoonDisc` |
| Perfect Fire VFX / Vefects | [링크](https://www.fab.com/listings/d2136c01-8d35-403f-a637-146e8173bdb3) | 무료 / 44,110원 | 나이아가라 이미터 4개(`NE_FireFlame`, `NE_Heat`, `NE_Smokes`, `NE_Sparkles`), 머티리얼 `M_VFX_Erosion`·`M_VFX_HeatDistortion`과 인스턴스 `MI_VFX_*` 4개(`HeatDistortion`은 화면에 쓰지 않지만 이미터가 참조해 남김), 텍스처 `T_VFX_*` 9개, 불 소리 `SFX_Fire*_L` 3개(아직 연결 안 함) | `Content/Channels/Campfire/Effects/`, `Content/Channels/Campfire/Audio/` |
| Realistic Starter VFX Pack Vol 2 / FX Cat UA | [링크](https://www.fab.com/listings/ac2818b3-7d35-4cf5-a1af-cbf8ff5c61c1) | 무료 / 44,110원 | 텍스처 3장(`T_Fire_D`, `T_Fire_F`, `T_Smoke_Wisp`) | `Content/Channels/Campfire/Effects/Textures/` |

- 팩 폴더는 쓰는 에셋만 프로젝트 폴더로 옮긴 뒤 지웠다. 원본이 필요하면 Fab에서 다시 받는다
- 모닥불 불꽃(`NS_Campfire_FlameHybrid`)은 팩의 이미터·결 텍스처에 직접 계산한 윤곽 텍스처(`T_Campfire_FlameEnv`)를 섞은 것이라 팩 에셋에 의존한다. 연기·불똥 시스템도 팩 이미터를 쓴다

### 글꼴

| 이름 | 라이선스 | 쓰는 것 | 위치 |
|---|---|---|---|
| [Pretendard](https://github.com/orioncactus/pretendard) 1.309 | SIL Open Font License 1.1 | Medium, SemiBold, Bold | `Content/UI/Fonts/`, 원본 `ArtSource/UI/Fonts/` |

- 게임에 넣어 팔 수 있다. 글꼴 파일만 따로 파는 것은 안 되고, 배포할 때 저작권 표시와 라이선스 전문을 함께 넣어야 한다. **출시 전에 게임의 라이선스 표기에 추가한다**
- 한 파일이 1MB를 넘어 평소 커밋에 넣지 않는다. 없으면 위 저장소의 릴리스에서 OTF 3개를 받아 `ArtSource/UI/Fonts/`에 두고, `Content/UI/Fonts/`에 `FF_Pretendard_<굵기>` 이름의 Font Face로 임포트한다. 이름이 같아야 `F_Pretendard`가 찾는다

### CC0 스캔 (구운 텍스처의 재료)

Poly Haven과 ambientCG의 에셋은 모두 CC0 1.0이다. 상업 이용·수정·원본 재배포가 자유롭고 저작자 표시 의무가 없다([Poly Haven 라이선스](https://polyhaven.com/license), [ambientCG 라이선스](https://docs.ambientcg.com/license/), 2026-12-24 확인).
원본은 `ArtSource/Scans/<이름>/`에 두고, 용량 때문에 git에 올리지 않는다. 텍스처를 다시 구울 때만 필요하고, 게임에는 이것을 섞어 구운 텍스처만 들어간다.

| 이름 | 쓰는 곳 |
|---|---|
| [pine_bark](https://polyhaven.com/a/pine_bark) | 소나무 장작 껍질 |
| [bark_willow_02](https://polyhaven.com/a/bark_willow_02) | 참나무 장작 껍질, 어항의 유목 |
| [rock_boulder_dry](https://polyhaven.com/a/rock_boulder_dry) | 화로 3단계 가공석 면 |
| [rock_moss_set_02](https://polyhaven.com/a/rock_moss_set_02) | 화로 돌, 어항의 돌 (스캔 바위 모델의 형태와 텍스처) |
| [Bark010](https://ambientcg.com/a/Bark010) | 자작나무 장작 껍질 (요철) |
| [Wood059](https://ambientcg.com/a/Wood059) | 쪼갠 면의 결 |
| [Wood061](https://ambientcg.com/a/Wood061) | 쪼갠 면의 결, 집 사이딩·데크·보·트림·문의 나뭇결, 마당 울타리와 벤치, 새 모이통 나무 |
| [TreeEnd001](https://ambientcg.com/a/TreeEnd001), [TreeEnd002](https://ambientcg.com/a/TreeEnd002), [TreeEnd004](https://ambientcg.com/a/TreeEnd004) | 톱으로 자른 단면 |
| [oak_veneer_05](https://polyhaven.com/a/oak_veneer_05) | 집 바닥 판재, 참나무 가구, 턴테이블·재킷 받침·책장 칸막이 |
| [walnut_veneer_02](https://polyhaven.com/a/walnut_veneer_02) | 집 바닥·보·데크의 산 무늬, 호두나무 가구, 레코드 2단계 기계·주크박스·스노글로브 받침의 나무, 어항 2·3단계와 망원경 3단계의 나무 |
| [white_stucco](https://polyhaven.com/a/white_stucco) | 집 벽의 요철, 타일 줄눈의 모래 결 |
| [concrete_floor_worn_001](https://polyhaven.com/a/concrete_floor_worn_001) | 집 기초 콘크리트, 난로 받침 돌, 새 모이통의 지방 덩이 |
| [rubberized_track](https://polyhaven.com/a/rubberized_track) | 지붕 싱글의 알갱이 |
| [rough_linen](https://polyhaven.com/a/rough_linen) | 침구·쿠션, 책 표지의 짜임 |
| [Scratches003](https://ambientcg.com/a/Scratches003), [Scratches004](https://ambientcg.com/a/Scratches004) | 주크박스 금속·플라스틱의 긁힘과 닦임 자국, 디테일 텍스처(`T_PropDetail_Mask`)의 실금(Scratches003) |
| [Fingerprints006](https://ambientcg.com/a/Fingerprints006) | 주크박스의 손자국, 디테일 텍스처의 손자국 |
| [SurfaceImperfections013](https://ambientcg.com/a/SurfaceImperfections013) | 주크박스의 먼지·녹 점 |
| [Fabric030](https://ambientcg.com/a/Fabric030), [Fabric036](https://ambientcg.com/a/Fabric036) | 소파·안락의자·의자 천의 짜임 (Fabric036은 침구·쿠션에도 섞음), 레코드 2단계 기계의 펠트, 주크박스 스피커 천 |

### 음원 (레코드판 곡)

모두 CC0 1.0이다. 상업 이용·수정·재배포가 자유롭고 저작자 표시 의무가 없다. 표시할 때는 "곡 제목 - 작곡자 (CC0)"로 적는다.
원본은 `ArtSource/Audio/Record/<장르>/`에 두고, 용량 때문에 git에 올리지 않는다. `ArtSource/Audio/level_tracks.js`로 음량을 맞추고 끝의 긴 무음을 자른 것이 `Content/Channels/Record/Audio/SW_Record_*`다. 곡을 바꾸는 방법은 `ArtGuide.md` "레코드판 곡 바꾸기"에 있다.
이 폴더도 git에서 빼고(`.gitignore`), 프로젝트를 끝낼 때 최종본을 GitHub Releases에 올린다. 판 에셋은 이 곡들을 참조한 채 올라가 있어, 새로 복제한 작업 폴더에서는 음악이 나오지 않고 한 면이 바로 끝난다. 아래 표의 8곡은 커밋 `19e2ee1`에 남아 있어 `git restore --source=19e2ee1 -- Content/Channels/Record/Audio`로 받을 수 있다.

| 곡 | 작곡자 | 받은 날 | 쓰는 곳 |
|---|---|---|---|
| [Harmony in the Mists](https://opengameart.org/content/harmony-in-the-mists) | Tsorthan Grove | 2026-12-27 | 앰비언트 앞면 1 |
| [Biolumina](https://opengameart.org/content/biolumina) | Tsorthan Grove | 2026-12-27 | 앰비언트 앞면 2 |
| [Echoes of Yesterday](https://opengameart.org/content/echoes-of-yesterday) (드럼 없는 버전) | Tsorthan Grove | 2026-12-27 | 앰비언트 뒷면 1 |
| [Waking States](https://opengameart.org/content/waking-states) | Tsorthan Grove | 2026-12-27 | 앰비언트 뒷면 2 |
| [Foggy Headed](https://freemusicarchive.org/music/holiznacc0/lo-fi-and-chill/foggy-headed/) | HoliznaCC0 | 2026-12-27 | 로파이 힙합 앞면 1 |
| [Pretty Little Lies](https://freemusicarchive.org/music/holiznacc0/lo-fi-and-chill/pretty-little-lies-1/) | HoliznaCC0 | 2026-12-27 | 로파이 힙합 앞면 2 |
| [Something In the Air](https://freemusicarchive.org/music/holiznacc0/lo-fi-and-chill/something-in-the-air/) | HoliznaCC0 | 2026-12-27 | 로파이 힙합 뒷면 1 |
| [Creature Comforts](https://freemusicarchive.org/music/holiznacc0/lo-fi-and-chill/creature-comforts/) | HoliznaCC0 | 2026-12-27 | 로파이 힙합 뒷면 2 |

- Tsorthan Grove는 각 곡 페이지에 "Free to use, no attribution required"라고 적었고, [자기 사이트](https://tsorthangrove.co.uk/)에서 AI를 쓰지 않는다고 밝혔다
- HoliznaCC0의 곡은 작곡자가 OpenGameArt에 올린 [Lo-Fi and Chill 묶음 3](https://opengameart.org/node/161819)에서 받았다. 배포 페이지와 Free Music Archive의 곡 페이지에 모두 CC0로 적혀 있고, 곡 페이지에 연주곡·AI 생성 아님으로 표시돼 있다. 같은 작곡자의 [Bandcamp 앨범](https://holiznacc0.bandcamp.com/album/lofi-and-chill)에는 CC BY 4.0으로 표시된 곡이 있어, 크레딧에 이름을 적어 두는 것이 안전하다
- 같은 묶음의 Come Again은 쓰지 않는다. 이 곡을 넣은 다른 게임에서 [Twitch 음소거가 보고됐다](https://steamcommunity.com/app/3244210/discussions/0/604149124789498603/)
- CC0여도 방송 플랫폼의 자동 저작권 신고(YouTube Content ID, Twitch 음소거)가 잘못 걸리지 않는다는 보장은 없다. 신고가 걸리면 위 링크를 근거로 이의를 제기하고, 되풀이되면 곡을 바꾼다

## git에서 뺀 에셋

`.gitignore`에 적힌 아래 경로는 디스크에만 있다. Fab 팩 원본과 그것을 복제하거나 고치거나 뽑아낸 것이다(직접 만든 것이 섞여 있으면 표에 적는다).

| 경로 | 내용 |
|---|---|
| `Content/Environment/Nature/` | Frostscape. 젖음·눈·LOD·Nanite·이끼 거칠기 수정과, 모닥불 앞 나무 전용 사본(`_Cam` 텍스처·머티리얼)이 들어 있다. 텍스처 그룹과 사본은 `.claude/skills/graphics-optimization/scripts/texture_groups.py`로 다시 만든다 |
| `Content/Environment/Sky/GoodSky/`, `Sky/Curves/` | Good SKY와 거기서 나온 곡선. 게임이 쓰는 하늘 재질 `M_GoodSky_StarField`는 팩 재질을 복제해 별과 은하수를 바꾼 것이다(별 코드: `ArtSource/Blender/scripts/sky_starfield.hlsl`) |
| `Content/Environment/Sky/Textures/` | 달 원반, 별 파노라마(쓰지 않음), 은하수(`T_Sky_MilkyWay_BC`. 직접 만든 것이라 릴리스에 넣어도 된다. 지워지면 `ArtSource/Blender/scripts/sky_milkyway_bake.py`로 다시 굽는다) |
| `Content/Environment/Materials/MPC_Season`, `MPC_GlobalWind` | Frostscape 파라미터 컬렉션 |
| `Content/Environment/Landscape/M_YardLandscape`, `MI_YardLandscape` | Frostscape 지형 재질을 복제해 풀·젖음·눈·먼 거리 색을 더한 것 |
| `Content/Channels/Campfire/Effects/`, `Audio/` | 모닥불 이펙트·소리. 직접 만든 `M_Campfire_*`, `MI_Campfire_*`, `T_Campfire_*`만 예외로 올린다. 나이아가라 시스템 `NS_Campfire_*`는 직접 조립했지만 팩 이미터가 안에 복사돼 있어 뺀다 |
| `ArtSource/Export/MoonDisc/` | Moon 팩 메시를 렌더한 달 원반 원본 |
| `ArtSource/Export/SkyCurves/` | Good SKY 곡선에서 뽑은 CSV |

git에 있는 에셋 가운데 위 파일을 참조하는 것은 다음과 같다. 팩 파일이 없으면 이것들도 제대로 나오지 않는다.

| git에 있는 에셋 | 참조하는 것 | 없을 때 |
|---|---|---|
| `M_PropMaster`, `MF_Wetness` | `MPC_Season` | **집·가구·화로·보관 장작 재질이 모두 컴파일되지 않는다** |
| `Main` 레벨의 지형 액터 | `MI_YardLandscape` | 지형이 기본 재질로 나온다 |
| `Config/DefaultGame.ini`의 `SeasonCollection` | `MPC_Season` | 젖음·눈·구름량이 재질에 전달되지 않는다 |
| `LGT_YardGrass`, `Content/Environment/Foliage/FT_*`, 레벨의 폴리지 액터 | Frostscape 메시 | 풀·숲·바위 |
| `BP_StreamSkyDome`, `MI_Sky` | Good SKY 머티리얼·텍스처·곡선 | 하늘 |
| `BP_ChannelStation_Campfire` | `NS_Campfire_*` | 불·연기·불똥 |
| `M_Campfire_FlameHybrid`, `M_Campfire_Smoke`와 인스턴스 | `T_Fire_D`, `T_Fire_F`, `T_Smoke_Wisp` | 불꽃·연기 재질 |

- **새 클론·워크트리에는 이 파일들이 없다.** 그대로 레벨을 열면 숲·하늘·불이 비어 보이고, 그 상태로 저장하면 참조가 지워질 수 있다. 에디터를 켜기 전에 이미 갖고 있는 작업 폴더에서 같은 경로로 복사한다. Fab에서 다시 받은 원본에는 우리가 고친 것이 없으므로 대신 쓸 수 없다
- **git이 되돌려 주지 못한다.** 고치기 전에 사본을 만들고, 작업 폴더 밖에 백업을 따로 둔다
- 디스크에서 지워지는 경우: `git clean -x`(또는 `-X`), 이 파일들을 추적하던 옛 커밋이나 브랜치로 옮겼다가 돌아올 때, 추적을 뺀 커밋을 다른 작업 폴더에서 pull·merge 할 때. 먼저 사본을 만든다

## 직접 만든 것 (외부 라이선스 없음)

- 집·가구·마당 소품(울타리·기둥 등), 숯불 더미: Blender 스크립트로 형태와 텍스처를 절차 생성 (`ArtSource/Blender/scripts/`)
- 책장의 책 제목: 지어낸 제목을 `book_titles.py`로 그려 텍스처에 구움. 글꼴은 Windows에 설치된 것(Georgia, Times New Roman, Franklin Gothic Medium, Constantia)을 그림으로만 썼고 글꼴 파일은 넣지 않았다
- 레코드 재킷 5종과 판 라벨: 지어낸 음반사·제목으로 `record_art.py`가 도형과 글자를 그려 구움. 글꼴은 Windows에 설치된 것(Segoe UI, Century, Trebuchet MS, Arial Narrow, Garamond)을 그림으로만 썼고 글꼴 파일은 넣지 않았다. 턴테이블·받침·칸막이의 나무는 위 CC0 스캔을 섞었다
- 산세베리아 화분: `decor_props.py`가 잎·화분·흙의 형태와 무늬를 모두 계산해 구움. 사진과 스캔은 쓰지 않았다
- 레코드 2단계 기계와 주크박스: `record_machines.py`가 형태를 만들고 텍스처를 구움. 나무와 천, 주크박스의 금속·플라스틱 흠집에 위 CC0 스캔을 섞었다. 실물은 사진으로 비율과 부품만 참고했고 상표·로고는 넣지 않았다
- 레코드 자동 뒤집기 기계(`record_flipper.py`)와 재킷 3장 받침·판 닦는 솔(`record_props.py`): 형태를 만들고 텍스처를 구움. 나무와 천에만 위 CC0 스캔을 섞었다. 뒤집기 기계는 옛 특허의 작동 원리만 참고했고 상표·로고는 넣지 않았다
- 캔들·향꽂이·스노글로브·고양이 어미와 새끼: `decor_small.py`, `decor_cat.py`가 형태와 무늬를 계산해 구움. 스노글로브의 나무 받침과 오두막, 캔들 심지에만 위 CC0 스캔을 섞었다
- 장작과 화로 3단계: 형태와 숯 무늬는 스크립트로 만들고, 껍질·나뭇결·돌은 위 CC0 스캔을 섞어 구움
- 장작 패기 소품(절단목 3종과 갈라진 조각, 그루터기, 쪼갬목 그물 보관함, 절단목 받침, 도끼): `chopping_props.py`가 형태를 만들고 텍스처를 구움. 껍질·나뭇결·단면은 장작과 같은 CC0 스캔을 섞었다
- 가스 토치와 불줄기(`SM_GasTorch`, `SM_TorchJet`): `torch_props.py`가 형태를 만들고 텍스처를 구움. 스캔과 외부 자료는 쓰지 않았고, 상표가 없는 가상의 제품이다
- 어항·망원경·새 모이통 각 3단계: `aquarium_props.py`, `telescope_props.py`, `feeder_props.py`가 형태를 만들고 텍스처를 구움. 바닥재·모이·수초 잎·달 무늬는 `channel_textures.py`가 계산했고, 나무·돌·유목·지방 덩이에 위 CC0 스캔을 섞었다. 실물은 사진과 제원으로 비율과 부품만 참고했고 상표·로고는 넣지 않았다
- 공용 방송 카메라: `broadcast_camera.py`가 형태를 만들고 텍스처를 구움. 외부 재료 없음. 실물 제원(본체·렌즈 크기)만 참고했고 상표·로고와 특정 제품의 디자인은 넣지 않았다
- 장작 패기 소리(`SW_AxeStrike_*`, `SW_WoodSplit_*`): `ArtSource/Audio/Campfire/chop_sounds.py`가 계산해 만듦. 녹음은 쓰지 않았다
- 밤하늘의 별과 은하수: 별은 `sky_starfield.hlsl`이 재질 안에서 계산해 그리고, 은하수 텍스처는 `sky_milkyway_bake.py`가 계산해 구움. 사진과 실제 별 목록은 쓰지 않아 실제 별자리와 다르다
- 지형 높이와 식생 배치, 비·눈, 날씨 연출, UI 위젯, 방송 화면, 데이터 에셋, 블루프린트, C++ 코드
- 모닥불 불꽃의 윤곽 텍스처(Blender 유체 시뮬레이션으로 계산), 장작이 타는 재질
- `Content/Environment/Foliage/`의 폴리지 타입은 직접 만들었지만 Frostscape 메시를 가리킨다
- UI 아이콘(`T_Icon_*`): `ArtSource/UI/Icons/`의 SVG를 직접 그림. 외부 아이콘 세트는 쓰지 않았다
- 프로젝트 플러그인 폴더도 없다. 엔진과 엔진 플러그인은 Unreal Engine EULA를 따른다

## Fab 표준 라이선스에서 지켜야 할 것

약관에서 직접 확인한 내용이다.

| 항목 | 내용 | 근거 |
|---|---|---|
| 상업 출시 | 에셋을 넣은 게임을 일반에 판매·배포할 수 있다(유통사·퍼블리셔 경유 포함). 무료로 받은 것도 같다 | 요약문, 4c |
| 등급 | Personal은 거래 시점에 지난 12개월 디지털 콘텐츠 업계 총수익(선지급금·조달 자금 포함, 지배·계열 법인 합산)이 미화 10만 달러 미만일 때만. 두 등급의 권리 범위는 같다 | 2a, 요약문 |
| 기준을 넘은 뒤 | 이미 받은 에셋을 Professional로 올릴 필요는 없다. 그 뒤에 새로 받는 에셋은 Professional이어야 한다(뒤 문장은 2a의 "거래 시점" 기준에서 나온 해석) | 요약문, 2a |
| 원본 공유 | 프로젝트를 함께 만드는 협업자(직원·계열사·계약자)와 비공개 저장소로만. 협업자는 재배포할 수 없고 필요가 끝나면 지워야 한다. 공개 저장소·에셋만 따로 배포·재판매는 안 된다 | 5a |
| 게임 약관 | 최종 사용자는 게임에 들어 있는 형태로만 쓸 수 있고, 추출하거나 게임 밖에서 쓰지 못하게 제한해야 한다. 출시할 때 게임 이용 약관에 넣는다 | 4c |
| 모딩·에디터 | 에셋을 제3자가 자기 작업물에 넣을 수 있게 하는 도구(레벨 에디터, 템플릿, 내보내기 기능)에 넣을 수 없다. 모드 지원을 넣게 되면 다시 확인한다 | 6 iii |
| 영상·방송 | 에셋이 보이는 영상·이미지·스트리밍은 자유롭게 배포할 수 있다 | 4b |
| 크레딧 | 표준 라이선스는 판매자 표기 의무가 없다 | 요약문 |
| 수정 | 프로젝트에 넣기 위한 수정·조정은 허용. 텍스처 하나만 꺼내 쓰기, 메시를 렌더해 텍스처로 굽기(`T_MoonDisc`)를 직접 언급한 문장은 없고 "수정·조정" 범위로 해석했다. 파생물도 단독 배포하지 않는다 | 요약문, 3a |
| 생성형 AI | NoAI로 표시된 에셋은 생성형 AI의 데이터셋·개발·학습 입력에 쓸 수 없다. 위 여섯 개는 모두 "AI 사용 허용: 아니요"다. 이 에셋의 텍스처나 렌더를 이미지 생성 AI에 넣지 않는다. 게임에서 쓰는 것과는 무관하다 | 6 vii, 16l |

## 확인하지 못한 것

- 실제 취득 등급과 시점 (위 "먼저 처리할 것" 2번)
- Good SKY는 리스팅 설명에 2019년 언리얼 스폰서 콘텐츠(영구 컬렉션)라고 적혀 있다. Fab 이전(구 언리얼 마켓플레이스)에 받았다면 취득 당시 계약이 적용될 수 있다. 구 마켓플레이스 콘텐츠 계약: [Epic Content License Agreement](https://www.unrealengine.com/eula/content)
- 리스팅의 "AI 사용 허용: 아니요"가 약관의 NoAI 표시와 같은 것이라는 공식 설명은 찾지 못했다(같다고 보고 적었다)
- 기준 수익을 넘은 뒤 이미 받은 에셋의 업데이트를 받을 때 등급 처리

## 새 외부 에셋을 들일 때

1. 리스팅의 "라이선스 조건"을 확인한다. 표준 라이선스가 아니면(CC BY는 저작자 표시 필요, UE 전용 등) 조건을 이 문서에 따로 적는다
2. 받은 날짜와 등급을 위 표에 추가한다
3. 쓰는 에셋만 프로젝트 폴더로 옮기고 팩 폴더는 지운다 (CLAUDE.md "최적화·그래픽 설정")
4. 팩 에셋 원본은 커밋하지 않는다. 받은 폴더를 `.gitignore`와 위 "git에서 뺀 에셋" 표에 추가한다 (CC0는 커밋해도 된다)

찾고 고르고 설치하는 절차는 `asset-reference` 스킬에 있다.
