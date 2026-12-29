---
name: texture-group-review-checks
description: 텍스처 그룹(단계별 최대 크기) 변경 검수 때 확인할 것 - 분류 누락, git에 남지 않는 lod_group, 높음 단계 상한, 낮음의 타일링 텍스처
metadata:
  type: project
---

- 분류 누락은 `grep -a -l TEXTUREGROUP_Project0 -r Content`와 `find Content -name "T_*.uasset"`의 차집합으로 에디터 없이 뽑는다. 2026-12-30에는 512px 가구와 집 문·금속·타일·테두리가 빠져 있었다
- LODGroup은 uasset 안에만 있다. 1MB 이상(LFS 규칙상 미커밋)과 `.gitignore`의 Fab 텍스처는 git에 남지 않으므로 적용 스크립트가 추적되는 곳에 있는지 본다
- `MaxLODSize`를 High와 같게 두면 높음·시네마틱·패키지도 줄어든다. ArtGuide의 "높은 단계의 품질은 그대로"와 어긋나는지 본다
- 타일링 4K(나무껍질 등)를 낮음 256으로 내리면 근접에서 얼룩으로 뭉갠다. 근접 캡처 `close_0_*` 원본을 본다
- 엔진 동작(5.9): `r.TextureGroup.QualityLevel`은 Scalability 플래그가 없고, 스트리머가 매 갱신마다 다시 계산한다. 재임포트는 기존 LODGroup을 보존한다. 관련: [[scalability-review-checks]]

**Why:** 2026-12-30 배경 텍스처 그룹 검수에서 확인.
**How to apply:** `Config/DefaultDeviceProfiles.ini`나 텍스처 LODGroup이 바뀐 검수 때.

추가(2026-12-30, 방송 카메라 앵글 분류 검수)
- 분류 누락은 T_ 접두 전체를 크기순으로 뽑으면 바로 보인다. 이날은 Nature의 T_Moss(바위·가지 재질이 씀), 가구 Armchair·Workbench가 기본 그룹이었다
- 5.9 `UGameViewportClient::Draw`는 `bDisableWorldRendering`이어도 본 화면 시점을 스트리밍에 등록한다(가려진 동안 시점이 사라진다는 가설은 틀림)
- `IStreamingManager::AddViewInformation`으로 넣은 시점은 랜드스케이프 그래스 카메라로도 쓰인다(`grass.UseStreamingManagerForCameras=1`)
- MI를 복제해 텍스처만 바꾸면 `TextureStreamingData`가 원본 텍스처 이름으로 남는다(uasset 이름표에 원본이 함께 보임). 원본 MI의 자식 인스턴스가 값 어긋남도 없다
