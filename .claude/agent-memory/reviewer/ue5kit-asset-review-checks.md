---
name: ue5kit-asset-review-checks
description: ue5kit으로 만든 에셋 검수 때 확인할 함정 (cull의 큰 면 오삭제, UCX 이름과 메시 노드 이름 불일치)
metadata:
  type: project
---

2026-12-22 거실 가구 6종 검수에서 빌드 로그·렌더만으로는 드러나지 않은 문제 두 가지.

- `ue5kit.cull`은 면 중심과 꼭짓점 근처 점만 검사한다. 문짝·서랍 뒤의 큰 카커스 앞면이 통째로 지워져 틈이 뚫렸다(PCDesk, KitchenCounter, Fridge). EEVEE 미리보기는 뒷면 컬링이 없어 안 보인다.
- `ue5kit.collision_box`는 `UCX_SM_<Name>_00`을 만드는데 메시 오브젝트 이름은 `<Name>`이다. UE 5.9 Interchange는 노드 이름으로 매칭하므로(`InterchangeLODDataParser.cpp` GetCollisionMeshType) 콜리전으로 인식되지 않는다.

같은 날 17종 검수에서 확인 (UCX는 이후 UE에서 박스를 직접 넣는 방식으로 운용).

- `cull(ground=True)`는 매달린 물체(천장등·펜던트)의 최저면, 즉 아래에서 보이는 면을 지워 틈이 뚫렸다. 위를 향하는 레이캐스트로 확인한다.
- 구멍을 판 뒤 베벨한 상판(세면대)은 안쪽 볼 벽에 가려진 챔퍼가 지워져 테두리에 실틈이 생긴다.

2026-12-24 에셋 스킬 분리(blender-asset / texture-material / asset-reference) 검수에서 확인 (이후 고쳐졌을 수 있음).

- `k.bake` 기본값의 `unwrap`은 활성 UV에 쓰므로 스캔 메시의 `scan` UV를 덮어쓴다. `k.lathe`는 r=0 점이 있으면 넓이 0 면이 생긴다
- 헤드리스 시작 장면의 Cube는 `setup_scene()` 기본값으로 안 지워진다
- `ue_import.py`는 임포트 뒤 `load_asset`만 보므로 다시 임포트가 실패해도 옛 에셋으로 통과한다
- 옮긴 코드의 "전후 동일" 검증은 `make_assembly`처럼 안 돌린 경로를 따로 확인한다(산출 경로를 scratchpad로 돌려 헤드리스 실행)

**Why:** 키트 차원의 문제라 새 에셋마다 반복될 수 있다.
**How to apply:** 에셋 검수 때 (1) 저장된 .blend에 여러 방향 레이캐스트를 쏴 첫 히트가 뒷면인 곳을 센다(저장 없이 헤드리스), (2) `grep -a`로 FBX의 Model 이름과 UCX 이름을 대조한다. 키트가 고쳐졌는지는 ue5kit.py를 먼저 확인한다.

2026-12-24 마우스 검수에서 확인 (이후 고쳐졌을 수 있음).

- `k.cull`(dist 2 mm)은 좁은 홈에 앉은 부품(마우스 휠, 틈 1.4 mm)의 보이는 면을 지운다. 빌더가 찍는 "열린 모서리 0"은 cull 전 값이라 근거가 안 된다. 내보낸 FBX에서 다시 센다
