// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "UI/Theme/StreamUITheme.h"
#include "ShopEntryWidget.generated.h"

class UImage;
class UShopItemDefinition;
class UShopSubsystem;
class UStreamProgressSubsystem;
class UTextBlock;
class UThemeButton;
class UThemeTextBlock;

//상점의 상품 카드 하나. 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API UShopEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void SetItem(const UShopItemDefinition& InItem);

	const UShopItemDefinition* GetItem() const { return Item; }

	//보유 상태와 구매 가능 여부 갱신
	void Refresh();
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> PhotoImage;

	//상품을 쓰는 채널. 쇼핑몰의 상표 자리
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ChannelText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DescriptionText;

	//가진 수량. 살 수 없으면 그 이유
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> OwnedText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PriceText;

	//구매하기, 살 수 없는 상태, 산 꾸미기를 놓거나 치우는 문구 중 하나
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> BuyText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeButton> BuyButton;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<const UShopItemDefinition> Item;

	UPROPERTY(Transient)
	TObjectPtr<UShopSubsystem> Shop;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;
#pragma endregion

#pragma region "Private Functions"
	void SetBuyButton(const FText& Label, EStreamButtonStyle Style, bool bEnabled);

	UFUNCTION()
	void HandleBuyClicked();
#pragma endregion
};
