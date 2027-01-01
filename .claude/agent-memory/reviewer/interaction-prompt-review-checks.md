---
name: interaction-prompt-review-checks
description: 상호작용 안내·F2 패널·PIE 시험 스크립트 검수 때 볼 점 (매 프레임 색 역할 뒤집기, 저장 파일 복원)
metadata:
  type: project
---

- 테마 위젯의 SetColorRole·SetFillRole은 "값이 바뀔 때만 적용"이라, 한 틱 안에서 기본값을 넣고 다시 덮으면 캐시가 무력해진다
- PIE 시험 스크립트는 시작할 때 플레이 저장을 백업하고 끝에 그것을 되돌려야 한다. 고정 백업으로 덮으면 사용자의 진행이 사라진다 (`theme_pie.py`의 `go()`는 2026-12-31에 고침)
- F2 패널은 게임 화면 클릭을 입력 전처리기에서 소비하고 닫힌다 (2026-12-31부터)
- `UTextBlock::SetText`를 매 프레임 불러도 내용이 같으면 다시 배치되지 않는다 (5.9 SlateAttribute가 FText를 DeepCompare로 비교). 성능 문제로 지적하지 않는다
- `UKeyHintBox`는 글을 대괄호로 나누므로 표시 이름에 `[`가 들어가면 줄이 갈라진다. 휴대 방송 화면의 조작은 왼쪽 아래 목록이 아니라 화면 아래 가로 한 줄(`UPipHandheldWidget::RefreshHints`)에 있다. 회색 조건이 `UPipHandheldWidget`의 실제 조작 조건과 같은지 대조한다 (2026-12-31)

- `UKeyHintBox`는 세로(왼쪽 아래)와 가로(휴대 화면) 두 곳에서 쓰므로, 강조·흐림 처리가 방향별로 플랜과 맞는지 본다 (2027-01-01)
- 코드가 덮어쓰는 WBP 위젯의 원래 값(외곽선 굵기 등)은 `WorkData/UI/theme/theme_widgets.py`에서 대조하면 빠르다

**Why:** 2026-12-31 상호작용 안내 개편 검수에서 확인.
**How to apply:** 안내 위젯, PIE 시험 스크립트, 패널 입력 처리를 검수할 때. 이후 고쳐졌을 수 있으니 코드를 먼저 확인.

- HUD에 값을 밀어 넣는 API(`SetMissions` 등)는 `HudWidget`이 HUD의 BeginPlay에서 생기므로, 그보다 먼저 부르면 조용히 버려지는지 본다. 하위 시스템의 OnWorldBeginPlay는 액터 BeginPlay보다 먼저 온다 (2026-12-31 임무 목록 검수에서 지적)
- F2 패널의 정적 변수는 PIE·레벨을 다시 열어도 남는다. HUD 위젯에 건 강제 값은 새 HUD에 없으므로, 켜짐 표시가 HUD와 짝을 이루는지 본다
