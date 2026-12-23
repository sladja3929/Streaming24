---
name: asset-diff-review-checks
description: 바이너리 에셋·레벨 액터 변경을 git으로 검수할 때의 함정(LFS 포인터)과 환경 작업에서 확인된 점검점
metadata:
  type: project
---

- `git show HEAD:<uasset>`는 LFS 포인터(약 129바이트)만 돌려줘 문자열 검색이 거짓 음성이 된다. `git cat-file --filters HEAD:<path>`로 읽는다
- 인계 문서가 "원문"이라 부르는 에디터 Python 스크립트는 이후 MCP로 조정한 파라미터 기본값과 어긋날 수 있다. 문서의 값 표와 스크립트 상수를 대조한다
- 커밋 안 된 여러 작업이 `Main` 외부 액터에 섞인다. 새 액터가 미커밋 C++ 클래스를 참조하는지, `__ExternalObjects__`(폴더)가 커밋 목록에 있는지 본다
- 게임 일 수(`GetDay`, 자정에 바뀜)로 밤 하늘 값(달 위상 등)을 만들면 밤중에 값이 튄다

**Why:** 2026-12-23 환경(지형·하늘) 마무리 검수에서 네 가지 모두 실제로 확인됨.
**How to apply:** 레벨·에셋 위주 검수와 시계 연동 연출 검수 때. 이전 검수 메모리는 저장소 루트 `.claude/agent-memory/reviewer/`에 있다.
