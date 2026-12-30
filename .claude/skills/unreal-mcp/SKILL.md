---
name: unreal-mcp
description: unreal-mcp(언리얼 에디터 MCP)를 쓰는 모든 작업의 공통 규칙과 함정. 에셋·BP·레벨·애님 그래프를 MCP로 편집하거나, 에디터를 실행·종료하거나, PIE·로그를 확인하거나, ap_toolset 툴을 추가·수정할 때 먼저 읽는다. 작업별 스킬의 MCP 공통 주의사항도 이 문서가 원본이다.
---

#unreal-mcp 공통 규칙과 함정

모두 ActionPractice 프로젝트에서 실제로 겪은 문제에서 나온 규칙이다(엔진 5.9 MCP 공통, 5.8 대비 변경점 포함). 작업별 절차 스킬이 생기면 그쪽을 따른다.
`Streaming24`는 이 프로젝트의 .uproject 이름이다(CLAUDE.md #빌드 참조).
BP 기본값 규칙의 핵심은 CLAUDE.md "#MCP 에셋 편집 주의사항", 이유·확인·복구 절차는 아래 "프로퍼티 편집"의 BP 기본값 항목에 있다.

##에디터 실행·종료와 빌드
-실행 전 `tasklist`로 UnrealEditor.exe가 이미 떠 있는지 확인한다. 사용자가 연 에디터가 있으면 새로 띄우지 않고 MCP 연결만 쓴다
  -중복 인스턴스가 에셋 파일을 잡아 저장이 실패한다(Windows 오류 32). MCP 포트(8000)는 먼저 뜬 인스턴스가 가져가서 수정은 원래 에디터에 들어가고 저장만 막힌다
-실행: `"C:/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe" "D:/unreal/Streaming24/Streaming24.uproject"`를 백그라운드로 띄우고 http://127.0.0.1:8000/mcp 응답을 기다린다
  -창으로 띄운다. `-RenderOffScreen`(창 없는 실행)은 MCP·PIE·캡처가 모두 되지만 쓰지 않는다(사용자 결정). PIE 화면 크기가 달라 성능 수치를 비교할 수 없고, 떠 있는지 눈으로 알 수 없어 중복 실행하기 쉽다
  -엔진에는 창을 뒤로 띄우거나 최소화로 시작하는 옵션이 없다. 최소화 상태에서는 화면을 그리지 않아 PIE 캡처·측정이 되지 않는다
-에디터 하나(MCP 포트 8000)를 여러 Claude 세션이 함께 쓴다. 내가 띄우지 않은 PIE가 돌거나 에디터가 닫히면 사용자가 아니라 다른 세션일 수 있다
  -`Saved/Logs/Streaming24.log`의 `LogModelContextProtocol: Dispatching tool` 줄(내가 보내지 않은 호출)과 세션 목록(`list_sessions` linked)으로 누가 쓰는지 확인한다
  -레벨·에셋을 편집하기 전에 그 세션에 순서를 묻고(SendMessage), 넘겨받기 전에는 에디터를 띄우거나 편집하지 않는다. 다른 세션의 PIE·에디터는 끄지 않는다
-빌드 후 에디터는 내가 MCP로 할 작업이 남았을 때만 실행한다 (CLAUDE.md #빌드)
-종료는 ap_toolset `EditorSessionTools.request_editor_close(own_unsaved_packages, quit_now)`로 직접 한다 (사용자가 이 워크스페이스에서 허락함). 내 변경을 먼저 저장하고 호출한다
  -PIE가 돌고 있거나, own_unsaved_packages에 적지 않은 미저장 패키지가 있으면 거부된다(allowed false). 이때는 끄지 않고 not_mine 목록을 보여 주며 사용자에게 요청한다
  -own_unsaved_packages에는 이 세션이 직접 바꿨고 버릴 패키지만 적는다(캡처용 임시 액터를 둔 레벨 등). 사용자가 바꿨을 수 있는 패키지는 적지 않는다
  -미저장 패키지가 하나도 없으면 호출 약 1.5초 뒤 에디터가 스스로 정상 종료한다(closing 'graceful'). 종료는 `tasklist`로 확인하고, 1분이 지나도 떠 있으면 강제 종료하지 않고 사용자에게 알린다
  -버릴 내 변경만 남았으면 closing 'needs_force'가 온다. 정상 종료는 저장 확인 창에서 멈추므로 결과의 pid로 1분 안에 `taskkill //PID <pid> //F` 한다 (표식은 1분 뒤 무효. 지났으면 툴을 다시 호출)
  -quit_now=False는 확인만 하고 표식을 남기지 않는다. 실제로 끌 때 True로 다시 호출한다
  -한계: 툴은 미저장(dirty) 패키지만 본다. 머티리얼 에디터에서 Apply하지 않은 편집처럼 패키지를 dirty로 만들지 않는 작업은 잡지 못한다. 사용자가 에셋 에디터를 열어 둔 것을 알고 있으면 needs_force로 끄지 않고 먼저 묻는다
  -툴이 허가 표식(Saved/ClaudeEditorClose.json: 시각·pid)을 남기고, PreToolUse 훅 `.claude/hooks/editor-close-guard.js`가 표식 없는 종료 명령(taskkill·Stop-Process·에디터를 띄운 작업의 TaskStop·MCP 스크립트의 quit_editor)을 막는다. 막히면 우회하지 않고 이 툴을 먼저 호출한다
  -툴이 등록되지 않은 상태(에디터가 응답하지 않음 등)면 직접 끄지 않고 사용자에게 요청한다
-Claude Code 세션이 에디터보다 먼저 시작됐으면 MCP 연결이 실패(ECONNREFUSED) 상태로 남을 수 있다. 사용자에게 재연결을 요청한다
-MCP 서버 설정은 Config/DefaultEditorPerProjectUserSettings.ini의 `[/Script/ModelContextProtocol.ModelContextProtocolSettings]` 섹션이다 (5.9에서 ModelContextProtocolEngine에서 이름이 바뀜)
-툴세트 플러그인은 .uproject에서 필요한 것만 켠다. AllToolsets는 Shell·FileSystem 같은 범용 툴까지 켜므로 false로 둔다. 새 툴세트가 필요하면 엔진 Plugins/Experimental/Toolsets에서 찾아 항목을 추가하고 에디터를 재시작한다
-로그에 "Failed to listen on port"가 나오면 다른 프로세스가 8000 포트를 잡고 있는 것이다. 점유 프로세스를 먼저 확인하고, 바꿔야 하면 `-ModelContextProtocolPort=<port>` 실행 인자나 EditorPerProjectUserSettings.ini의 ServerPortNumber로 바꾼 뒤 .mcp.json도 맞춘다
-C++ 함수 본문만 바꿨으면 에디터를 켠 채 LiveCodingToolset.CompileLiveCoding으로 반영한다. UCLASS/UFUNCTION/UPROPERTY 추가·시그니처 변경, Build.cs 변경은 에디터 종료 → 빌드 → 재실행이 필요하다. Live Coding 활성 중에는 UBT 빌드가 거부되므로, Live Coding으로만 반영한 변경은 다음 에디터 종료 때 정식 빌드로 마무리한다
-Live Coding 결과에 "data type changes may cause packaging to fail"이 나오면, 그 USTRUCT/UCLASS를 참조하는 에셋(StateTree 노드, DA 등)을 정식 빌드·재시작 전까지 편집·저장하지 않는다
  -임시 타입을 참조한 채 저장되어 재시작 후 노드가 None이 된 사례가 있다. 재시작 후 describe_state_tree에서 `<None>` 노드가 없는지 확인한다

##툴 호출
-`call_tool`은 toolset_name(예: `ap_toolset.toolsets.anim_montage.AnimMontageTools`, `EditorToolset.AssetToolset`)과 tool_name(접두사 없는 툴 이름)을 따로 넘긴다
-5.9 엔진 툴은 이름이 PascalCase, 인자가 camelCase다 (예: `EditorToolset.AssetToolset.SaveAsset(assetPath)`). 5.8의 snake_case 툴(ObjectTools.set_properties 등)은 없다. ap_toolset 툴은 snake_case 그대로다
  -툴세트 이동: SceneTools → EditorToolset.LevelToolset / ObjectTools·AssetTools·ActorTools·StaticMeshTools·SkeletalMeshTools·MaterialTools → EditorToolset.*Toolset / EditorAppToolset → EditorToolset.EditorAppToolset (execute_python의 전체 이름 기준) / ProgrammaticToolset → editor_toolset.toolsets.python_scripting.PythonScriptingTools / LogsToolset → Engine.LogSubsystem / BlueprintTools → BlueprintToolsets.BlueprintToolset(+BlueprintDslToolset) / UMGToolSet → UMGEditor.WidgetBlueprintEditorSubsystem / CaptureViewport → SceneCaptureToolset
-MCP 툴 검색 모드(bEnableToolSearch)라 클라이언트에는 list_toolsets·describe_toolsets·describe_tools·call_tool 4개만 보인다
-에디터가 slow task 중이면(첫 실행 셰이더 컴파일, 실행 중인 execute_python 등) 툴 호출이 "Not run: ... slow task"로 거부된다. 변경 없이 거부되므로 끝난 뒤 다시 호출한다. execute_python 실행 중에 다른 MCP 호출을 병렬로 보내지 않는다
-툴세트·인자 확인은 list_toolsets·describe_toolsets 대신 `ProjectToolsetAdminTools.describe_tools_compact`로 한다 (5.8 describe_toolset 1회 평균 1.2만 자, 최대 5만 자로 세션 토큰의 가장 큰 단일 원인이었음)
  -toolset_name·tool_names 둘 다 필수다(안 넘기면 스키마 오류). toolset_name='', tool_names='' → 툴세트 이름·툴 개수 목록 / toolset_name + tool_names='' → 툴별 한 줄 시그니처(`*` 필수 인자) / tool_names="a,b" 추가 → 해당 툴의 전체 설명·스키마만
  -엔진 툴세트(editor_toolset.*, EditorAppToolset 등)도 조회된다. 시그니처로 부족한 툴만 tool_names로 상세 조회한다
  -같은 세션에서 이미 조회한 툴세트·툴은 다시 조회하지 않고 앞선 결과를 쓴다 (컨텍스트 압축 뒤 내용이 사라졌을 때만 다시 조회)
  -없는 툴세트·툴 이름은 오류(ValueError)로 후보 목록을 돌려준다
  -describe_tools_compact가 등록되지 않은 상태면 먼저 reload_project_toolsets를 호출한다. 그래도 쓸 수 없으면 describe_tools(tool_names 배열)로 필요한 툴만 본다
  -엔진 툴세트(NiagaraToolset 등)가 목록에 없으면 reload_project_toolsets(ap_toolset 전용)가 아니라 에디터 콘솔 `ModelContextProtocol.RefreshTools`로 다시 등록한다. 그래도 없으면 .uproject에서 해당 툴세트 플러그인이 켜져 있는지 확인한다
-같은 에셋을 바꾸거나 앞 결과에 의존하는 수정 호출은 순서대로 하나씩 실행한다. MCP 호출은 완료 순서가 뒤바뀔 수 있어 병렬 호출은 서로 독립된 조회·작업에만 쓴다
-일부 툴은 예외 없이 실패한다(false·빈 결과 반환, 저장 건너뜀 등). 수정 호출 뒤에는 반환값을 확인하고, 중요한 변경은 다시 읽어 검증한다
-스키마상 필수인 인자는 기본값이 있어 보여도 넘긴다
  -ap_toolset 툴에서 기본값이 빈 문자열('')인 인자
-자주 틀리는 인자 형식: ObjectToolset.GetProperties(instance, properties 배열 → 결과는 JSON 문자열), ObjectToolset.SetProperties(instance, values JSON 문자열), AssetToolset.SaveAsset(assetPath 하나, 반환값 없음), UpdateMetadataTags의 setTags 원소는 {key, value}
-여러 툴 호출은 `editor_toolset.toolsets.python_scripting.PythonScriptingTools.execute_python`으로 묶어 왕복을 줄인다. 세션에서 처음 쓸 때 read_me를 한 번 읽는다
  -script 인자는 `{"language": "Python", "content": "..."}` 객체다 (문자열을 넘기면 CodeBlock 변환 오류)
  -스크립트 안에서 `await call_tool('EditorToolset.AssetToolset.IsDirty', assetPath=p)`처럼 전체 툴 이름과 키워드 인자로 부른다. 마지막 식의 값이 결과로 돌아오고 print는 LogPython 로그로 간다
  -import는 최상위에서만, time.sleep 대신 `await asyncio.sleep`. 루프 안에서는 `await asyncio.sleep(0)`으로 에디터에 양보한다
  -call_tool 실패는 예외로 올라와 try/except로 잡힌다 (5.8 execute_tool_script와 다름)
  -이미지 같은 큰 결과는 스크립트 안에서 파일로 저장하고 경로·요약만 반환한다
-대량 에셋 로드 금지: 처음 여는 메시는 스태틱 메시·거리장 빌드가 동기로 돌아 에디터를 수 분~수십 분 막는다. 호출을 중단해도 에디터 쪽 스크립트는 끝까지 실행된다
  -조사는 실제로 쓸 에셋 몇 개만 소량씩 한다. 대량 조회가 필요하면 사용자에게 먼저 확인한다
  -진행 상황은 `Saved/Logs/Streaming24.log`의 `Built static mesh [N s]` 줄로 확인한다

##프로퍼티 편집
-BP 기본값(CDO·컴포넌트 템플릿)은 BlueprintDefaultsTools.set_blueprint_defaults로만 바꾼다 (레벨 배치 인스턴스 전파 + BP·액터 패키지 저장). 결과를 검증할 때는 배치 인스턴스 값까지 확인한 뒤 결론을 낸다
  -ObjectToolset.SetProperties로 BP CDO·컴포넌트 템플릿을 직접 바꾸지 않는다. 열린 레벨의 배치 인스턴스에 전파되지 않아 PIE에 반영 안 되고, 이 상태로 레벨을 저장하면 이전 값이 인스턴스 오버라이드로 굳는다
  -ObjectToolset.ResetProperties를 BP 인스턴스·컴포넌트에 쓰지 않는다. BP 값이 아닌 네이티브 클래스 기본값으로 되돌린다 (인스턴스를 BP 값으로 맞출 때는 sync_blueprint_instances)
  -EditDefaultsOnly 프로퍼티도 배치 인스턴스까지 전파된다. 인스턴스에서는 set_editor_property가 거부되므로("cannot be edited on instances") 툴이 C++ `UStreaming24EditorScriptLibrary::CopyPropertyValue`로 템플릿 값을 복사한다. 인스턴스 서브오브젝트를 담은 프로퍼티는 복사하지 않고 failed_instances로 돌려준다. 이 함수가 없다는 오류가 나오면 Streaming24Editor 모듈을 빌드하고 에디터를 다시 띄운다
  -BP 값을 바꿨는데 PIE 동작이 그대로면 check_blueprint_instances로 배치 인스턴스 값부터 확인한다. 결과의 unloaded_map_references(로드 안 된 맵)는 해당 맵을 열었을 때 다시 확인한다
  -결과의 failed_instances·kept_overrides가 비어 있지 않거나 호출이 중간에 실패하면 check_blueprint_instances → sync_blueprint_instances(force=True)로 복구한다 (재호출은 이전 값이 이미 바뀌어 전파 안 됨)
-배열: 크기 변경과 기존 원소 변경을 한 호출에 넣으면 "ArrayAdd/ArrayRemove: elements changed alongside the size change"로 거부된다 (5.9에서도 동일함을 확인)
  -늘릴 때: GetProperties로 읽은 기존 원소를 그대로 둔 채 새 원소만 붙인다. 기존 원소도 바꿔야 하면 같은 크기로 먼저 바꾼 뒤, 다시 읽은 값에 새 원소를 붙인다
  -줄이거나 통째로 바꿀 때: 빈 배열로 한 번 설정한 뒤 새 배열을 설정한다
  -빈 배열에 원소를 처음 채우는 것은 한 번에 된다
-ActorToolset.SetActorTransform(actor={refPath}, translation, rotation, scale): 5.9에서는 넘기지 않은 항목이 현재 값을 유지함을 확인했다 (5.8에서는 0으로 초기화됐음). 확인은 GetActorTransform
-BP가 실제로 쓰는 에셋(Niagara, 머티리얼 등)은 컴포넌트 프로퍼티를 MCP로 읽어 확정한 뒤 수정한다. 바이너리 문자열 grep은 후보 탐색용이다 (쓰지 않는 에셋을 고친 사례)
-BP에 새 SceneComponent를 추가해 기존 컴포넌트를 그 아래로 옮길 때는 Mobility를 먼저 맞춘다. Static 자식은 Movable 부모에 부착이 거부되어 배치 인스턴스에서 월드 원점에 떨어진다
  -확인은 BlueprintDefaultsTools.describe_instance_components (ActorToolset.GetParentComponent는 BP 계층만 읽어 정상으로 보인다)
-꺼져 있는 설정(StateTree 상태·노드의 비활성, DA에서 비운 항목 등)은 사용자가 일부러 꺼 둔 것으로 본다. 버그 수정 수단으로 다시 켜지 말고, 왜 그 기능이 실행되는지(데이터·코드 경로)부터 추적해 "켜는 안"과 "실행 자체를 막는 안"을 함께 제시한다

##에셋 종류별 후처리
-MCP 수정은 자동 저장되지 않는다. AssetToolset.SaveAsset로 에셋 하나씩 저장한다
  -SaveAsset는 dirty가 아닌 패키지를 건너뛴다. 5.9에서 SetProperties·SetPinValue·StateTree 편집은 dirty를 정상 표시함을 확인했다 (5.8 set_pin_value는 dirty를 안 만들어 저장이 빠졌던 사례). 다른 툴로 바꾼 뒤 IsDirty가 false면 AssetMaintenanceTools.mark_assets_dirty 후 저장하고, 결과는 IsDirty나 git status·파일 수정 시각으로 확인한다
  -메타데이터 태그는 AssetToolset.UpdateMetadataTags(setTags=[{key, value}], removeTags=[이름])로 바꾼다. 5.9에서 removeTags 동작을 확인했다 (5.8에서는 실패해 AssetMaintenanceTools.remove_metadata_tags를 썼음). dirty 표시용으로 임시 태그를 달지 않는다
  -PIE 실행 중에는 저장이 "Asset does not exist"로 실패했다(5.8, 실제로 있는 에셋도). 사용자가 PIE 중일 수 있으니 IsPIERunning을 확인하고, 끝난 뒤 다시 저장한다. 수정 내용은 메모리에 남아 있다
  -`EditorAssetLibrary.save_loaded_asset(에셋)`은 변경 표시가 없으면 저장하지 않고도 True를 돌려준다. 머티리얼 인스턴스의 부모 변경(`set_material_instance_parent`)이 그랬다. `save_loaded_asset(에셋, False)`로 저장하고 git status나 파일 수정 시각으로 확인한다
-화면에 보이는 머티리얼의 부모를 바꾸면 에디터가 크래시할 수 있다(`UniformExpressionCache` assert. 하늘 돔에서 두 번). 저장하지 않은 변경이 없는지 확인한 뒤 빈 레벨(`EditorLoadingAndSavingUtils.new_blank_map`)로 옮겨 바꾸고 원래 레벨을 다시 연다(예: `WorkData/Sky/star_edit.py`의 `update`, 이 PC에만 있음)
-StateTree: 편집 후 반드시 컴파일한다 (ap_toolset StateTreeCompileTools)
-블렌드스페이스: SampleData(샘플 추가·이동·삭제)를 바꾸면 AnimMontageTools.resample_blend_space를 호출한다. 리플렉션 편집은 블렌드 데이터를 재계산하지 않아 새 샘플이 무시된다
-BP·ABP 그래프: 편집 후 BlueprintToolset.CompileBlueprint(blueprint='/Game/.../X.X', bWarningsAsErrors=True)로 경고까지 확인한다. blueprint는 패키지 경로가 아닌 오브젝트 경로(`.X` 포함)여야 한다. 결과가 빈 배열이면 오류·경고 없음
-사운드: AudioTools(import_sound_waves → create_sound_cue → create_sound_asset)로 만든다. 웨이브 여러 개를 넘기면 Random 노드 Cue가 된다. SoundCue 기본 VolumeMultiplier가 0.75이므로 음량을 맞춘 파일이면 1.0으로 바꾼다. 감쇠·동시 재생 제한·볼륨은 ObjectToolset.SetProperties로 설정한다 (Concurrency는 maxCount와 platformMaxCount.default를 함께 설정)
-같은 시점에 겹치는 노티파이를 추가하면 엔진(RefreshCacheData)이 다른 트랙으로 옮기거나 새 트랙을 만들고, 새 트랙 이름이 기존 트랙과 같아질 수 있다. 이름 기반 트랙 조회는 첫 트랙만 보므로 노티파이가 사라진 것처럼 보인다
  -list_notifies는 전체 Notifies 배열 기준이며 track이 null이면 이름이 겹친 트랙에 있는 것이다. 사라진 것처럼 보여도 다시 추가하지 말고 list_notifies 결과로 판단한다 (중복 이펙트를 만든 사례)
  -remove_notifies_by_name은 같은 표시 이름(예: "Environment Impact")을 모두 지운다. 하나만 지울 때는 지운 뒤 남길 것을 다시 추가하고 프로퍼티를 복사한다
-AnimNotify를 몽타주 0초에 두면 시작 프레임에서 건너뛸 수 있어 0.01초에 둔다. 몽타주의 Notifies 배열(TriggerChance 등 이벤트 필드)은 ObjectToolset로 읽거나 쓸 수 없다. 사운드 빈도 조절은 SoundConcurrency의 retriggerTime으로 한다

##나이아가라 (NiagaraToolset_System)
-마켓 팩 이펙트는 쇼케이스용으로 EmitterState Loop Behavior가 Infinite인 경우가 많다. 원샷으로 스폰하면 주기마다 다시 터지고 사라지지 않으므로 복제본에서 Once로 바꾼다
-이미터가 월드 스페이스(bLocalSpace false)면 스폰 Scale은 위치 셰이프 오프셋에만 먹고 스프라이트 크기·속도는 안 커진다. 크기는 에셋 값으로 조절한다
-scriptName은 ENiagaraScriptUsage 이름(EmitterUpdateScript, ParticleSpawnScript, ParticleUpdateScript)이다. SpawnBurst_Instantaneous는 EmitterUpdateScript에 있다
-같은 시스템 안의 이미터를 템플릿으로 AddEmitter할 수 있다. templateEmitter 경로는 `<시스템>:<이미터이름>_N` 형태의 내부 객체 이름이며(예: `NS_X.NS_X:Shockwave_2`), 표시 이름만으로는 거부된다. uasset 문자열에서 후보를 찾는다
-AddModule은 moduleLocationRef로 지정한 모듈 **뒤에** 넣는다. Drag 등 힘 모듈은 SolveForcesAndVelocity보다 앞이어야 하므로, Solve를 지우고 힘 모듈 뒤에 다시 추가해 순서를 맞춘다
-스택을 이어서 여러 번 바꾸면(값 설정, 모듈 제거) 중간 상태가 컴파일되고 마지막 변경이 화면에 나오지 않을 수 있다. 에셋 값·컴파일 상태(UpToDate)·오류 수는 모두 정상으로 보인다. 바꿀 때마다 GetSystemCompileState로 컴파일이 끝나기를 기다린다
  -의심되면 PIE에서 콘솔 `fx.DumpParticleData 1` → 0.05초 뒤 `0`으로 입자 실제 값을 로그에 받아 확인한다(크기 0, 지운 모듈의 속성이 남아 있으면 옛 스크립트가 도는 것). 이미 어긋났으면 관련 모듈을 SetModuleEnabled로 껐다 켜면 다시 컴파일된다
-다이내믹 입력 안쪽 값은 inputNameStack에 체인을 넣어 설정한다 (예: ['Scale Alpha', 'Scale Curve'], ['Scale RGB', 'Color']). 커브 DI는 DataInterface propertyValues JSON의 Curve.keys로 쓴다
-다른 시스템과 공유하는 머티리얼(MI)은 바꾸지 말고 색·알파는 이미터의 ScaleColor·InitializeParticle Color로 조절한다
-원샷 시스템은 LevelToolset.AddToSceneFromAsset 직후 캡처로 찍어도 보이지 않는다(재생 시점을 못 맞춤, 컴포넌트 툴세트에 리셋 툴 없음). 가시성 확인은 PIE에서 한다
-지면에서 퍼지는 링은 위치 오프셋을 올리지 않는다. AddVelocityFromPoint 원점이 지면에 남아 위쪽 속도 성분이 생겨 아래에서 위로 퍼진다. 가시성은 알파·수명·크기로 올린다
-알파 배율이 0.1대면 배경 위에서 거의 안 보인다(ActionPractice 숲 맵 기준 링 0.6, 먼지 구름 0.75~0.8)

##애님 그래프 (AnimBlueprintToolset.AnimBlueprintDslToolset)
-5.9부터 ABP 그래프는 DSL로 편집한다: Docs(문법) → Read(assetPath, scope)로 정규형 DSL과 revision을 받고 → Edit(정확한 문자열 치환 목록, revision) 또는 Write(DSL 전체). 노드 타입의 입력·프로퍼티는 Schema(assetPath, nodeType)로 본다
-DSL의 노드·그래프 이름은 영문이다 (5.8 find_node_types의 한국어 현지화 노드 ID 함정은 해당 없음)
-스켈레탈 컨트롤 노드는 컴포넌트 공간 포즈를 쓴다. 로컬↔컴포넌트 변환 노드는 자동으로 들어가지 않으므로 직접 넣어 연결한다
-일반 BP 그래프는 BlueprintToolsets.BlueprintToolset을 쓴다. CreateNode의 reference는 `Owner.Member` 형식이다(예: `KismetSystemLibrary.PrintString`). GetNodeTypePins로 추가 전에 핀을 확인하고, 핀 값은 GetNodeInfos의 pinId로 SetPinValue한다
-Edit의 edits 원소는 {oldString, newString, bReplaceAll}이다. revision은 같은 scope로 Read한 값을 넘기고(scope마다 revision이 다름), 편집 결과의 새 revision으로 이어서 편집한다
-노드 추가 예: `(bind Root_0 (`Root` :`Result` LinkedInputPose_0))`를 `(bind Slot_0 (`Slot` :`Source` LinkedInputPose_0 :`SlotName` UpperBody))` + `(bind Root_0 (`Root` :`Result` Slot_0))`로 바꾼다 (Schema로 본 입력·파라미터 이름을 :`이름` 값 형태로 쓴다)
  -"edit took the full-rebuild path" 경고는 그래프를 다시 만들었다는 뜻이다. Read로 결과를 확인하고 CompileBlueprint → SaveAsset한다 (5.9 TEMP_ 복제본에서 Slot 삽입·컴파일·저장 확인)

##애니메이션 포즈 수정 (AnimMontageTools)
-키 편집 전 AssetToolset.Duplicate로 TEMP_ 백업을 만들고, 반복 수정은 TEMP_ 작업본에서 한 뒤 copy_bone_keys로 원본에 옮긴다 (원본의 몽타주 참조·노티파이 유지)
-포즈 확인: preview_animation_pose(무기 메시·손 소켓·grip_oh_socket 지정 시 게임과 같은 방식으로 부착) → SetCameraTransform + CaptureActiveEditorView(아래 "캡처") → clear_animation_previews. 레벨은 저장하지 않는다
  -여러 시점을 다른 label·위치로 나란히 띄우면 한 장으로 흐름을 본다 (execute_python 스크립트로 일괄 생성)
  -같은 액터에 같은 시퀀스를 다시 지정하면 키 수정 전 포즈가 남는다. 툴이 매번 액터를 새로 만들므로 직접 재사용하지 않는다
  -루트 모션 시퀀스는 재생 시 루트가 잠겨 제자리에서 보인다
-수정: 특정 방향으로 맞출 때는 aim_bones(본 로컬 축 → 컴포넌트 공간 목표 방향, 매 프레임 조준), 일정 각도만 더할 때는 rotate_bones(컴포넌트 공간 축·각도). 둘 다 구간 블렌드 인·아웃 지원
  -상체 등 부모를 먼저 돌린 뒤 손을 조준해야 손 방향이 유지된다. 순서를 바꿔야 하면 copy_bone_keys로 백업에서 되돌린 뒤 다시 적용
  -무기 방향 조준축은 preview 결과의 무기 축과 get_bone_axes(같은 시점)의 손 축 내적으로 손 로컬 축을 구한다
  -get_bone_axes·get_bone_poses는 원시 키 기준이라 편집 직후 바로 검증할 수 있다

##UMG 위젯 (UMGEditor.WidgetBlueprintEditorSubsystem)
-5.9에서 UMGToolSet 플러그인이 없어지고 위젯 트리 편집은 WidgetBlueprintEditorSubsystem(GetWidgets, CreateAndAddWidget, RenameWidget, RemoveWidget, WrapWidgets, CompileWidgetBlueprint 등)으로 옮겨졌다. 읽기 전용 분석은 WidgetStaticAnalysisToolset(DescribeWidget, GetWidgetConnectionMap)
  -widgetBlueprint는 `/Game/UI/WBP_X.WBP_X`, 위젯 ref는 `/Game/UI/WBP_X.WBP_X:WidgetTree.<위젯이름>` 형식이다 (GetWidgets 결과의 refPath를 그대로 쓴다)
  -5.9 TEMP_ 복제본에서 CreateAndAddWidget(parentWidget 지정), RenameWidget, RemoveWidget, WrapWidgets, CompileWidgetBlueprint, SaveAsset을 확인했다. ExportWidgetPreviewToPNG(filename)로 디자이너 미리보기를 PNG로 받아 볼 수 있다
-C++ BindWidget 타입을 바꾸면(예: UButton → UMenuButtonWidget) 에디터 시작 시 기존 WBP 컴파일에서 "generated variable ... failed to find a property" ensure가 난다. WBP의 해당 위젯을 새 타입으로 교체하면 해소된다
-같은 이름으로 위젯을 다시 만들 때는 기존 위젯을 RenameWidget(Legacy_ 접두사)으로 먼저 바꾼 뒤 RemoveWidget한다 (이름 충돌 방지)
-다른 WBP(WBP_MenuButton 등)는 CreateAndAddWidget의 widgetClass에 `/Game/UI/WBP_X.WBP_X_C`로 넣고, 인스턴스 프로퍼티(LabelText 등)는 ObjectToolset.SetProperties로 위젯 템플릿에 설정한다
-폰트·브러시처럼 큰 구조체는 GetProperties로 읽은 값을 고쳐 통째로 다시 쓴다. 텍스트는 일반 문자열로 넣어도 된다
-WBP 위젯 템플릿 편집은 BP 기본값 규칙 대상이 아니다. WBP CDO 값(ControlsWidgetClass 등)은 set_blueprint_defaults로 바꾼다
-폰트: ap_toolset UIAssetTools.import_font_faces(.ttf/.otf → FontFace) → create_font(타입페이스 이름·FontFace 목록 → 런타임 Font). 엔진 자동 임포트는 Font 에셋을 만들지 않는다. UMG에서는 Font + TypefaceFontName으로 지정
-UI 그라데이션은 Custom 노드 1개 + VertexColor(위젯 ColorAndOpacity가 정점 색으로 들어옴) 머티리얼로 만든다 (ActionPractice 사례: M_UI_FadeBand·M_UI_Vignette. 이 프로젝트에는 아직 없는 에셋)

##툴 테스트와 백업
-툴 테스트로 실제 에셋을 바꿨으면 컴파일·저장 전에 원래 값으로 되돌린다. 실수로 저장했으면 즉시 복원하고 보고한다
-툴 동작 확인은 임시 복제본에서 하고 끝나면 지운다
-서로 참조하는 에셋이 든 폴더를 AssetToolset.Delete(폴더 경로)로 한 번에 지우지 않는다. DeleteDirectory → ForceDeleteObjects가 "사용 중" 모달 창을 띄운 뒤 에디터가 크래시했다(SoundCue + SoundWave 시험 폴더). 참조하는 쪽(Cue 등)부터 에셋 경로 단위로 하나씩 지우고 마지막에 폴더를 지운다
-execute_python 안의 call_tool 오류는 try/except로 잡힌다. 실패를 기대하는 시험 호출도 스크립트 안에서 예외로 확인할 수 있다
-백업은 AssetToolset.Duplicate로 `TEMP_` 접두사 사본을 만들고, 작업이 끝나면 사용자 확인 후 삭제한다. 이름 변경으로 백업하면 원래 경로에 리다이렉터가 남아 같은 이름으로 다시 만들 수 없다
-검증용 임시 액터는 `TEMP_` 접두사로 배치하고 레벨은 저장하지 않는다

##PIE와 로그
-사용자가 플레이 중일 수 있으므로 임의로 PIE를 종료하지 않는다
-5.9 InputToolset.ApplyInput으로 내가 띄운 PIE의 플레이어에 Enhanced Input을 넣을 수 있다
  -예: `request={'entries': [{'action': {'refPath': '/Game/Input/Actions/IA_Move.IA_Move'}, 'value': {'x': 0, 'y': 1, 'z': 0}}], 'durationSeconds': 1.0}` → 약 370 이동 확인(ActionPractice). 입력 액션 경로는 이 프로젝트의 IA 에셋으로 바꾼다. durationSeconds 0 탭은 handledTicks 0으로 발동하지 않았으므로 0.1초 이상 누른다
  -결과의 bHasHandler·handledTicks로 입력이 처리됐는지 먼저 보고, 결과 상태는 GetProperties·로그로 확인한다
  -PIE는 EditorToolset.EditorAppToolset.StartPIE/StopPIE. IsPIERunning이 false일 때만 띄우고, 내가 띄운 PIE만 끈다
  -행동 순서·판정·로그·태그 확인 같은 재현은 직접 하고, 타이밍 감각과 체감 품질(움직임, 미끄러짐)은 사용자에게 요청한다
  -PIE 중 UI 클릭·입력은 SlateInspectorToolset으로 한다 (5.9에서 일시정지 메뉴를 IA_Pause로 열고 "계속하기" 클릭으로 닫히는 것까지 확인)
    -Windows(action='list')로 창 ref(w_1)를 얻고 Snapshot(ref, maxDepth=80)으로 트리를 받는다. 결과는 수만 자라 파일로 저장해 grep한다. UMG 버튼은 `button "계속하기" [umg=WBP_MenuButton.Button(Button)] [ref=b_N]`처럼 나온다
    -Snapshot은 앞에 보이는 탭만 담는다. 에셋 편집기 탭이 앞에 있으면 PIE 뷰포트가 트리에 없으므로, 레벨 탭(`tab "Lvl_..."`)을 Click으로 먼저 앞에 가져온다
    -Click(ref)이 true여도 결과는 따로 확인한다. WaitFor(textGone)는 Collapsed된 위젯의 텍스트도 찾아 false가 나온다. 닫힘 확인은 HitTest("Collapsed" 사유)나 CaptureGameViewport로 한다
-로그는 Engine.LogSubsystem.GetLogEntries(logCategory, pattern 정규식, maxEntries) 또는 `Saved/Logs/Streaming24.log`에서 본다. 사용자가 "마지막 PIE 로그"라고 하면 마지막 PIE 시작 이후 구간을 찾는다
  -로그 원문을 수백 줄씩 출력하지 않는다. grep -c로 건수부터 보고, 측정 로그(`[ChaseMeasure]` 등)는 python으로 시각·값을 집계해 요약 표로 보며, 원문은 이상 구간 앞뒤 몇 줄만 본다 (로그 원문 출력이 1회 1~2만 자까지 커진 사례)
-원인이 불분명하거나 사용자와 내 추측이 엇갈리면, 추가 수정 대신 임시 측정 로그(구분 접두사 예: `[ChaseMeasure]`)를 넣고 재현을 요청한다. 원인을 확정한 뒤 로그를 지운다

##캡처
-5.9에서 CaptureViewport는 SceneCaptureToolset 플러그인으로 옮겨졌다
  -CaptureActiveEditorView(mode='Lit', options={}): 현재 에디터 카메라를 오프스크린 렌더한다. 에디터 창이 뒤에 있어도 되고 아이콘·기즈모 없는 깨끗한 장면이 나온다 (기본 1024×1024). 구도는 EditorAppToolset.SetCameraTransform으로 먼저 잡는다
  -Capture(world, camera, mode, options): 지정 카메라로 렌더
  -CaptureEditorViewport: 실제 뷰포트를 다시 그려 찍는다(에디터 아이콘 포함). 뷰포트가 보이지 않으면(창이 뒤·최소화) 거부되므로 CaptureActiveEditorView를 쓰거나 사용자에게 에디터를 앞으로 가져와 달라고 한다
  -CaptureGameViewport(world, maxResolution): PIE 화면을 UMG 포함해 찍는다. world는 필수이며 ListWorlds의 worldType 'PIE' 항목 world를 넘긴다(빈 refPath는 거부). 레벨 탭이 가려져 있으면 "UI ... could not be captured" 경고와 함께 장면만 찍히므로 레벨 탭을 앞에 둔다
  -ListModes의 Wireframe·ShaderComplexity·LightComplexity 등 진단 모드로도 찍을 수 있다
-결과 image.data는 base64 PNG다(수 MB). execute_python 안에서 호출해 파일로 저장하고 경로만 반환한다:
  `r = await call_tool('SceneCaptureToolset.SceneCaptureToolset.CaptureActiveEditorView', mode='Lit', options={})` → `open(경로, 'wb').write(base64.b64decode(r['image']['data']))`
  -저장 위치는 scratchpad나 WorkData/<작업 이름>/(git 미추적). 사용자에게 직접 보여 줄 것만 collab/에 둔다. 크면 이 스킬의 scripts/shrink.ps1(-Src 원본 -Dst 결과.jpg [-W 폭])로 축소해서 본다
  -타이틀 배경 같은 깨끗한 장면 이미지는 CaptureActiveEditorView로 찍는다 (5.8 CaptureViewport는 아이콘·볼륨 와이어·축 기즈모가 찍혀 잘라내야 했음)
-EditorToolset.EditorAppToolset.CaptureEditorImage는 에디터 창 전체를 약 1280×700으로 축소해 찍는다. 에디터 UI 확인용으로만 쓴다. 특정 창·위젯은 SlateInspectorToolset.Screenshot(ref)로 찍을 수 있다

##ap_toolset 툴 추가·수정
-Python 수정은 ProjectToolsetAdminTools.reload_project_toolsets로 반영한다. 새 툴세트 클래스는 `toolsets/__init__.py` 등록 목록에 추가한 뒤 리로드하면 등록된다
-C++ 래퍼(Source/Streaming24Editor 모듈의 UStreaming24*Library) 추가·시그니처 변경은 에디터 종료 → 빌드 → 재실행이 필요하다
-툴 작성 원칙
  -실패 이유를 반환값으로 돌려준다. bool 반환 + out 파라미터는 Python에서 false일 때 None으로 축약되어 메시지가 사라진다
  -입력을 직접 검사한다. 엔진은 Float 파라미터에 "abc"를 넣어도 0으로 성공 처리한다
  -쓰기 전에 계산을 끝내 일부만 바뀐 에셋이 남지 않게 한다. 되돌리기가 안 되는 편집은 설명에 백업을 먼저 하라고 적는다
  -적용 후 다시 읽어 검증하고, 같은 입력으로 다시 실행해도 안전하게 만든다
  -툴 설명은 실제 동작과 맞춘다 (예: StateTreeEditTools.move_state의 Into는 첫 자식으로 넣는다)
-새 툴은 실제 에셋의 임시 복제본으로 검증하고 reviewer 검수를 거친 뒤, 사용법을 해당 작업 스킬에 반영한다
