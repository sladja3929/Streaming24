// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/DrowsinessWidget.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Engine/World.h"
#include "Sleep/SleepSubsystem.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogDrowsinessWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogDrowsinessWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UDrowsinessWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	Sleep = GetWorld()->GetSubsystem<USleepSubsystem>();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	Refresh();
}

void UDrowsinessWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	BlinkTime = FMath::Fmod(BlinkTime + InDeltaTime, FMath::Max(BlinkSeconds, 0.1f));
	Refresh();
}

void UDrowsinessWidget::Refresh()
{
	const float Drowsiness = Sleep ? Sleep->GetDrowsiness() : 0.f;
	//흐림 효과는 그리는 것만으로 비용이 들므로 졸리지 않으면 접어 둠
	const ESlateVisibility LayerVisibility = Drowsiness > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	Blur->SetVisibility(LayerVisibility);
	Shade->SetVisibility(LayerVisibility);

	if (Drowsiness <= 0.f)
	{
		//다음에는 눈을 뜬 상태에서 시작
		BlinkTime = 0.f;
		return;
	}

	const float Closed = 0.5f - 0.5f * FMath::Cos(BlinkTime / FMath::Max(BlinkSeconds, 0.1f) * UE_TWO_PI);
	const float Amount = Drowsiness * FMath::Lerp(OpenEyeRatio, 1.f, Closed);
	Blur->SetBlurStrength(MaxBlurStrength * Amount);
	Shade->SetRenderOpacity(MaxShadeOpacity * Amount);
}
