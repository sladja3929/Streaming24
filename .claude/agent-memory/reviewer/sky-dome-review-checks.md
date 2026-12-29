---
name: sky-dome-review-checks
description: 하늘 돔(AStreamSkyDome)·기후 하늘 값이 바뀐 검수 때 확인할 해 원반 밝기, 갱신 간격, 신구 파라미터 대조 방법
metadata:
  type: project
---

- 해 원반은 밝기가 매우 높아 `Sun Self Birghtness Intensity`를 0.2배로 줄여도 화면에서는 또렷한 원반으로 남는다. "해를 가린다"는 주장은 파라미터 값이 아니라 낮 비·눈의 위쪽 하늘 캡처로 확인한다
- 하늘 값은 `ADayNightController`의 틱 간격(0.05초)으로만 바뀐다. 별·달을 확대하는 화면(망원경, 별 관측 채널)이 생기면 계단 움직임을 본다
- 별·달 곡선 `CF_GoodSky_Stars`는 곡선 시각 5~19.54에서 0이라, 낮에 달 방향을 갱신하지 않아도 보이지 않는다. 곡선을 바꾸면 다시 확인한다
- 해·달 가림은 `Sun Self Birghtness Intensity`와 `UseMoon`만 줄인다. `Light direction`을 쓰는 `Sun Glow Birghtness Intensity`(배경 색 배율, 약함)와 구름 BackLit은 별도라 "빛 번짐까지 가림" 주장 때 따로 본다
- 그래프 연결은 `WorkData/Environment/tools/goodsky_graph.json` + `graph_print.py`로 에디터 없이 추적. Custom 노드 코드는 uasset에 UTF-16으로 있어 스크립트와 대조 가능
- `Content/Environment/Sky/GoodSky/`는 gitignore라 달 머티리얼 수정은 커밋에 남지 않음

**Why:** 2026-12-23 하늘 구동 C++ 전환 검수, 2026-12-30 해·달 구름 가림 검수에서 확인.
**How to apply:** `Source/Streaming24/Sky`, `FWeatherLook`의 CloudCoverage·Overcast, 하늘 머티리얼·곡선이 바뀐 검수 때. 관련: [[weather-review-checks]], [[asset-diff-review-checks]]
