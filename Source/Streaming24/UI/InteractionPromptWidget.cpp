// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/InteractionPromptWidget.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Interaction/InteractionComponent.h"
#include "Interaction/StreamCarryableItem.h"
#include "Player/CarryComponent.h"
#include "Player/StreamPlayerCharacter.h"
#include "UI/MissionKey.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogInteractionPromptWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogInteractionPromptWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

#define LOCTEXT_NAMESPACE "InteractionPrompt"

namespace
{
	void SetShown(UWidget& Widget, bool bShown)
	{
		Widget.SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UInteractionPromptWidget::Refresh(const AStreamPlayerCharacter& Player, TConstArrayView<FName> MissionKeys)
{
	//쓰는 상태에서는 시점이 고정되어 조준점과 대상 안내가 필요 없음
	const bool bUsing = Player.IsUsingItem();
	RefreshHints(Player, bUsing, MissionKeys);
	RefreshHeldName(Player);
	SetShown(*FocusPanel, !bUsing);

	if (!bUsing)
	{
		const UInteractionComponent& Interaction = *Player.GetInteractionComponent();
		RefreshCrosshair(Interaction, MissionKeys.Contains(MissionKey::Interact));
		RefreshHold(Interaction);
		RefreshStatus(Interaction);
	}
}

void UInteractionPromptWidget::RefreshHints(const AStreamPlayerCharacter& Player, bool bUsing, TConstArrayView<FName> MissionKeys)
{
	TArray<FKeyHintGroup, TInlineAllocator<3>> Groups;
	const UInteractionComponent& Interaction = *Player.GetInteractionComponent();
	const FText& Prompt = Interaction.GetFocusedPrompt();

	if (!bUsing && Interaction.GetFocusedTarget() && !Prompt.IsEmpty())
	{
		const FText Format = Interaction.IsReadyToRelease() ? LOCTEXT("Release", "[LMB] 놓아서 {0}") : Interaction.GetFocusedHoldTime() > 0.f ? LOCTEXT("Hold", "[LMB] 길게 눌러 {0}") : LOCTEXT("Press", "[LMB] {0}");
		Groups.Add({ FText::Format(Format, Prompt).ToString(), Interaction.CanInteractNow() });
	}

	if (const AStreamCarryableItem* Carried = Player.GetCarryComponent()->GetCarriedItem())
	{
		const FText Hint = Carried->GetHeldHint();
		const FText DisabledHint = Carried->GetDisabledHint();
		//가리킨 대상에 하는 조작과 든 물건의 조작을 선으로 나눔
		bool bNewSection = true;

		if (!Hint.IsEmpty())
		{
			Groups.Add({ Hint.ToString(), true, bNewSection });
			bNewSection = false;
		}

		if (!DisabledHint.IsEmpty())
		{
			Groups.Add({ DisabledHint.ToString(), false, bNewSection });
		}
	}

	SetShown(*HintPanel, !Groups.IsEmpty());
	KeyHints->SetHints(Groups, MissionKeys);
}

void UInteractionPromptWidget::RefreshHeldName(const AStreamPlayerCharacter& Player)
{
	const AStreamCarryableItem* Carried = Player.GetCarryComponent()->GetCarriedItem();
	const FText Name = Carried ? Carried->GetHeldName() : FText::GetEmpty();
	SetShown(*HeldNamePanel, !Name.IsEmpty());
	HeldNameText->SetText(Name);
}

void UInteractionPromptWidget::RefreshCrosshair(const UInteractionComponent& Interaction, bool bMission)
{
	const bool bCanAct = Interaction.CanInteractNow();
	const float Size = bCanAct ? ActiveCrosshairSize : IdleCrosshairSize;
	CrosshairSize->SetWidthOverride(Size);
	CrosshairSize->SetHeightOverride(Size);
	Crosshair->SetFill(!bCanAct ? EStreamUIColor::Text : bMission ? EStreamUIColor::Mission : EStreamUIColor::Brand);
	Crosshair->SetOutline(bCanAct ? EStreamUIColor::Text : EStreamUIColor::Background, bCanAct ? 2.f : 1.f);
}

void UInteractionPromptWidget::RefreshHold(const UInteractionComponent& Interaction)
{
	const float Progress = Interaction.GetHoldProgress();
	SetShown(*HoldPanel, Progress > 0.f);
	HoldBar->SetPercent(Progress);

	//다 차서 떼면 실행되는 때를 색으로 알림
	HoldBar->SetFillRole(Interaction.IsReadyToRelease() ? EStreamUIColor::Positive : EStreamUIColor::Hold);
}

void UInteractionPromptWidget::RefreshStatus(const UInteractionComponent& Interaction)
{
	const FText& Reason = Interaction.GetFocusedBlockReason();
	const FText& Status = Reason.IsEmpty() ? Interaction.GetFocusedStatus() : Reason;
	UObject* Target = Interaction.GetFocusedTarget();
	const bool bShown = Target && !Status.IsEmpty();
	SetShown(*StatusPanel, bShown);

	if (!bShown || ShownTarget != Target)
	{
		ShownTarget = Target;
		StatusOpacity = 0.f;
	}

	if (bShown)
	{
		StatusText->SetText(Status);
		StatusOpacity = FMath::Min(StatusOpacity + GetWorld()->GetDeltaSeconds() / StatusFadeTime, 1.f);
		StatusPanel->SetRenderOpacity(StatusOpacity);
	}
}

#undef LOCTEXT_NAMESPACE
