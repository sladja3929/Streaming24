// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Progress/ChannelState.h"
#include "BroadcastBadgeWidget.generated.h"

class UThemeBorder;
class UThemeTextBlock;

//방송 상태 배지(LIVE·방송 사고·오프라인). HUD와 방송 화면이 함께 사용
UCLASS(Abstract)
class STREAMING24_API UBroadcastBadgeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void SetState(EBroadcastState InState);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeBorder> StateBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> StateText;
#pragma endregion

private:
#pragma region "Private Variables"
	//아직 표시한 적이 없으면 비어 있음
	TOptional<EBroadcastState> ShownState;
#pragma endregion
};
