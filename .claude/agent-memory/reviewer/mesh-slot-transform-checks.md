---
name: mesh-slot-transform-checks
description: 한 메시가 다른 메시의 자리 트랜스폼(ISM Slots)으로 날아가는 연출은 길이축·피벗 규약을 대조. kit json 쿼터니언으로 node에서 계산 가능
metadata:
  type: project
---

2026-12-28 장작 그물 보관함 검수에서 확인 (이후 고쳐졌을 수 있음).

- `SM_FirewoodBlock_Quarter`는 길이축 +Z·원점이 밑면, 보관함 자리(`Slots`)는 `SM_Firewood_A`(길이축 X·원점 무게중심) 기준이다. 자리 트랜스폼을 그대로 쓰면 90도 틀어지고 33 cm가 한쪽으로 뻗어 철망·바닥을 뚫는다
- 확인법: `ArtSource/Export/Campfire_kit.json`의 slots(loc, quat)에 조각 바운딩 박스 8점을 변환해 보관함 안치수와 비교한다 (node 사용, 이 PC의 `python`은 멈추는 스텁)
- PIE 관통 검사 스크립트가 평면 하나만 보면 옆면·바닥 관통은 0건으로 나온다

**Why:** 화면 캡처는 도착 뒤 상태만 담아 0.3초짜리 낙하 구간의 관통이 보이지 않는다.
**How to apply:** 연출용 메시와 쌓인 표시용 메시가 다른 비행·적재 연출 검수 때. 관련: [[moving-part-check-frame]]

2026-12-30 장작 넣기(손→화로) 검수에서 추가 (이후 고쳐졌을 수 있음):
- 거리에 따라 이동 시간이 달라지는 연출은 나중에 놓은 물체가 먼저 도착할 수 있다. 도착 때 여러 자리에 재질·배율을 적용하는 코드가 앞 물체의 결과를 덮는지 두 순서 모두 따져 본다
- 길이축 방향만 비교해 뒤집기를 고르면 길이축 둘레의 회전은 그대로 남는다. 궤적 json의 pitch·yaw·roll로 쿼터니언 총 회전각을 계산해 후보끼리 비교한다
- 모닥불 자리의 BurnStart·BurnEnd 원본 값은 `WorkData/Campfire/tools/campfire_ue.py`의 `BURN`에 있어 자리 선택을 손으로 계산할 수 있다
