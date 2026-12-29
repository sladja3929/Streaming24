---
name: onair-indicator-review-checks
description: 방송 중 표시(발광·빛 번짐·붉은 조명) 검수 때 켬/끔 픽셀 차이와 방송 화면 누출을 확인하는 방법
metadata:
  type: project
---

2026-12-29 방송 중 표시 검수에서 확인 (이후 고쳐졌을 수 있음).

- 빛 번짐은 야외(모닥불)에서 보여도 밝은 실내(레코드판 방)에서는 거의 안 보일 수 있다. 채널마다 on/off 캡처의 표시등 둘레 바깥 픽셀을 비교한다 (실내 실측 (247,221,166) -> (250,212,144))
- 조명은 SceneCapture에서 숨길 수 없다. 조명 자리와 렌즈 거리로 렌즈 앞 도달 범위를 계산하고, 방송 화면 누출은 PIP before/after로 비교한다
- `WorkData/BroadcastCamera/shots/st_*_pip*.png`는 EXR이다. scratchpad에 `.exr`로 복사해 Blender 헤드리스로 읽으면 수치 비교가 된다

**Why:** 캡처를 눈으로만 보면 LIVE 글자판이 밝아 번짐과 조명이 빠진 것처럼 보이는 경우를 놓친다.

**How to apply:** 어항·모이통 채널에 공용 카메라를 달 때, 망원경 방송 상태를 연결할 때. 관련: [[channel-prop-asset-review-checks]], [[scene-capture-review-checks]]

2026-12-29 "꺼지면 사라지는 LIVE 등"(마스크 MI로 재질 칸 분리) 재검수에서 더한 것.

- 재질 칸을 나눈 작업은 FBX·uasset을 `grep -ao "M[I]*_Cam[A-Za-z]*"`로 읽으면 에디터 없이 칸 이름·연결을 확인할 수 있다
- 동작을 바꾼 뒤 스크립트 머리말·docstring에 옛 동작("꺼지면 어두운 판", "M_CamTally·M_CamLive만 씀")이 남았다. ArtGuide만 고치고 `telescope_props.py` 머리말과 `channel_props_ue.py` docstring은 빠지기 쉽다
- 캡처 전후 비교는 같은 시각에 찍힌 세트인지 파일 시각과 MI 저장 시각을 먼저 본다(`air_after_*`는 실내 빛 번짐 MI 변경 전, `air_indoor_*`가 직전 상태)
- 원본 캡처는 PowerShell System.Drawing으로 잘라 scratchpad에 대조표를 만들면 된다
