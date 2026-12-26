---
name: blender-uv-aspect-checks
description: Blender UV 연산이 재질의 비정사각 이미지 비율을 따라가 UV가 늘어나는 함정, numpy 시드 배열 함정, 확인 방법
metadata:
  type: project
---

2026-12-25 산세베리아(`decor_props.py`) 검수에서 확인 (이후 고쳐졌을 수 있음).

- 활성 재질 칸(slot 0)에 정사각이 아닌 이미지 노드(무늬 아틀라스 2816x1536)가 있으면 `smart_project`·`average_islands_scale`·`pack_islands`가 그 비율을 적용해 굽기 UV가 축마다 1.8~3.4배 늘어난다. 스크립트가 찍는 "1K당 px/m"은 넓이 기준이라 드러나지 않는다
- `np.where`로 만든 배열을 `seed + side`처럼 시드에 더하면 2차원 배열이 시드 하나가 된다. Blender의 numpy 1.26에서는 조용히 돌고 2.x에서는 TypeError

**Why:** 화면은 정상에 가까워 캡처만으로는 안 잡힌다.
**How to apply:** 절차 생성 에셋 검수 때 저장된 .blend를 헤드리스로 열어 삼각형별 UV 야코비안의 특이값 비율을 잰다(저장·굽기 없이). 관련: [[ue5kit-asset-review-checks]]
