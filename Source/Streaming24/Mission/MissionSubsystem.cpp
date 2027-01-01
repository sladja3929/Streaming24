// Fill out your copyright notice in the Description page of Project Settings.

#include "Mission/MissionSubsystem.h"

#include "Broadcast/BroadcastSimSubsystem.h"
#include "Channel/ChannelMaterialItem.h"
#include "Channel/ChannelStation.h"
#include "Clock/GameClockSubsystem.h"
#include "Components/ActorComponent.h"
#include "Data/ChannelDefinition.h"
#include "Engine/World.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/StreamAction.h"
#include "Interaction/StreamInteractable.h"
#include "Mission/MissionCatalog.h"
#include "Mission/MissionProgress.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"
#include "Player/StreamPlayerController.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/MissionKey.h"
#include "Weather/WeatherSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogMissionSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogMissionSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//체크 표시가 늦게 느껴지지 않는 선에서 띄엄띄엄 확인
	constexpr float CheckInterval = 0.1f;
}

void UMissionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Clock = Collection.InitializeDependency<UGameClockSubsystem>();
	Progress = Collection.InitializeDependency<UStreamProgressSubsystem>();
	Weather = Collection.InitializeDependency<UWeatherSubsystem>();
	Simulation = Collection.InitializeDependency<UBroadcastSimSubsystem>();
	Catalog = UMissionCatalog::Get();
	Progress->OnProgressLoaded.AddUObject(this, &UMissionSubsystem::HandleProgressLoaded);
}

bool UMissionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UMissionSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMissionSubsystem, STATGROUP_Tickables);
}

void UMissionSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!Catalog)
	{
		return;
	}

	if (PendingStart)
	{
		StartNewGame(PendingStart.GetValue());
	}

	CheckCountdown -= DeltaTime;

	if (bStarted && CheckCountdown <= 0.f)
	{
		CheckCountdown = CheckInterval;
		AdvanceMissions();
	}
}

void UMissionSubsystem::StartNewGame(bool bTutorial)
{
	//채널은 레벨이 시작되며 하나씩 등록되므로 그전에는 미룸
	if (!GetWorld()->HasBegunPlay())
	{
		PendingStart = bTutorial;
		return;
	}

	PendingStart.Reset();

	if (Catalog)
	{
		DEBUG_LOG(TEXT("새 게임: %s"), bTutorial ? TEXT("튜토리얼부터") : TEXT("튜토리얼 건너뛰기"));
		Progress->StartNewGame(bTutorial ? Catalog->TutorialStart : Catalog->SkippedStart, bTutorial);
		OnNewGameStarted.Broadcast();
	}
}

TOptional<FChannelContext> UMissionSubsystem::FindChannel(FName ChannelId) const
{
	const AChannelStation* Station = Simulation->FindStation(ChannelId);
	return Station ? TOptional<FChannelContext>(Simulation->MakeContext(*Station->GetDefinition())) : TOptional<FChannelContext>();
}

void UMissionSubsystem::AdvanceMissions()
{
	const auto Find = [this](FName ChannelId) { return FindChannel(ChannelId); };
	const FMissionContext Context{ *Progress, Clock->GetTotalMinutes(), Weather->GetWeather(), Find, Weather->GetRainStrength() };
	FMissionProgress& Missions = Progress->GetMissions();
	const bool bWasTutorial = Missions.bTutorial;
	MissionRules::Advance(*Catalog, Context, Missions);

	if (Missions.bTutorial)
	{
		UpdateClipScript();

		if (Missions.RainEndMinutes == INDEX_NONE && !Progress->FindChannel(Catalog->RainPurposeChannel) && MissionRules::WantsRain(*Catalog, Missions))
		{
			ScheduleRain();
		}
	}
	else if (bWasTutorial)
	{
		ReleaseWeather();
		OnTutorialFinished.Broadcast();
	}

	SetDisplay(MissionRules::MakeDisplay(*Catalog, Context, Missions));
}

void UMissionSubsystem::UpdateClipScript()
{
	FMissionProgress& Missions = Progress->GetMissions();
	const FMissionGroupDefinition* Active = Catalog->FindGroup(Missions.ActiveGroup);

	if (!Active || Simulation->IsAsleep() || Progress->GetActionCount(StreamAction::OpenHandheld) <= 0)
	{
		return;
	}

	for (int32 Index = 0; Index < Active->Lines.Num(); ++Index)
	{
		const FMissionLineDefinition& Line = Active->Lines[Index];
		const FChannelState* State = Progress->FindChannel(Line.Condition.ChannelId);

		//방송 화면이 있어야 클립으로 저장할 수 있음
		if (Line.ClipEventId.IsNone() || Missions.Lines[Index].bDone || !State || State->BroadcastState != EBroadcastState::Live || State->ActiveClipEvent.IsActive())
		{
			continue;
		}

		const int32 Now = Clock->GetTotalMinutes();

		if (Missions.NextClipMinutes == INDEX_NONE)
		{
			Missions.NextClipMinutes = Now + Catalog->ClipDelayMinutes;
		}
		else if (Now >= Missions.NextClipMinutes)
		{
			const bool bForced = Simulation->ForceClipEvent(Line.Condition.ChannelId, Line.ClipEventId);
			Missions.NextClipMinutes = (bForced ? State->ActiveClipEvent.EndMinutes : Now) + Catalog->ClipRepeatMinutes;
			DEBUG_LOG(TEXT("튜토리얼 클립 이벤트 %s: %s"), *Line.ClipEventId.ToString(), bForced ? TEXT("시작") : TEXT("채널 정의에 없음"));
		}
	}
}

void UMissionSubsystem::ScheduleRain()
{
	const int32 StartMinutes = Clock->GetTotalMinutes() + Catalog->RainDelayMinutes;
	Progress->GetMissions().RainEndMinutes = StartMinutes + Catalog->RainMinutes;

	TArray<FWeatherPeriod> Overrides = Progress->GetWeatherOverrides();
	Overrides.Add(FWeatherPeriod{ EStreamWeather::Rain, StartMinutes, StartMinutes + Catalog->RainMinutes });
	Weather->SetScheduleOverrides(MoveTemp(Overrides));
	DEBUG_LOG(TEXT("튜토리얼 비 예약: %d분 뒤부터 %d분 동안"), Catalog->RainDelayMinutes, Catalog->RainMinutes);
}

void UMissionSubsystem::ReleaseWeather()
{
	const int32 EndMinutes = Weather->GetNextBlockMinutes();
	TArray<FWeatherPeriod> Overrides = Progress->GetWeatherOverrides();

	//이미 예보에 나온 비는 그대로 내림
	for (FWeatherPeriod& Override : Overrides)
	{
		if (Override.Weather == EStreamWeather::Clear)
		{
			Override.EndMinutes = FMath::Min(Override.EndMinutes, EndMinutes);
		}
	}

	Weather->SetScheduleOverrides(MoveTemp(Overrides));
}

void UMissionSubsystem::SetDisplay(const FMissionGroup& NewDisplay)
{
	bool bSame = Display.Id == NewDisplay.Id && Display.Lines.Num() == NewDisplay.Lines.Num();

	for (int32 Index = 0; bSame && Index < Display.Lines.Num(); ++Index)
	{
		bSame = Display.Lines[Index].Count == NewDisplay.Lines[Index].Count;
	}

	if (!bSame)
	{
		Display = NewDisplay;
		OnMissionsChanged.Broadcast(Display);
	}
}

TArray<FName> UMissionSubsystem::GetHintKeys(const AStreamPlayerCharacter& Character) const
{
	TArray<FName> Keys;
	const FMissionProgress& Missions = Progress->GetMissions();
	const FMissionGroupDefinition* Active = Catalog ? Catalog->FindGroup(Missions.ActiveGroup) : nullptr;

	if (!Active || Missions.Lines.Num() != Active->Lines.Num())
	{
		return Keys;
	}

	const UObject* Target = Character.GetInteractionComponent()->GetFocusedTarget();
	const FName Action = Target ? IStreamInteractable::Execute_GetInteractionAction(Target, &Character) : FName();
	const UActorComponent* TargetComponent = Cast<UActorComponent>(Target);
	const AChannelStation* TargetStation = Cast<AChannelStation>(TargetComponent ? TargetComponent->GetOwner() : Target);
	const AChannelMaterialItem* Held = Cast<AChannelMaterialItem>(Character.GetCarryComponent()->GetCarriedItem());
	const AStreamPlayerController* Controller = Character.GetController<AStreamPlayerController>();
	const bool bHandheldOut = Controller && Controller->GetHandheld();

	const auto IsChannel = [](const AChannelStation* Station, FName ChannelId)
	{
		return !Station || ChannelId.IsNone() || Station->GetDefinition()->ChannelId == ChannelId;
	};

	for (int32 Index = 0; Index < Active->Lines.Num(); ++Index)
	{
		const FMissionLineDefinition& Line = Active->Lines[Index];

		if (Missions.Lines[Index].bDone)
		{
			continue;
		}

		if (!Action.IsNone() && Line.HintActions.Contains(Action) && IsChannel(TargetStation, Line.Condition.ChannelId))
		{
			Keys.AddUnique(MissionKey::Interact);
		}

		if (!bHandheldOut && Line.HintActions.Contains(StreamAction::OpenHandheld))
		{
			Keys.AddUnique(MissionKey::Handheld);
		}

		//이벤트가 지나가는 중인지는 알려 주지 않고 임무가 남은 동안 계속 강조
		if (bHandheldOut && !Line.ClipEventId.IsNone())
		{
			Keys.AddUnique(MissionKey::Clip);
		}

		if (Held && IsChannel(Held->GetStation(), Line.Condition.ChannelId))
		{
			for (const FName Key : Line.HeldKeys)
			{
				Keys.AddUnique(Key);
			}
		}
	}

	return Keys;
}

void UMissionSubsystem::CompleteActiveGroup()
{
	for (FMissionLineProgress& Line : Progress->GetMissions().Lines)
	{
		Line.bDone = true;
	}
}

void UMissionSubsystem::HandleProgressLoaded()
{
	PendingStart.Reset();
	bStarted = true;

	//앞 진행의 목록은 바로 지우고, 채널이 불러온 상태를 정리한 다음 프레임에 새로 판정
	CheckCountdown = 0.f;
	SetDisplay(FMissionGroup());
}
