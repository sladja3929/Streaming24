// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Progress/ChannelState.h"
#include "HudChannelEntryWidget.generated.h"

class UBroadcastBadgeWidget;
class UThemeIcon;

//HUD의 채널 하나. 채널 아이콘과 방송 상태만 보여 주고, 클립 이벤트는 직접 화면을 봐야 알 수 있으므로 표시하지 않음
UCLASS(Abstract)
class STREAMING24_API UHudChannelEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void SetChannel(FName InChannelId);

	FName GetChannelId() const { return ChannelId; }

	void SetState(const FChannelState& InState);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeIcon> ChannelIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBroadcastBadgeWidget> StateBadge;
#pragma endregion

private:
#pragma region "Private Variables"
	FName ChannelId;
#pragma endregion
};
