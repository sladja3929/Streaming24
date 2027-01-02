// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/ChannelProfileFormWidget.h"
#include "ChannelCreatePageWidget.generated.h"

class UChannelDefinition;
class UShopSubsystem;
class UStreamProgressSubsystem;
class UTextBlock;

//방송 페이지에서 열려 있지 않은 채널을 골랐을 때 나오는 채널 만들기 페이지. 이름·방송 이름·아이콘을 정하면 완성될 채널의 모습이 옆에 바로 보임
//처음 여는 채널과 폐쇄한 채널이 같은 화면을 씀. 개설도 여기에서 처리
UCLASS(Abstract)
class STREAMING24_API UChannelCreatePageWidget : public UChannelProfileFormWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//채널을 연 뒤 발행. 글을 쓰던 칸이 가져간 포커스를 화면이 되찾을 때 씀
	FSimpleDelegate OnOpened;
#pragma endregion

#pragma region "Public Functions"
	//만들 채널을 정함. 같은 채널이면 쓰던 글을 그대로 둠
	void SetChannel(const UChannelDefinition& InDefinition);

	//만들던 채널이 다른 경로로 열렸으면 쓰던 글을 버림
	void DiscardIfOpened();

	//개설할 수 있는지와 그 이유를 지금 상태에 맞춤
	void RefreshAvailability();
#pragma endregion

protected:
#pragma region "Protected Variables"
	//채널 종류가 들어간 제목
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PageTitleText;

	//개설할 수 없는 이유
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ReasonText;

	//미리보기의 이름. 비워 두어 기본 이름이 쓰일 때는 흐리게 보임
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> PreviewNameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeTextBlock> PreviewTitleText;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void Refresh() override;
	virtual bool CanConfirm() const override;
	virtual void Confirm() override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TObjectPtr<UShopSubsystem> Shop;

	//만들고 있는 채널. 개설하면 비워, 다음에 같은 채널을 만들 때 새로 시작함
	UPROPERTY(Transient)
	TObjectPtr<const UChannelDefinition> Definition;

	//시작 장비가 있어 개설할 수 있는지 여부
	bool bCanOpen = false;
#pragma endregion
};
