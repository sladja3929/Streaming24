---
name: retexture-review-checks
description: 가구·타일 텍스처 재베이크 검수 방법 (UV 마스크 평균색 대조, 머티리얼 기능 주장 확인). 다른 reviewer 메모는 저장소 루트 .claude/agent-memory/reviewer/
metadata:
  type: project
---

- 평균색 비교는 PNG 전체 평균이 아니라 `.blend`의 내보낸 메시 UV를 래스터한 마스크 안에서 선형 휘도로 한다(이전본은 `WorkData/House/tex_backup_*`를 새 크기로 축소). 2026-12-24 검수에서 가구 나무 -12~-18%, 옥외 벤치 -10%였는데 문서는 유지라고 적혀 있었다
- 스크립트 주석이 "UE 머티리얼이 이런 처리를 한다"고 적으면 uasset에서 확인한다. `M_PropMaster`에는 당시 천 디테일 노멀도 거칠기 문턱값 분기도 없었는데 `furniture_mats.py`는 있다고 적었다
- 재임포트 확인은 uasset의 FileMD5와 PNG md5 대조가 빠르다

**Why:** 평균색 유지 제한과 "UE가 맡는다"는 주석은 눈으로 전후를 봐서는 드러나지 않는다.
**How to apply:** 텍스처·재질 재생성 검수 때. 루트 메모의 texture-regen-review-checks와 함께 본다.
