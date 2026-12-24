---
name: blender-asset
description: Blender로 3D 모델의 형태를 만들어 UE5용 FBX로 내보내는 절차와 도구(ue5kit). 소품·장비·건축 조각의 모델링, 스캔 메시 가공, 숨은 면 삭제, UV, 충돌, 내보내기를 할 때 먼저 읽는다. 재질·텍스처·베이크·UE 임포트는 texture-material 스킬, 실물 참고와 외부 에셋은 asset-reference 스킬.
---

# Blender 모델링 → UE5 내보내기

품질·예산·명명 규칙은 `docs/ArtGuide.md`가 기준이다. 작업 전에 해당 등급(hero/interact/prop/small/module)을 정한다.
헬퍼 `scripts/ue5kit.py`를 쓰고 bpy 보일러플레이트를 새로 쓰지 않는다. 함수 시그니처가 헷갈리면 그 파일만 Grep한다.

실제 물건이 있는 것은 모델링 전에 `asset-reference` 스킬 1번(실물 참고)부터 한다.

## 1. 실행 방법
| 방법 | 쓸 때 |
|---|---|
| **헤드리스 스크립트** `ArtSource/Blender/scripts/<주제>_props.py` | 기본. 같은 물건을 단계별로 여러 개 만들거나 다시 굽게 될 것. 스크립트가 git에 남아 수치만 고쳐 다시 만들 수 있다 |
| **Blender MCP** (`execute_blender_code`, `look`) | 형태를 눈으로 보며 잡을 때, 하나만 만드는 소품. 연결돼 있지 않으면 헤드리스로 한다 |

헤드리스:
```
"C:/Program Files/Blender Foundation/Blender 4.5/blender.exe" -b --python <스크립트> -- <대상>
```
- 시스템 `python`은 응답하지 않는 껍데기다. 파이썬이 필요하면 Blender의 것을 쓴다
- 대상을 인자로 받아 하나만 다시 구울 수 있게 만든다. 화로 하나 굽는 데 약 40초다. 1분이 넘으면 백그라운드로 돌린다
- 두 개를 동시에 굽지 않는다(GPU 하나를 나눠 쓴다)
- 구조는 `campfire_props.py`를 따른다: 재질 함수 → 형태 함수 → 대상별 `make_*` → 인자로 고른 것만 실행. 새 스크립트의 머리:
```python
import sys
import bpy

for skill in ("blender-asset", "texture-material"):
    sys.path.insert(0, f"D:/unreal/Streaming24/.claude/skills/{skill}/scripts")

import ue5kit as k
import matkit as mk

want = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
k.setup_scene(clear=True)                #시작 장면의 큐브까지 지움. 대상마다 다시 부름
```

MCP(세션당 1회, 키트 수정 후 재실행):
```python
import sys; p="D:/unreal/Streaming24/.claude/skills/blender-asset/scripts"
sys.path.insert(0,p) if p not in sys.path else None
import importlib, ue5kit as k; importlib.reload(k); k.setup_scene()
```
연결 오류가 날 때만 `get_addon_status`를 호출한다.

## 2. 순서
1. **블록아웃.** 실측 크기로 파트를 만든다. 다른 에셋이 있으면 `k.setup_scene(clear=True)` 대신 컬렉션으로 분리
   - 회전체(링, 플래터, 테두리)는 `k.lathe(name, [(r, z), ...], mat, segs)`. 세그먼트 수는 ArtGuide "형태"
2. **형태 다듬기.** `k.bevel(part, width, segments)`(실루엣 모서리), `k.subd(part, 1)`(유기적 파트), `k.shade/weighted`
3. **재질.** `k.assign(part, mat)`. 만드는 법은 `texture-material` 스킬
4. **합치기.** `k.join(parts, "Name")` → `k.link(obj, "Name")` → `k.finalize(obj)` → `k.cull(obj)`(숨은 면 삭제)
   - 매달린 물체(천장등, 걸이형 모이통)는 `k.cull(obj, ground=False)`. 기본값은 맨 아래 면을 바닥에 닿은 면으로 보고 지운다
5. **검사.** `k.stats(["Name"], budget="hero")`
6. **베이크.** `k.bake(obj, cat="hero")`. 조각 간격, 여러 메시가 한 장을 나눠 쓰는 경우, 마스크는 `texture-material` 스킬 4번
7. **내보내기.** `k.export("Name")`
   → `ArtSource/Export/Name/SM_Name.fbx`, `ArtSource/Blender/Name.blend`
   - 충돌은 UE에서 넣는다(`import_mesh`의 `collision=`). `k.collision_box`로 만든 `UCX_` 충돌은 FBX에는 들어가지만 지금 임포트 경로에서는 메시에 붙지 않는다(2026-12-24 확인)
   - 여러 메시가 텍스처 한 벌을 나눠 쓰거나 유리 덮개처럼 따로 들일 파트가 있으면 `k.export_objs([obj], path)`로 하나씩 내보낸다. 이름은 직접 `SM_`으로 붙이고, `.blend`는 따로 저장한다
   - 게임에서 다른 물건을 얹을 자리는 `k.ue_transform(M)`으로 UE 값(cm, 쿼터니언)으로 바꿔 JSON에 적고 C++ 데이터에 넣는다
8. **UE로 들이기.** `texture-material` 스킬 5번

## 3. 스캔 메시를 쓸 때
돌처럼 손으로 만들면 어색한 형태는 스캔 메시를 재료로 쓴다(`k.import_scan_mesh(폴더)`. 받는 법은 `asset-reference` 스킬).
- **이음매 용접이 먼저다.** glTF는 UV 이음매마다 정점이 갈라져 있어, 그대로 면을 줄이면 이음매가 벌어져 검은 실금이 생긴다. `import_scan_mesh`가 처리한다
- **UV를 새로 펼치지 않는다.** 스캔의 원래 조각을 `UVMap` 층에 배율만 바꿔 배치하고 `k.bake(..., keep_uv=True)`로 굽는다. 자동으로 다시 펼치면 조각이 수백 개로 잘려 텍스처가 버려지고 이음매가 늘어난다(`campfire_props.py`의 `pit_unwrap`)
- 묻히거나 서로 가린 면은 지운 뒤에 배치해야 텍스처 공간이 남는다(`drop_hidden`)
- 몇 개뿐인 스캔을 여럿 놓을 때는 회전·비균일 배율로 바꾸고, 같은 돌의 같은 면이 나란히 보이지 않게 한다. 색도 돌마다 조금씩 다르게(`tint_all`)

## 4. 확인
- 헤드리스: `k.shot([obj], png, direction=, pad=)`. **게임 카메라와 같은 방향**으로도 한 장 찍는다. 위에서 본 그림만으로는 방송 화면에서 가려지는 것을 모른다
- MCP: `k.frame([obj])` → `look(mode="camera", shading="solid", max_size=384)`. 근접 디테일은 `look(mode="angles", target=[...], views=[...], distance=..., max_size=640)`을 에셋당 1–2회
- 수치는 이미지 대신 `k.stats()` / `get_scene_info(query=...)`로 본다. 코드의 print는 한 줄 요약
- 한 단계(파트 여러 개 생성 등)는 `execute_blender_code` 한 번에 묶는다. 변경이 없으면 같은 뷰를 다시 보지 않는다
- 미리보기는 뒷면 컬링이 없어 면이 빠진 곳이 안 보인다. `cull` 뒤에는 UE에서 여러 방향으로 확인한다

## 5. 주의
- Blender UI가 한국어라 기본 이름이 한글로 생긴다(예: `평면`). 만든 직후 바로 이름을 지정한다
- 셰이더 노드는 이름이 아니라 `type`으로 찾는다. 노드 이름은 현지화된다
- `_studio` 컬렉션(바닥·조명)과 `_` 접두사 오브젝트는 stats·frame·export에서 빠진다
- 퀄리티를 올리는 지점은 형태다. 기본 도형만 쌓지 말고 bmesh 인셋/익스트루드, 회전체, 실제 홈과 나사, 케이블 같은 디테일을 넣는다
- 난수로 흩뿌리는 형태는 시드를 고정한다. 다시 구웠을 때 배치가 바뀌면 C++에 넣은 자리 값과 어긋난다
- 키트 함수를 고치면 그 키트를 쓰는 스크립트 하나를 임시 폴더로 다시 구워 앞뒤 결과를 비교한다
- AI 3D 생성기(generate_3d)와 에셋 라이브러리는 사용자가 켜야 쓸 수 있다. 꺼져 있으면 직접 모델링한다
