---
name: material-shader-review-checks
description: 파이썬이 만드는 머티리얼 Custom 노드(HLSL) 검수 때 확인할 24시간 시간 곱 잡음, 마스크 sin 등고선, 층 문턱값, uasset 코드 확인법
metadata:
  type: project
---

- `sin(Time * (a + Mask * b))`처럼 픽셀마다 다른 주파수에 절대 `Time`(View.GameTime, 되감기 없음)을 곱하면 몇 분 뒤 픽셀 잡음·블록 무늬가 된다. 주파수는 상수, 픽셀 값은 위상에만 쓰는지 본다
- 구운 마스크에 큰 배수를 곱해 `sin`에 넣으면(`sin(Mask.r*40)`) 등고선 띠가 생긴다. 캡처를 잘라 확대해야 보인다
- "A→B→C 층이 함께 보인다"류 요구는 문턱값 간격과 거리값의 실제 분포(AABB 꼭짓점 정규화는 0~1을 다 못 씀)를 계산해 창이 있는지 확인하고, 캡처에서 한 물체에 세 층이 있는지 본다
- 에셋에 실제 반영된 코드 확인: 한글 주석이 있으면 uasset 안에 UTF-16으로 저장되므로 `tr -d '\000' < X.uasset | grep -a -o`로 검색

**Why:** 2026-12-24 모닥불 장작·숯불 재질 검수에서 네 가지 모두 확인됨.
**How to apply:** `WorkData/<주제>/tools/*.py`가 재질을 만드는 변경을 검수할 때(git 미추적이지만 재질의 원본). 관련: [[channel-station-review-checks]], [[asset-diff-review-checks]]
