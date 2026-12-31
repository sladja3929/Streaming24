// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Theme/ThemePaintWidgets.h"
#include "Brushes/SlateColorBrush.h"
#include "Clock/DayPhase.h"
#include "Data/StreamTuningData.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Sky/StreamSkyMath.h"
#include "Widgets/SLeafWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogThemePaintWidgets, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogThemePaintWidgets, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//타원 위의 한 점. 각도는 라디안이며 0이 오른쪽, 화면 좌표라 커질수록 시계 방향
	FVector2f GetEllipsePoint(const FVector2f& Center, const FVector2f& Radii, float Angle)
	{
		return Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radii;
	}

	TArray<FVector2f> MakeArcPoints(const FVector2f& Center, const FVector2f& Radii, float StartAngle, float EndAngle)
	{
		constexpr float SegmentAngle = UE_PI / 32.f;
		const int32 SegmentCount = FMath::Max(1, FMath::CeilToInt32(FMath::Abs(EndAngle - StartAngle) / SegmentAngle));
		TArray<FVector2f> Points;
		Points.Reserve(SegmentCount + 1);

		for (int32 Index = 0; Index <= SegmentCount; ++Index)
		{
			Points.Add(GetEllipsePoint(Center, Radii, FMath::Lerp(StartAngle, EndAngle, static_cast<float>(Index) / SegmentCount)));
		}

		return Points;
	}

	void AddWeighted(FSkyDialColors& Sum, const FSkyDialColors& Colors, float Weight)
	{
		Sum.Top += Colors.Top * Weight;
		Sum.Bottom += Colors.Bottom * Weight;
	}
}

class SSkyDial : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSkyDial) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		SetCanTick(false);
	}

	void SetLook(float InCornerRadius, float InBodySize)
	{
		CornerRadius = InCornerRadius;
		BodySize = InBodySize;
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	//Body가 nullptr이면 해와 달을 그리지 않음
	void SetSky(const FSkyDialColors& InSky, float InStarOpacity, float InArc, const FStreamUIIcon* Body)
	{
		Sky = InSky;
		StarOpacity = InStarOpacity;
		Arc = InArc;
		BodyBrush.SetResourceObject(Body ? Body->Texture.Get() : nullptr);
		BodyTint = Body ? Body->Tint : FLinearColor::Transparent;
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		return FVector2D(92.0, 48.0);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
		const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
		const FPaintGeometry Whole = AllottedGeometry.ToPaintGeometry();

		//Orient_Horizontal은 색이 위에서 아래로 바뀜
		TArray<FSlateGradientStop> Stops;
		Stops.Emplace(FVector2f::ZeroVector, Sky.Top * Tint);
		Stops.Emplace(Size, Sky.Bottom * Tint);
		FSlateDrawElement::MakeGradient(OutDrawElements, LayerId, Whole, MoveTemp(Stops), Orient_Horizontal, ESlateDrawEffect::None, FVector4f(CornerRadius, CornerRadius, CornerRadius, CornerRadius));

		PaintStars(AllottedGeometry, OutDrawElements, LayerId + 1, Tint);

		//해와 달이 지평선에 걸쳐도 창 밖으로 나가지 않게 반지름만큼 안쪽에 길을 둠
		const float Margin = BodySize * 0.5f + 3.f;
		const FVector2f Center(Size.X * 0.5f, Size.Y - Margin);
		const FVector2f Radii(FMath::Max(0.f, Size.X * 0.5f - Margin), FMath::Max(0.f, Center.Y - Margin));
		const float BodyAngle = UE_PI * (1.f + Arc);
		const float LineThickness = 1.5f * AllottedGeometry.Scale;
		const FLinearColor LineColor = FLinearColor::White * Tint;
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Whole, { FVector2f(6.f, Center.Y), FVector2f(Size.X - 6.f, Center.Y) }, ESlateDrawEffect::None, LineColor.CopyWithNewOpacity(LineColor.A * 0.4f), true, LineThickness);

		//지나온 길은 진하게, 남은 길은 흐리게 표시
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Whole, MakeArcPoints(Center, Radii, BodyAngle, UE_TWO_PI), ESlateDrawEffect::None, LineColor.CopyWithNewOpacity(LineColor.A * 0.3f), true, LineThickness);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Whole, MakeArcPoints(Center, Radii, UE_PI, BodyAngle), ESlateDrawEffect::None, LineColor.CopyWithNewOpacity(LineColor.A * 0.8f), true, LineThickness);

		if (BodyBrush.GetResourceObject())
		{
			const FVector2f BodyPosition = GetEllipsePoint(Center, Radii, BodyAngle) - FVector2f(BodySize * 0.5f);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(FVector2f(BodySize), FSlateLayoutTransform(BodyPosition)), &BodyBrush, ESlateDrawEffect::None, BodyTint * Tint);
		}

		return LayerId + 2;
	}

private:
	void PaintStars(const FGeometry& AllottedGeometry, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FLinearColor& Tint) const
	{
		if (StarOpacity <= 0.f)
		{
			return;
		}

		//창 크기에 대한 비율. 달이 지나는 길과 겹치지 않는 자리
		static const FVector2f Stars[] = { { 0.1f, 0.24f }, { 0.24f, 0.13f }, { 0.4f, 0.55f }, { 0.58f, 0.44f }, { 0.78f, 0.14f }, { 0.91f, 0.3f } };
		const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());

		for (const FVector2f& Star : Stars)
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(FVector2f(2.f), FSlateLayoutTransform(Star * Size)), &StarBrush, ESlateDrawEffect::None, (FLinearColor::White * Tint).CopyWithNewOpacity(Tint.A * StarOpacity * 0.7f));
		}
	}

	FSkyDialColors Sky;
	FSlateBrush BodyBrush;
	FSlateColorBrush StarBrush = FSlateColorBrush(FLinearColor::White);
	FLinearColor BodyTint = FLinearColor::Transparent;
	float StarOpacity = 0.f;
	float Arc = 0.f;
	float CornerRadius = 10.f;
	float BodySize = 20.f;
};

TSharedRef<SWidget> USkyDial::RebuildWidget()
{
	Dial = SNew(SSkyDial);
	return Dial.ToSharedRef();
}

void USkyDial::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	ApplyToSlate();
}

void USkyDial::SetTime(float MinuteOfDay, const UStreamTuningData& Tuning)
{
	const FStreamCelestialPose Pose = StreamSky::GetCelestialPose(MinuteOfDay / GameTime::MinutesPerHour, Tuning);
	const FDayPhaseWeights Weights = Tuning.PhaseSchedule.GetWeights(MinuteOfDay);
	bSunUp = Pose.bSunUp;
	Arc = Pose.Arc;
	Sky = { FLinearColor(0.f, 0.f, 0.f, 0.f), FLinearColor(0.f, 0.f, 0.f, 0.f) };
	AddWeighted(Sky, MorningSky, Weights[EDayPhase::Morning]);
	AddWeighted(Sky, DaySky, Weights[EDayPhase::Day]);
	AddWeighted(Sky, EveningSky, Weights[EDayPhase::Evening]);
	AddWeighted(Sky, NightSky, Weights[EDayPhase::Night]);
	StarOpacity = Weights[EDayPhase::Night];
	ApplyToSlate();
}

void USkyDial::ApplyToSlate()
{
	if (Dial)
	{
		const FStreamUIIcon* Body = UStreamUITheme::Get()->FindIcon(bSunUp ? TEXT("Sky_Sun") : TEXT("Sky_Moon"));
		BodyTexture = Body ? Body->Texture : nullptr;
		Dial->SetLook(CornerRadius, BodySize);
		Dial->SetSky(Sky, StarOpacity, Arc, Body);
	}
}

void USkyDial::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	Dial.Reset();
}
