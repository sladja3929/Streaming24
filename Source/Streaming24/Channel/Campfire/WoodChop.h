//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

//한 번 내려친 결과
enum class EWoodChopResult : uint8
{
	//나무를 맞히지 못함
	Missed,
	//갈라지지 않고 금만 감
	Cracked,
	//토막이 반으로 갈라짐
	Halved,
	//반쪽 하나가 두 조각으로 갈라짐
	Quartered
};

struct FWoodChopStrike
{
	EWoodChopResult Result = EWoodChopResult::Missed;

	//맞은 반쪽 (0 왼쪽, 1 오른쪽). 토막이 갈라지기 전이면 INDEX_NONE
	int32 Half = INDEX_NONE;
};

//절단목 하나를 패는 규칙. 토막 → 반쪽 둘 → 조각 넷. 월드를 필요로 하지 않음
//조준 위치는 토막 반지름을 1로 본 좌표 (X 오른쪽, Y 앞쪽, 원점은 토막 가운데)
struct STREAMING24_API FWoodChop
{
	//반쪽으로 갈라진 뒤 오른쪽 반쪽의 가운데. 왼쪽은 X를 뒤집은 자리
	static const FVector2D HalfCenter;

	//앞뒤로 빗나간 거리는 이 비율로만 침. 서서 내려다보면 앞뒤 거리를 가늠하기 어려움
	static constexpr float DepthWeight = 0.5f;

	//가운데로 보는 거리. 이보다 멀면 가장자리
	static constexpr float BlockCenterRadius = 0.55f;
	static constexpr float HalfCenterRadius = 0.5f;

	//나무를 맞힌 것으로 보는 거리
	static constexpr float BlockHitRadius = 1.4f;
	static constexpr float HalfHitRadius = 1.3f;

	//ExtraHits는 처음 반으로 쪼갤 때 더 드는 타수
	explicit FWoodChop(int32 ExtraHits = 0) : BlockHitsLeft(1 + FMath::Max(ExtraHits, 0)) {}

	//내려칠 조각과 결과를 정하고 상태를 바꿈
	FWoodChopStrike Strike(const FVector2D& Aim);

	bool IsHalved() const { return BlockHitsLeft <= 0; }

	bool IsHalfDone(int32 Half) const { return bHalfDone[Half]; }

	//토막에 금이 갔는지 여부
	bool IsBlockCracked() const { return bBlockCracked; }

	bool IsHalfCracked(int32 Half) const { return bHalfCracked[Half]; }

	bool IsFinished() const { return bHalfDone[0] && bHalfDone[1]; }

private:
	int32 BlockHitsLeft = 1;

	bool bBlockCracked = false;

	//가장자리를 친 벌은 조각마다 한 번뿐이라 금이 간 뒤에는 어디를 쳐도 됨
	bool bBlockEdgeHit = false;

	bool bHalfCracked[2] = { false, false };

	bool bHalfDone[2] = { false, false };

	static float GetDistance(const FVector2D& Aim, const FVector2D& Center);
};
