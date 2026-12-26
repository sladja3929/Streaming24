---
name: moving-part-check-frame
description: 움직이는 부품 겹침 검사 스크립트는 UE 부품 기준 오프셋을 world에 그대로 더할 수 있음(기계가 Yaw 180). 굽지 않고 산출물 재현 확인하는 법
metadata:
  type: project
---

2026-12-27 레코드 뒤집기 기계 검수에서 확인 (이후 고쳐졌을 수 있음).

- 레코드 기계의 `BodyMesh`는 Yaw 180이라 `DiscAway` 같은 데크 기준 값의 X·Y는 스테이션·Blender 배치에서 부호가 뒤집힌다. `WorkData/Record/tools/flipper_scene.py`의 AWAY 검사가 회전 없이 world에 더해 정상 값을 "기둥 통과", 반대 방향 값을 권장값으로 기록했다
- 재현 확인: `k.bake`, `pc.bake_glow`, `k.shot`을 빈 함수로 바꾸고 `k.EXPORT_DIR`, `k.BLEND_DIR`, kit json 경로를 scratchpad로 돌린 뒤 `make_*(True)`를 부른다. 커밋된 FBX는 굽기에서 삼각화돼 loop 수가 다르므로 (정점, UV) 쌍으로 비교한다

**Why:** 검사 스크립트의 "겹침 없음"·"닿는다" 결과가 JSON의 값 근거가 되는데, 좌표계가 틀려도 출력은 그럴듯하다.
**How to apply:** 연출 경로 값이 담긴 kit json 검수 때 C++의 부착 계층으로 좌표계를 다시 따져 검사한다. 관련: [[ue5kit-asset-review-checks]], [[asset-diff-review-checks]]
