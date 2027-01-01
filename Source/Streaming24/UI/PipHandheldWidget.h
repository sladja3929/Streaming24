// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "PipHandheldWidget.generated.h"

class UBroadcastViewSubsystem;
class UKeyHintBox;
class UPanelWidget;
class UPipViewWidget;
class UStreamProgressSubsystem;

//들고 다니며 보는 작은 방송 화면 1~2개. 입력을 가져가지 않아 이동·상호작용과 함께 쓰고, 조작은 플레이어 입력이 전달
UCLASS(Abstract)
class STREAMING24_API UPipHandheldWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Functions"
	//숨긴 동안에는 캡처하지 않음. 보던 채널은 다시 보일 때까지 유지
	void SetShown(bool bInShown);

	//보이는 화면을 모두 클립. 어느 화면에서 일어난 일인지 고르지 않아도 됨
	void SaveClips();

	//선택한 화면의 채널을 다음(Direction이 음수면 이전) 채널로 바꿈
	void StepChannel(int32 Direction);

	//화면이 둘일 때 채널을 바꿀 화면 전환
	void SelectNextView();

	//지금 임무에 필요해 강조할 조작의 키
	void SetMissionKeys(TConstArrayView<FName> Keys) { MissionKeys = Keys; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	UPROPERTY(EditDefaultsOnly, Category = "Pip")
	TSubclassOf<UPipViewWidget> ViewClass;

	UPROPERTY(EditDefaultsOnly, Category = "Pip", meta = (ClampMin = "100"))
	float ViewWidth = 384.f;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ViewList;

	//휴대 화면의 조작 안내. 대상·든 물건의 조작 목록과 섞이지 않게 화면 바로 아래에 둠
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UKeyHintBox> KeyHints;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UBroadcastViewSubsystem> View;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPipViewWidget>> Views;

	//화면마다 보는 채널
	TArray<FName> Channels;

	TArray<FName> MissionKeys;

	int32 SelectedIndex = 0;

	//마지막으로 화면을 만들 때의 개수. 기기를 바꾸면 달라짐
	int32 BuiltViewCount = 0;

	bool bShown = false;
#pragma endregion

#pragma region "Private Functions"
	void Rebuild();

	//선택 표시와 자주 찍을 채널 갱신
	void RefreshSelection();

	void RefreshHints();

	void HandleChannelChanged(FName ChannelId);
	void HandleProgressLoaded();
#pragma endregion
};
