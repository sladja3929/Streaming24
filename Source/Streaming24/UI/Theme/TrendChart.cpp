// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/Theme/TrendChart.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "UI/MoneyFormat.h"
#include "Widgets/SLeafWidget.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogTrendChart, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogTrendChart, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//세로축을 나누는 칸 수의 기준. 1·2·5 단위에 맞추느라 조금 달라짐
	constexpr int32 TargetSteps = 3;

	constexpr float LineWidth = 2.f;
	constexpr float GridWidth = 1.f;
	constexpr float MaxBarWidth = 24.f;
	constexpr float BarGap = 2.f;
	constexpr float BarRadius = 4.f;
	constexpr float MarkerSize = 10.f;
	constexpr float MarkerRing = 2.f;
	constexpr float AreaOpacity = 0.1f;
	constexpr float UnfinishedOpacity = 0.45f;

	//글과 그래프 사이의 간격
	constexpr float TextGap = 10.f;
}

TrendChartAxis::FAxis TrendChartAxis::Make(double LowestValue, double HighestValue, bool bFromZero, double MinStep)
{
	//변화가 작으면 확대하지 않음. 값의 5%도 안 되는 흔들림이 급등락처럼 보이지 않게 함
	const double Spread = FMath::Max3(HighestValue - LowestValue, HighestValue * 0.05, MinStep);
	const bool bZero = bFromZero || LowestValue < Spread;
	//확대하지 않을 때는 값이 가운데에 오게 위아래를 같이 넓힘
	const double Margin = (Spread - (HighestValue - LowestValue)) * 0.5;
	const double Lower = LowestValue - Margin;
	const double Upper = bZero ? HighestValue : HighestValue + Margin;
	const double RawStep = (bZero ? FMath::Max(HighestValue, MinStep) : Spread) / TargetSteps;
	const double Magnitude = FMath::Pow(10.0, FMath::FloorToDouble(FMath::LogX(10.0, RawStep)));
	const double Ratio = RawStep / Magnitude;

	FAxis Axis;
	Axis.Step = FMath::Max((Ratio <= 1.0 ? 1.0 : Ratio <= 2.0 ? 2.0 : Ratio <= 5.0 ? 5.0 : 10.0) * Magnitude, MinStep);
	Axis.Min = bZero ? 0.0 : FMath::FloorToDouble(Lower / Axis.Step) * Axis.Step;
	Axis.Max = FMath::Max(FMath::CeilToDouble(Upper / Axis.Step) * Axis.Step, Axis.Min + Axis.Step);
	return Axis;
}

class STrendChart : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(STrendChart) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		SetCanTick(false);
	}

	void SetLook(ETrendChartKind InKind, const FLinearColor& InSeries, const FLinearColor& InSurface, const FSlateFontInfo& InFont)
	{
		const UStreamUITheme& Theme = *UStreamUITheme::Get();
		Kind = InKind;
		Series = InSeries;
		Font = InFont;
		TextColor = Theme.GetColor(EStreamUIColor::Text);
		MutedColor = Theme.GetColor(EStreamUIColor::TextMuted);
		GridColor = Theme.GetColor(EStreamUIColor::Text).CopyWithNewOpacity(0.12f);
		MarkerBrush = FSlateRoundedBoxBrush(InSeries, MarkerSize * 0.5f + MarkerRing, InSurface, MarkerRing);
		TipBrush = FSlateRoundedBoxBrush(Theme.GetColor(EStreamUIColor::Background), 6.f, GridColor, GridWidth);
		BarBrush = FSlateRoundedBoxBrush(FLinearColor::White, FVector4(BarRadius, BarRadius, 0.f, 0.f));
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	void SetPoints(const TArray<FTrendChartPoint>& InPoints, ETrendChartUnit InUnit)
	{
		Points = InPoints;
		Unit = InUnit;
		Hovered = Points.IsValidIndex(Hovered) ? Hovered : INDEX_NONE;
		double Lowest = 0.0;
		double Highest = 0.0;

		for (int32 Index = 0; Index < Points.Num(); ++Index)
		{
			Lowest = Index == 0 ? Points[Index].Value : FMath::Min(Lowest, Points[Index].Value);
			Highest = Index == 0 ? Points[Index].Value : FMath::Max(Highest, Points[Index].Value);
		}

		Axis = TrendChartAxis::Make(Lowest, Highest, Kind == ETrendChartKind::Bar, Unit == ETrendChartUnit::Money ? 0.01 : 1.0);
		Invalidate(EInvalidateWidgetReason::Paint);
	}

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
	{
		return FVector2D(400.0, 240.0);
	}

	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		const FPlot Plot = MakePlot(MyGeometry);
		const FVector2f Position = FVector2f(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));

		//점이나 막대를 정확히 가리키지 않아도 그 날의 칸 안이면 반응
		SetHovered(Points.IsEmpty() ? INDEX_NONE : FMath::Clamp(FMath::FloorToInt32((Position.X - Plot.Left) / Plot.SlotWidth), 0, Points.Num() - 1));
		return FReply::Unhandled();
	}

	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override
	{
		SLeafWidget::OnMouseLeave(MouseEvent);
		SetHovered(INDEX_NONE);
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		const FPlot Plot = MakePlot(AllottedGeometry);
		const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();
		const FPainter Painter = { AllottedGeometry, OutDrawElements, Font, Tint };
		PaintAxis(Painter, LayerId, Plot);

		if (Points.IsEmpty())
		{
			return LayerId;
		}

		PaintLabels(Painter, LayerId, Plot);

		if (Kind == ETrendChartKind::Bar)
		{
			PaintBars(Painter, LayerId + 1, Plot);
		}
		else
		{
			PaintLine(Painter, LayerId + 1, Plot);
		}

		if (Points.IsValidIndex(Hovered))
		{
			PaintTip(Painter, LayerId + 3, Plot);
		}

		return LayerId + 4;
	}

private:
	//글을 뺀 그래프의 자리
	struct FPlot
	{
		float Left = 0.f;
		float Top = 0.f;
		float Right = 0.f;
		float Bottom = 0.f;
		float SlotWidth = 1.f;
	};

	struct FPainter
	{
		const FGeometry& Geometry;
		FSlateWindowElementList& Elements;
		const FSlateFontInfo& Font;
		FLinearColor Tint;

		void Line(int32 Layer, TArray<FVector2f> Line, const FLinearColor& Color, float Width) const
		{
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Line), ESlateDrawEffect::None, Color * Tint, true, Width * Geometry.Scale);
		}

		void Box(int32 Layer, const FVector2f& Position, const FVector2f& Size, const FSlateBrush& Brush, const FLinearColor& Color) const
		{
			FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position)), &Brush, ESlateDrawEffect::None, Brush.TintColor.GetSpecifiedColor() * Color * Tint);
		}

		void Text(int32 Layer, const FVector2f& Position, const FText& Text, const FLinearColor& Color) const
		{
			FSlateDrawElement::MakeText(Elements, Layer, Geometry.ToPaintGeometry(Measure(Text, Font), FSlateLayoutTransform(Position)), Text, Font, ESlateDrawEffect::None, Color * Tint);
		}
	};

	static FVector2f Measure(const FText& Text, const FSlateFontInfo& Font)
	{
		return FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font));
	}

	FText FormatValue(double Value) const
	{
		return Unit == ETrendChartUnit::Money ? MoneyFormat::Text(Value) : FText::AsNumber(FMath::RoundToInt64(Value));
	}

	FPlot MakePlot(const FGeometry& Geometry) const
	{
		const FVector2f Size = FVector2f(Geometry.GetLocalSize());
		const float TextHeight = Measure(INVTEXT("0"), Font).Y;
		float AxisWidth = 0.f;

		for (double Value = Axis.Min; Value <= Axis.Max + Axis.Step * 0.5; Value += Axis.Step)
		{
			AxisWidth = FMath::Max(AxisWidth, Measure(FormatValue(Value), Font).X);
		}

		FPlot Plot;
		Plot.Left = AxisWidth + TextGap;
		//마우스를 올렸을 때의 글이 그래프를 가리지 않게 위를 비움
		Plot.Top = TextHeight + 20.f;
		Plot.Right = FMath::Max(Size.X, Plot.Left + 1.f);
		Plot.Bottom = FMath::Max(Size.Y - TextHeight - TextGap, Plot.Top + 1.f);
		Plot.SlotWidth = (Plot.Right - Plot.Left) / FMath::Max(Points.Num(), 1);
		return Plot;
	}

	float GetX(const FPlot& Plot, int32 Index) const
	{
		return Plot.Left + Plot.SlotWidth * (Index + 0.5f);
	}

	float GetY(const FPlot& Plot, double Value) const
	{
		return FMath::Lerp(Plot.Bottom, Plot.Top, static_cast<float>((Value - Axis.Min) / (Axis.Max - Axis.Min)));
	}

	void SetHovered(int32 Index)
	{
		if (Hovered != Index)
		{
			Hovered = Index;
			Invalidate(EInvalidateWidgetReason::Paint);
		}
	}

	void PaintAxis(const FPainter& Painter, int32 Layer, const FPlot& Plot) const
	{
		for (double Value = Axis.Min; Value <= Axis.Max + Axis.Step * 0.5; Value += Axis.Step)
		{
			const float Y = GetY(Plot, Value);
			const FText Text = FormatValue(Value);
			const FVector2f TextSize = Measure(Text, Font);
			Painter.Line(Layer, { FVector2f(Plot.Left, Y), FVector2f(Plot.Right, Y) }, GridColor, GridWidth);
			Painter.Text(Layer, FVector2f(Plot.Left - TextGap - TextSize.X, Y - TextSize.Y * 0.5f), Text, MutedColor);
		}
	}

	void PaintLabels(const FPainter& Painter, int32 Layer, const FPlot& Plot) const
	{
		float Widest = 1.f;

		for (const FTrendChartPoint& Point : Points)
		{
			Widest = FMath::Max(Widest, Measure(Point.Label, Font).X + TextGap);
		}

		//겹치지 않게 건너뛰되, 마지막 날은 꼭 적음
		const int32 Stride = FMath::Max(FMath::CeilToInt32(Widest / Plot.SlotWidth), 1);

		for (int32 Index = Points.Num() - 1; Index >= 0; Index -= Stride)
		{
			const float Width = Measure(Points[Index].Label, Font).X;
			const float X = FMath::Clamp(GetX(Plot, Index) - Width * 0.5f, Plot.Left, FMath::Max(Plot.Right - Width, Plot.Left));
			Painter.Text(Layer, FVector2f(X, Plot.Bottom + TextGap * 0.8f), Points[Index].Label, MutedColor);
		}
	}

	void PaintBars(const FPainter& Painter, int32 Layer, const FPlot& Plot) const
	{
		const float Width = FMath::Clamp(Plot.SlotWidth - BarGap, 1.f, MaxBarWidth);

		for (int32 Index = 0; Index < Points.Num(); ++Index)
		{
			const float Top = GetY(Plot, Points[Index].Value);
			const float Opacity = Points[Index].bUnfinished ? UnfinishedOpacity : 1.f;
			const FLinearColor Color = Index == Hovered ? FMath::Lerp(Series, FLinearColor::White, 0.12f) : Series;

			if (Plot.Bottom - Top >= 1.f)
			{
				Painter.Box(Layer, FVector2f(GetX(Plot, Index) - Width * 0.5f, Top), FVector2f(Width, Plot.Bottom - Top), BarBrush, Color.CopyWithNewOpacity(Opacity));
			}
		}
	}

	void PaintLine(const FPainter& Painter, int32 Layer, const FPlot& Plot) const
	{
		TArray<FVector2f> Line;

		for (int32 Index = 0; Index < Points.Num(); ++Index)
		{
			Line.Emplace(GetX(Plot, Index), GetY(Plot, Points[Index].Value));
		}

		if (Line.Num() > 1)
		{
			PaintArea(Painter, Layer, Plot, Line);
			Painter.Line(Layer, Line, Series, LineWidth);
		}

		const int32 Marked = Points.IsValidIndex(Hovered) ? Hovered : Points.Num() - 1;

		if (Marked == Hovered)
		{
			Painter.Line(Layer, { FVector2f(Line[Marked].X, Plot.Top), FVector2f(Line[Marked].X, Plot.Bottom) }, MutedColor.CopyWithNewOpacity(0.6f), GridWidth);
		}

		const float Size = MarkerSize + MarkerRing * 2.f;
		Painter.Box(Layer + 1, Line[Marked] - FVector2f(Size * 0.5f), FVector2f(Size), MarkerBrush, FLinearColor::White);
	}

	//선 아래를 옅게 채움
	void PaintArea(const FPainter& Painter, int32 Layer, const FPlot& Plot, const TArray<FVector2f>& Line) const
	{
		const FSlateRenderTransform& Transform = Painter.Geometry.GetAccumulatedRenderTransform();
		const FColor Color = (Series.CopyWithNewOpacity(AreaOpacity) * Painter.Tint).ToFColor(true);
		TArray<FSlateVertex> Vertices;
		TArray<SlateIndex> Indices;

		for (const FVector2f& Point : Line)
		{
			const SlateIndex First = static_cast<SlateIndex>(Vertices.Num());
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Point, FVector2f::ZeroVector, Color));
			Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, FVector2f(Point.X, Plot.Bottom), FVector2f::ZeroVector, Color));

			if (First > 0)
			{
				const SlateIndex Previous = First - 2;
				Indices.Append({ Previous, static_cast<SlateIndex>(Previous + 1), First, First, static_cast<SlateIndex>(Previous + 1), static_cast<SlateIndex>(First + 1) });
			}
		}

		const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(WhiteBrush);
		FSlateDrawElement::MakeCustomVerts(Painter.Elements, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
	}

	void PaintTip(const FPainter& Painter, int32 Layer, const FPlot& Plot) const
	{
		const FTrendChartPoint& Point = Points[Hovered];
		const FVector2f Padding(10.f, 5.f);
		const FVector2f LabelSize = Measure(Point.Label, Font);
		const FText Value = FormatValue(Point.Value);
		const FVector2f Size = FVector2f(LabelSize.X + TextGap + Measure(Value, Font).X, LabelSize.Y) + Padding * 2.f;
		const FVector2f Position(FMath::Clamp(GetX(Plot, Hovered) - Size.X * 0.5f, 0.f, FMath::Max(Plot.Right - Size.X, 0.f)), 0.f);
		Painter.Box(Layer, Position, Size, TipBrush, FLinearColor::White);
		Painter.Text(Layer + 1, Position + Padding, Point.Label, MutedColor);
		Painter.Text(Layer + 1, Position + Padding + FVector2f(LabelSize.X + TextGap, 0.f), Value, TextColor);
	}

	TArray<FTrendChartPoint> Points;
	TrendChartAxis::FAxis Axis;
	FSlateFontInfo Font;
	FSlateBrush MarkerBrush;
	FSlateBrush TipBrush;
	FSlateBrush BarBrush;
	FSlateBrush WhiteBrush = *FCoreStyle::Get().GetBrush("GenericWhiteBox");
	FLinearColor Series;
	FLinearColor TextColor;
	FLinearColor MutedColor;
	FLinearColor GridColor;
	ETrendChartKind Kind = ETrendChartKind::Line;
	ETrendChartUnit Unit = ETrendChartUnit::Count;

	//마우스가 가리키는 날. 없으면 INDEX_NONE
	int32 Hovered = INDEX_NONE;
};

TSharedRef<SWidget> UTrendChart::RebuildWidget()
{
	Chart = SNew(STrendChart);
	return Chart.ToSharedRef();
}

void UTrendChart::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	ApplyToSlate();
}

void UTrendChart::SetPoints(TArray<FTrendChartPoint> InPoints, ETrendChartUnit InUnit)
{
	Points = MoveTemp(InPoints);
	Unit = InUnit;

	if (Chart)
	{
		Chart->SetPoints(Points, Unit);
	}
}

void UTrendChart::ApplyToSlate()
{
	if (Chart)
	{
		const UStreamUITheme& Theme = *UStreamUITheme::Get();
		FSlateFontInfo Font = Theme.Fonts.FindRef(EStreamTextStyle::Caption);
		Font.Size = FontSize;
		Chart->SetLook(Kind, Theme.GetColor(SeriesColor), Theme.GetColor(SurfaceColor), Font);
		Chart->SetPoints(Points, Unit);
	}
}

void UTrendChart::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	Chart.Reset();
}
