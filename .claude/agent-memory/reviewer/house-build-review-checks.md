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

2026-12-24 창틀 검수에서 확인 (이후 고쳐졌을 수 있음).

- 실내 케이싱만 고치고 같은 구조의 실외 케이싱(`window`, `door_frame(ext=True)`)은 남는 식으로 안팎이 어긋날 수 있다. `s_win_out` 캡처를 낮음 단계 원본으로 본다
- 메시 하나만 다시 내보내 `WorkData/`에서 임포트하면 uasset의 원본 경로가 git 밖을 가리킨다. `grep -a '\.fbx'`로 확인한다
- 외피를 면 단위로 쌓는 방식이라 한 방향 면 하나로 막은 틈은 반대쪽에서 뚫린다(여닫이창 멈춤 띠, 밖에서 10 mm 틈. 실내 캡처로는 안 보임). 헤드리스에서 `build_walls()`를 불러 안팎 양쪽 BVH 레이캐스트로 뒷면 첫 히트를 세고 백업 스크립트의 값과 비교한다
