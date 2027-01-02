// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Components/Widget.h"
#include "CoreMinimal.h"
#include "UI/Theme/StreamUITheme.h"
#include "TrendChart.generated.h"

class STrendChart;

UENUM(BlueprintType)
enum class ETrendChartKind : uint8
{
	//이어지는 값의 흐름. 변화가 보이도록 세로축이 0에서 시작하지 않을 수 있음
	Line,
	//하루마다 따로 쌓인 양. 세로축은 늘 0부터
	Bar
};

enum class ETrendChartUnit : uint8
{
	Count,
	Money
};

//그래프의 하루
struct FTrendChartPoint
{
	double Value = 0.0;

	//가로축과 마우스를 올렸을 때 나오는 날짜
	FText Label;

	//아직 지나는 중인 날. 막대를 흐리게 그려 끝난 날과 구분
	bool bUnfinished = false;
};

//값 한 가지가 날마다 어떻게 바뀌었는지 보여 주는 작은 그래프. 마우스를 올린 날의 값을 글로 보여 줌
UCLASS()
class STREAMING24_API UTrendChart : public UWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(EditAnywhere, Category = "Theme")
	ETrendChartKind Kind = ETrendChartKind::Line;

	//선과 막대의 색. 글은 늘 글 색을 씀
	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamUIColor SeriesColor = EStreamUIColor::ChartSubscribers;

	//그래프가 놓인 바탕. 점의 테두리에 씀
	UPROPERTY(EditAnywhere, Category = "Theme")
	EStreamUIColor SurfaceColor = EStreamUIColor::Surface;

	UPROPERTY(EditAnywhere, Category = "Theme", meta = (ClampMin = "1"))
	float FontSize = 15.f;
#pragma endregion

#pragma region "Public Functions"
	//오래된 날부터
	void SetPoints(TArray<FTrendChartPoint> InPoints, ETrendChartUnit InUnit);

	virtual void SynchronizeProperties() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual TSharedRef<SWidget> RebuildWidget() override;
#pragma endregion

private:
#pragma region "Private Variables"
	TSharedPtr<STrendChart> Chart;

	TArray<FTrendChartPoint> Points;

	ETrendChartUnit Unit = ETrendChartUnit::Count;
#pragma endregion

#pragma region "Private Functions"
	void ApplyToSlate();
#pragma endregion
};

//그래프의 세로축. 월드와 위젯을 모름
namespace TrendChartAxis
{
	struct FAxis
	{
		double Min = 0.0;
		double Max = 1.0;
		double Step = 1.0;
	};

	//눈금이 1·2·5 단위로 떨어지고 모든 값이 안에 들어오는 축. MinStep보다 잘게 나누지 않음
	STREAMING24_API FAxis Make(double LowestValue, double HighestValue, bool bFromZero, double MinStep);
}
