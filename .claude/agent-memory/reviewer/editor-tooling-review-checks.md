---
name: editor-tooling-review-checks
description: 에디터 Python 측정 도구(gfx_kit 등)·스킬 절차 검수 점검점, 지형 스크립트 산출물 재현 확인법
metadata:
  type: project
---

에디터 도구·절차 문서를 검수할 때 볼 것 (2026-12-23 환경 5차에서 발견, 이후 고쳐졌을 수 있으니 코드 확인)

- `UGameUserSettings`의 `get_*_quality`는 실제 적용 중인 단계가 아니라 저장해 둔 값. F9 패널은 `Scalability::SetQualityLevels`를 직접 부르므로 GUS로 "원래 값 복원"하면 어긋남 (`sg.*` cvar로 읽어야 함)
- 토글형 콘솔 명령(`Stream.PauseClock`)을 "정지시킨다"는 도우미에 넣으면 두 번째 호출에서 재개됨
- 스킬의 예제 코드는 그대로 붙여 실행된다고 보고 분기 누락 확인 (남의 PIE를 StopPIE, 예시 인자로는 아무 일도 안 함)
- 카메라·소품 위치를 옮기면 `WorkData/Environment/tools/`의 하드코딩 좌표(pie_walk_test 조준점, pie_shots 시점) 확인
- `yard_terrain.py` 산출물 재현: 스크립트를 scratchpad에 복사해 `OUT`만 바꾸고 `Blender 4.5/4.5/python/bin/python.exe -I`로 실행 → `ArtSource/Export/Landscape`와 cmp (미추적 파일이라 git diff 불가, bpy 없으면 미리보기만 건너뜀)

**Why:** 바이너리 에셋·미추적 파일이 많아 diff로는 안 보이고, 도구 버그는 다음 세션의 측정·사용자 PIE에 영향.
**How to apply:** 측정·배치 도구나 작업 절차 문서가 변경 목록에 있을 때. 관련 [[scalability-review-checks]]

2026-12-24 프레임 제한·시작 기본값(중간/60fps) 검수에서 추가 (이후 고쳐졌을 수 있음)

- 시작 기본값은 `Scalability::SetQualityLevels`로만 걸어 GUS 저장값은 옛 값 그대로. `gus.apply_non_resolution_settings()`를 직접 부르는 도구·테스트(`WorkData/UI`, `WorkData/Environment/tools`)는 품질과 `t.MaxFPS`를 저장값(0)으로 되돌려 버림
- 단계 복원 목록에 `sg.LandscapeQuality`가 빠지면 F9 상태가 "사용자 지정"이 됨(`GetSingleQualityLevel`이 Landscape와 해상도 배율까지 비교)
- "중간"은 해상도 배율 71%를 포함(`PerfIndexValues_ResolutionQuality`). `profile`·`shot` 직접 호출의 측정 조건에 영향
