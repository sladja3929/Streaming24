// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "StreamScreenWidget.generated.h"

class UButton;

//게임 화면을 덮고 입력을 가져가는 화면의 공통 부모. 열고 닫기는 AStreamPlayerController가 담당
UCLASS(Abstract)
class STREAMING24_API UStreamScreenWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	UStreamScreenWidget(const FObjectInitializer& ObjectInitializer);

	//화면을 연 키로도 닫을 수 있게 닫기 키 추가
	void AddCloseKeys(TConstArrayView<FKey> Keys);
#pragma endregion

protected:
#pragma region "Protected Variables"
	//눌렀다 떼면 화면을 닫는 키
	UPROPERTY(EditDefaultsOnly, Category = "Screen")
	TArray<FKey> CloseKeys = { EKeys::Escape, EKeys::E };

	//마우스로 닫는 버튼. 없어도 닫기 키로 닫을 수 있음
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UButton> CloseButton;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	//버튼 클릭에도 연결
	UFUNCTION(BlueprintCallable, Category = "Screen")
	void RequestClose();
#pragma endregion

private:
#pragma region "Private Variables"
	//이 화면에서 누르기 시작한 닫기 키
	FKey PressedCloseKey;
#pragma endregion
};
