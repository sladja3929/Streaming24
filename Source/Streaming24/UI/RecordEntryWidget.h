//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "RecordEntryWidget.generated.h"

class UButton;
class UImage;
class URecordDefinition;
class UTextBlock;

DECLARE_DELEGATE_OneParam(FOnRecordEntryClicked, const URecordDefinition&);

//판 선택 화면의 장르 한 칸. 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API URecordEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	FOnRecordEntryClicked OnClicked;
#pragma endregion

#pragma region "Public Functions"
	void SetRecord(const URecordDefinition& InRecord);

	void Refresh(const FText& Status, bool bSelectable, bool bSelected);

	const URecordDefinition* GetRecord() const { return Record; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> JacketImage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	//시청자가 늘어나는 구간과 기후
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> FitText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StockText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SelectButton;

	//고른 판에만 보이는 테두리
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> SelectedFrame;

	//재킷 텍스처에서 앞면이 차지하는 영역 (record_props.py의 make_jacket)
	UPROPERTY(EditDefaultsOnly, Category = "Record")
	FBox2D JacketFrontUV = FBox2D(FVector2D(0., 0.), FVector2D(0.488, 1.));

	//재고가 없는 판의 재킷 색
	UPROPERTY(EditDefaultsOnly, Category = "Record")
	FLinearColor EmptyTint = FLinearColor(0.25f, 0.25f, 0.25f, 1.f);
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;

	virtual void NativeDestruct() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<const URecordDefinition> Record;
#pragma endregion

#pragma region "Private Functions"
	UFUNCTION()
	void HandleClicked();
#pragma endregion
};
