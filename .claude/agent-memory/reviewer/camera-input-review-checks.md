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
