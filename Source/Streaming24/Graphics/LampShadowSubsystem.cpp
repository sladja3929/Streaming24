// Fill out your copyright notice in the Description page of Project Settings.

#include "Graphics/LampShadowSubsystem.h"
#include "Channel/ChannelStation.h"
#include "Components/LocalLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogLampShadowSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogLampShadowSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

//그래픽 단계별 값은 Config/DefaultScalability.ini의 ShadowQuality에서 지정
static TAutoConsoleVariable<int32> CVarLampShadows(TEXT("Stream.LampShadows"), 1, TEXT("실내등이 그림자를 드리울지 여부 (0 끔, 1 켬)"), ECVF_Scalability);

void ULampShadowSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	VariableHandle = CVarLampShadows->OnChangedDelegate().AddUObject(this, &ULampShadowSubsystem::HandleVariableChanged);
	LevelAddedHandle = FWorldDelegates::LevelAddedToWorld.AddUObject(this, &ULampShadowSubsystem::HandleLevelAdded);
	ApplyLampShadows();
}

bool ULampShadowSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void ULampShadowSubsystem::ApplyLampShadows()
{
	if (CVarLampShadows.GetValueOnGameThread() != 0)
	{
		for (const TWeakObjectPtr<ULocalLightComponent>& Lamp : MutedLamps)
		{
			if (Lamp.IsValid())
			{
				Lamp->SetCastShadows(true);
			}
		}

		MutedLamps.Reset();
		return;
	}

	//내려간 레벨의 등 정리
	MutedLamps.RemoveAll([](const TWeakObjectPtr<ULocalLightComponent>& Lamp) { return !Lamp.IsValid(); });

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->IsA<AChannelStation>())
		{
			continue;
		}

		TInlineComponentArray<ULocalLightComponent*> Lights(*It);

		for (ULocalLightComponent* Light : Lights)
		{
			if (!Light->CastShadows)
			{
				continue;
			}

			Light->SetCastShadows(false);

			//움직이지 않는(Static) 조명은 실행 중에 바뀌지 않음
			if (!Light->CastShadows)
			{
				MutedLamps.Add(Light);
			}
		}
	}

	DEBUG_LOG(TEXT("그림자를 꺼 둔 등 %d개"), MutedLamps.Num());
}

void ULampShadowSubsystem::HandleVariableChanged(IConsoleVariable* Variable)
{
	ApplyLampShadows();
}

void ULampShadowSubsystem::HandleLevelAdded(ULevel* Level, UWorld* World)
{
	if (World == GetWorld())
	{
		ApplyLampShadows();
	}
}

void ULampShadowSubsystem::Deinitialize()
{
	CVarLampShadows->OnChangedDelegate().Remove(VariableHandle);
	FWorldDelegates::LevelAddedToWorld.Remove(LevelAddedHandle);
	MutedLamps.Empty();
	Super::Deinitialize();
}
