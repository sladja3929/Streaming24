---
name: house-build-review-checks
description: 집 모델(house_build.py) 치수·배치 변경 검수 때 확인할, 스크립트 밖에서 어긋나기 쉬운 지점
metadata:
  type: project
---

`ArtSource/Blender/scripts/house_build.py`의 치수·배치가 바뀌면 다음을 함께 확인한다.

- `collab/House/House_정리.md`(git 미추적, 사용자용): 방 크기, 배치표, 콜리전 개수, UE 문짝 배치 좌표표가 손으로 적혀 있어 스크립트를 따라가지 않는다. 2026-12-22 확장 검수 때 전부 옛 값이었다.
- 연통 좌표(`build_roof`의 px, py)는 LAYOUT의 Stove와 따로 적혀 있다.

**Why:** 문짝 좌표표는 UE 배치에 그대로 쓰이므로 옛 값이면 배치가 틀어진다.
**How to apply:** 집 모델 검수마다 위 두 곳을 diff 범위 밖이어도 대조한다.
