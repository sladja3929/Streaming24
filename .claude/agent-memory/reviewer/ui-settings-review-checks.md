---
name: ui-settings-review-checks
description: UI 테마·메뉴·사용자 설정(GameUserSettings) 검수 때 패키지 빌드에서만 드러나는 함정
metadata:
  type: project
---

- 패키지(UGameEngine::Init)는 `CreateGameUserSettings` 안의 LoadSettings, 이어서 LoadSettings를 다시, `ApplyNonResolutionSettings` 안의 ValidateSettings까지 여러 번 부른다. LoadSettings는 매번 `ScalabilityQuality`를 현재 콘솔 변수 값으로 덮고, Init 중에는 `IsInitialized()`가 false라 단계를 콘솔 변수에 적용하지 않는다. "첫 실행 기본 단계"는 멤버 값만 바꾸면 화면에 반영되지 않는다 (5.9 확인)
- `UStreamSettings`의 soft 참조를 매번 `LoadSynchronous`로 읽는 Get()은 붙잡아 두는 곳이 없으면 GC 뒤 다시 디스크에서 읽는다. 에디터는 RF_Standalone이라 재현되지 않고 `-game`·패키지에서만 나온다. AssetManager의 AlwaysCook은 쿠킹만 보장한다
- 짧은 레벨 이름의 OpenLevel은 5.9에서 AssetRegistry로 찾으므로 패키지에서도 되지만, 같은 이름의 패키지가 있으면 첫 번째가 열린다
- 테마 위젯은 SynchronizeProperties에서 색을 다시 쓴다. 코드가 색을 바꾸는 위젯은 역할이 Custom인지 uasset 이름표로 확인한다
- `EnumDisplayNameFn`이 붙은 열거형은 패키지에서도 GetDisplayNameTextByValue가 한글을 돌려준다. 지적 전에 확인

- PIE에서 SaveSettings를 부르면 단계(sg.*)는 EditorSettings.ini에, 나머지 멤버는 GameUserSettings.ini에 나뉘어 저장된다. 단계와 짝이 되는 기록(bQualityInitialized 등)을 PIE에서 켜면 `-game`에서 어긋난다. 에디터의 "독립 실행"은 GameUserSettingsINI를 따로 쓴다
- 콘솔 변수를 바꾸는 첫 실행 초기화는 GameInstance 서브시스템 Initialize가 안전한 시점이다 (LoadSettings·ApplyNonResolutionSettings 뒤, 5.9 확인)
- 알림(OnResolutionScaleChanged 등)이 "적용값이 바뀔 때"만 나가면, 다른 방식을 고른 상태에서 표시용 값(자동 배율 %)이 낡는다. 표시에 쓰는 입력(출력 크기)이 바뀌는 경로마다 알림이 나가는지 본다
- 설정 항목이 묶은 엔진 그룹의 부수 효과를 BaseScalability.ini에서 확인한다: EffectsQuality는 `r.MaterialQualityLevel`(창유리 Quality Switch)·`r.VolumetricCloud`·SSS, ShadowQuality는 `r.VolumetricFog`·`r.LightMaxDrawDistanceScale`도 바꾼다. ShadowQuality 0만 골라도 낮 실내가 햇빛 누출로 하얗게 뜬다(전체 낮음도 같음)
- UPROPERTY(Config) 값은 Set 함수의 Clamp를 거치지 않고 읽힌다
- 에디터에는 `Saved/Config/WindowsEditor`만 있어 `-game` 실행도 같은 GameUserSettings.ini를 쓴다

**Why:** 2026-12-31 UI 테마·HUD·메뉴 검수에서 확인 (이후 고쳐졌을 수 있음).
**How to apply:** 설정 항목, 데이터 에셋 접근자, 메뉴 화면이 추가될 때. 관련: [[scalability-review-checks]], [[sim-step-review-checks]]
