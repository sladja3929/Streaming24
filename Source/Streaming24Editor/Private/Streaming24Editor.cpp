#include "Streaming24Editor.h"
#include "Editor.h"
#include "Engine/Engine.h"
#include "Modules/ModuleManager.h"
#include "Scalability.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreaming24Editor, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreaming24Editor, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//낮음 0, 중간 1, 높음 2, 에픽 3
	constexpr int32 StartupQualityLevel = 1;
	constexpr float StartupMaxFps = 60.f;
}

void FStreaming24EditorModule::StartupModule()
{
	//엔진이 저장된 품질과 프레임 제한을 모두 적용한 뒤에 덮어쓰도록 에디터 초기화가 끝난 시점 사용
	EditorInitializedHandle = FEditorDelegates::OnEditorInitialized.AddRaw(this, &FStreaming24EditorModule::ApplyStartupGraphicsDefaults);
}

void FStreaming24EditorModule::ApplyStartupGraphicsDefaults(double StartupDuration)
{
	//설정 파일에는 저장하지 않음. 켠 뒤에는 F9 패널이나 에디터 품질 메뉴로 자유롭게 변경
	Scalability::FQualityLevels Levels;
	Levels.SetFromSingleQualityLevel(StartupQualityLevel);
	Scalability::SetQualityLevels(Levels);

	if (GEngine)
	{
		GEngine->SetMaxFPS(StartupMaxFps);
	}

	DEBUG_LOG(TEXT("에디터 시작 기본값 적용: 그래픽 단계 %d, 프레임 제한 %.0f"), StartupQualityLevel, StartupMaxFps);
}

void FStreaming24EditorModule::ShutdownModule()
{
	FEditorDelegates::OnEditorInitialized.Remove(EditorInitializedHandle);
}

IMPLEMENT_MODULE(FStreaming24EditorModule, Streaming24Editor)
