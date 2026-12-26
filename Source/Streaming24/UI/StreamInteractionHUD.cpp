// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/StreamInteractionHUD.h"
#include "CanvasItem.h"
#include "Debug/StreamDebugOverlay.h"
#include "Debug/StreamDebugPanel.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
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

	if (GetWorld()->GetTimeSeconds() < GoalMessageEndTime)
	{
		DrawPrompt(LOCTEXT("GoalReached", "목표 수익 달성!"), Canvas->ClipX * 0.5f, Canvas->ClipY * 0.2f);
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
		DrawPrompt(Carried->GetHeldHint(), Canvas->ClipX * 0.5f, HintY);

		if (Player->IsUsingItem())
		{
			//쓰는 동안에는 시점이 고정되어 조준점과 상호작용 문구가 필요 없음
			DrawProgressBar(Carried->GetUseProgress(), Canvas->ClipX * 0.5f, HintY + 32.f);
			return;
		}
	}

	const UInteractionComponent* Interaction = Player->GetInteractionComponent();
	const bool bHasTarget = Interaction->GetFocusedTarget() != nullptr;
	const float CenterX = Canvas->ClipX * 0.5f;
	const float CenterY = Canvas->ClipY * 0.5f;

	//대상을 잡으면 조준점을 크게, 노란색으로 표시
	const float DotSize = bHasTarget ? 10.f : 5.f;
	const FLinearColor DotColor = bHasTarget ? FLinearColor(1.f, 0.75f, 0.1f) : FLinearColor(1.f, 1.f, 1.f, 0.8f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), CenterX - DotSize * 0.5f - 1.f, CenterY - DotSize * 0.5f - 1.f, DotSize + 2.f, DotSize + 2.f);
	DrawRect(DotColor, CenterX - DotSize * 0.5f, CenterY - DotSize * 0.5f, DotSize, DotSize);

	const float PromptY = CenterY + 36.f;

	if (bHasTarget)
	{
		const float HoldTime = Interaction->GetFocusedHoldTime();
		const FText Format = HoldTime > 0.f ? LOCTEXT("Hold", "[E] 꾹 눌러 {0}") : HoldTime < 0.f ? INVTEXT("{0}") : LOCTEXT("Press", "[E] {0}");
		DrawPrompt(FText::Format(Format, Interaction->GetFocusedPrompt()), CenterX, PromptY);
	}
	else if (Carried)
	{
		const FText Prompt = Player->GetCarryComponent()->CanPutDown() ? LOCTEXT("PutDown", "[E] 내려놓기") : LOCTEXT("CannotPutDown", "여기에는 놓을 수 없음");
		DrawPrompt(Prompt, CenterX, PromptY);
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

void AStreamInteractionHUD::DrawPrompt(const FText& Text, float CenterX, float Y)
{
	//한글 글리프가 있는 Slate 기본 폰트 사용 (엔진 기본 UFont에는 한글 없음)
	FCanvasTextItem Item(FVector2D(CenterX, Y), Text, FCoreStyle::GetDefaultFontStyle("Bold", 16), FLinearColor::White);
	//Font가 비어 있으면 엔진이 그리기를 건너뜀. 런타임 캐시 폰트여야 위의 Slate 폰트가 쓰임
	Item.Font = GEngine->GetMediumFont();
	Item.bCentreX = true;
	Item.EnableShadow(FLinearColor::Black);
	Canvas->DrawItem(Item);
}

void AStreamInteractionHUD::HandleGoalReached()
{
	GoalMessageEndTime = GetWorld()->GetTimeSeconds() + GoalMessageDuration;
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
