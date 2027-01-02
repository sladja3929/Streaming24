---
name: scene-capture-review-checks
description: 방송 화면(PIP) 장면 캡처와 시드 추첨·연출 액터 변경 검수 때 확인할 엔진 동작과 함정
metadata:
  type: project
---

- 저빈도 캡처에 `bAlwaysPersistRenderingState`를 켜면 자동 노출은 캡처한 프레임의 DeltaTime만큼만 적응한다(UE 5.9 `PostProcessEyeAdaptation.cpp`의 `DeltaWorldTime`, 카메라 컷이면 즉시 적응). 캡처 간격이 길수록 밝기가 늦게 따라온다. 단, 지금은 `DefaultEngine.ini`에서 `r.DefaultFeature.AutoExposure=False`라 문제가 아니며, 레벨 볼륨에서 자동 노출을 켤 때만 해당
- 그림자 표시 플래그를 끈 낮음 단계는 엔진 `ShadowQuality@0`의 `r.ShadowQuality=0`과 일치하므로 본 화면과의 불일치로 지적하지 않는다
- 해시 추첨에서 용도 구분값(Salt)을 시각과 XOR하면 두 Salt의 XOR 차이만큼 떨어진 시각끼리 같은 난수가 나온다. Salt를 별도 섞기 단계로 넣었는지 본다
- 분 스텝 루프 안에서 데이터로 지정한 액터를 생성하면 BP BeginPlay가 동기 실행된다. `Channels`·`Stations` 배열의 참조를 그 뒤에 쓰는지 본다

**Why:** 2026-12-23 PIP·클립(2-6) 검수에서 확인.
**How to apply:** `BroadcastViewSubsystem`, `ClipEvents`, `BroadcastSimSubsystem::HandleMinuteStep`을 바꾸는 검수(수면 2-7 포함) 때. 관련: [[sim-step-review-checks]], [[scalability-review-checks]]

2026-12-24 멀티캠 최적화 검수에서 추가:
- `EClipResult`에는 `Offline`도 있다. 여러 화면의 결과를 합칠 때 "NoEvent가 아니면 담았음"으로 판단하면 안내가 사라진다
- 본 화면을 끈 동안의 환경광은 장면 캡처로 갱신되지 않는다(엔진이 `bIsSceneCapture`면 건너뜀). 한 바퀴는 기본 설정에서 16프레임
- 캡처의 뷰 상태는 컴포넌트 OnUnregister에서 바로 해제되므로 채널을 빨리 바꿔도 쌓이지 않는다(렌더 타깃만 GC 대기)

2026-12-30 방송 화면 갱신 빈도 상향 검수에서 추가 (이후 고쳐졌을 수 있음):
- 반 프레임을 뺀 값(`GetDueSeconds`)을 `PickNext`의 지연 비율 분모로도 쓰면 낮은 fps에서 분모가 0에 가까워져 조작 중 화면이 매번 뽑히고 나머지가 굶는다. 문턱값을 손대면 화면 여러 개 x 낮은 fps를 node로 모사해 본다
- 간격을 "가장 가까운 프레임"으로 맞추면 30fps PC에서는 중간·높음이 매 프레임 캡처가 된다. 60fps 밖의 캡처 프레임 비율을 따로 계산한다
- 조건문 안에서만 단언하는 루프 테스트는 조건이 한 번도 참이 아니면 통과한다. 호출 횟수를 함께 단언하는지 본다

2026-12-30 재검수에서 추가 (분모·단일 화면 30fps·빈 테스트는 고쳐진 것 확인):
- "몇 프레임에 한 번" 같은 제한을 화면별 값(MinFrames)으로 걸면 화면 2개가 번갈아 찍어 전체 제한이 깨진다. 전역 상한은 화면 여러 개로 모사해 확인
- 프레임 시간 이동 평균에 비례 제어를 걸면 끊김 한 번(50~100ms)에도 1~2초 최저 빈도로 떨어진다. 표본 상한·첫 표본 값을 node 모사로 확인

2026-12-31 낮음 방송 화면 간추리기(`FullDetail`) 검수에서 추가 (이후 고쳐졌을 수 있음):
- 캡처의 숨김 목록은 컴포넌트의 약참조라, 월드 파티션 구역이 다시 들어오면 새 컴포넌트는 보인다. 갱신 조건이 레벨 "개수"뿐이면 한 간격 안에 하나 빠지고 하나 들어올 때 놓친다
- (2027-01-01부터) PC 방송 탭은 캡처가 아니라 본 화면 렌더러로 그려 `Stream.BroadcastView.*` 중 PCResolutionScale만 적용된다. `bWorldViewCovered`는 없어졌다. [[pc-broadcast-tab-review-checks]]
