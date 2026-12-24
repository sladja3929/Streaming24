// Fill out your copyright notice in the Description page of Project Settings.

#include "Sleep/SleepReport.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogSleepReport, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogSleepReport, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

double FSleepReport::GetRevenue() const
{
	double Total = 0.0;

	for (const FSleepChannelReport& Channel : Channels)
	{
		Total += Channel.Revenue;
	}

	return Total;
}

void FSleepReportRecorder::Begin(int32 TotalMinutes, EStreamWeather Weather, TConstArrayView<FChannelState> Channels)
{
	Report = FSleepReport();
	Report.StartMinutes = TotalMinutes;
	Report.EndMinutes = TotalMinutes;
	Report.Weathers.Add({ Weather, TotalMinutes, TotalMinutes });
	Progresses.Reset();

	for (const FChannelState& State : Channels)
	{
		AddChannel(State);
	}
}

void FSleepReportRecorder::AddChannel(const FChannelState& State)
{
	FSleepChannelReport& Channel = Report.Channels.AddDefaulted_GetRef();
	Channel.ChannelId = State.ChannelId;
	Channel.StartViewers = State.Viewers;
	Channel.StartSubscribers = State.Subscribers;
	Channel.StartGauges = State.Gauges;

	FChannelProgress& Progress = Progresses.AddDefaulted_GetRef();
	Progress.StartRevenue = State.TotalRevenue;
	Progress.LastEventId = State.ActiveClipEvent.EventId;
	Progress.LastEventEndMinutes = State.ActiveClipEvent.EndMinutes;
}

void FSleepReportRecorder::Record(int32 TotalMinutes, EStreamWeather Weather, TConstArrayView<FChannelState> Channels)
{
	Report.EndMinutes = TotalMinutes;

	if (Report.Weathers.IsEmpty() || Report.Weathers.Last().Weather != Weather)
	{
		Report.Weathers.Add({ Weather, TotalMinutes, TotalMinutes });
	}

	Report.Weathers.Last().EndMinutes = TotalMinutes;

	for (const FChannelState& State : Channels)
	{
		const int32 Index = Report.Channels.IndexOfByPredicate([&State](const FSleepChannelReport& Channel) { return Channel.ChannelId == State.ChannelId; });

		if (Index == INDEX_NONE)
		{
			AddChannel(State);
			continue;
		}

		FSleepChannelReport& Channel = Report.Channels[Index];
		FChannelProgress& Progress = Progresses[Index];
		Progress.ViewerMinutes += State.Viewers;

		if (State.BroadcastState == EBroadcastState::Live)
		{
			++Channel.LiveMinutes;
		}
		else if (State.BroadcastState == EBroadcastState::Accident)
		{
			++Channel.AccidentMinutes;

			if (Channel.FirstAccidentMinutes == INDEX_NONE)
			{
				Channel.FirstAccidentMinutes = TotalMinutes;
			}
		}

		const FActiveClipEvent& Event = State.ActiveClipEvent;

		if (Event.IsActive() && (Event.EventId != Progress.LastEventId || Event.EndMinutes != Progress.LastEventEndMinutes))
		{
			Progress.LastEventId = Event.EventId;
			Progress.LastEventEndMinutes = Event.EndMinutes;
			Channel.MissedEvents.Add({ Event.EventId, TotalMinutes });
		}
	}
}

FSleepReport FSleepReportRecorder::Finish(TConstArrayView<FChannelState> Channels)
{
	const int32 Minutes = Report.EndMinutes - Report.StartMinutes;

	for (int32 Index = 0; Index < Report.Channels.Num(); ++Index)
	{
		FSleepChannelReport& Channel = Report.Channels[Index];
		const FChannelState* State = Channels.FindByPredicate([&Channel](const FChannelState& Candidate) { return Candidate.ChannelId == Channel.ChannelId; });

		if (!State)
		{
			continue;
		}

		Channel.EndViewers = State->Viewers;
		Channel.EndSubscribers = State->Subscribers;
		Channel.EndGauges = State->Gauges;
		Channel.Revenue = State->TotalRevenue - Progresses[Index].StartRevenue;
		Channel.AverageViewers = Minutes > 0 ? Progresses[Index].ViewerMinutes / Minutes : State->Viewers;

		//자는 동안 시작한 이벤트가 있으면 진행 중인 이벤트는 항상 그 마지막 항목
		if (State->ActiveClipEvent.IsActive() && !Channel.MissedEvents.IsEmpty())
		{
			Channel.MissedEvents.Pop();
		}
	}

	return MoveTemp(Report);
}
