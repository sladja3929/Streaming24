// Fill out your copyright notice in the Description page of Project Settings.

#include "Mission/MissionRules.h"

#include "Algo/AllOf.h"
#include "Algo/AnyOf.h"
#include "Algo/MinElement.h"
#include "Clock/DayPhase.h"
#include "Data/ChannelDefinition.h"
#include "Mission/MissionCatalog.h"
#include "Mission/MissionProgress.h"
#include "Progress/StreamProgressSubsystem.h"
#include "UI/MissionListWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogMissionRules, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogMissionRules, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	bool IsRainy(EStreamWeather Weather)
	{
		return Weather == EStreamWeather::Rain;
	}

	bool IsAllDone(const FMissionProgress& Missions)
	{
		return Algo::AllOf(Missions.Lines, &FMissionLineProgress::bDone);
	}

	int32 GetLineCount(const FMissionLineDefinition& Line, const FMissionLineProgress& LineProgress, const FMissionContext& Context)
	{
		return FMath::Max(MissionRules::GetCount(Line.Condition, Context) - LineProgress.StartCount, 0);
	}

	void UpdateLines(const FMissionGroupDefinition& Group, const FMissionContext& Context, FMissionProgress& Missions)
	{
		//저장한 뒤 줄이 늘었으면 새 줄은 남은 것으로 시작
		Missions.Lines.SetNum(Group.Lines.Num());

		for (int32 Index = 0; Index < Group.Lines.Num(); ++Index)
		{
			FMissionLineProgress& LineProgress = Missions.Lines[Index];
			LineProgress.bDone |= GetLineCount(Group.Lines[Index], LineProgress, Context) >= MissionRules::GetRequired(Group.Lines[Index].Condition);
		}
	}

	//거두면 잃는 진행이 있는지 여부. 상태를 보는 줄은 다시 띄워도 바로 체크되므로 세지 않음
	bool HasProgress(const FMissionGroupDefinition& Group, const FMissionProgress& Missions)
	{
		for (int32 Index = 0; Index < Group.Lines.Num(); ++Index)
		{
			if (Group.Lines[Index].bSinceShown && Missions.Lines[Index].bDone)
			{
				return true;
			}
		}

		return false;
	}

	//방송해야 하는 일인지 여부. 나머지는 장비만 있으면 할 수 있음
	bool NeedsBroadcast(EMissionConditionType Type)
	{
		return Type == EMissionConditionType::Broadcasting || Type == EMissionConditionType::Viewers || Type == EMissionConditionType::ClipSaved;
	}

	//열려 있지 않은 채널로 방송해야 하는 묶음인지 여부. 장비가 없거나 개설하기 전에는 할 수 없음
	bool NeedsClosedChannel(const FMissionGroupDefinition& Group, const FMissionContext& Context)
	{
		return Algo::AnyOf(Group.Lines, [&Context](const FMissionLineDefinition& Line)
		{
			return NeedsBroadcast(Line.Condition.Type) && !Context.Progress.FindChannel(Line.Condition.ChannelId);
		});
	}

	void Close(FMissionProgress& Missions, bool bCompleted)
	{
		if (bCompleted)
		{
			Missions.CompletedGroups.Add(Missions.ActiveGroup);
		}

		DEBUG_LOG(TEXT("임무 %s: %s"), bCompleted ? TEXT("완료") : TEXT("거둠"), *Missions.ActiveGroup.ToString());
		Missions.ActiveGroup = NAME_None;
		Missions.Lines.Reset();
	}

	void Open(const FMissionGroupDefinition& Group, const FMissionContext& Context, FMissionProgress& Missions)
	{
		Missions.ActiveGroup = Group.GroupId;
		Missions.Lines.Reset();

		for (const FMissionLineDefinition& Line : Group.Lines)
		{
			Missions.Lines.AddDefaulted_GetRef().StartCount = Line.bSinceShown ? MissionRules::GetCount(Line.Condition, Context) : 0;
		}

		UpdateLines(Group, Context, Missions);
		DEBUG_LOG(TEXT("임무 시작: %s"), *Group.GroupId.ToString());
	}

	//다음에 띄울 묶음. 튜토리얼은 차례를 지키고, 그 뒤에는 조건이 맞는 것 중 앞의 것
	const FMissionGroupDefinition* FindNext(const UMissionCatalog& Catalog, const FMissionContext& Context, FMissionProgress& Missions)
	{
		if (Missions.bTutorial)
		{
			const FMissionGroupDefinition* Next = Catalog.TutorialGroups.FindByPredicate([&Missions](const FMissionGroupDefinition& Group) { return !Missions.CompletedGroups.Contains(Group.GroupId); });

			if (Next)
			{
				return MissionRules::CanStart(*Next, Context) ? Next : nullptr;
			}

			Missions.bTutorial = false;
			DEBUG_LOG(TEXT("튜토리얼 완료"));
		}

		return Catalog.OnceGroups.FindByPredicate([&Missions, &Context](const FMissionGroupDefinition& Group)
		{
			return !Missions.CompletedGroups.Contains(Group.GroupId) && !NeedsClosedChannel(Group, Context) && MissionRules::CanStart(Group, Context);
		});
	}
}

int32 MissionRules::GetCount(const FMissionCondition& Condition, const FMissionContext& Context)
{
	//장비로 하는 일은 채널을 열지 않아도 셈
	const FChannelState* State = Context.Progress.FindOpenOrClosedChannel(Condition.ChannelId);

	switch (Condition.Type)
	{
	case EMissionConditionType::Action:
		return Condition.ChannelId.IsNone() ? Context.Progress.GetActionCount(Condition.Name) : State ? State->ActionCounts.FindRef(Condition.Name) : 0;
	case EMissionConditionType::Purchased:
		return Context.Progress.GetPurchaseCount(Condition.Name);
	case EMissionConditionType::Raining:
		return IsRainy(Context.Weather) ? 1 : 0;
	case EMissionConditionType::NotRaining:
		return IsRainy(Context.Weather) || Context.RainStrength > 0.f ? 0 : 1;
	case EMissionConditionType::TimeReached:
		return Context.TotalMinutes >= Condition.Value * GameTime::MinutesPerHour ? 1 : 0;
	case EMissionConditionType::ScriptedRainEnded:
	{
		const int32 RainEndMinutes = Context.Progress.GetMissions().RainEndMinutes;
		return RainEndMinutes != INDEX_NONE && Context.TotalMinutes >= RainEndMinutes ? 1 : 0;
	}
	default:
		break;
	}

	const bool bNeedsOpened = Condition.Type == EMissionConditionType::ChannelOpened || NeedsBroadcast(Condition.Type);

	if (!State || (bNeedsOpened && !Context.Progress.FindChannel(Condition.ChannelId)))
	{
		return 0;
	}

	switch (Condition.Type)
	{
	case EMissionConditionType::ChannelOpened:
		return 1;
	case EMissionConditionType::Broadcasting:
		return State->BroadcastState != EBroadcastState::Offline ? 1 : 0;
	case EMissionConditionType::Gauge:
	{
		const float* Lowest = Algo::MinElement(State->Gauges);
		return Lowest && *Lowest >= Condition.Value ? 1 : 0;
	}
	case EMissionConditionType::Viewers:
		return FMath::FloorToInt32(State->Viewers);
	case EMissionConditionType::ClipSaved:
	{
		int32 Total = 0;

		for (const TPair<FName, int32>& Clip : State->ClipCounts)
		{
			Total += Clip.Value;
		}

		return Total;
	}
	default:
		break;
	}

	const TOptional<FChannelContext> Channel = Context.FindChannel(Condition.ChannelId);

	if (!Channel)
	{
		return 0;
	}

	const UChannelBehavior& Behavior = Channel->Definition.GetBehavior();

	switch (Condition.Type)
	{
	case EMissionConditionType::MainOn:
		return Behavior.IsMainOff(*Channel, *State) ? 0 : 1;
	case EMissionConditionType::MainOff:
		return Behavior.IsMainOff(*Channel, *State) ? 1 : 0;
	case EMissionConditionType::Status:
		return Behavior.GetStatusCount(*Channel, *State, Condition.Name);
	default:
		return 0;
	}
}

int32 MissionRules::GetRequired(const FMissionCondition& Condition)
{
	switch (Condition.Type)
	{
	case EMissionConditionType::Action:
	case EMissionConditionType::Purchased:
	case EMissionConditionType::Viewers:
	case EMissionConditionType::ClipSaved:
	case EMissionConditionType::Status:
		return FMath::Max(Condition.Count, 1);
	default:
		return 1;
	}
}

bool MissionRules::IsMet(const FMissionCondition& Condition, const FMissionContext& Context)
{
	return GetCount(Condition, Context) >= GetRequired(Condition);
}

bool MissionRules::CanStart(const FMissionGroupDefinition& Group, const FMissionContext& Context)
{
	const auto Met = [&Context](const FMissionCondition& Condition) { return IsMet(Condition, Context); };

	if (Algo::AnyOf(Group.AlternativeStarts, Met))
	{
		return true;
	}

	return Group.StartConditions.IsEmpty() ? Group.AlternativeStarts.IsEmpty() : Algo::AllOf(Group.StartConditions, Met);
}

void MissionRules::Advance(const UMissionCatalog& Catalog, const FMissionContext& Context, FMissionProgress& Missions)
{
	if (!Missions.ActiveGroup.IsNone())
	{
		const FMissionGroupDefinition* Active = Catalog.FindGroup(Missions.ActiveGroup);

		if (!Active)
		{
			//저장 뒤 정의에서 지워진 묶음
			Close(Missions, false);
		}
		else if (Missions.Lines.Num() == Active->Lines.Num() && IsAllDone(Missions))
		{
			Close(Missions, true);
		}
		else
		{
			UpdateLines(*Active, Context, Missions);

			//한 번만 뜨는 묶음은 손대기 전에 까닭이 없어지거나 앞선 묶음이 뜰 때가 되면 거두고 다음 기회에 다시 띄움
			//방송할 채널이 폐쇄되면 하던 중이라도 거둠
			const bool bKeep = HasProgress(*Active, Missions) && !NeedsClosedChannel(*Active, Context);

			if (Missions.bTutorial || IsAllDone(Missions) || bKeep || FindNext(Catalog, Context, Missions) == Active)
			{
				return;
			}

			Close(Missions, false);
		}
	}

	while (const FMissionGroupDefinition* Next = FindNext(Catalog, Context, Missions))
	{
		Open(*Next, Context, Missions);

		if (!IsAllDone(Missions))
		{
			return;
		}

		//이미 다 해 둔 묶음은 띄우지 않음
		Close(Missions, true);
	}
}

FMissionGroup MissionRules::MakeDisplay(const UMissionCatalog& Catalog, const FMissionContext& Context, const FMissionProgress& Missions)
{
	FMissionGroup Display;
	const FMissionGroupDefinition* Active = Catalog.FindGroup(Missions.ActiveGroup);

	if (!Active || Missions.Lines.Num() != Active->Lines.Num())
	{
		return Display;
	}

	Display.Id = Active->GroupId;
	Display.Title = Active->Title;

	for (int32 Index = 0; Index < Active->Lines.Num(); ++Index)
	{
		const FMissionLineDefinition& Definition = Active->Lines[Index];
		FMissionLine& Line = Display.Lines.AddDefaulted_GetRef();
		Line.Label = Definition.Label;
		Line.Required = GetRequired(Definition.Condition);
		Line.Count = Missions.Lines[Index].bDone ? Line.Required : FMath::Min(GetLineCount(Definition, Missions.Lines[Index], Context), Line.Required);
	}

	return Display;
}

bool MissionRules::WantsRain(const UMissionCatalog& Catalog, const FMissionProgress& Missions)
{
	return Algo::AnyOf(Catalog.TutorialGroups, [&Missions](const FMissionGroupDefinition& Group)
	{
		const bool bCompleted = Missions.CompletedGroups.Contains(Group.GroupId);

		for (int32 Index = 0; Index < Group.Lines.Num(); ++Index)
		{
			const bool bDone = bCompleted || (Missions.ActiveGroup == Group.GroupId && Missions.Lines.IsValidIndex(Index) && Missions.Lines[Index].bDone);

			if (Group.Lines[Index].bSchedulesRain && bDone)
			{
				return true;
			}
		}

		return false;
	});
}
