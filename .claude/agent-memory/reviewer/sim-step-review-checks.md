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

2026-12-24 수면(2-7) 검수에서 추가:
- 시계를 멈추는 상태(수면 리포트 등)는 화면이 닫혀야 풀린다. 화면 클래스 미지정·다른 화면이 먼저 열림으로 빠져나올 길이 없어지는지 본다(`IsScreenOpen()`은 어떤 화면인지 구분하지 않음)
- 스텝 결과 집계는 `UBroadcastSimSubsystem::OnMinuteSimulated`를 구독해야 순서가 맞는다
- `UEnum::GetDisplayNameTextByValue`는 패키징 빌드에서 메타데이터가 없어 영문 식별자를 반환한다(UE 5.9 `Enum.cpp`). 플레이어용 UI에 쓰는 enum은 `UENUM(meta=(EnumDisplayNameFn="..."))`가 있는지 본다. 에디터 테스트는 메타데이터 경로만 타므로 meta 연결이 빠져도 통과할 수 있다
- 전체 화면 `UBackgroundBlur`의 저사양 대체는 `Slate.ForceBackgroundBlurLowQualityOverride`(ECVF_Scalability)로 단계별로 넣을 수 있다
