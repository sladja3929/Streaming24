// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "UI/ShopEntryWidget.h"
#include "ShopScreenWidget.generated.h"

class UMenuButtonWidget;
class UPanelWidget;
class UScrollBox;
class UStreamProgressSubsystem;
class UTextBlock;

//상점 왼쪽에서 고르는 상품 분류
enum class EShopCategory : uint8
{
	All,
	ChannelSet,
	Material,
	Equipment,
	Decor,
	Count
};

//쇼핑몰 사이트처럼 보이는 PC 상점 페이지. 여닫기는 UComputerScreenWidget이 담당. 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API UShopScreenWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Shop")
	TSubclassOf<UShopEntryWidget> EntryClass;

	UPROPERTY(EditDefaultsOnly, Category = "Shop")
	TSubclassOf<UMenuButtonWidget> CategoryClass;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MoneyText;

	//다음 대출 상환
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> GoalText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> CategoryList;

	//보고 있는 분류의 이름과 상품 수
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CategoryText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UScrollBox> ItemScroll;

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

	//EShopCategory 순서
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMenuButtonWidget>> CategoryButtons;

	EShopCategory Category = EShopCategory::All;
#pragma endregion

#pragma region "Private Functions"
	void BuildCategories();

	void BuildEntries();

	void SelectCategory(EShopCategory InCategory);

	//고른 분류의 상품만 보이게 하고 분류 버튼과 제목을 맞춤
	void RefreshCategory();

	void HandleChannelChanged(FName ChannelId);
	void HandleProfileChanged(FName ChannelId);

	UFUNCTION()
	void HandleMoneyChanged(double NewMoney);
#pragma endregion
};
