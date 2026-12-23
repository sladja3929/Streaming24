---
name: sim-step-review-checks
description: 시계 스텝·방송 시뮬레이션에 연결되는 변경 검수 때 확인할 갱신 순서와 PIE 중 데이터 수정 함정
metadata:
  type: project
---

- 네이티브 멀티캐스트 델리게이트는 나중에 구독한 쪽부터 호출한다(UE 5.9 `MulticastDelegateBase.h` 역순 루프). `InitializeDependency`로 먼저 초기화한 서브시스템이 `OnMinuteStep`을 구독하면 방송 시뮬레이션보다 늦게 불린다.
- 에셋은 PIE 중 수정하는 것이 전제(플랜 4-1)라, 배열 개수·ID·참조를 바꿨을 때 런타임 상태와 어긋나는지 본다.

**Why:** 2026-12-23 방송 시뮬레이션(2-1, 2-2) 검수에서 확인. 의존성 선언만 보면 순서가 보장된 것처럼 보인다.
**How to apply:** 기후(2-5)·수면(2-7)처럼 같은 스텝을 구독하는 시스템이 추가되면 호출 순서를 확인한다.
