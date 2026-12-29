---
name: hand-placed-foliage-review-checks
description: 손으로 자리를 정한 식생·무너진 울타리 검수 - 밀도 조절로 낮은 단계에서 사라짐, 쓰러뜨린 가로대의 서 있을 때용 충돌 박스
metadata:
  type: project
---

2026-12-29 울타리 무너짐 검수에서 확인 (이후 고쳐졌을 수 있으니 코드·에셋 확인)

- `FT_Bush_*`·`FT_Fern_*`·`FT_Branch_*`는 밀도 조절이 켜져 있어 `yard_terrain.py`의 `GAP_PROPS`처럼 손으로 놓은 것도 낮음 0.35 / 중간 0.6 / 높음 0.8로 솎인다
- `FT_YardRail_*`는 BlockAll이고 박스가 가로대 축 위 0.45 m ~ 아래 1.0 m라, 땅에 눕힌 가로대 위에 안 보이는 턱이 남는다

**Why:** 높음 캡처만 보거나 걷기 시험의 최종 거리만 보면 둘 다 드러나지 않는다.
**How to apply:** 손 배치 식생이 늘면 같은 시점의 lv0/lv1/lv2 캡처를 같은 영역으로 잘라 비교하고, 메시를 기울이거나 눕히면 충돌 박스가 따라오는지 `ArtSource/Export/*/kit.json`으로 계산한다. 관련 [[level-placement-review-checks]]
