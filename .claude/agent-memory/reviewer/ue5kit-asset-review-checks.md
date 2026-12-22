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

**Why:** 키트 차원의 문제라 새 에셋마다 반복될 수 있다.
**How to apply:** 에셋 검수 때 (1) 저장된 .blend에 여러 방향 레이캐스트를 쏴 첫 히트가 뒷면인 곳을 센다(저장 없이 헤드리스), (2) `grep -a`로 FBX의 Model 이름과 UCX 이름을 대조한다. 키트가 고쳐졌는지는 ue5kit.py를 먼저 확인한다.
