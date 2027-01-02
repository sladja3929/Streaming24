---
name: graphics-optimization
description: 그래픽·성능·최적화 작업의 절차와 함정. Nanite·LOD·폴백 메시, 그래픽 단계(Config/DefaultScalability.ini), 식생·폴리지, 조명·그림자·후처리 비용, 텍스처 스트리밍, GPU 시간·VRAM 측정, 단계별 화면 비교를 다루거나 새 메시·식생·이펙트·레벨을 들일 때 먼저 읽는다.
---

#그래픽·최적화 작업 절차

기준 값(LOD 단계 수, 컬 거리, 밀도, 텍스처 규칙)은 `docs/ArtGuide.md` "최적화와 그래픽 설정"이 원본이다. 이 문서는 그 기준을 **어기지 않고 바꾸는 절차**와 실제로 겪은 함정이다.
에디터·MCP 공통 규칙은 `unreal-mcp` 스킬을 따른다.
목표: 낮음 단계에서 저사양 PC도 원활히 돌아간다. 인디 게임이라 초고사양 전용 기능(하드웨어 레이트레이싱 등)은 쓰지 않는다.

##지금 걸려 있는 설정 (바꾸기 전에 왜 그런지 확인)
| 설정 | 값 | 위치 | 이유 |
|---|---|---|---|
| 마스크 재질의 Nanite | 끔 | `Main` 레벨 World Settings > Nanite > Allow Masked Materials | 알파로 잘라내는 잎을 Nanite로 그리면 화면을 덮는 픽셀만큼 비용이 든다(높음 숲 29 → 13 ms). 잎이 든 식생은 모든 단계에서 폴백 메시(LOD0) + LOD로 그린다 |
| `r.Nanite.AllowMaskedMaterials` | 1 (건드리지 않음) | 전역 | 0이면 컴포넌트의 Force Nanite For Masked까지 막혀 마스크 재질 방송 소품을 Nanite로 그릴 수 없다 |
| `r.Nanite` | 모든 단계 0 | `Config/DefaultScalability.ini` `[ShadingQuality@N]`(설정 메뉴에서 따로 고르는 그룹에 두면 풀·나무만 바꿔도 집이 바뀐다) | 켜도 화면은 거의 같고 높음에서 GPU가 0.9~1.1 ms 늘었다(RTX 3080, 1920×1080). 모든 메시를 폴백 + LOD로 그린다 |
| 숲 식생의 그림자 캐시 | Rigid (울타리 안 `_Yard`만 Auto) | 폴리지 타입 `FT_Hemlock_*`·`FT_Bush_*`·`FT_Fern_*`의 Shadow Cache Invalidation Behavior | Auto면 바람에 흔들리는 나무가 그림자맵을 매 프레임 다시 그리게 한다. 고사리·덤불·먼 숲(`_Far`)은 그림자도 끔(해가 돌 때 다시 그리는 비용) |
| `foliage.LODDistanceScale` | 낮음·중간 0.5, 높음 0.7 | `Config/DefaultScalability.ini` `[FoliageQuality@N]` | 숲은 가까이 갈 수 없는 배경이라 일찍 단순한 LOD로 넘긴다. 나무 그림자도 싸진다. 풀에도 적용된다. 대신 `r.Shadow.Virtual.ResolutionLodBiasDirectional`로 태양 그림자 해상도를 낮추는 방법은 쓰지 않는다(처마에 얼룩, 장작 보관대 철망·난간 그림자가 뭉개짐) |
| 식생 Shape Preservation | 나무·덤불 None, 고사리 Preserve Area | 메시의 Nanite 설정 | Preserve Area는 폴백 메시의 가는 가지를 굵은 덩어리로 부풀린다. 가지 재질이 없는 메시에만 쓴다 |
| 단계 수 | 낮음 0, 중간 1, 높음 2 (3은 시네마틱) | `Config/DefaultEngine.ini` `sg.*.NumLevels=4` | 에픽은 높음과 화면 차이가 거의 없고 비용만 컸다. `@3` 섹션은 읽히지 않는다 |
| 안티앨리어싱·배율 | TSR, 50 / 67 / 67% | `r.AntiAliasingMethod=4`, `PerfIndexValues_ResolutionQuality` | TSR이 없으면 가는 무늬가 지글거린다. 배율 개수는 단계 수(4)와 맞춘다. 1080p 출력 기준 값이고, 출력이 더 크면 설정의 자동 배율이 더 낮춘다(`UStreamGameUserSettings::GetResolutionScale`. 2560×1440 중간 50.2%). PIE를 시작하거나 창 크기를 바꿔도 다시 맞춰지므로, 재거나 찍을 때는 `sg.ResolutionQuality`를 확인한다 |
| TSR 어두운 곳 판정 | `r.TSR.ShadingRejection.ExposureOffset=3` | `Config/DefaultEngine.ini` `[SystemSettings]` | 0이면 밤하늘이 도는 동안 별이 줄로 번진다. 세 단계의 모닥불·실내·숲·비 장면에서 비용 차이가 없었다 |
| 중간의 Lumen 방식 | 높음과 같음 | `[GlobalIlluminationQuality@1]` | 방식이 다르면 어두운 곳의 색감이 단계마다 달라진다 |
| 실내등 그림자 샘플 | 높음 2 (엔진 4) | `[ShadowQuality@2]` | 광선 수를 줄이면 그림자 경계에 알갱이가 보인다. 안 보이는 방의 등을 끄면 열린 문 너머가 어두워져 쓰지 않는다 |
| 방송 화면(PIP) 그림자 | 높음 1 = `bNeedsShadows` 카메라만 | `[ShadowQuality@N]` `Stream.BroadcastView.Shadows`(그림자 페이지 풀과 늘 함께 바뀌어야 함) | 찍는 비용의 가장 큰 부분. 실내 창가 카메라는 끄면 햇빛이 벽을 뚫고 들어온다 |
| 방송 화면(PIP) 갱신 빈도 | 휴대 화면 15 / 20 / 30fps (PC 방송 탭의 영상은 캡처가 아니라 본 화면 렌더러로 그려 본 화면 프레임 그대로. 배율은 `Stream.BroadcastView.PCResolutionScale`, ArtGuide "PC 방송 탭의 영상") | `[EffectsQuality@N]` `Stream.BroadcastView.RateScale`, `StreamTuningData.h` `CaptureInterval`, `BroadcastViewPlan::GetDueSeconds` | 5 / 7 / 10fps는 끊겨 보였다. 본 화면과 겹칠 때는 두 프레임에 한 번까지만 찍고, 본 화면이 목표 프레임에 못 미치면 최저 5fps까지 스스로 줄인다(그래서 무거운 장면의 비용을 잴 때는 찍힌 횟수도 함께 본다). `Stream.BroadcastView.LODScale`은 식생·풀에 적용되지 않아(엔진이 `foliage.LODDistanceScale`만 봄) 비용이 줄지 않는다. 비용은 ArtGuide |
| 방송 화면(PIP) 간추리기 | 낮음 0, 중간·높음 1 | `[EffectsQuality@N]` `Stream.BroadcastView.FullDetail`, `DA_StreamTuning` `SkippedFoliage` | 찍는 비용은 삼각형 수가 아니라 나무 그루 수에서 나온다(LOD를 강제로 낮춰도 줄지 않음). 캡처에서만 컴포넌트를 숨긴다. 숲을 다시 뿌리거나 `_Far`의 바람 거리를 바꾸면 낮음의 휴대 화면을 다시 본다 |
| 하드웨어 레이트레이싱 | 끔 | `Config/DefaultEngine.ini` | 켠 화면에 차이가 없고 VRAM만 더 썼다 |
| Generate Nanite Fallback Meshes | 켬 (엔진 기본) | Windows 타깃 설정 | 끄면 패키지 빌드에서 폴백이 빠져 잎 식생이 그려지지 않는다 |
| 배경 텍스처의 단계별 최대 크기 | 텍스처 그룹 Project01~04 | `Config/DefaultDeviceProfiles.ini`, `Source/Streaming24/Graphics/TextureGroupQuality.cpp` | 4K 숲 텍스처가 스트리밍 풀을 거의 채워 낮음에서 한도를 넘었다. 엔진 변수 `r.TextureGroup.QualityLevel`은 스케일 설정 파일에 적을 수 없어 코드로 연결한다. 커맨드릿(쿠킹)에서는 켜지 않는다(켜면 패키지에서 큰 밉이 빠진다). 에디터 프로세스 안에서 쿠킹하는 방식(Cook on the side)은 이 보호를 받지 못하니 쓰지 않는다. 편집 뷰포트에도 적용되므로 텍스처를 확인하는 캡처는 높음에서 찍는다 |
| `Stream.SunStepDegrees` | 0.05 | `Source/Streaming24/Clock/DayNightController.cpp` | 해·달 라이트가 돌 때마다 그림자맵 전체를 다시 그린다. 0.05도에 고도의 사인을 곱한 각도씩 모아 돌린다. 중간 숲 시점의 ShadowDepths 평균이 13:00에 3.3 → 1.9 ms, 18:00에 4.1 → 3.6 ms로 줄었다(RTX 3080, 2350×1226, 시계 배속 1, 2026-12-30). 해가 낮을수록 효과가 작다 |
| 실내등 Attenuation Radius | 욕실·복도 550, 서재·침실·빈방·현관 600, 거실 700, 아일랜드 450 | `Main` 레벨 `Light_*` | 벽 너머 전등도 범위가 겹치면 그림자 비용이 든다. 여섯 개를 700에서 줄여 GPU가 거실 약 0.65 ms, 서재 약 0.85 ms 줄었다(중간, 13:00, 시계 정지, 같은 PC·화면 크기). 450/550까지 줄이면 0.85~1.2 ms지만 방 안이 어두워진다 |
| 집 외피 Fallback Target | Relative Error 0 | `SM_House_*` | 자동 단순화 폴백은 창틀·문틀을 비튼다 |
| `Stream.Campfire.LightShadows` | 낮음 0, 중간·높음 1 | `Config/DefaultScalability.ini` `[ShadowQuality@N]` | 끄면 모닥불 불빛이 화로 벽을 뚫고 나온다. 중간 비용 GPU 0.4~0.6 ms. |
| `r.ShadowQuality` | 낮음 1 (엔진 기본 0) | `[ShadowQuality@0]` | 0이면 햇빛이 벽을 뚫고 들어와 낮의 실내가 하얗게 뜬다 |
| `r.Shadow.Virtual.Clipmap.LastLevel` | 낮음 15, 그 밖 22 | `[ShadowQuality@N]` | 해가 도는 프레임에 다시 그릴 먼 숲을 뺀다. 13은 마당에서 본 집의 그림자까지 빠진다 |
| `Stream.LampShadows` | 낮음 0, 중간·높음 1 | `[ShadowQuality@N]`, `Source/Streaming24/Graphics/LampShadowSubsystem.cpp` | 낮음은 간접광이 없어 실내등 그림자의 그늘이 파랗게 물들고 GPU도 더 든다 |
| 낮음·중간의 그림자 페이지 풀 | 1024쪽(엔진 기본값 512) | `[ShadowQuality@0]`, `[ShadowQuality@1]` `r.Shadow.Virtual.MaxPhysicalPages` | 512쪽은 큰 창에서 시점을 크게 돌릴 때 넘쳐 그림자가 잠깐 빠졌다. 1024쪽은 GPU 시간이 같고 VRAM만 약 75MB 는다. 그림자 광원을 더하면 큰 창(3840×2040)에서 시점을 돌려 보고 로그의 `Page Pool overflow`를 확인한다(1080p에서는 같은 자리에서 512쪽도 넘치지 않아 드러나지 않았다). 85%를 넘으면 로그 없이 그림자 해상도부터 낮아지니 흐려졌는지도 본다 |

방송 카메라가 가까이 찍는 소품도 폴백 메시와 LOD로 그려진다. 폴백을 원본과 같게 두고(Fallback Target Relative Error 0), 카메라 거리에서 LOD0이 나오는지 확인한다. Force Nanite For Masked는 `r.Nanite=1`일 때만 듣는다.

##성능을 재는 경우
사용자가 직접 요청했거나, 유리 그래픽 변경·기후 변경 수준으로 영향이 큰 대규모 개편일 때만 잰다(사용자 결정). 소품·채널 오브젝트를 만들거나 들이는 보통의 3D 작업에서는 재지 않는다. 품질 단계별 고려는 측정과 별개로 3D 작업마다 항상 한다(아래 "작업 전에" 1번, "새로 들일 때", "화면 확인"). 재지 않았으면 성능 수치를 말하지 않는다.
이 문서에서 재라고 적은 곳은 모두 이 경우에만 해당한다.

##작업 전에
1. 바꾸려는 것이 어느 그래픽 단계에 영향을 주는지 적는다. 무거운 기능을 새로 넣으면 낮은 단계에서 끄거나 줄이는 값을 **같은 작업에서** `Config/DefaultScalability.ini`에 넣는다
2. 바꾸기 **전** 상태를 먼저 찍는다(아래 "화면 확인"). 성능을 재는 경우면 함께 잰다(아래 "측정"). 바꾼 뒤에만 찍으면 원래 있던 결함인지 내가 만든 것인지 가릴 수 없다
3. 콘솔 변수의 뜻이 확실하지 않으면 엔진 소스(`C:/Epic Games/UE_5.9/Engine/Source`)에서 그 변수를 읽는 코드를 찾아 확인한다. 이름만 보고 넣지 않는다(위 표의 전역 변수가 그렇게 들어갔다가 빠졌다)
   - 넣을 구역은 설정 메뉴에서 그 항목만 바꿨을 때를 생각해 고른다(ArtGuide "설정 메뉴와 단계"). 네 항목이 서로 다른 조합도 확인한다
4. 팩 에셋의 설정을 바꾸는 스크립트를 다시 돌리기 전에, 그 스크립트가 지금 기준과 다른 옛 값을 되돌려 넣지 않는지 읽는다

##새로 들일 때
- **스태틱 메시**: LOD 3단계 이상을 꼭 넣는다. Nanite로 그리지 않으므로 메시의 Nanite 설정은 켜든 끄든 되지만, 켜면 Fallback Target을 Relative Error 0으로 둔다(가구는 `set_lods(paths, chain=FURNITURE_CHAIN)`, 천장등·펜던트등은 `CHAINS`). 여럿 놓을 것은 폴리지 타입이나 인스턴스로 배치
- **식생(잎)**: Nanite 설정은 켠 채(폴백이 LOD0이 된다) 가지가 있으면 Shape Preservation None, LOD 체인을 같은 작업에서 만든다(`gfx_kit.py`의 `set_lods`, 기준은 `CHAINS`. 메시 이름이 `CHAINS`의 말과 맞지 않는 새 수종은 `chain=`을 직접 준다. 결과의 `lod_tris`로 LOD별 삼각형 수를 확인한다). 폴리지 타입에 컬 거리·밀도 조절·WPO 거리·그림자 고정(ArtGuide 표)
- **지형 풀(랜드스케이프 그래스)**: Enable Density Scaling을 끄고 층 3개로 나눠 `r.grass.DensityQualityLevel`로 켜고 끈다. 켜면 단계를 바꿀 때 풀 자리가 모두 바뀐다. 방법은 ArtGuide "지형 풀의 밀도"
- **머티리얼**: 지면·식생은 젖음·눈·구름량을 `MPC_Season`에서 받는다. 마스크·반투명은 꼭 필요한 곳에만. 단계별로 나눌 때는 Quality Switch를 쓰되 낮음 / 중간 / 높음 세 갈래다
- **텍스처**: 스트리밍 켬, 밉 생성, 잎은 Alpha Coverage 보존. 무압축 HDR 금지. 메인 오브젝트가 아니면 배경 텍스처 그룹에 넣는다(ArtGuide "텍스처 그룹" 표). 느슨한 그룹은 방송 카메라 앵글 안에 실제로 보이는 가까운 것만 쓴다. 카메라와의 거리만 보지 않고 방송 화면(휴대 화면)으로 확인한다. 방송 캡처의 시점은 `BroadcastViewSubsystem`이 스트리밍에 따로 알린다(엔진은 본 화면만 알림)
- **이펙트·조명·후처리**: 단계별 값을 스케일 설정에 넣고(비·눈의 `Stream.PrecipitationDensity`가 예), 그림자를 드리우는 광원 수는 되도록 늘리지 않는다
- **손으로 자리를 정한 식생**: 레벨에 직접 넣지 않는다. 식생은 `ArtSource/Blender/scripts/yard_terrain.py`가 내보낸 파일로 종류별로 통째로 다시 뿌리므로(`scatter_foliage(clear_existing=True)`) 레벨에만 넣은 것은 다음에 사라진다. 스크립트의 `FIXED_TREES`(창밖 중경은 `MID_TREES`, 무너진 울타리 틈의 소품은 `GAP_PROPS`. 난수를 쓰지 않아 다른 배치가 바뀌지 않는다)에 넣고 다시 내보낸 뒤, 내보낸 파일의 해시를 전·후로 비교해 바뀐 종류만 다시 뿌린다
  - 다시 뿌리는 도구: `WorkData/Environment/tools/apply_terrain.py`의 `await g['foliage'](call_tool, keys=['Hemlock_A_Yard', ...])` → `g['save']()`. 내보낸 파일이 있는 종류만 다시 뿌리므로, 어떤 종류의 마지막 인스턴스를 빼면 그 파일이 생기지 않아 레벨에 옛 인스턴스가 남는다. 그때는 빈 목록 파일로 한 번 뿌려 비운다
  - 손으로 놓은 덤불·고사리·풀은 밀도 조절(`Enable Density Scaling`)이 꺼진 타입을 쓴다. 숲의 타입을 그대로 쓰면 낮음·중간에서 솎여 빠진다. 무너진 울타리의 `FT_*_Gap`이 예
- **플레이어가 닿는 곳의 나무**: 숲의 폴리지 타입(`_Near`, `_Far`)은 충돌이 없다. 울타리 안에 놓는 나무는 `_Yard` 폴리지 타입(BlockAll)을 쓴다. 지금 있는 것은 헴록 A·E뿐이다. `FT_Hemlock_A_Yard`는 모닥불 앞 나무 한 그루 전용(느슨한 텍스처 사본)이니 다른 나무를 여기에 더 심지 않는다. 다른 수종을 울타리 안에 놓으려면 그 수종의 `FT_<종류>_Near`를 `FT_<종류>_Yard`로 복제해 충돌 프로파일을 BlockAll로 바꾼 뒤 뿌린다
- **새 레벨**: World Settings의 Allow Masked Materials를 끈다(레벨마다 있는 설정이고 퍼시스턴트 레벨 값이 쓰인다)
- **디버그로 조작할 값**이 생기면 F2 패널에 줄을 추가한다(CLAUDE.md "디버그 패널")

##측정 (위 "성능을 재는 경우"에만)
도구: `.claude/skills/graphics-optimization/scripts/gfx_kit.py` (머리말에 사용법). 내가 띄운 PIE 안에서 그래픽 단계를 있는 그대로 적용해 시점별 GPU 시간·VRAM과 그 단계의 콘솔 변수 값을 잰다.

```python
k = {}
exec(compile(open('D:/unreal/Streaming24/.claude/skills/graphics-optimization/scripts/gfx_kit.py', encoding='utf-8').read(), 'gfx_kit', 'exec'), k)
started = await k['ensure_pie'](call_tool)      #False면 사용자나 다른 세션이 띄운 PIE다

if started:                                     #남의 PIE에서는 재지도 끄지도 않는다
    try:
        k['clear_day']()                        #13:00 맑음, 시계 정지
        r = await k['measure'](call_tool, shots_dir='D:/unreal/Streaming24/WorkData/Environment/shots/', prefix='이름')
    finally:
        await call_tool('EditorToolset.EditorAppToolset.StopPIE')
```

- 조건을 맞춘다: 같은 시점(`VIEWS`), 13:00 맑음, 시계 정지, 해상도 배율 100%. 결과의 `viewport`(PIE 화면 크기)가 다르면 수치를 비교하지 않는다. 에디터 창 크기가 바뀌어도 달라진다
- 에디터는 켤 때마다 중간 / 60fps 제한으로 시작한다. `measure`와 `instance_cost`는 재는 동안 제한을 풀고 끝나면 되돌린다. `profile`을 직접 부를 때는 F2 패널에서 "무제한"으로 바꾸고 해상도 배율도 100%로 맞춘 뒤 잰다(중간·높음은 배율 67%, 제한에 걸리면 GPU 클럭이 내려가 GPU 시간이 달라질 수 있다)
- 비교는 **같은 PIE 세션에서 전·후를 이어서** 잰 것만 믿는다(콘솔 변수, 폴리지 인스턴스처럼 PIE 안에서 바꿀 수 있는 것). 다른 날, 다른 창 크기의 값과 나란히 놓지 않는다
- 에셋 변경(LOD, Nanite 설정, 머티리얼)은 PIE를 끄고 해야 하므로 같은 PIE 세션으로 잴 수 없다. 같은 에디터·같은 창 크기에서 PIE를 다시 켜서 재고, **바꾼 것이 보이지 않는 시점을 함께 재서** 세션 사이 편차를 확인한다. 그 시점의 차이보다 작은 변화는 변화라고 쓰지 않는다
- `profile`은 `Saved/Profiling/CSV/`에 새로 생긴 파일만 읽고 지운다. 캡처(`shot`, `measure`)는 기본이 화면 폭 그대로다. 줄여서 찍은 것으로 화면 품질을 판단하지 않는다
- 콘솔로 한 번 넣은 변수(`r.Nanite 0` 등)는 그 에디터 세션에서 그래픽 단계가 다시 바꾸지 못한다. 단계별 자연 상태를 먼저 재고, 콘솔로 강제한 뒤에는 에디터를 다시 띄운다
- 텍스처 그룹의 단계별 최대 크기와 스트리밍 풀 크기는 에디터 PIE에도 적용된다. 필요량은 콘솔 `DumpTextureStreamingStats`의 Target/Pool로 본다. 밉 편향(`r.Streaming.MipBias`)과 VRAM 제한은 에디터에서 적용되지 않으므로 패키지 빌드나 `-game` 실행에서 `stat streaming`으로 본다
- 낮음 단계의 실제 체감은 해상도 배율까지 내린 값이다. 저사양 실기 측정은 아직 없다(이 PC의 수치로 저사양을 단정하지 않는다). 기준 GPU(ArtGuide "단계별 기준 PC")에 맞춰 이 PC의 클럭을 낮춰 잰 값이 가장 가까운 근사다
- PIE의 GPU 시간에는 에디터 창을 그리는 비용이 들어 있다(CSV `GPU/SlateUI`, 4K 창에서 1.0 ms로 장면·단계와 무관하게 일정). 예산과 비교할 때는 이 항목을 함께 재서 따로 적는다
- GPU 클럭을 낮춰 잴 때 메모리 클럭은 부하가 없을 때만 바뀌고 부하 중에 풀리기도 한다. 건 값을 믿지 말고 잴 때마다 `nvidia-smi --query-gpu=clocks.gr,clocks.mem`으로 실제 값을 읽는다. 클럭 변경은 관리자 권한이 필요한 시스템 설정이라 사용자 승인을 받고, 끝나면 되돌린다
- StartPIE를 새 창 모드로 띄우면 에디터 설정의 새 창 크기가 그 값으로 저장된다. 스크립트에서 되돌려도 파일에는 남으므로 에디터를 끈 뒤 `Saved/Config/WindowsEditor/EditorPerProjectUserSettings.ini`의 `NewWindowWidth`·`NewWindowHeight`를 확인한다
- `measure`·`profile`은 중앙값이라 몇 프레임에 한 번씩 드는 비용(그림자맵 다시 그리기 등)을 놓친다. 그런 것은 평균과 상위 10%로 비교하고, `clear_day()`가 멈춘 시계를 다시 돌린 상태로 잰다
- 같은 조건인데 화면 내용과 무관한 패스(`GPU/TemporalSuperResolution`)까지 함께 늘었으면 GPU 상태 차이다. 그 회차의 늘어난 값을 변경 탓으로 보지 않는다. VRAM은 그 에디터에서 앞서 높음 단계를 한 번이라도 켰으면 낮은 단계 값이 높게 남으므로, 에디터를 새로 띄우고 낮음부터 잰 값끼리 비교한다
- 측정값을 문서에 적을 때는 조건(창 크기, 단계, 시점, 날짜)을 같이 적는다
- 시계를 멈추고 재면 해가 돌 때 그림자맵을 다시 그리는 비용이 빠진다. 그림자·식생을 바꿨으면 해가 낮은 시각에 시계를 돌리고도 잰다(모든 프레임을 모아 상위 5%를 본다). 해가 도는 순간만 보려면 콘솔 `r.Shadow.Virtual.Cache.ForceInvalidateDirectional 1`로 매 프레임 다시 그리게 한다(끝나면 0)
- 기후는 게임이 자동으로 바꾼다. 재거나 찍기 전에 `clear_day()`로 고정하고(맑음, 13:00, 시계 정지) 캡처 위쪽 상태 줄의 "(정지)"와 기후를 확인한다. 콘솔 `Stream.PauseClock`은 토글이라 직접 쓰지 않는다(`clear_day`는 시계 서브시스템에 정지를 건다). 그래픽 단계는 콘솔 `sg.*`가 아니라 `write_levels`(게임 설정 경유, F2 패널 버튼과 같은 길)로 바꾼다
- 폴리지 인스턴스 하나의 비용은 PIE 안에서 그 인스턴스를 뺐다 넣으며 잰다: `k['find_instance'](메시 이름, x, y)` → `await k['instance_cost'](찾은 것, 시점)`. 단계를 고정한 채 PIE 월드의 인스턴스만 번갈아 빼고 넣으며 여러 번 잰다(레벨은 바뀌지 않는다). 단계를 돌려 가며 한 번씩 잰 값은 같은 조건에서도 몇 ms씩 흔들려 한 그루 차이를 가리지 못했다. 배치 후보를 화면으로 고를 때도 같은 방법을 쓴다
- 에디터 하나를 여러 세션이 함께 쓴다. `ensure_pie`가 False를 돌려주면 다른 세션이나 사용자의 PIE다. 재지 않고 기다린다(`unreal-mcp` 스킬 "에디터 실행·종료와 빌드")

##화면 확인
- 단계마다 본다: 낮음·중간·높음. 높은 단계만 보고 끝내지 않는다. 단계마다 LOD로 넘어가는 거리가 다르다
- **축소한 모음 이미지로 "차이 없음"이라고 쓰지 않는다.** 원본을 확대해서 보고, 바꾼 대상 바로 앞(수 m)에서 한 장 더 찍는다. 나무 옆 30 cm짜리 덩어리는 1280 폭 전경에서 몇 픽셀이다
- 폴리지 LOD는 `foliage.ForceLOD N`(끝나면 `-1`)으로 하나씩 강제해 찍는다. 어느 LOD의 문제인지 바로 갈린다
- Nanite로 그려지는지는 `SceneCaptureToolset.CaptureActiveEditorView(mode='VisualizeNanite', options={})`로 본다. `r.Nanite`가 1일 때만 쓸 수 있다(지금은 모든 단계가 0이라 콘솔로 켜야 한다)
- 스태틱 메시 에디터 미리보기는 레벨 설정을 타지 않아 잎이 Nanite로 보인다. 폴백 메시는 `Main` 레벨에서 확인한다
- 수치로 볼 때: `k['audit'](경로들)`이 LOD별·재질 칸별 삼각형 수와 면적을 낸다. 재질 칸 하나의 삼각형이 늘었는데 면적이 크게 줄거나 늘면 그 칸을 화면에서 확인한다
- `k['nanite_masked_report']()`: 레벨의 Nanite 메시 중 마스크 재질이 든 것, LOD 체인 유무, 강제로 켠 컴포넌트

##겪은 함정
- 재질 칸 이름을 확인하지 않고 "잎뿐인 메시"라고 판단했다가 틀렸다(덤불에 `Bark` 칸이 있었다). 메시의 성격은 `mesh_info`의 `slots`로 확인한다
- Nanite 설정(Shape Preservation, Fallback Target)을 바꾸면 폴백과 그 아래 LOD가 전부 다시 만들어지고, 그 메시를 쓰는 폴리지 액터 패키지도 변경 표시된다. 메시와 함께 저장한다(외부 액터 패키지는 `AssetToolset.SaveAsset`이 아니라 `EditorLoadingAndSavingUtils.save_packages`)
- 폴리지 타입의 값을 스크립트로 바꾸면 레벨 컴포넌트에 전파되지만 폴리지 액터가 모두 변경 표시되지는 않는다(20개 중 7개만 표시된 적이 있다). 바뀐 컴포넌트가 든 액터를 모두 `modify()`한 뒤 저장하고, 에디터를 다시 띄워 컴포넌트 값을 확인한다
- 메시에서 Nanite를 끄면 LOD0이 원본(나무 13~22만 삼각형)이 된다. 식생을 Nanite에서 빼려고 메시 설정을 끄지 않는다
- 낮은 단계만 폴백으로 그리던 때의 결함이, 높은 단계까지 폴백으로 바꾸면 모든 단계에 드러난다. 그리는 경로를 바꾸면 그 경로의 메시를 처음 보는 것처럼 확인한다
- `r.UseClusteredDeferredShading_ToBeRemoved 1`을 PIE에서 켜면 셰이더 파이프라인 생성에 실패해 에디터가 종료된다. 이름에 `ToBeRemoved`가 붙은 변수는 시험하지 않는다. 셰이더 조합이 바뀌는 변수를 시험하기 전에는 미저장 변경을 먼저 저장한다
- `-RenderOffScreen`(창 없는 에디터)은 PIE 화면 크기가 달라 수치를 창 있는 실행과 비교할 수 없다. 에디터는 창으로 띄운다(사용자 결정)
- PIE 중에는 에셋 로드·수정이 되지 않는다(`load_asset`이 None). 에셋 수정은 PIE를 끄고 한다
- `Config/DefaultScalability.ini`는 에디터가 켜질 때만 읽힌다. 시험하느라 콘솔로 넣은 값은 `UnsetCVar <이름> -setby=Console`로 걷어낸다
- 반투명 면은 낮음에서 햇빛 그림자를 받지 못할 수 있다. 실내 쪽 면이 집을 뚫고 온 햇빛에 뿌옇게 되던 것을 `M_House_Glass`의 RoomLit으로 덜어냈고, 낮음에 햇빛 그림자를 넣은 뒤에도 그대로 둔다
- `r.ShadowQuality`가 0일 때 씬에 등록된 정적 메시는 그림자 그리기 명령이 없어, 실행 중에 값을 올려도 그림자를 드리우지 않는다. 0인 단계를 만들지 않고, 콘솔로 0을 시험했다면 값을 되돌린 뒤 메시를 다시 등록한다(`r.Nanite 1` → 되돌리기)
- 그림자 비용은 메시를 다시 등록하거나 단계를 바꾼 뒤 3초 이상 기다려 잰다. 그 전에는 그림자맵을 새로 그리는 비용이 섞여 몇 배로 나온다. 해가 도는 프레임은 시계를 돌린 채 상위 5%로 따로 본다
- `Forward Selected Directional Light` 노드는 기본 패스에서만 컴파일된다. `View.DirectionalLightColor`를 읽는다
- `write_levels`는 해상도 배율을 바꾸지 않는다. PIE에서는 화면 크기에 맞춘 자동 배율(2350×1226 중간 56.8%)이 그대로 남고, 낮음으로 바꿔도 낮음의 배율이 되지 않는다. 단계별 촬영·측정 때 배율을 직접 지정하고 기록한다
- 측정을 강제로 멈추면 CSV 기록이 켜진 채 남는다. `CsvProfile Stop`을 보내고 `Saved/Profiling/CSV`에 남은 파일을 확인한다

##끝낼 때
- 기준이 바뀌었으면 `docs/ArtGuide.md` "최적화와 그래픽 설정"과 이 문서의 표를 같은 작업에서 고친다. 스케일 설정 파일의 주석도 실제 동작과 맞춘다
- 옛 방식을 되돌려 넣는 스크립트·주석이 남지 않았는지 찾는다(`Grep`으로 바꾼 설정 이름 검색)
- reviewer 프롬프트의 변경 목록에 바뀐 에셋과 전·후 캡처 경로를 넣는다. 캡처는 원본을 확대해서 보라고 적는다
- 확인하지 못한 것(걷는 중 LOD 전환, 저사양 실기, 패키지 빌드)은 보고에 그대로 적는다
