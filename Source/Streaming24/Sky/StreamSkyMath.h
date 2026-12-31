// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

class UStreamTuningData;

//해·달의 위치와 라이트 방향. 방위는 월드 Yaw
struct STREAMING24_API FStreamCelestialPose
{
	bool bSunUp = true;

	//떠 있는 천체가 뜬 순간 0, 지는 순간 1
	float Arc = 0.f;

	//라이트가 따르는 천체(낮은 해, 밤은 달)를 향하는 방향
	FRotator BodyRotation = FRotator::ZeroRotator;

	//해를 향하는 방향. 밤에는 지평선 아래로 이어짐
	FVector SunDirection = FVector::UpVector;

	//해와 달이 교대할 때 0까지 줄어드는 라이트 배율
	float LightFade = 1.f;

	//라이트는 천체의 반대 방향으로 비춤
	FRotator GetLightRotation() const { return FRotator(-BodyRotation.Pitch, BodyRotation.Yaw + 180.f, 0.f); }
};

//시각을 하늘 표현 값으로 바꾸는 계산. 상태가 없으며 조명과 하늘이 함께 사용
namespace StreamSky
{
	STREAMING24_API FStreamCelestialPose GetCelestialPose(float HourOfDay, const UStreamTuningData& Tuning);

	//게임 시각을 하늘 색 곡선의 시각으로 변환. 일출·일몰 시각을 바꿔도 곡선의 여명·노을이 그 시각에 나타남
	STREAMING24_API float GetCurveHour(float HourOfDay, const UStreamTuningData& Tuning);

	//달 위상 (0 이상 1 미만, 0.5가 보름). 달이 떠 있는 자정이 아니라 정오에 바뀜
	STREAMING24_API float GetMoonPhase(int32 TotalMinutes, int32 CycleDays);

	//별이 돈 비율 (0 이상 1 미만)
	STREAMING24_API float GetStarRotation(double TotalMinutes);
}
