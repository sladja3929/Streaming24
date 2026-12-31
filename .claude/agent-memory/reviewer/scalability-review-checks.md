---
name: scalability-review-checks
description: 그래픽 단계·최적화 변경 검수 때 확인할 엔진 동작(밉 편향, 에디터에서 무시되는 값, 컬 거리 배율)
metadata:
  type: project
---

- `r.Streaming.MipBias`는 `r.Streaming.UsePerTextureBias`(기본 1)일 때 무조건 적용되는 편향이 아니라, 풀 예산을 넘었을 때 텍스처마다 줄일 수 있는 상한이다. "4K가 1K로 내려간다" 같은 문구는 틀리다
- 에디터(`GIsEditor`)에서는 `GlobalMipBias`가 0으로 고정되고 `LimitPoolSizeToVRAM`도 꺼진다(`TextureStreamingHelpers.cpp` `Update`). PIE의 F2·perf_test로는 낮음 단계 텍스처를 검증할 수 없다
- 컬 거리는 `r.ViewDistanceScale`(낮음 0.4)이 곱해진다. 배치 JSON의 거리 분포와 대조해 먼 수목선이 사라지지 않는지 본다
- 성능 표가 최종 `DefaultScalability.ini` 값으로 잰 것인지 확인한다. 에디터를 켠 채 고친 ini는 재시작 전까지 반영되지 않는다
- 그룹 구역에 넣은 cvar는 구역 이름과 무관하게 전역이다. `FoliageQuality`의 `r.Nanite=0`은 식생만이 아니라 집 외피(`SM_House_*`, Nanite·LOD 1개)까지 폴백 메시로 바꾼다. 어떤 메시가 Nanite인지는 uasset의 `NaniteEnabled`/`Triangles` 태그로 에디터 없이 확인한다
- `r.Nanite.AllowMaskedMaterials=0`이면 컴포넌트의 Force Nanite For Masked는 무효다(`Nanite::IsMaskingAllowed`는 cvar && (월드 설정 || 강제)). 강제 옵션이 살아 있는 것은 World Settings의 Nanite Allow Masked Materials=false 방식뿐
- "화면 차이 없음" 주장은 같은 시점 캡처 쌍을 잘라 확대해서 확인한다. 2026-12-23 4차에서 LOD 식생 캡처에만 검은(낮음에서는 회색) 삼각형 조각이 있었다(`perf5_*_forest` 1280폭 기준 (740,275), (160,290))
- 에셋 설정을 되돌린 수정은 옛 값을 다시 넣는 멱등 스크립트가 남아 있는지 grep한다(4차: yard_edit_3.py가 나무를 Preserve Area로 되돌림). "잎만 있는 메시" 같은 주장은 uasset의 재질 슬롯 이름으로 확인한다(SM_Bush_*에도 Bark 슬롯이 있음)
- 저장된 설정이 없는 첫 실행은 `FQualityLevels::SetDefaults`가 `sg.ResolutionQuality=0`으로 둬 `PerfIndexValues_ResolutionQuality`가 아니라 화면 해상도 자동 배율이 적용된다(`r.ScreenPercentage.Default.Desktop.Mode=1`). 단계 그룹만 NumLevels-2가 된다. 에디터는 시작 모듈이 배율을 지정해 드러나지 않는다
- `sg.*.NumLevels=4`여도 하드웨어 벤치마크는 `PerfIndexThresholds` 개수대로 3(=Cine)을 돌려준다
- 프로젝트 AA가 TSR이어도 `ShowFlags.TemporalAA=false`인 장면 캡처(PIP)는 FXAA로 떨어진다(`SceneView.cpp` SetupAntiAliasingMethod)
- 이 PC의 시스템 `python`은 멈춘 스텁이라 부르지 않는다. 캡처 자르기·확대는 powershell `System.Drawing`으로 한다

- VSM "Page Pool overflow (" 로그는 넘침이 시작될 때만 한 번 찍힌다(`VirtualShadowMapCacheManager.cpp`). 경고 건수 비교는 심한 정도를 못 보이므로 `Saved/Logs`의 미배정 쪽 수와 Global Resolution Lod Bias를 읽는다. 중간의 풀은 2026-12-31에 512에서 1024쪽으로 늘리는 변경을 검수했다(512는 4K 창에서 넘침). 풀의 85%(`r.Shadow.Virtual.DynamicRes.MaxPagePoolLoadFactor`)를 넘으면 넘침 로그 없이 그림자 해상도가 먼저 낮아지므로, overflow 0만으로는 여유를 알 수 없다(CSV `VSM` 카테고리는 기본 꺼짐)
- 본 화면 그림자를 켜고 끄는 변경은 방송 화면(PIP)이 `Stream.BroadcastView.Shadows`·`bNeedsShadows`로 따로 정해지는 것과 대조한다(모닥불 카메라는 중간·높음 모두 그림자 없음)
- 그림자 단계 변경은 메뉴 조합(그림자만 낮음 + 전체 중간·높음: Lumen 켜짐 + 등 그림자 없음 + VSM 512쪽)이 캡처·로그에 있는지, 휴대 화면을 켠 예산까지 쟀는지 본다(2026-12-31에는 낮음 전체 + 1080p만 확인)
- WorldSubsystem의 `OnWorldBeginPlay`는 액터 BeginPlay보다 먼저다. 거기서 액터를 한 번 훑는 코드는 BeginPlay·스폰으로 생긴 컴포넌트를 놓친다
- 환산값 검산은 `WorkData/Optimization/sunlow_r*.json`식 원본을 node로 읽어 (값 - 1.0) x 배율로 한다(python 스텁 대신)
- 지형 풀 단계 값(`UseGrassVarityPerQualityLevels`): `r.grass.DensityQualityLevel` 변화는 flush를 일으키지 않지만(`GrassCVarSinkFunction`) 일반 갱신이 층을 천천히 켜고 끈다. 밀도 0 층은 Halton(Use Grid 끔)의 색인을 밀지 않아 자리가 바뀔 수 있다. 쿡은 `ViewDistanceQuality@N`에 적힌 값만 남기고 Default는 가장 낮은 단계 값이 된다. 에셋 값은 에디터 없이 Blender 번들 python으로 태그 속성을 읽어 확인할 수 있다
- `r.Nanite`를 높음에서 끄면 Fallback Target Auto인 메시(`SM_Rock_*`, `SM_DeadTree`, 폴백 4~15%)가 높음에서도 폴백이 된다. 울타리 무너진 자리(GAP_PROPS)처럼 손 닿는 곳의 것을 근접 캡처로 확인. `foliage.LODDistanceScale`은 전역이라 `_Yard`·Gap·풀에도 걸리고, Rigid 그림자는 정지 캡처로 검증할 수 없다
- 소품 LOD 전환 거리는 1.78 x 반지름 / 화면 크기(가로 90도, 16:9). 반지름은 uasset `ApproxSize`로 구해 문서의 "몇 m까지 LOD N" 문구를 단계(T1·T2·T3)마다 검산한다
- 기준 GPU 환산표(ArtGuide "단계별 기준 PC")는 예산 열(Time Spy 비 4.2/2.33/1.66)과 환산에 쓰는 실측 배율(2.5/2.4/1.68 등)을 서로 대조한다. 낮춘 클럭 측정(`ref_low_*`)에는 SlateUI 열이 없어 낮음 마당·안개·실내 배율은 UI 몫을 가정해야 재현된다(2026-12-30)
- `foliage.LODDistanceScale`은 폴리지로 놓은 마당 울타리(`FT_YardPost_*`·`FT_YardRail_*`)와 `_Yard` 나무에도 걸린다
**Why:** 2026-12-23 환경 2차·4차 수정 검수에서 문서·주석이 실제 엔진 동작이나 캡처와 어긋났다.
**How to apply:** `Config/DefaultScalability.ini`나 ArtGuide 최적화 절이 바뀐 검수 때. 관련: [[asset-diff-review-checks]]
