// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/MissionEntryWidget.h"
#include "UI/MissionListWidget.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogMissionEntryWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogMissionEntryWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "MissionEntry"

void UMissionEntryWidget::SetLine(const FMissionLine& Line, bool bAnimate)
{
	const bool bNowDone = Line.IsDone();
	PopRemaining = bNowDone && bAnimate ? (bDone ? PopRemaining : PopTime) : 0.f;
	bDone = bNowDone;

	Mark->SetFill(bDone ? EStreamUIColor::Positive : EStreamUIColor::Background, bDone ? 1.f : 0.f);
	Mark->SetOutline(EStreamUIColor::TextMuted, bDone ? 0.f : 2.f);
	CheckIcon->SetVisibility(bDone ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	const EStreamUIColor TextColor = bDone ? EStreamUIColor::TextMuted : EStreamUIColor::Text;
	LabelText->SetText(Line.Label);
	LabelText->SetColorRole(TextColor);
	CountText->SetText(FText::Format(LOCTEXT("Count", "{0}/{1}"), FMath::Min(Line.Count, Line.Required), Line.Required));
	CountText->SetColorRole(TextColor);
	CountText->SetVisibility(Line.Required > 1 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	ApplyPop();
}

void UMissionEntryWidget::Advance(float DeltaTime)
{
	if (PopRemaining > 0.f)
	{
		PopRemaining = FMath::Max(PopRemaining - DeltaTime, 0.f);
		ApplyPop();
	}
}

void UMissionEntryWidget::ApplyPop()
{
	const float Scale = FMath::InterpEaseIn(1.f, PopScale, PopRemaining / PopTime, 2.f);
	Mark->SetRenderScale(FVector2D(Scale));
}

#undef LOCTEXT_NAMESPACE
