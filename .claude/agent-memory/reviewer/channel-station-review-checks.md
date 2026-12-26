---
name: channel-station-review-checks
description: 채널별 스테이션(AChannelStation 파생) 검수 때 확인할 장시간 시간 정밀도, 제자리 로드, 화면용 추종 값 함정
metadata:
  type: project
---

- `GetTimeSeconds()`(double)에 속도를 곱해 float로 받는 노이즈·흔들림은 하루 이상 켜 두면 계단처럼 끊긴다. `FMath::PerlinNoise1D`는 256 주기이므로 double에서 Fmod(…, 256.0) 한 뒤 float로 바꾸는지 본다
- `UStreamProgressSubsystem::LoadProgress`는 레벨을 다시 열지 않고 제자리에서 상태를 바꾼다. "로드 뒤에는 기본값"이라는 연출 상태(재질, 배율)는 실제로 초기화되는지 확인한다
- 게이지를 부드럽게 따라가는 화면용 값(ShownFuel 등)을 규칙 판정에 쓰면 연속 보충·디버그 강제 값에서 어긋난다
- BeginPlay에서 데이터 배열 크기대로 만든 컴포넌트 배열은 PIE 중 원본 배열이 바뀌면 색인이 어긋난다
- 5.9 `UNiagaraComponent::SetAsset`은 사용자 파라미터를 비우고, 켜져 있던 컴포넌트는 `bAutoActivate`가 꺼져 있어도 함수 안에서 다시 켠다. 코드가 따로 든 켜짐 플래그와 어긋나는지 본다
- `CreateDefaultSubobject`로 만든 라이트 컴포넌트는 Movable(Stationary 지정은 `ALight` 액터 쪽)이라 런타임 반경·그림자 변경이 먹는다. 모빌리티 지적 전에 확인

**Why:** 2026-12-24 모닥불 스테이션(ACampfireStation) 1·2차 검수에서 확인.
**How to apply:** 레코드판·어항·망원경·모이통 스테이션이 추가될 때. 관련: [[sim-step-review-checks]], [[scalability-review-checks]]

2026-12-25 레코드판 1단계 검수에서 추가 (이후 고쳐졌을 수 있음):
- "기록이 없으면 Materials[0]"처럼 배열 순서에 기대는 기본값은 저장 데이터에 None으로 남는다. 순서를 바꾸면 기존 저장의 의미가 바뀐다
- 게이지 "가득이면 거부"는 게임 1분(현실 1초) 뒤에 풀린다. 새 값으로 덮어쓰는 채널은 재료 1개를 통째로 낭비할 수 있다
- 손에 든 회전(`HeldRotation`)과 내려놓는 회전(`FindPutDownTransform`은 시선 yaw만 사용)은 별개다. 얇은 물체는 내려놓았을 때 모서리만 보이는지 확인한다
- 캡처 오버레이의 방송 상태·게이지를 읽는다. 오프라인·시계 정지·강제 값 상태면 배율과 실제 진행은 미검증이다

2026-12-26 레코드판 면·먼지·튐 검수에서 추가 (이후 고쳐졌을 수 있음):
- 꾹 누르는 동안 상태가 바뀌면 `UInteractionComponent`가 대상이 같다는 이유로 누른 시간을 유지한다. 같은 컴포넌트가 상태에 따라 다른 행동을 하면 엉뚱한 행동이 실행될 수 있다
- 재킷처럼 "실물 1개"인 것을 여러 표시(받침대·책장·든 물체·기계)가 각자 조건으로 그리면 0개나 2개로 보이는 조합이 생긴다. 상태 조합표로 확인한다
- "잠든 순간의 값"을 저장하지 않고 현재 값에서 경과 시간을 빼 역산하면 상한에 걸린 값에서 틀린다
- `UAudioComponent::SetSound`는 재생 중이면 새 소리를 0초부터 한 번 재생한다(5.9). `Play(Offset)` 전에 `Stop()`이 있는지 본다
