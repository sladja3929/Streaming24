// Fill out your copyright notice in the Description page of Project Settings.

#include "Clock/DayPhase.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogDayPhase, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogDayPhase, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

EDayPhase FDayPhaseSchedule::GetPhase(float MinuteOfDay) const
{
	for (int32 Index = static_cast<int32>(EDayPhase::Count) - 1; Index >= 0; --Index)
	{
		const EDayPhase Phase = static_cast<EDayPhase>(Index);

		if (MinuteOfDay >= GetStartMinute(Phase))
		{
			return Phase;
		}
	}

	return EDayPhase::Night;
}

FDayPhaseWeights FDayPhaseSchedule::GetWeights(float MinuteOfDay) const
{
	FDayPhaseWeights Weights;
	const float HalfBlend = BlendMinutes * 0.5f;
	constexpr int32 PhaseCount = static_cast<int32>(EDayPhase::Count);

	for (int32 Index = 0; Index < PhaseCount; ++Index)
	{
		const EDayPhase Phase = static_cast<EDayPhase>(Index);
		//자정을 사이에 둔 경계도 가까운 쪽 거리로 계산
		const float Offset = FMath::Wrap(MinuteOfDay - GetStartMinute(Phase), -GameTime::MinutesPerDay * 0.5f, GameTime::MinutesPerDay * 0.5f);

		if (FMath::Abs(Offset) < HalfBlend)
		{
			const EDayPhase Previous = static_cast<EDayPhase>((Index + PhaseCount - 1) % PhaseCount);
			const float Alpha = (Offset + HalfBlend) / BlendMinutes;
			Weights[Phase] = Alpha;
			Weights[Previous] = 1.f - Alpha;
			return Weights;
		}
	}

	Weights[GetPhase(MinuteOfDay)] = 1.f;
	return Weights;
}

bool FDayPhaseSchedule::IsValid() const
{
	const float BlendHours = BlendMinutes / GameTime::MinutesPerHour;
	const auto IsLongEnough = [BlendHours](float Start, float End)
	{
		return End > Start && End - Start >= BlendHours;
	};

	return IsLongEnough(MorningStartHour, DayStartHour) && IsLongEnough(DayStartHour, EveningStartHour)
		&& IsLongEnough(EveningStartHour, NightStartHour) && IsLongEnough(NightStartHour, MorningStartHour + 24.f);
}

float FDayPhaseSchedule::GetStartMinute(EDayPhase Phase) const
{
	switch (Phase)
	{
	case EDayPhase::Morning:
		return MorningStartHour * GameTime::MinutesPerHour;
	case EDayPhase::Day:
		return DayStartHour * GameTime::MinutesPerHour;
	case EDayPhase::Evening:
		return EveningStartHour * GameTime::MinutesPerHour;
	default:
		return NightStartHour * GameTime::MinutesPerHour;
	}
}
