// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Clock/DayPhase.h"
#include "CoreMinimal.h"

//게임 분을 화면에 표시할 글로 변환
namespace GameTimeText
{
	//하루 중 시각. 예: 06:30
	inline FText Clock(int32 TotalMinutes)
	{
		const int32 MinuteOfDay = TotalMinutes % GameTime::MinutesPerDay;
		return FText::FromString(FString::Printf(TEXT("%02d:%02d"), MinuteOfDay / GameTime::MinutesPerHour, MinuteOfDay % GameTime::MinutesPerHour));
	}

	//날짜와 시각. 예: 2일차 06:30
	inline FText DayAndClock(int32 TotalMinutes)
	{
		return FText::Format(NSLOCTEXT("GameTimeText", "DayAndClock", "{0}일차 {1}"), TotalMinutes / GameTime::MinutesPerDay + 1, Clock(TotalMinutes));
	}

	//길이. 예: 5시간 40분, 8시간, 25분
	inline FText Duration(int32 Minutes)
	{
		const int32 Hours = Minutes / GameTime::MinutesPerHour;
		const int32 Rest = Minutes % GameTime::MinutesPerHour;

		if (Hours == 0)
		{
			return FText::Format(NSLOCTEXT("GameTimeText", "Minutes", "{0}분"), Rest);
		}

		return Rest == 0 ? FText::Format(NSLOCTEXT("GameTimeText", "Hours", "{0}시간"), Hours) : FText::Format(NSLOCTEXT("GameTimeText", "HoursMinutes", "{0}시간 {1}분"), Hours, Rest);
	}
}
