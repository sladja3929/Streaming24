// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/StreamInteractionHUD.h"
#include "Blueprint/UserWidget.h"
#include "Broadcast/BroadcastSimSubsystem.h"
#include "Channel/ChannelStation.h"
#include "Data/ChannelDefinition.h"
#include "Debug/StreamDebugOverlay.h"
#include "Debug/StreamDebugPanel.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Mission/MissionSubsystem.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/SettlementText.h"
#include "UI/Theme/StreamUITheme.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamInteractionHUD, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamInteractionHUD, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "StreamInteractionHUD"

void AStreamInteractionHUD::BeginPlay()
{
	Super::BeginPlay();

	if (UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>())
	{
		Progress->OnSettled.AddUObject(this, &AStreamInteractionHUD::HandleSettled);
		//되돌아가면 없던 일이 되는 안내가 이어지지 않게 함
		Progress->OnGameOver.AddUObject(this, &AStreamInteractionHUD::ClearMessages);
		Progress->OnProgressLoaded.AddUObject(this, &AStreamInteractionHUD::ClearMessages);
	}

	if (UMissionSubsystem* MissionSubsystem = GetWorld()->GetSubsystem<UMissionSubsystem>())
	{
		MissionSubsystem->OnMissionsChanged.AddUObject(this, &AStreamInteractionHUD::SetMissions);
		SetMissions(MissionSubsystem->GetDisplay());
		SetMissionKeysProvider(FGetMissionKeys::CreateUObject(MissionSubsystem, &UMissionSubsystem::GetHintKeys));
	}

	APlayerController* Controller = GetOwningPlayerController();

	if (!Controller)
	{
		return;
	}

	if (const TSubclassOf<UStreamHudWidget> HudClass = UStreamUITheme::Get()->HudClass.LoadSynchronous())
	{
		HudWidget = CreateWidget<UStreamHudWidget>(Controller, HudClass);
		HudWidget->AddToPlayerScreen();
		ApplyMissions();
		ApplyMissionKeys();
	}
	else
	{
		DEBUG_LOG(TEXT("UI 테마에 HudClass가 없어 HUD를 표시하지 않음"));
	}

#if !UE_BUILD_SHIPPING
	StreamDebugPanel::Register(*Controller);
#endif
}

void AStreamInteractionHUD::DrawHUD()
{
	Super::DrawHUD();

#if !UE_BUILD_SHIPPING
	if (Canvas)
	{
		StreamDebugOverlay::Draw(*Canvas, *GetWorld());
	}
#endif
}

void AStreamInteractionHUD::ShowHUD()
{
	Super::ShowHUD();

	if (HudWidget)
	{
		//Collapsed면 위젯 틱도 멈춰 스스로 다시 켜지지 않음
		HudWidget->SetVisibility(bShowHUD ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void AStreamInteractionHUD::HandleSettled(const FDailySettlement& Settlement)
{
	if (IsAsleep())
	{
		return;
	}

	QueueMessage(SettlementText::Revenue(Settlement));

	if (const FText Loan = SettlementText::Loan(Settlement); !Loan.IsEmpty())
	{
		QueueMessage(Loan);
	}

	const UBroadcastSimSubsystem* Simulation = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();
	const UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();

	for (const FName ChannelId : Settlement.StaleChannels)
	{
		if (const AChannelStation* Station = Simulation->FindStation(ChannelId))
		{
			QueueMessage(FText::Format(LOCTEXT("ChannelNotice", "{0}: {1}"), Progress->GetChannelName(*Station->GetDefinition()), SettlementText::Stale()));
		}
	}
}

void AStreamInteractionHUD::ClearMessages()
{
	if (HudWidget)
	{
		HudWidget->ClearMessages();
	}
}

bool AStreamInteractionHUD::IsAsleep() const
{
	const UBroadcastSimSubsystem* Simulation = GetWorld()->GetSubsystem<UBroadcastSimSubsystem>();
	return Simulation && Simulation->IsAsleep();
}

void AStreamInteractionHUD::ShowMessage(const FText& Text)
{
	if (HudWidget)
	{
		HudWidget->ShowMessage(Text, MessageDuration);
	}
}

void AStreamInteractionHUD::QueueMessage(const FText& Text)
{
	if (HudWidget)
	{
		HudWidget->QueueMessage(Text, MessageDuration);
	}
}

void AStreamInteractionHUD::SetMissions(const FMissionGroup& Group)
{
	ensureMsgf(Group.IsEmpty() || !Group.Id.IsNone(), TEXT("임무 묶음에 Id가 없어 다른 묶음과 구분할 수 없음"));
	Missions = Group;
	ApplyMissions();
}

void AStreamInteractionHUD::SetMissionKeysProvider(FGetMissionKeys Provider)
{
	MissionKeysProvider = MoveTemp(Provider);
	ApplyMissionKeys();
}

#if !UE_BUILD_SHIPPING
void AStreamInteractionHUD::SetMissionOverride(const TOptional<FMissionGroup>& Group)
{
	MissionOverride = Group;
	ApplyMissions();
}

void AStreamInteractionHUD::SetMissionKeysOverride(const TOptional<TArray<FName>>& Keys)
{
	MissionKeysOverride = Keys;
	ApplyMissionKeys();
}
#endif

void AStreamInteractionHUD::ApplyMissions()
{
	if (!HudWidget)
	{
		return;
	}

	const FMissionGroup* Group = &Missions;

#if !UE_BUILD_SHIPPING
	if (MissionOverride)
	{
		Group = &MissionOverride.GetValue();
	}
#endif

	HudWidget->GetMissionList().SetGroup(*Group);
}

void AStreamInteractionHUD::ApplyMissionKeys()
{
	if (!HudWidget)
	{
		return;
	}

	HudWidget->OnGetMissionKeys = MissionKeysProvider;

#if !UE_BUILD_SHIPPING
	if (MissionKeysOverride)
	{
		HudWidget->OnGetMissionKeys = FGetMissionKeys::CreateLambda([Keys = MissionKeysOverride.GetValue()](const AStreamPlayerCharacter&) { return Keys; });
	}
#endif
}

void AStreamInteractionHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if !UE_BUILD_SHIPPING
	if (const APlayerController* Controller = GetOwningPlayerController())
	{
		StreamDebugPanel::Unregister(*Controller);
	}
#endif

	Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
