---
name: nanite-usage-and-pack-untrack-checks
description: 스크립트로 만든 재질의 Nanite 사용 플래그 누락(로그로만 드러남)과, 라이선스 때문에 팩 에셋을 추적 해제할 때의 누락 지점
metadata:
  type: project
---

2026-12-24 모닥불 2차 개선 검수에서 확인.

**Nanite 사용 플래그**
- 메시의 Nanite 설정이 켜져 있어도 재질에 Used with Nanite가 없으면 PIE에서 Nanite 프록시가 안 만들어지고 폴백 메시로 그려진다 (`NaniteResourcesHelper.h`의 bHasInvalidUsage). 화면은 정상이라 캡처로는 못 잡는다.
- **How to apply:** `Saved/Logs/*.log`에서 `missing usage flag`를 grep. 5.9는 MI에도 UsageFlags가 있어 uasset 문자열 grep으로는 판정 불가. 수정 API는 `MaterialEditingLibrary.set_base_material_usage` (set_material_usage는 5.9에서 폐기 예정).

**팩 에셋 추적 해제**
- 확인할 곳: `ArtSource/Export/`의 팩 파생 산출물(MoonDisc png, SkyCurves csv), 이력에만 남은 이미 삭제된 팩 파일, 제외 폴더에 섞인 자작 에셋(Campfire/Effects), 추적 에셋이 제외 에셋을 참조하는 경우(M_PropMaster, MF_Wetness → MPC_Season).
- **How to apply:** `git ls-files -ci --exclude-standard`와 추적 uasset의 `grep -a '/Game/'`를 함께 본다.

**재검수에서 추가 (2026-12-24)**
- 이름이 자작처럼 바뀐 팩 복제본은 경로 검색으로 안 잡힌다. 파라미터·그룹 이름이 제외된 팩 함수와 같은지 대조한다 (`M_YardLandscape`의 `01) Ground`, `Snow_Brightness`가 `MF_Landscape_Snow`와 일치, 생성 스크립트 없음).
- 문서의 이력 경로 수는 `git log --all --no-renames --name-only --format=`에서 제외 경로만 세어 대조한다.
- "안 보이는 면 삭제"는 이음매 틈으로 보이는 뒷면까지 지울 수 있다. 틈을 크게 확대해 바닥색이 비치는지 본다 (화로 3단계 라이너).
