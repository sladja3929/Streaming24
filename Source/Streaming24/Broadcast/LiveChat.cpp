// Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/LiveChat.h"
#include "Data/LiveChatData.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogLiveChat, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogLiveChat, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//방금 나온 말과 사람을 다시 고르지 않으려고 살피는 줄 수
	constexpr int32 RecentMessageCount = 12;

	//평균이 1인 지수 분포. 사람들이 제각각 말하는 것처럼 간격이 들쭉날쭉해짐
	float RollGap(FRandomStream& Random)
	{
		return -FMath::Loge(FMath::Max(1.f - Random.GetFraction(), UE_KINDA_SMALL_NUMBER));
	}

	//후보 중 최근에 나오지 않은 것을 고름. 모두 최근에 나왔으면 그중 아무것이나 고름
	const FText& PickFresh(TConstArrayView<const FText*> Candidates, const FChatFeed& Feed, FText FChatMessage::*Field, FRandomStream& Random)
	{
		const TConstArrayView<FChatMessage> Recent = TConstArrayView<FChatMessage>(Feed.Messages).Right(RecentMessageCount);
		TArray<const FText*> Fresh;

		for (const FText* Candidate : Candidates)
		{
			if (!Recent.ContainsByPredicate([Candidate, Field](const FChatMessage& Message) { return (Message.*Field).EqualTo(*Candidate); }))
			{
				Fresh.Add(Candidate);
			}
		}

		const TConstArrayView<const FText*> Pool = Fresh.IsEmpty() ? Candidates : TConstArrayView<const FText*>(Fresh);
		return *Pool[Random.RandHelper(Pool.Num())];
	}
}

float LiveChat::GetMessagesPerMinute(const FLiveChatTuning& Tuning, double Viewers)
{
	//한 명도 없으면 아무도 말하지 않음
	return Viewers < 1.0 ? 0.f : FMath::Min(Tuning.RateScale * FMath::Pow(static_cast<float>(Viewers), Tuning.RateExponent), Tuning.MaxPerMinute);
}

bool LiveChat::Matches(const FChatLineSet& Set, const FChatSituation& Situation)
{
	return Set.bAccident == Situation.bAccident && (Set.Phases.IsEmpty() || Set.Phases.Contains(Situation.Phase)) && (Set.Weathers.IsEmpty() || Set.Weathers.Contains(Situation.Weather));
}

void LiveChat::Advance(const FLiveChatTuning& Tuning, TConstArrayView<FChatLineSet> ChannelLines, const FChatSituation& Situation, double Viewers, float Seconds, FRandomStream& Random, FChatFeed& Feed)
{
	float Amount = FMath::Min(GetMessagesPerMinute(Tuning, Viewers) * Seconds / 60.f, static_cast<float>(Tuning.MaxMessages));

	if (Feed.NextSerial == 0 && Feed.Remaining <= 0.f)
	{
		Feed.Remaining = RollGap(Random);
	}

	if (Amount < Feed.Remaining)
	{
		Feed.Remaining -= Amount;
		return;
	}

	TArray<const FText*> Lines;
	TArray<const FText*> Names;

	for (const TConstArrayView<FChatLineSet> Sets : { TConstArrayView<FChatLineSet>(Tuning.CommonLines), ChannelLines })
	{
		for (const FChatLineSet& Set : Sets)
		{
			for (int32 Repeat = 0; Matches(Set, Situation) && Repeat < Set.Weight; ++Repeat)
			{
				for (const FText& Line : Set.Lines)
				{
					Lines.Add(&Line);
				}
			}
		}
	}

	for (const FText& Name : Tuning.ViewerNames)
	{
		Names.Add(&Name);
	}

	while (Amount >= Feed.Remaining)
	{
		Amount -= Feed.Remaining;
		Feed.Remaining = RollGap(Random);

		if (!Lines.IsEmpty() && !Names.IsEmpty())
		{
			FChatMessage Message;
			Message.Serial = Feed.NextSerial++;
			Message.Author = PickFresh(Names, Feed, &FChatMessage::Author, Random);
			Message.Text = PickFresh(Lines, Feed, &FChatMessage::Text, Random);
			Feed.Messages.Add(MoveTemp(Message));
		}
	}

	Feed.Remaining -= Amount;
	Feed.Messages.RemoveAt(0, FMath::Max(Feed.Messages.Num() - Tuning.MaxMessages, 0));
}
