---
name: construction-component-cook-check
description: OnConstruction에서 NewObject로 만든 컴포넌트는 패키지에 저장되지 않아, PIE에서는 보여도 쿡 빌드에서는 사라짐
metadata:
  type: project
---

2026-12-28 `AChannelPropPreview` 검수: OnConstruction에서 `NewObject` 뒤에 `CreationMethod = UserConstructionScript`를 넣은 컴포넌트는 `BlueprintCreatedComponents`에 들지 않아 외부 액터 파일에 SceneRoot만 저장됐다.

**Why:** PIE는 `PPF_DuplicateForPIE`가 OwnedComponents를 모두 복제하고, 에디터·`-game`은 구성을 다시 돌려 정상으로 보인다. 쿡 빌드는 `RequiresCookedData`라 배치 액터의 OnConstruction을 부르지 않는다.

**How to apply:** 런타임에 컴포넌트를 만드는 배치 액터는 uasset의 name table에 컴포넌트 클래스가 있는지 확인한다(`grep -a -o StaticMeshComponent`). `Main`은 World Partition이라 `bIsEditorOnlyActor`만 켜면 PIE에서도 빠지므로 해결책으로 그대로 권하지 않는다. 관련: [[level-placement-review-checks]]
