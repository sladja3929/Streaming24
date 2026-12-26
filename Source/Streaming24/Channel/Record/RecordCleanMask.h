//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

//판 한 면에서 닦은 자리. 판 메시의 로컬 XY를 격자로 나눠 기록하고, 라벨과 판 바깥은 닦을 자리에서 뺌
class STREAMING24_API FRecordCleanMask
{
public:
#pragma region "Public Variables"
	static constexpr int32 GridSize = 32;
#pragma endregion

#pragma region "Public Functions"
	//반지름은 cm. 모든 자리를 닦지 않은 상태로 되돌림
	void Reset(float InDiscRadius, float LabelRadius);

	//From에서 To까지 도구를 문지름. 새로 닦인 비율(0~1) 반환
	float Wipe(const FVector2D& From, const FVector2D& To, float BrushRadius);

	float GetCleanRatio() const { return GrooveCount > 0 ? static_cast<float>(CleanCount) / GrooveCount : 0.f; }

	//가장자리에 조금 남은 자리는 다 닦은 것으로 봄
	bool IsDone() const { return GetCleanRatio() >= 0.95f; }

	void MarkAllClean();

	//먼지가 남은 자리는 255, 닦은 자리는 0. X가 가로, Y가 세로인 GridSize 정사각 그림
	const TArray<uint8>& GetPixels() const { return Pixels; }
#pragma endregion

private:
#pragma region "Private Variables"
	float DiscRadius = 0.f;

	TArray<uint8> Pixels;

	//닦을 자리인지 여부
	TBitArray<> Groove;

	int32 GrooveCount = 0;

	int32 CleanCount = 0;
#pragma endregion
};
