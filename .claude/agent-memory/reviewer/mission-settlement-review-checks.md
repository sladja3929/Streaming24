---
name: mission-settlement-review-checks
description: 임무·튜토리얼·정산 검수 때 볼 점 (기상 자동 저장과 리포트 닫기 순서, 튜토리얼 상점 제한과 다른 안내·무료 땔감의 어긋남)
metadata:
  type: project
---

- 기상 자동 저장(`USleepSubsystem::WakeUp`)은 리포트를 닫기 전에 일어난다. 리포트를 닫을 때 기록하는 값(DismissReport)은 그 저장에 없으므로, "자동 저장됨"을 보고 종료한 뒤 이어 하는 경로를 본다
- 튜토리얼 상점 제한(TutorialLocked·MoneyReserved)은 `UShopSubsystem::CheckPurchase`에만 있다. 다른 곳의 해금 안내(`FinishBlock`)나 `NeedsFreePack`의 돈 비교는 이 제한을 모른다
- 1회성 묶음은 한 번에 하나만 뜬다. 시작 조건이 계속 참인 묶음은 스스로 거두지 않아 뒤의 묶음을 막는다
- `DA_StreamTuning`에는 경제 값이 저장되어 있지 않아 헤더 기본값이 그대로 쓰인다 (값이 바뀌었는데 에셋이 M이 아니어도 정상)

- 8시 기상 + 상한 16시간이면 강제 수면이 정확히 0시라 정산과 같은 프레임에 겹침. 리포트는 `Settlement.TotalMinutes > StartMinutes`만 넣으므로 0시 정산에 딸린 안내는 HUD에만 나오고, HUD 대기 안내는 화면이 열려 있어도 시간이 지나감
- SetPause는 같은 프레임의 나머지 틱 서브시스템을 막지 못함(UWorld::Tick이 bIsPaused를 처음에 한 번 읽음)
- 폐쇄된 채널이 든 묶음은 `NeedsClosedChannel`이 거둔다(2027-01-01 확인). 새 조건 종류를 넣으면 이 판정에도 걸리는지 본다
- 시작 돈의 원본은 `DA_MissionCatalog`의 TutorialStart·SkippedStart. `NewGameMoney`와 `FNewGameStart::Money` 기본값은 따로 있어 값이 어긋나기 쉽다
- 상환 하루 전 안내, 튜토리얼 중 상환일 연기처럼 "규칙은 맞지만 플레이어에게 알리지 않는" 구멍을 문구 분기마다 확인

**Why:** 2026-12-31 튜토리얼·정산, 2027-01-01 신선도·폐쇄 검수에서 확인 (이후 고쳐졌을 수 있음).
**How to apply:** 임무 묶음, 새 채널의 튜토리얼, 신선도·폐쇄 단계를 검수할 때. 관련: [[sim-step-review-checks]]
