---
name: weather-review-checks
description: 기후·지붕 가림·디버그 강제 값이 바뀐 검수 때 확인할 중복 상수, 전역 콘솔 변수 잔존, 안개 농도 계산법
metadata:
  type: project
---

- 지붕 가림(`T_HouseShelter`)의 범위 `ShelterRect`는 텍스처와 별개로 M_Rain·M_Snow·M_PropMaster 기본값에 각각 복사된다. 집 외형이 바뀐 변경이면 네 곳이 함께 갱신됐는지 본다.
- `Stream.*Override` 콘솔 변수는 프로세스 전역이라 PIE를 끝내도 남는다. 월드 단위 상태(서브시스템, MPC 인스턴스)와 수명이 다르다.
- 높이 안개의 실제 농도는 `FogDensity/1000 * exp2(-FogHeightFalloff/1000 * (카메라Z - 안개Z))`이고 투과율은 `exp2(-농도*거리)`다. Main의 안개 액터는 Z -6850이라 Z 0에서 약 0.39배가 된다. 튜닝 값만 보고 짙다고 판단하지 않는다.
- F9 패널에 줄을 추가하면 버튼·슬라이더를 순번으로 찾는 `WorkData/Environment/tools/debug_panel_test.py`의 색인도 밀린다.

**Why:** 2026-12-23 2-5 기후·계절 검수에서 확인.
**How to apply:** 집 모델, 비·눈 머티리얼, 안개 수치, 디버그 패널이 바뀐 검수 때. 관련: [[sim-step-review-checks]], [[asset-diff-review-checks]]
