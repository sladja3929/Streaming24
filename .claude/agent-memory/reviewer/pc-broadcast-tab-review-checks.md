---
name: pc-broadcast-tab-review-checks
description: PC 방송 탭(본 화면 렌더러로 영상 그리기, 채팅, 구독자 추이 안내) 검수 때 확인할 점과 이미 문제없음을 확인한 엔진 동작
metadata:
  type: project
---

- 안내(`ChannelTrend::ChooseAdvice`)는 구독자 증감만 보고 원인을 고른다. 감소 원인은 신선도와 방송 사고 둘이고 꺼진 방송은 구독자가 변하지 않으므로, 상태(꺼짐·사고 직후)마다 권하는 행동이 맞는지 본다
- 볼 때만 계산하는 값(채팅)은 안 보는 동안 상태가 바뀐 경우(카메라에서 껐다 켬)를 따로 본다
- 기록 길이(`HistoryDays`)가 세는 수의 상한이 되는지 본다
- GPU 시간만 적힌 측정은 `cost.json`의 vram도 확인한다(뷰 상태가 하나 더 생김)
- 채널 아이콘(`ResolveChannelIcon`)의 대체 조건이 "고를 수 있는 목록"(`ChannelPictures`)이 아니라 `Icons` 전체를 봄. 목록에서 항목을 뺄 때의 동작을 따로 확인 (2027-01-02 지적)
- 5.9에서 확인해 문제없던 것: 동적 해상도는 CalcSceneView보다 먼저 화면 배율 인터페이스를 정함, 영역 밖은 엔진이 검게 칠함, 오디오 리스너는 GetAudioListenerPosition이라 방송 카메라를 따라가지 않음, 레벨 이동 때 위젯 제거가 플레이어 컨트롤러 파괴보다 먼저

- 채널 분석(2027-01-02): 신선도가 문턱(0.6) 이상이면 구독자 감소를 모두 사고 탓으로 단정함(클립으로 막 회복한 채널, 신선도 0.6~0.7의 자연 감소). 덜 찬 첫날이 하루 평균에 그대로 들어가는지, 평균 기간과 구독자 변화 기간이 같은지 확인
- 확인해 문제없던 것: 자정 순서(1분 계산 → RecordDay → Settle → 수면 기상 저장), 수면·시각 이동 모두 1분 스텝을 거침

- 채널 만들기 페이지(2027-01-02): 쓰던 글을 지우는 기준이 "다른 정의로 바뀔 때"와 "이 페이지에서 개설했을 때"뿐이라, 다른 경로(F2·콘솔)로 열고 닫으면 옛 글·설명이 남고, 안 열린 다른 탭을 보고 오면 글이 사라짐
- 확인해 문제없던 것: UWidget::HasKeyboardFocus는 안쪽 글 칸의 포커스까지 봄, 글 칸은 ClearKeyboardFocusOnCommit을 꺼야 Enter 뒤 닫기 키가 살아 있음(build_sites.py에서 끔), 포커스를 잃을 때 한글 조합은 CPS_COMPLETE로 확정됨

- 세트 구매와 개설 분리(2027-01-02): 개설 가능 판정은 `UShopSubsystem::HasChannelSet`(세트의 IsSoldOut, 세트가 없으면 bOpenAtNewGame) 한 곳. 새 채널을 넣으면 세트의 MaxPurchases가 1인지와 폐쇄 뒤 재개설을 함께 확인

**Why:** 2027-01-01 PC 방송 탭 개편 검수에서 확인 (이후 고쳐졌을 수 있음).
**How to apply:** `StreamLocalPlayer`, `PipMonitorWidget`, `LiveChat*`, `ChannelTrend`를 바꾸는 검수 때. 관련: [[scene-capture-review-checks]], [[mission-settlement-review-checks]]
