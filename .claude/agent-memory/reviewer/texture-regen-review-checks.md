---
name: texture-regen-review-checks
description: 절차 생성 텍스처·공용 재질 값 변경 검수 방법 (재현성·재임포트 일치 확인법, 반복되는 누락 지점)
metadata:
  type: project
---

`ArtSource/Blender/scripts/*_textures.py`와 재임포트 uasset 검수 방법.

- 스크립트를 scratchpad의 `x/Blender/scripts/`에 복사해 시스템 `python -I`로 실행하면 `x/Export/House`에 생성된다(numpy 있음). PNG 바이트는 zlib 차이로 달라지므로 픽셀로 비교한다
- uasset의 `"FileMD5"` 문자열을 PNG md5와 대조하면 재임포트 누락·오래된 임포트를 바로 안다
- PNG가 그대로인데 다시 임포트된 uasset(N맵 등)은 LFS 낭비라 되돌리라고 지적
- 캡처가 젖음·눈 0, 낮 맑음으로 고정돼 있으면 러프니스·Specular 변경의 비·눈·밤 상태는 미검증이다(`M_PropMaster`는 ORM 러프니스가 눈 덮임 마스크에도 쓰임)
- 실외용으로 고친 Trim 텍스처는 실내문(`SM_House_Door_Interior`)·걸레받이·창틀에도 번진다

**Why:** 2026-12-24 집 환경 융화 검수에서 확인.
**How to apply:** 텍스처·재질 값 위주 변경 검수 때. 관련: [[asset-diff-review-checks]], [[house-build-review-checks]]
