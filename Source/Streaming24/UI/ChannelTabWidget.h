// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "ChannelTabWidget.generated.h"

class UThemeButton;
class UThemeChannelIcon;
class UThemeTextBlock;
struct FChannelIcon;
enum class EStreamUIColor : uint8;

//PC 방송 탭 위쪽의 채널 하나. 아이콘, 이름, 지금 상태를 보여 주고 누르면 그 채널로 넘어감
UCLASS(Abstract)
class STREAMING24_API UChannelTabWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	FSimpleDelegate OnClicked;
#pragma endregion

#pragma region "Public Functions"
	void SetChannel(FName InChannelId);

	void SetProfile(const FText& DisplayName, const FChannelIcon& ChosenIcon);

	//열려 있지 않은 채널. 아이콘과 이름 없이 종류만 보여 줌
	void SetUnopened(const FText& Kind);

	FName GetChannelId() const { return ChannelId; }

	void SetSelected(bool bInSelected);

	void SetStatus(const FText& Status, EStreamUIColor ColorRole);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeButton> Button;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeChannelIcon> Icon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> StatusText;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Variables"
	FName ChannelId;

	bool bSelected = false;
#pragma endregion

#pragma region "Private Functions"
	UFUNCTION()
	void HandleClicked();
#pragma endregion
};
