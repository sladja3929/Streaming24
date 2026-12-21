#UE 프로젝트 생성 시 적용할 템플릿

ActionPractice에서 가져온 에디터 MCP 작업 환경. .uproject를 만든 뒤 아래 순서로 적용하고, 끝나면 이 폴더는 지워도 된다.
프로젝트 이름은 Streaming24 (D:/unreal/Streaming24/Streaming24.uproject). 마법사로 임시 하위 폴더에 만든 뒤 파일을 루트로 옮긴다.

##1. .uproject 플러그인
-`uproject-plugins.json`의 항목을 .uproject `Plugins` 배열에 추가
  -ModelContextProtocol: 엔진 내장 MCP 서버(포트 8000, 루트 .mcp.json의 unreal-mcp가 접속)
  -나머지 *Toolset(s): MCP에 노출되는 엔진 툴세트. 안 쓰는 것은 빼도 된다
-PythonScriptPlugin은 ModelContextProtocol이 의존해 자동으로 켜진다. 안 켜지면 직접 추가

##2. Config
-`Config/DefaultEditorPerProjectUserSettings.ini`의 내용을 프로젝트 같은 파일에 합친다 (에디터 시작 시 MCP 서버 자동 시작)

##3. 프로젝트 툴세트 (Python)
-`Content/Python/`을 프로젝트 `Content/Python/`으로 복사. init_unreal.py가 에디터 시작 시 ap_toolset을 등록한다
-C++ 라이브러리가 없어도 Python 전용 툴(BlueprintDefaultsTools, AssetMaintenanceTools, AudioTools, RetargetTools, ProjectToolsetAdminTools.describe_tools_compact 등)은 바로 동작한다
-아래 C++ 라이브러리를 쓰는 툴(StateTree 편집·컴파일, 몽타주 일부, 랜드스케이프, 폰트 생성)은 4번 적용 전까지 호출 시 오류를 낸다

##4. 에디터 모듈 C++ 라이브러리 (선택)
-`Source/EditorModule/`을 `Source/Streaming24Editor/`로 옮기고 이름을 바꾼다
  -파일·클래스: ActionPractice* → Streaming24* (UActionPracticeEditorScriptLibrary 등)
  -API 매크로: ACTIONPRACTICEEDITOR_API → STREAMING24EDITOR_API
  -Build.cs: 클래스명 변경, PrivateDependencyModuleNames의 "ActionPractice"를 "Streaming24"로 (게임 모듈 의존이 없으면 삭제), GameplayTags·StateTree 등 안 쓰는 의존성은 정리
  -모듈 클래스(FStreaming24EditorModule: IModuleInterface, IMPLEMENT_MODULE)는 새로 작성. ActionPractice의 디테일 패널 커스터마이제이션은 게임 전용이라 가져오지 않았다
  -.uproject Modules에 `{ "Name": "Streaming24Editor", "Type": "Editor", "LoadingPhase": "PostEngineInit" }` 추가, Editor.Target.cs ExtraModuleNames에 추가
-Python 쪽 `getattr(unreal, 'ActionPractice...Library')`와 오류 메시지·docstring의 ActionPractice도 같이 바꾼다 (`grep -rn ActionPractice Content/Python`)

##5. 마무리
-.claude/settings.local.json permissions에 빌드 명령 한 줄을 허용으로 추가
