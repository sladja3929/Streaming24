---
name: scs-delete-resave-check
description: BP에서 SCS 컴포넌트를 지운 변경은 배치 액터(외부 액터 파일)가 BP보다 늦게 저장됐는지 이름표로 확인
metadata:
  type: project
---

2026-12-29 모닥불 임시 받침(`CameraStand`) 삭제 검수: BP 이름표에서는 사라졌는데 배치 액터의 외부 액터 파일에는 `CameraStand`와 `CameraStand_GEN_VARIABLE`이 남아 있었다. 액터를 저장한 시각이 BP 저장보다 21초 빨랐다.

**Why:** 에디터·PIE는 구성을 다시 돌려 화면이 정상이라 캡처로는 드러나지 않는다. 구성을 다시 돌리지 않는 쿡 빌드에서 어떻게 되는지는 확인하지 못했다.

**How to apply:** `tr -c '[:print:]' '\n' < 파일 | grep 이름`으로 BP와 외부 액터를 둘 다 보고 `ls --time-style=full-iso`로 저장 순서를 비교한다. 함께 볼 것: 삼각 받침처럼 오목한 메시에 볼록 충돌 하나를 쓰면 다리 사이까지 막히고, 내려놓기(`ECC_PhysicsBody`)가 그 위에 물체를 띄운다. 관련: [[construction-component-cook-check]], [[level-placement-review-checks]]
