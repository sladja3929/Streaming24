// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/BroadcastViewPlan.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogBroadcastViewPlan, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogBroadcastViewPlan, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

int32 BroadcastViewPlan::PickNext(TConstArrayView<FBroadcastFeedTiming> Feeds)
{
	int32 Best = INDEX_NONE;
	float BestLateness = 1.f;

	for (int32 Index = 0; Index < Feeds.Num(); ++Index)
	{
		const FBroadcastFeedTiming& Feed = Feeds[Index];

		if (!Feed.bOnAir)
		{
			continue;
		}

		if (!Feed.bHasPicture)
		{
			return Index;
		}

		//간격에 비해 가장 늦은 화면을 골라 어느 화면도 밀려나지 않게 함
		const float Lateness = Feed.ElapsedSeconds / FMath::Max(Feed.Interval, UE_KINDA_SMALL_NUMBER);

		if (Lateness >= BestLateness)
		{
			Best = Index;
			//같은 값이면 앞의 화면을 유지
			BestLateness = Lateness + UE_KINDA_SMALL_NUMBER;
		}
	}

	return Best;
}

void BroadcastViewPlan::AssignChannels(TConstArrayView<FName> Opened, int32 Count, TArray<FName>& InOutSlots)
{
	const int32 SlotCount = FMath::Clamp(Count, 0, Opened.Num());
	TArray<FName> Slots;

	for (const FName& Channel : InOutSlots)
	{
		if (Slots.Num() < SlotCount && Opened.Contains(Channel))
		{
			Slots.AddUnique(Channel);
		}
	}

	for (const FName& Channel : Opened)
	{
		if (Slots.Num() < SlotCount)
		{
			Slots.AddUnique(Channel);
		}
	}

	InOutSlots = MoveTemp(Slots);
}

bool BroadcastViewPlan::StepChannel(TConstArrayView<FName> Opened, int32 SlotIndex, int32 Direction, TArray<FName>& InOutSlots)
{
	const int32 Start = InOutSlots.IsValidIndex(SlotIndex) ? Opened.IndexOfByKey(InOutSlots[SlotIndex]) : INDEX_NONE;

	if (Start == INDEX_NONE || Direction == 0)
	{
		return false;
	}

	const int32 Step = Direction > 0 ? 1 : Opened.Num() - 1;

	for (int32 Index = (Start + Step) % Opened.Num(); Index != Start; Index = (Index + Step) % Opened.Num())
	{
		if (!InOutSlots.Contains(Opened[Index]))
		{
			InOutSlots[SlotIndex] = Opened[Index];
			return true;
		}
	}

	return false;
}
