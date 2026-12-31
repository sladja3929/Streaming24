// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/MissionListWidget.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "UI/MissionEntryWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogMissionListWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogMissionListWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

bool FMissionGroup::IsDone() const
{
	return !Lines.IsEmpty() && !Lines.ContainsByPredicate([](const FMissionLine& Line) { return !Line.IsDone(); });
}

void UMissionListWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (!EntryClass)
	{
		DEBUG_LOG(TEXT("EntryClass가 없어 임무를 표시하지 않음: %s"), *GetNameSafe(GetClass()));
	}

	ApplyOpacity(0.f);
}

void UMissionListWidget::SetGroup(const FMissionGroup& InGroup)
{
	const bool bSameGroup = !InGroup.IsEmpty() && InGroup.Id == Shown.Id && InGroup.Lines.Num() == Shown.Lines.Num();

	if (!bSameGroup)
	{
		Pending = InGroup;
		return;
	}

	Pending.Reset();
	Shown = InGroup;
	TitleText->SetText(Shown.Title);

	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		Entries[Index]->SetLine(Shown.Lines[Index], true);
	}
}

void UMissionListWidget::Advance(float DeltaTime, bool bEnabled)
{
	if (!bEnabled)
	{
		if (Pending)
		{
			ShowGroup(FMissionGroup(*Pending));
		}

		for (UMissionEntryWidget* Entry : Entries)
		{
			Entry->FinishPop();
		}

		//다시 켰을 때 이미 끝난 묶음은 나타나지 않게 함
		DoneElapsed = Shown.IsDone() ? DoneHoldTime : 0.f;
		ApplyOpacity(0.f);
		return;
	}

	const bool bDone = Shown.IsDone();
	DoneElapsed = bDone ? DoneElapsed + DeltaTime : 0.f;
	const bool bLeaving = Shown.IsEmpty() || (bDone ? DoneElapsed >= DoneHoldTime : Pending.IsSet());
	ApplyOpacity(FMath::Clamp(Opacity + (bLeaving ? -DeltaTime : DeltaTime) / FadeTime, 0.f, 1.f));

	if (bLeaving && Opacity <= 0.f && Pending)
	{
		ShowGroup(FMissionGroup(*Pending));
	}

	for (UMissionEntryWidget* Entry : Entries)
	{
		Entry->Advance(DeltaTime);
	}
}

void UMissionListWidget::ShowGroup(const FMissionGroup& InGroup)
{
	Shown = InGroup;
	Pending.Reset();
	DoneElapsed = 0.f;
	TitleText->SetText(Shown.Title);

	const int32 EntryCount = EntryClass ? Shown.Lines.Num() : 0;

	while (Entries.Num() > EntryCount)
	{
		Entries.Pop()->RemoveFromParent();
	}

	while (Entries.Num() < EntryCount)
	{
		UMissionEntryWidget* Entry = CreateWidget<UMissionEntryWidget>(this, EntryClass);
		EntryList->AddChild(Entry);
		Entries.Add(Entry);
	}

	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		Entries[Index]->SetLine(Shown.Lines[Index], false);
	}
}

void UMissionListWidget::ApplyOpacity(float InOpacity)
{
	Opacity = InOpacity;
	ListPanel->SetRenderOpacity(Opacity);
	ListPanel->SetVisibility(Opacity > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}
