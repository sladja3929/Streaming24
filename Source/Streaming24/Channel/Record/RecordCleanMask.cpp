//Fill out your copyright notice in the Description page of Project Settings.

#include "Channel/Record/RecordCleanMask.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogRecordCleanMask, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogRecordCleanMask, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void FRecordCleanMask::Reset(float InDiscRadius, float LabelRadius)
{
	DiscRadius = InDiscRadius;
	Pixels.Init(255, GridSize * GridSize);
	Groove.Init(false, GridSize * GridSize);
	GrooveCount = 0;
	CleanCount = 0;

	for (int32 Index = 0; Index < Pixels.Num(); ++Index)
	{
		const FVector2D Cell = (FVector2D(Index % GridSize + 0.5, Index / GridSize + 0.5) / GridSize * 2. - FVector2D::One()) * DiscRadius;
		const double Distance = Cell.Size();

		if (Distance >= LabelRadius && Distance <= DiscRadius)
		{
			Groove[Index] = true;
			++GrooveCount;
		}
	}
}

float FRecordCleanMask::Wipe(const FVector2D& From, const FVector2D& To, float BrushRadius)
{
	int32 NewCount = 0;

	for (int32 Index = 0; Index < Pixels.Num(); ++Index)
	{
		if (Pixels[Index] == 0)
		{
			continue;
		}

		const FVector2D Cell = (FVector2D(Index % GridSize + 0.5, Index / GridSize + 0.5) / GridSize * 2. - FVector2D::One()) * DiscRadius;

		if (FMath::PointDistToSegmentSquared(FVector(Cell, 0.), FVector(From, 0.), FVector(To, 0.)) <= FMath::Square(BrushRadius))
		{
			Pixels[Index] = 0;
			NewCount += Groove[Index] ? 1 : 0;
		}
	}

	CleanCount += NewCount;
	return GrooveCount > 0 ? static_cast<float>(NewCount) / GrooveCount : 0.f;
}

void FRecordCleanMask::MarkAllClean()
{
	Pixels.Init(0, GridSize * GridSize);
	CleanCount = GrooveCount;
}
