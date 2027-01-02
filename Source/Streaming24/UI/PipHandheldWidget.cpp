// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/PipHandheldWidget.h"
#include "Broadcast/BroadcastViewPlan.h"
#include "Broadcast/BroadcastViewSubsystem.h"
#include "Broadcast/ClipEvents.h"
#include "Components/PanelWidget.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/PipViewWidget.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogPipHandheldWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogPipHandheldWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "PipHandheld"

namespace
{
#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<int32> CVarHandheldViews(
		TEXT("Stream.BroadcastView.HandheldViews"),
		0,
		TEXT("휴대 화면 개수 강제(0 튜닝 데이터 값, 1~2)"));
#endif

	int32 GetHandheldViewCount()
	{
		int32 Count = UStreamTuningData::Get()->BroadcastView.HandheldViewCount;

#if !UE_BUILD_SHIPPING
		if (CVarHandheldViews.GetValueOnGameThread() > 0)
		{
			Count = CVarHandheldViews.GetValueOnGameThread();
		}
#endif

		return FMath::Clamp(Count, 1, 2);
	}
}

void UPipHandheldWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	View = GetWorld()->GetSubsystem<UBroadcastViewSubsystem>();
	Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>();
	SetVisibility(ESlateVisibility::Collapsed);

	if (Progress)
	{
		Progress->OnChannelOpened.AddUObject(this, &UPipHandheldWidget::HandleChannelChanged);
		Progress->OnChannelClosed.AddUObject(this, &UPipHandheldWidget::HandleChannelChanged);
		Progress->OnChannelProfileChanged.AddUObject(this, &UPipHandheldWidget::HandleChannelChanged);
		Progress->OnProgressLoaded.AddUObject(this, &UPipHandheldWidget::HandleProgressLoaded);
	}
}

void UPipHandheldWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!bShown)
	{
		return;
	}

	if (BuiltViewCount != GetHandheldViewCount())
	{
		Rebuild();
	}

	RefreshHints();
}

void UPipHandheldWidget::SetShown(bool bInShown)
{
	if (!View || !Progress || bShown == bInShown)
	{
		return;
	}

	bShown = bInShown;
	SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	if (bShown)
	{
		Rebuild();
	}
	else
	{
		View->Release(*this);
	}
}

void UPipHandheldWidget::Rebuild()
{
	BuiltViewCount = GetHandheldViewCount();
	BroadcastViewPlan::AssignChannels(View->GetOpenedChannels(), BuiltViewCount, Channels);
	ViewList->ClearChildren();
	Views.Reset();

	if (!ViewClass)
	{
		DEBUG_LOG(TEXT("ViewClass가 없어 화면을 만들지 않음: %s"), *GetNameSafe(this));
	}

	//개설된 채널이 없어도 빈 화면 하나는 보여 줌
	for (int32 Index = 0; ViewClass && Index < FMath::Max(Channels.Num(), 1); ++Index)
	{
		if (UPipViewWidget* NewView = CreateWidget<UPipViewWidget>(this, ViewClass))
		{
			NewView->SetViewWidth(ViewWidth);
			NewView->SetChannel(Channels.IsValidIndex(Index) ? Channels[Index] : NAME_None);
			ViewList->AddChild(NewView);
			Views.Add(NewView);
		}
	}

	View->Watch(*this, Channels);
	RefreshSelection();
	RefreshHints();
}

void UPipHandheldWidget::RefreshSelection()
{
	SelectedIndex = Channels.IsValidIndex(SelectedIndex) ? SelectedIndex : 0;
	View->SetFocusedChannel(Channels.IsValidIndex(SelectedIndex) ? Channels[SelectedIndex] : NAME_None);

	for (int32 Index = 0; Index < Views.Num(); ++Index)
	{
		//화면이 하나면 고를 것이 없으므로 표시하지 않음
		Views[Index]->SetHighlighted(Views.Num() > 1 && Index == SelectedIndex);
	}
}

void UPipHandheldWidget::RefreshHints()
{
	TArray<FKeyHintGroup, TInlineAllocator<4>> Groups;
	Groups.Add({ LOCTEXT("Clip", "[RMB] 클립 저장").ToString(), !Channels.IsEmpty() });

	//어느 화면에도 나오지 않은 채널이 있어야 바꿀 수 있음
	Groups.Add({ LOCTEXT("Channel", "[Scroll] 채널 변경").ToString(), View->GetOpenedChannels().Num() > Channels.Num() });

	//화면이 하나인 기기에는 없는 조작
	if (Views.Num() > 1)
	{
		Groups.Add({ LOCTEXT("Select", "[MMB] 화면 선택").ToString(), true });
	}

	Groups.Add({ LOCTEXT("Close", "[Tab] 닫기").ToString(), true });
	KeyHints->SetHints(Groups, MissionKeys);
}

void UPipHandheldWidget::SaveClips()
{
	if (!bShown)
	{
		return;
	}

	TArray<EClipResult, TInlineAllocator<2>> Results;
	bool bAnyScene = false;

	for (UPipViewWidget* Each : Views)
	{
		Results.Add(Each->SaveClip());
		bAnyScene |= Results.Last() == EClipResult::Saved || Results.Last() == EClipResult::AlreadySaved;
	}

	for (int32 Index = 0; Index < Views.Num(); ++Index)
	{
		//담을 장면이 있던 화면이 하나라도 있으면 나머지 화면의 "장면 없음"은 알리지 않음
		if (!bAnyScene || Results[Index] != EClipResult::NoEvent)
		{
			Views[Index]->ShowClipResult(Results[Index]);
		}
	}
}

void UPipHandheldWidget::StepChannel(int32 Direction)
{
	if (bShown && Views.IsValidIndex(SelectedIndex) && BroadcastViewPlan::StepChannel(View->GetOpenedChannels(), SelectedIndex, Direction, Channels))
	{
		Views[SelectedIndex]->SetChannel(Channels[SelectedIndex]);
		View->Watch(*this, Channels);
		RefreshSelection();
	}
}

void UPipHandheldWidget::SelectNextView()
{
	if (bShown && Views.Num() > 1)
	{
		SelectedIndex = (SelectedIndex + 1) % Views.Num();
		RefreshSelection();
	}
}

void UPipHandheldWidget::HandleChannelChanged(FName ChannelId)
{
	HandleProgressLoaded();
}

void UPipHandheldWidget::HandleProgressLoaded()
{
	if (bShown)
	{
		Rebuild();
	}
}

void UPipHandheldWidget::NativeDestruct()
{
	SetShown(false);

	if (Progress)
	{
		Progress->OnChannelOpened.RemoveAll(this);
		Progress->OnChannelClosed.RemoveAll(this);
		Progress->OnChannelProfileChanged.RemoveAll(this);
		Progress->OnProgressLoaded.RemoveAll(this);
	}

	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
