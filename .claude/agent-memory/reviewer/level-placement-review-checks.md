---
name: level-placement-review-checks
description: MCP로 레벨 배치한 변경 검수 때 디스크의 외부 액터 값을 직접 확인 (에디터에서만 옮겨지고 저장 안 된 액터가 있었음)
metadata:
  type: project
---

2026-12-22 가구 17종 배치 검수에서, 캡처에는 `GB_Record_Turntable`·`Test_Record`가 새 책상 위에 있었지만
`Content/__ExternalActors__` 파일에는 옛 Z 값이 남아 책상 속에 묻혀 있었다.

**Why:** 캡처·에디터 조회는 메모리 상태라 "저장 완료" 보고와 캡처만으로는 드러나지 않는다.
**How to apply:** 새 가구·지지면이 생기면 그 위에 있던 기존 액터(턴테이블, 상호작용 테스트 소품, 모니터)가
git status에 M으로 잡혔는지 본다. 값은 uasset의 name table에서 RelativeLocation을 node로 읽으면 확인할 수 있다(에디터 불필요).
상호작용 대상은 가구 콜리전 박스 안에 들어가면 `InteractionComponent` 트레이스가 막힌다.
관련: [[ue5kit-asset-review-checks]], [[house-build-review-checks]]

2026-12-23 울타리 검수에서는 `yard_terrain.py`의 "선에 걸리는 식생 정리" 단계가 같은 스크립트가 선 옆에 놓은 장식 돌까지 지웠다.
생성 스크립트에 정리·필터 단계가 있으면 산출 JSON에 의도한 배치가 남아 있는지 좌표로 대조한다(`fence.json`의 `removed` 수가 단서).
