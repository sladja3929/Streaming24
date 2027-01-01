//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/StreamScreenWidget.h"
#include "RecordSelectWidget.generated.h"

class ARecordStation;
class AStreamPlayerCharacter;
class UPanelWidget;
class URecordDefinition;
class URecordEntryWidget;
class URecordShelfComponent;
class UTextBlock;

//책장에서 판을 고르는 화면. 고른 판은 화면을 닫을 때 손에 듦. 배치와 모양은 WBP에서 지정
UCLASS(Abstract)
class STREAMING24_API URecordSelectWidget : public UStreamScreenWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//연 직후 한 번 호출. 빈손일 때만 엶
	void SetShelf(URecordShelfComponent& InShelf, AStreamPlayerCharacter& InInteractor);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Record")
	TSubclassOf<URecordEntryWidget> EntryClass;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> RecordList;

	//닫으면 어떻게 되는지, 고를 수 없으면 왜인지 알리는 문구
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HintText;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void RequestClose() override;
#pragma endregion

private:
#pragma region "Private Variables"
	TWeakObjectPtr<URecordShelfComponent> Shelf;

	TWeakObjectPtr<AStreamPlayerCharacter> Interactor;

	//아무것도 고르지 않았으면 nullptr
	UPROPERTY(Transient)
	TObjectPtr<const URecordDefinition> Selected;

	UPROPERTY(Transient)
	TArray<TObjectPtr<URecordEntryWidget>> Entries;

	//화면을 연 실제 시각(초)
	double OpenedTime = 0.0;
#pragma endregion

#pragma region "Private Functions"
	//고른 판을 다시 누르면 고르지 않은 상태로 되돌림
	void HandleRecordClicked(const URecordDefinition& Record);

	//고르던 채널이 폐쇄되면 아무것도 꺼내지 않고 닫음
	void HandleChannelClosed(FName ChannelId);

	void Refresh();

	//그 판이 지금 어디에 있는지
	FText GetStatusText(const ARecordStation& Station, const URecordDefinition& Record) const;
#pragma endregion
};
