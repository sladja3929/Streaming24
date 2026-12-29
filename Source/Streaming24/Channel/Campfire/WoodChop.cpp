//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Campfire/WoodChop.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogWoodChop, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogWoodChop, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

const FVector2D FWoodChop::HalfCenter(1., 0.25);

FWoodChopStrike FWoodChop::Strike(const FVector2D& Aim)
{
	FWoodChopStrike Strike;

	if (!IsHalved())
	{
		const float Distance = GetDistance(Aim, FVector2D::ZeroVector);

		if (Distance > BlockHitRadius)
		{
			return Strike;
		}

		if (Distance > BlockCenterRadius && !bBlockEdgeHit)
		{
			bBlockEdgeHit = true;
		}
		else
		{
			--BlockHitsLeft;
		}

		bBlockCracked = true;
		Strike.Result = IsHalved() ? EWoodChopResult::Halved : EWoodChopResult::Cracked;
		return Strike;
	}

	//남은 반쪽 중 조준한 곳에 가까운 쪽
	float BestDistance = HalfHitRadius;

	for (int32 Half = 0; Half < 2; ++Half)
	{
		const FVector2D Center(Half == 0 ? -HalfCenter.X : HalfCenter.X, HalfCenter.Y);
		const float Distance = GetDistance(Aim, Center);

		if (!bHalfDone[Half] && Distance <= BestDistance)
		{
			BestDistance = Distance;
			Strike.Half = Half;
		}
	}

	if (Strike.Half == INDEX_NONE)
	{
		return Strike;
	}

	if (BestDistance > HalfCenterRadius && !bHalfCracked[Strike.Half])
	{
		bHalfCracked[Strike.Half] = true;
		Strike.Result = EWoodChopResult::Cracked;
	}
	else
	{
		bHalfDone[Strike.Half] = true;
		Strike.Result = EWoodChopResult::Quartered;
	}

	return Strike;
}

float FWoodChop::GetDistance(const FVector2D& Aim, const FVector2D& Center)
{
	return static_cast<float>(FVector2D(Aim.X - Center.X, (Aim.Y - Center.Y) * DepthWeight).Size());
}
