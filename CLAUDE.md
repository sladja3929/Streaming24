# Streaming24

UE5 1인 개발 인디 게임: 24시간 앰비언트 라이브 채널(로파이 레코드판, 모닥불 ASMR, 새 모이주기, 어항, 별 관측)을 운영하는 1인칭 채널 운영 시뮬레이션 + 인크리멘탈.
기획서: `collab/24시간 라이브 채널 게임 기획서.md` (게임 규칙·수치 질문은 여기서 확인, git 미추적).

## 기본 원칙
- 한국어로 소통. 툴 호출 사이 한 줄 진행 문장, 컨텍스트 압축 직후 재개, 리포트까지 사용자에게 보이는 모든 텍스트는 한국어 (코드 식별자·에셋 이름·로그 원문만 예외)
- Unreal Engine 5.9 C++ 프로젝트 (엔진: `C:/Epic Games/UE_5.9`). 클래스 API를 제공할 때 무조건 5.9에서 유효한지 확인하고, 구버전 방식은 쓰지 않는다
- 직접 구현 요청이 없으면 설계 의도, 시스템 관계, 클래스 책임 분리를 먼저 설명한다

## 문서
- `docs/ArtGuide.md`: 아트 방향, 에셋 품질 등급, 명명, UE 임포트 설정. 에셋을 만들거나 임포트할 때 따른다.
- `docs/AssetLicenses.md`: 외부 에셋의 출처·라이선스·쓰는 범위. 외부 에셋을 들이거나 뺄 때 같은 작업에서 고친다.
- 에셋 작업은 단계마다 스킬을 읽는다: 실물 참고·외부 에셋·스캔 찾기와 들이기 `asset-reference` → 형태 `blender-asset` → 텍스처·머티리얼·UE 임포트 `texture-material`.
- docs/에는 다른 개발자가 프로젝트를 이해·수정하는 데 필요한 문서만 둔다. 애매하면 collab/에 둔다.

## 폴더
- `ArtSource/`: 아트 원본(.blend)과 내보낸 FBX·텍스처. UE `Content/`에 바로 넣지 않고 임포트한다.
- `collab/`: 사용자와 Claude의 소통 창구로만 쓴다. 기획서·플랜·결정사항·작업 정리 md와, 서로 보여 주려고 주고받는 스크린샷·로그만 둔다. git에 올리지 않는다. 사용자가 이미지·로그를 언급하면 여기서 먼저 찾고, 사용자용 정리 문서도 여기에 만든다. 작업 산출물(스크립트, 측정 json, 확인 캡처, 미리보기 렌더)은 두지 않는다.
- `WorkData/`: 작업 파일. git에 올리지 않는다. 주제별 하위 폴더로 나누고, 새 작업은 폴더를 새로 만든다
  - `Environment/`: `tools/`(에디터용 스크립트·덤프·측정 json), `shots/`(PIE·레벨 캡처), `yard/`(마당 소품 렌더)
  - `House/`: 집·가구 미리보기 렌더와 평면도, UE 확인 캡처
  - `UI/`: UI 위젯 생성·테스트 스크립트
  - `MCP/`: Blender MCP 애드온, MCP 점검 캡처
- `.claude/skills/`: 프로젝트 스킬 / `.claude/agents/`: reviewer·developer / `.claude/hooks/`: 컨벤션 검사 훅, 에디터 종료 확인 훅
- UE 프로젝트: 저장소 루트의 `Streaming24.uproject` (UE 5.9). 모듈: `Streaming24`(게임 런타임), `Streaming24Editor`(에디터 전용, MCP 툴셋용 스크립트 라이브러리 UStreaming24*Library)
- MCP 환경: ActionPractice 5.9 설정 기준 (`.uproject` 툴세트 플러그인, `Config/DefaultEditorPerProjectUserSettings.ini` 자동 시작, `Content/Python/ap_toolset` 프로젝트 툴세트)

## 빌드
- 빌드는 반드시 아래 한 가지 형태로만 실행한다 (git bash 기준, 경로/인자 변형 금지 — 권한 프롬프트 난립 방지)
  `"C:/Epic Games/UE_5.9/Engine/Build/BatchFiles/Build.bat" Streaming24Editor Win64 Development "D:/unreal/Streaming24/Streaming24.uproject" -waitmutex`
- cmd.exe 래퍼, 백슬래시 경로, UnrealBuildTool.exe 직접 호출 등 다른 형태로 조합하지 않는다
- 에디터가 켜져 있으면 빌드 전에 ap_toolset `EditorSessionTools.request_editor_close`로 직접 끈다. 내 변경은 먼저 저장한다
  - 툴이 거부하면(내가 만들지 않은 미저장 변경, 실행 중인 PIE) 끄지 않고, 돌려받은 패키지 목록을 보여 주며 사용자에게 저장·종료를 요청한다. 사용자가 닫았다고 하면 재확인 없이 바로 빌드
  - `own_unsaved_packages`에는 이 세션이 직접 바꿨고 버려도 되는 패키지만 적는다. 누가 바꿨는지 확실하지 않으면 적지 않는다
  - 이 툴을 거치지 않은 종료 명령(taskkill·Stop-Process·에디터 작업 TaskStop·스크립트의 quit_editor)은 `.claude/hooks/editor-close-guard.js`가 막는다. 막히면 우회하지 않는다
- 함수 본문만 바뀐 경우 에디터가 켜져 있으면 MCP Live Coding으로 반영 가능. 이 경우 다음 에디터 종료 시 정식 빌드로 마무리 (새 UFUNCTION·헤더 변경은 정식 빌드 필수)
- 빌드 후 에디터는 내가 MCP로 할 작업이 남아 있을 때만 직접 실행한다. 확인할 것이 없거나 사용자 작업(PIE 확인 등)만 남으면 켜지 않는다
- 에디터는 창으로 띄운다. 창 없는 실행(`-RenderOffScreen`)은 쓰지 않는다 (PIE 화면 크기가 달라져 성능 수치를 비교할 수 없고, 떠 있는지 눈으로 알 수 없다)

## 작업 흐름 (구현 / 검수)
- 구현은 메인 세션이 직접 하고, 완료 후 reviewer 서브에이전트로 검수한다
- reviewer 프롬프트에는 플랜 범위(목표·제외 항목), 변경 파일 목록, 빌드 결과만 넣는다. 구현 의도 해명은 넣지 않는다 (검수 독립성)
- reviewer를 호출할 때마다 Agent 인자로 모델과 노력을 직접 지정하고, 고른 모델과 이유를 한 줄로 알린다. 기본은 `model: sonnet`, `effort: high`. 아래 중 하나라도 해당하면 `model: opus`, `effort: medium`. 변경량이 많다는 이유만으로는 올리지 않는다
  - 저장 데이터 구조·버전 변환, 오프라인 진행·수면처럼 시간을 건너뛰는 정산
  - 여러 시스템이 같은 상태를 함께 바꾸거나 갱신 순서에 의존하는 변경 (시계·방송·재화·구매 등)
  - 이후 단계가 의존할 핵심 클래스 구조나 인터페이스를 새로 정하는 변경
  - 비동기·스레드, 직접 관리하는 객체 수명
  - Critical 수정 후 재검수, 원인이 불확실한 버그 수정
- reviewer 피드백은 메인 세션이 판단해 직접 반영하고, Critical 수정 후 필요 시 재검수
- developer 서브에이전트는 설계가 확정된 기계적 대량 변경이나 메인 컨텍스트 보호가 필요한 작업에만 위임
- 커밋은 사용자가 요청할 때만 하고, 커밋 시 push까지 함께 한다. 커밋에 넣을 에셋은 "LFS 용량 관리"를 따른다. 커밋 메시지에 Co-Authored-By 줄은 넣지 않는다
- 커밋 메시지는 제목 + 빈 줄 + 본문. 제목은 변경사항만 간결하게, 상세는 본문에 "- " 글머리표로
- 출력 크기를 모르는 조회는 건수·파일 목록부터 보고 필요한 부분만 읽는다: 소스 검색은 Grep 툴(files_with_matches → head_limit 지정 content), 로그는 grep -c로 건수 확인 후 필요한 구간만 읽거나 python으로 집계

## LFS 용량 관리
GitHub LFS 비용을 계정 전체 월 $1 이하로 유지한다(모든 저장소 합계 약 24GiB가 상한). 한 번 push한 용량은 지우거나 이력을 고쳐도 줄지 않는다.
- **평소 커밋에 넣는 것:** 코드·설정·문서와 `Content/`의 1MB 미만 에셋(BP, 데이터 에셋, 머티리얼, 외부 액터 등). LFS 파일 수의 절반이 넘지만 용량은 약 7%뿐이다(2026-12-27)
- **프로젝트를 끝낼 때 GitHub Releases에 최종본만 한 번 올리는 것:** `Content/`의 1MB 이상 에셋(텍스처·메시·오디오), `ArtSource/`의 `.blend`와 내보낸 PNG·FBX. 레코드판 곡도 같다. LFS에는 넣지 않는다. 그전에는 사용자가 올리라고 한 것만 올린다
- 릴리스 압축 파일은 저장소 루트 기준 경로로 묶어, 복제한 폴더에 풀면 옛 버전을 덮어쓰게 한다. `origin`이 공개 저장소라 `.gitignore`의 Fab 에셋은 넣지 않는다(목록: `docs/AssetLicenses.md`)
- 이미 추적 중인 큰 파일을 고쳤을 때도 같다. 스테이징하지 않고 작업 폴더의 변경으로 남겨 둔다. `git add -A`·`git commit -a`를 쓰지 않고 파일을 골라 스테이징한다
- 내용이 바뀌지 않았는데 다시 저장되거나 다시 임포트된 uasset은 크기와 상관없이 커밋에 넣지 않는다
- 커밋 전에 스테이징한 LFS 합계를 확인하고, 50MiB를 넘으면 목록을 보여 주고 확인받는다. 커밋 보고에는 미뤄 둔 큰 파일의 개수와 합계 크기를 적는다
- 미뤄 둔 파일은 작업 폴더에만 있다. stash·reset·checkout·restore·clean으로 덮거나 지우지 않는다. 새 worktree와 복제본에는 이 파일들이 없거나 옛 버전이다

## Compact Instructions (압축 요약에 남길 것)
- 사용자 결정·피드백·금지 지시는 원래 표현 그대로, 현재 작업 목표·플랜 범위(제외 항목 포함)·남은 단계
- 변경한 파일·에셋 경로와 변경 요지, 빌드·검증·reviewer 결과
- 이후 작업에 쓰는 확인 값(MCP로 읽은 프로퍼티 값 등)과 측정·로그 분석의 결론 수치
- 열려 있는 상태: 실행 중인 에디터·Blender·PIE·백그라운드 작업, TEMP_ 백업 에셋, 커밋하지 않은 변경
- 버릴 것: 도구 원문 출력(describe 결과, 로그·grep 원문), 이미 해결된 시행착오의 세부 과정

## 최적화·그래픽 설정
- 에셋·레벨·머티리얼·코드를 만들거나 바꿀 때 항상 그래픽 단계와 저사양을 함께 고려한다. 낮음 단계에서 저사양 PC도 원활히 돌아가야 한다
- Nanite·LOD·그래픽 단계 값·식생·조명 비용을 바꾸거나 성능을 재거나 새 메시·식생·이펙트·레벨을 들이기 전에 `graphics-optimization` 스킬을 읽는다 (지금 걸려 있는 설정과 이유, 측정 도구, 화면 확인 절차, 겪은 함정)
- 성능 측정(GPU 시간·VRAM·프레임)은 사용자가 직접 요청했거나, 유리 그래픽 변경·기후 변경 수준으로 영향이 큰 대규모 개편일 때만 한다. 그 밖의 3D·에셋 작업에서는 재지 않는다. 품질 단계별 고려(LOD·컬 거리·낮음·중간·높음 단계별 값)는 측정 여부와 상관없이 3D 작업마다 항상 한다
- 화면이 달라지는 설정은 바꾸기 전 상태를 먼저 찍은 뒤 바꾼다(측정 대상이면 재기도 한다). 화면 비교는 세 단계(낮음·중간·높음) 모두, 축소본이 아니라 원본 확대와 대상 바로 앞 근접 캡처로 한다
- 잎(마스크 재질)이 든 식생은 Nanite로 그리지 않는다(`Main` 레벨 World Settings의 Nanite Allow Masked Materials 끔). 전역 `r.Nanite.AllowMaskedMaterials`는 건드리지 않는다
- 기준과 수치는 `docs/ArtGuide.md` "최적화와 그래픽 설정"(LOD·Nanite, 인스턴싱, 컬 거리, 밀도 조절, 텍스처 스트리밍). 팩 에셋에 들어 있는 설정에 더해 직접 넣을 수 있는 것은 넣는다
- 단계별 값은 `Config/DefaultScalability.ini`, 배경 텍스처의 단계별 최대 크기는 `Config/DefaultDeviceProfiles.ini`(텍스처 그룹). 무거운 기능을 새로 넣으면 낮은 단계에서 끄거나 줄이는 값을 같은 작업에서 추가한다
- 마켓 팩은 쓰는 에셋만 `Content/Environment/` 등 프로젝트 폴더로 옮기고 팩 폴더는 지운다

## 디버그 패널 (F2)
- 플레이 중 F2로 여닫는다. 구현은 `Source/Streaming24/Debug/StreamDebugPanel.cpp` (Shipping 빌드 제외)
- 탭으로 나뉘고, 닫았다 열어도 보던 탭을 유지한다. 켜 둔 강제 값은 상태 줄에 "강제 중"으로 나온다
  - 열면 커서로 패널을 누르고, 게임 화면을 한 번 누르면 패널이 닫히며 시점 조작으로 돌아간다
  - 일반: 돈 추가, 지금 정산(구독자 추이는 그대로), 대출(다음 0시를 상환일로, 연체한 채 상환, 마지막 상환. 콘솔 `Stream.Loan`), 시각 이동(깨어 있은 시간은 늘지 않음), 배속·정지, 수면(바로 잠들기, 깨어 있은 시간 지정, 상한 수면 끄기), 기후·계절 강제, 구름량, 비·눈 강도(모닥불이 비에 젖는 속도에도 반영), 젖음, 눈 덮임, 방송 모두 켜기·끄기, 휴대 화면 수, 임무(튜토리얼부터·건너뛰고 새로 시작, 지금 묶음 넘기기), 임무 예시(임무 목록과 조작 강조의 모습만 확인. 실제 진행은 바꾸지 않음)
  - 채널마다 하나(레벨의 스테이션에서 자동 생성): 개설(시작 장비 세트까지 산 것으로 기록. 콘솔 `Stream.Channel <ID> Open`), 방송 켜기·끄기, 재고 추가, 성장(구독자 추가, 초반 유입 끝내기, 신선도), 구독자 추이(PC 방송 탭의 안내와 채널 분석 그래프 확인용. 지난 날들의 기록을 다시 만듦), 채팅 속도(시청자 수 강제. 콘솔 `Stream.Chat.ViewersOverride`, -1이면 해제), 폐쇄(지금 폐쇄. 개설 버튼으로 다시 열기. 재고·꾸미기·불·레코드처럼 장비를 바꾸는 줄은 채널을 열지 않아도 세트가 있으면 쓸 수 있음. 콘솔 `Stream.Channel <ID> Close`), 클립 이벤트 강제 발생(콘솔 `Stream.ClipEvent`, `Stream.Clip`), 채널 고유의 상태와 모습(모닥불 붙이기·끄기, 비에 젖음, 연료·화로, 레코드 재생·판)
  - 소품(임시): 아직 구현하지 않은 채널(어항·망원경·모이통)의 소품 단계 전환, 망원경 카메라의 방송 중 표시 켜기·끄기. 레벨의 `ChannelPropPreview_*` 액터(`Source/Streaming24/Debug/ChannelPropPreview.*`)가 있을 때만 나온다. 에디터·PIE 전용이라 패키지 빌드에서는 보이지 않고, 구매 기록·저장과 연결되어 있지 않다. 채널을 구현하면 그 채널의 액터를 지우고, 셋 다 없어지면 클래스와 탭도 지운다
  - 그래픽: 그래픽 단계, 프레임 제한, 상태 표시(기본 꺼짐, 콘솔 `Stream.DebugOverlay`)·FPS
- 에디터를 켤 때마다 그래픽 중간 / 60fps 제한으로 시작한다(임시 기본값, `Source/Streaming24Editor/Private/Streaming24Editor.cpp`). 저장된 에디터 품질 설정보다 우선한다
- 에디터에서 플레이하면 튜토리얼을 건너뛴 상태로 시작한다. 튜토리얼부터 보려면 PIE 전에 콘솔 `Stream.StartWithTutorial 1`을 넣는다
- 디버그로 조작할 값이 있는 시스템을 새로 만들면 같은 작업에서 패널의 맞는 탭에 줄을 추가한다 (`SStreamDebugPanel`의 `MakeGeneralTab`·`MakeChannelTab`·`MakeGraphicsTab`). 강제 값이면 `GetForcedText` 목록에도 넣는다

## MCP 에셋 편집 주의사항
- unreal-mcp 툴로 에셋·BP·레벨을 편집하거나 에디터·PIE를 다루기 전에 `unreal-mcp` 스킬(공통 규칙과 함정 원본)을 읽는다
- BP 기본값(CDO·컴포넌트 템플릿)은 ap_toolset BlueprintDefaultsTools.set_blueprint_defaults로만 수정한다. ObjectToolset.SetProperties·ResetProperties를 BP CDO·컴포넌트·배치 인스턴스에 쓰지 않는다 (이유·복구 절차는 스킬 "BP 기본값" 항목)

## 코드 컨벤션
(Source/ 하위 .h/.cpp는 PostToolUse 훅이 주석 공백 자동 수정, Allman·제어문 빈 줄 위반 보고)
- 중괄호는 Allman 스타일
- 주석은 //와 텍스트를 붙인다 -> "//주석 내용"
- 긴 설명이 필요 없는 주석은 문장으로 끝맺지 말고 명사형으로 작성
- if / for / while / switch 문 전후로 빈 줄 한 줄
- UPROPERTY 포인터 멤버는 로우 포인터 대신 TObjectPtr 등 언리얼 제공 포인터를 상황에 맞게 사용
- 멤버 변수는 웬만하면 생성자가 아닌 헤더 선언에서 초기화
- cpp가 길어 구역을 나눌 때는 #pragma region 사용
- cpp는 생성자+초기화 함수를 맨 위, 소멸자+종료 함수를 맨 끝에 배치 (#pragma region 사용 X)
- 헤더의 클래스 선언 형식:

```cpp
class MyClass
{
public:
#pragma region "Public Variables"
#pragma endregion

#pragma region "Public Functions"
#pragma endregion

protected:
#pragma region "Protected Variables"
#pragma endregion

#pragma region "Protected Functions"
#pragma endregion

private:
#pragma region "Private Variables"
#pragma endregion

#pragma region "Private Functions"
#pragma endregion
}
```

- cpp 파일을 만들 때 추가:

```cpp
#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
    DEFINE_LOG_CATEGORY_STATIC(Log현재클래스이름, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(Log현재클래스이름, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif
```
