// Fill out your copyright notice in the Description page of Project Settings.

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogTextureGroupQuality, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogTextureGroupQuality, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

//텍스처 그룹의 단계별 최대 크기(DefaultDeviceProfiles.ini의 MaxLODSize_Low·Medium·High)를 그래픽 설정의 텍스처 단계와 연결
//엔진의 r.TextureGroup.QualityLevel에는 Scalability 플래그가 없어 DefaultScalability.ini에 적을 수 없음
namespace
{
	void SyncTextureGroupQuality()
	{
		//쿠킹에서 켜지면 그때의 단계보다 큰 밉이 패키지에서 빠짐
		if (IsRunningCommandlet())
		{
			return;
		}

		static int32 AppliedLevel = INDEX_NONE;

		IConsoleManager& ConsoleManager = IConsoleManager::Get();
		const IConsoleVariable* TextureQuality = ConsoleManager.FindConsoleVariable(TEXT("sg.TextureQuality"));
		IConsoleVariable* GroupQuality = ConsoleManager.FindConsoleVariable(TEXT("r.TextureGroup.QualityLevel"));

		if (!TextureQuality || !GroupQuality)
		{
			return;
		}

		//0 낮음, 1 중간, 2 높음, 3 시네마틱
		const int32 Level = FMath::Clamp(TextureQuality->GetInt(), 0, 3);

		if (Level == AppliedLevel)
		{
			return;
		}

		AppliedLevel = Level;
		GroupQuality->Set(Level, ECVF_SetByGameSetting);

#if WITH_EDITOR
		//기본값은 에디터·PIE에서 단계별 크기를 무시하므로, 게임과 같은 화면을 보도록 켬
		if (IConsoleVariable* AffectEditor = ConsoleManager.FindConsoleVariable(TEXT("r.TextureQualitySettingsAffectEditor")))
		{
			AffectEditor->Set(true, ECVF_SetByGameSetting);
		}
#endif

		DEBUG_LOG(TEXT("텍스처 그룹 단계 적용: %d"), Level);
	}

	FAutoConsoleVariableSink TextureGroupQualitySink(FConsoleCommandDelegate::CreateStatic(&SyncTextureGroupQuality));
}
