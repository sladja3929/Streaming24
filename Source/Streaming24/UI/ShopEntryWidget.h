// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "ShopEntryWidget.generated.h"

class UButton;
class UShopItemDefinition;
class UShopSubsystem;
class UStreamProgressSubsystem;
class UTextBlock;

//상점 목록의 항목 한 줄. 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API UShopEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	void SetItem(const UShopItemDefinition& InItem);

	//가격·보유 상태·구매 가능 여부 갱신
	void Refresh();
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DescriptionText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> OwnedText;

	//가격, 살 수 없는 이유, 산 꾸미기를 놓거나 치우는 문구 중 하나
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BuyText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> BuyButton;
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
	UFUNCTION()
	void HandleBuyClicked();
#pragma endregion
};
