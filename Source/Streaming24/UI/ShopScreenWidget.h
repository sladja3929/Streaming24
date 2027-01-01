// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "ShopScreenWidget.generated.h"

class UPanelWidget;
class UShopEntryWidget;
class UStreamProgressSubsystem;
class UTextBlock;

//PC 상점 페이지. 여닫기는 UComputerScreenWidget이 담당. 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API UShopScreenWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Shop")
	TSubclassOf<UShopEntryWidget> EntryClass;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MoneyText;

	//다음 대출 상환
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GoalText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ItemList;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UShopEntryWidget>> Entries;
#pragma endregion

#pragma region "Private Functions"
	void BuildEntries();

	void HandleChannelChanged(FName ChannelId);

	UFUNCTION()
	void HandleMoneyChanged(double NewMoney);

#pragma endregion
};
