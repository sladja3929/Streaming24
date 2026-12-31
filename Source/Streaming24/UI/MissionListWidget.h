// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "MissionListWidget.generated.h"

class UMissionEntryWidget;
class UPanelWidget;
class UTextBlock;

//임무 목록의 한 줄에 표시할 값
struct FMissionLine
{
	FText Label;

	int32 Count = 0;

	//1보다 크면 "0/2"처럼 진행 수도 표시
	int32 Required = 1;

	bool IsDone() const { return Count >= Required; }
};

//한 번에 보여 주는 임무 묶음. 화면을 가리지 않게 네 줄까지만 사용
struct FMissionGroup
{
	//이름과 줄 수가 같으면 같은 묶음의 진행으로 보고, 다르면 앞 묶음을 거둔 뒤 새로 표시. 비워 두지 않음
	//마지막 줄까지 끝난 상태를 한 번 넘긴 뒤 다음 묶음을 넘겨야 완료 표시가 보임
	FName Id;

	FText Title;

	TArray<FMissionLine> Lines;

	bool IsEmpty() const { return Lines.IsEmpty(); }

	bool IsDone() const;
};

//왼쪽 위의 임무 체크리스트. 받은 값을 보여 주기만 하고, 무엇을 언제 띄우고 완료로 볼지는 부르는 쪽이 정함
UCLASS(Abstract)
class STREAMING24_API UMissionListWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//진행이 바뀔 때마다 전체를 다시 넘김. 줄이 없는 묶음이면 지움
	//보이는 묶음이 다 끝난 상태면 완료 표시를 마저 보여 준 뒤 새 묶음으로 바꿈
	void SetGroup(const FMissionGroup& InGroup);

	//나타남·사라짐과 완료 연출을 진행. HUD가 보이는 동안 매 프레임 호출
	//bEnabled가 false면 숨기고 연출 없이 최신 값만 유지
	void Advance(float DeltaTime, bool bEnabled);
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> ListPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> EntryList;

	UPROPERTY(EditDefaultsOnly, Category = "Mission")
	TSubclassOf<UMissionEntryWidget> EntryClass;

	//나타나거나 사라지는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Mission", meta = (ClampMin = "0.01", Units = "s"))
	float FadeTime = 0.35f;

	//모두 끝난 묶음을 거두기 전까지 보여 주는 시간
	UPROPERTY(EditDefaultsOnly, Category = "Mission", meta = (ClampMin = "0", Units = "s"))
	float DoneHoldTime = 2.f;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMissionEntryWidget>> Entries;

	//화면에 보이는 묶음
	FMissionGroup Shown;

	//보이는 묶음을 거둔 뒤 표시할 묶음
	TOptional<FMissionGroup> Pending;

	float Opacity = 0.f;

	//보이는 묶음이 모두 끝난 뒤 지난 시간
	float DoneElapsed = 0.f;
#pragma endregion

#pragma region "Private Functions"
	//묶음을 바꾸고 줄 위젯 수를 맞춤
	void ShowGroup(const FMissionGroup& InGroup);

	void ApplyOpacity(float InOpacity);
#pragma endregion
};
