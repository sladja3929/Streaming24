---
name: camera-input-review-checks
description: 플레이어 카메라 시야각·마우스 입력 변경 검수 때 볼 점 (FOV 감도 이중 적용 여부, 컬 거리, 든 물체)
metadata:
  type: project
---

- `Config/DefaultInput.ini`의 `bEnableFOVScaling=True`는 Enhanced Input에 적용되지 않음. `MassageAxisInput`은 `KeyState->Value`만 바꾸고 `EnhancedPlayerInput.cpp`는 `RawValue`를 읽음(5.9 소스로 2026-12-24 확인). 코드에서 감도를 배율로 나눠도 이중 적용이 아님.
- **Why:** ini만 보면 이중 감속 버그로 오판하기 쉬움.
- **How to apply:** 시야각을 바꾸는 변경에서는 감도 대신 다음을 확인. 거리 기준 컬(폴리지·그래스 컬 거리, 낮음 `r.ViewDistanceScale` 0.4)은 당겨 보면 경계가 드러남. `CarryAnchor`(60, 22, -24)의 든 물체는 좁은 시야각에서 화면 밖으로 나감.

2026-12-29 추가 (5.9 소스 확인): `AxisConfig`의 마우스 `Sensitivity`(0.07)는 Enhanced Input에도 적용된다. `ApplyAxisPropertyModifiers`가 Scalar 모디파이어로 붙임(`input.GlobalAxisConfigMode` 0 = 마우스만). 마우스 이동량 환산은 count x 0.07로 한다. `InputToolset.ApplyInput` 주입은 이 배율을 거치지 않아 손 감도를 재지 못한다.

2026-12-31 상호작용을 마우스 왼쪽 버튼으로 통일한 검수에서 확인 (5.9 소스).
- 같은 IMC 안에서 한 키에 액션 2개(IA_Interact, IA_ApplyItem)를 걸면 bConsumeInput이어도 둘 다 발생함. 소비는 낮은 우선순위 컨텍스트에만 적용됨
- `FInputModeGameOnly()`는 기본이 캡처 클릭 소비라 ini의 `IncludingInitialMouseDown`을 덮음. 알트탭 복귀 클릭은 상호작용이 되지 않음
- `FInputModeGameAndUI`(F2 패널)는 게임 화면 클릭이 입력으로도 전달됨. 마우스 버튼에 행동을 걸면 클릭이 곧 상호작용

2026-12-31 불 붙이기 토치 검수에서 추가 (이후 고쳐졌을 수 있음, 5.9 소스 확인).
- `bUsePawnControlRotation` 카메라의 월드 회전은 `UpdateCameraManager`(TG_PostPhysics 뒤, TG_PostUpdateWork 앞)에서 갱신됨. 액터 Tick(TG_PrePhysics)에서 카메라 트랜스폼으로 월드 고정 자세를 상대 좌표로 바꿔 카메라에 붙이면 시점을 돌릴 때 한 프레임 어긋남
- 컴포넌트 틱 기본은 TG_DuringPhysics라, 스테이션 Tick은 `UInteractionComponent`의 직전 프레임 진행률을 읽음
