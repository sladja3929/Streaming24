// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/StreamInteractionHUD.h"
#include "CanvasItem.h"
#include "Debug/StreamDebugOverlay.h"
#include "Debug/StreamDebugPanel.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/StreamCarryableItem.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"
#include "Player/StreamPlayerController.h"
#include "Progress/StreamProgressSubsystem.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "StreamInteractionHUD"

void AStreamInteractionHUD::BeginPlay()
{
	Super::BeginPlay();

	if (UStreamProgressSubsystem* Progress = GetWorld()->GetSubsystem<UStreamProgressSubsystem>())
	{
		Progress->OnGoalReached.AddUObject(this, &AStreamInteractionHUD::HandleGoalReached);
	}

#if !UE_BUILD_SHIPPING
	if (APlayerController* Controller = GetOwningPlayerController())
	{
		StreamDebugPanel::Register(*Controller);
	}
#endif
}

void AStreamInteractionHUD::DrawHUD()
{
	Super::DrawHUD();

#if !UE_BUILD_SHIPPING
	if (Canvas)
	{
		StreamDebugOverlay::Draw(*Canvas, *GetWorld());
	}
#endif

	const AStreamPlayerCharacter* Player = Cast<AStreamPlayerCharacter>(GetOwningPawn());

	if (!Player || !Canvas)
	{
		return;
	}

	if (GetWorld()->GetTimeSeconds() < MessageEndTime)
	{
		DrawPrompt(Message, Canvas->ClipX * 0.5f, Canvas->ClipY * 0.2f);
	}

	const AStreamPlayerController* Controller = Cast<AStreamPlayerController>(GetOwningPlayerController());

	if (Controller && Controller->IsScreenOpen())
	{
		return;
	}

	const AStreamCarryableItem* Carried = Player->GetCarryComponent()->GetCarriedItem();

	if (Carried)
	{
		const float HintY = Canvas->ClipY * 0.88f;
		DrawPrompt(Carried->GetHeldHint(), Canvas->ClipX * 0.5f, HintY, FLinearColor::White, Carried->GetDisabledHint());

		if (Player->IsUsingItem())
		{
			//쓰는 상태에서는 시점이 고정되어 조준점과 상호작용 문구가 필요 없음
			return;
		}
	}

	const UInteractionComponent* Interaction = Player->GetInteractionComponent();
	const bool bCanAct = Interaction->CanInteractNow();
	const float CenterX = Canvas->ClipX * 0.5f;
	const float CenterY = Canvas->ClipY * 0.5f;

	//할 수 있는 일이 있으면 조준점을 크게, 노란색으로 표시
	const float DotSize = bCanAct ? 10.f : 5.f;
	const FLinearColor DotColor = bCanAct ? FLinearColor(1.f, 0.75f, 0.1f) : FLinearColor(1.f, 1.f, 1.f, 0.8f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), CenterX - DotSize * 0.5f - 1.f, CenterY - DotSize * 0.5f - 1.f, DotSize + 2.f, DotSize + 2.f);
	DrawRect(DotColor, CenterX - DotSize * 0.5f, CenterY - DotSize * 0.5f, DotSize, DotSize);

	const float PromptY = CenterY + 36.f;

	if (Interaction->GetFocusedTarget())
	{
		const FText Format = Interaction->IsReadyToRelease() ? LOCTEXT("Release", "[E] 놓아서 {0}") : Interaction->GetFocusedHoldTime() > 0.f ? LOCTEXT("Hold", "[E] 길게 눌러 {0}") : LOCTEXT("Press", "[E] {0}");

		//막혔으면 할 수 없는 행동을 회색으로 두고 이유를 그 아래에 표시
		DrawPrompt(FText::Format(Format, Interaction->GetFocusedPrompt()), CenterX, PromptY, bCanAct ? FLinearColor::White : DisabledColor);
		DrawPrompt(Interaction->GetFocusedBlockReason(), CenterX, PromptY + 36.f);
	}

	const float HoldProgress = Interaction->GetHoldProgress();

	if (HoldProgress > 0.f)
	{
		DrawProgressBar(HoldProgress, CenterX, PromptY + 32.f);
	}
}

void AStreamInteractionHUD::DrawProgressBar(float Progress, float CenterX, float Y)
{
	constexpr float BarWidth = 160.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), CenterX - BarWidth * 0.5f, Y, BarWidth, 8.f);
	DrawRect(FLinearColor(1.f, 0.75f, 0.1f), CenterX - BarWidth * 0.5f, Y, BarWidth * Progress, 8.f);
}

void AStreamInteractionHUD::DrawPrompt(const FText& Text, float CenterX, float Y, const FLinearColor& Color, const FText& DisabledText)
{
	if (Text.IsEmpty())
	{
		return;
	}

	//한글 글리프가 있는 Slate 기본 폰트 사용 (엔진 기본 UFont에는 한글 없음)
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", 16);

	//밝은 배경에서도 읽히도록 진행 막대와 같은 바탕을 깖
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FText Suffix = DisabledText.IsEmpty() ? FText::GetEmpty() : FText::Format(INVTEXT("   {0}"), DisabledText);
	const double MainWidth = Measure->Measure(Text, Font).X;
	const FVector2D TextSize(MainWidth + Measure->Measure(Suffix, Font).X, Measure->Measure(Text, Font).Y);
	const FVector2D Padding(8.0, 3.0);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), CenterX - TextSize.X * 0.5f - Padding.X, Y - Padding.Y, TextSize.X + Padding.X * 2.0, TextSize.Y + Padding.Y * 2.0);

	const double Left = CenterX - TextSize.X * 0.5;
	FCanvasTextItem Item(FVector2D(Left, Y), Text, Font, Color);
	//Font가 비어 있으면 엔진이 그리기를 건너뜀. 런타임 캐시 폰트여야 위의 Slate 폰트가 쓰임
	Item.Font = GEngine->GetMediumFont();
	Item.EnableShadow(FLinearColor::Black);
	Canvas->DrawItem(Item);

	if (!Suffix.IsEmpty())
	{
		Item.Text = Suffix;
		Item.SetColor(DisabledColor);
		Canvas->DrawItem(Item, FVector2D(Left + MainWidth, Y));
	}
}

void AStreamInteractionHUD::HandleGoalReached()
{
	ShowMessage(LOCTEXT("GoalReached", "목표 수익 달성!"));
}

void AStreamInteractionHUD::ShowMessage(const FText& Text)
{
	Message = Text;
	MessageEndTime = GetWorld()->GetTimeSeconds() + MessageDuration;
}

void AStreamInteractionHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if !UE_BUILD_SHIPPING
	if (const APlayerController* Controller = GetOwningPlayerController())
	{
		StreamDebugPanel::Unregister(*Controller);
	}
#endif

	Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
