---
name: blender-asset
description: Model a game asset in the user's live Blender via the Blender MCP and export it to UE5 (FBX + baked BC/N/ORM textures). Use whenever the task is to create, edit, texture, bake or export a 3D model/prop in Blender for this project.
---

# Blender MCP → UE5 에셋 제작

품질·예산·명명 규칙은 `docs/ArtGuide.md`가 기준이다. 작업 전에 해당 등급(hero/interact/prop/small/module)을 정한다.
헬퍼 `scripts/ue5kit.py`를 쓰고 bpy 보일러플레이트를 새로 쓰지 않는다. 함수 시그니처가 헷갈리면 그 파일만 Grep한다.

## 1. 로드 (세션당 1회, 키트 수정 후 재실행)
```python
import sys; p="D:/unreal/Streaming24/.claude/skills/blender-asset/scripts"
sys.path.insert(0,p) if p not in sys.path else None
import importlib, ue5kit as k; importlib.reload(k); k.setup_scene()
```
연결 오류가 날 때만 `get_addon_status`를 호출한다.

## 2. 파이프라인
1. **블록아웃.** 실측 크기로 파트를 만들고 `k.assign(part, mat)`. 다른 에셋이 있으면 `k.setup_scene(clear=True)` 대신 컬렉션으로 분리.
2. **재질.** `k.pbr(name, kind, color, color2=, rough=, scale=, wear=, grime=, edge=, axis=)`
   - kind: `wood`(axis=결 방향) `metal` `painted`(color2=드러나는 금속) `plastic` `fabric` `ceramic` `rubber` `stone`
   - `edge`: 노멀맵으로 굽는 둥근 모서리 반경(m). 소형 0.0005–0.001, 일반 0.002–0.004
   - 유리·발광 화면은 `k.flat(...)`으로 별도 슬롯(굽지 않을 파트는 별도 오브젝트로 두고 bake 대상에서 제외)
   - 텍스처를 만들거나 고칠 때는 필요한 노멀 맵도 같은 작업에서 만든다(기준: `docs/ArtGuide.md` "노멀 맵"). 스캔 노멀을 UV와 다른 좌표로 입힐 때는 방향이 틀어지므로 `campfire_props.py`의 `slopes`·`log_normal`처럼 결·둘레 방향 기울기로 다시 조합한다
3. **형태 다듬기.** `k.bevel(part, width, segments)`(실루엣 모서리), `k.subd(part, 1)`(유기적 파트), `k.shade/weighted`
4. **합치기.** `k.join(parts, "Name")` → `k.link(obj, "Name")` → `k.finalize(obj)` → `k.cull(obj)`(숨은 면 삭제)
5. **검사.** `k.stats(["Name"], budget="hero")`
6. **베이크.** `k.bake(obj, cat="hero")` → `T_<Name>_BC/_N/_ORM.png`, 재질을 `M_<Name>` 하나로 교체.
   원본은 `<Name>_src`(제외된 `_src` 컬렉션)에 보존. 수정하려면 `k.unbake("Name")` → 수정 → 다시 bake.
   GPU(OptiX) 2K 기준 15초 안팎. 첫 실행만 커널 컴파일로 1–2분.
7. **내보내기.** `k.collision_box(obj)` (복잡한 형태는 파트별로 `name="UCX_SM_Name_01"`) → `k.export("Name")`
   → `ArtSource/Export/Name/SM_Name.fbx`, `ArtSource/Blender/Name.blend`

## 3. 확인 (토큰 절약)
- 중간 확인: `look(mode="camera", shading="solid", max_size=384)`. `k.frame([obj])`로 먼저 카메라를 맞춘다.
- 재질 확인: 베이크 **후** rendered(EEVEE)로 본다. 절차 재질의 Bevel/AO 노드는 Cycles에서만 보인다.
- 근접 디테일: `look(mode="angles", target=[...], views=[...], distance=..., max_size=640)`을 에셋당 1–2회.
- 텍스처 점검: `look(image="<png 경로>", max_size=256)`. 큰 원·면이 낭비되면 cull/파트 배치를 고친다.
- 수치는 이미지 대신 `k.stats()` / `get_scene_info(query=...)`로 본다. 코드의 print는 한 줄 요약.
- 한 단계(파트 여러 개 생성 등)는 `execute_blender_code` 한 번에 묶는다. 변경이 없으면 같은 뷰를 다시 보지 않는다.

## 4. 주의
- Blender UI가 한국어라 기본 이름이 한글로 생긴다(예: `평면`). 만든 직후 바로 이름을 지정한다.
- 셰이더 노드는 이름이 아니라 `type`으로 찾는다. 노드 이름은 현지화된다.
- `_studio` 컬렉션(바닥·조명)과 `_` 접두사 오브젝트는 stats·frame·export에서 빠진다.
- 퀄리티를 올리는 지점은 형태다. 기본 도형만 쌓지 말고 bmesh 인셋/익스트루드, 회전체(스크루·스핀), 실제 홈과 나사, 케이블 같은 디테일을 넣는다.
- AI 3D 생성기(generate_3d)와 에셋 라이브러리는 사용자가 켜야 쓸 수 있다. 꺼져 있으면 직접 모델링한다.
