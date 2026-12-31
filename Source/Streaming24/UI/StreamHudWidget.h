// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Weather/StreamWeather.h"
#include "StreamHudWidget.generated.h"

class UGameClockSubsystem;
class UHudChannelEntryWidget;
class UInteractionPromptWidget;
class UMissionListWidget;
class UPanelWidget;
class USkyDial;
class UStreamProgressSubsystem;
class UTextBlock;
class UThemeIcon;
class UWeatherSubsystem;
class AStreamPlayerCharacter;

//지금 임무에 필요한 조작의 키(LMB, R 등)를 돌려줌. 왼쪽 아래 조작 목록에서 그 줄을 강조
DECLARE_DELEGATE_RetVal_OneParam(TArray<FName>, FGetMissionKeys, const AStreamPlayerCharacter&);

//플레이 중 항상 떠 있는 화면. 시각·시간대·기후, 임무, 소유 금액, 채널별 방송 상태, 상호작용 문구, 알림
//다른 화면(PC, 메뉴 등)이 열려 있으면 알림만 남기고 숨김
UCLASS(Abstract)
class STREAMING24_API UStreamHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//매 프레임 조작 목록을 그리기 직전에 호출
	FGetMissionKeys OnGetMissionKeys;
#pragma endregion

#pragma region "Public Functions"
	void ShowMessage(const FText& Text, float Seconds);

	UMissionListWidget& GetMissionList() const { return *MissionList; }
#pragma endregion

protected:
#pragma region "Protected Variables"
	//시각·금액·채널·방송 화면 안내를 묶은 패널
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> StatusPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<USkyDial> SkyDial;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DayText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ClockText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UThemeIcon> WeatherIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WeatherText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMissionListWidget> MissionList;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MoneyText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UPanelWidget> ChannelList;

	//휴대 방송 화면을 꺼내지 않았을 때 그 자리에 두는 접힌 표시
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PipHint;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UInteractionPromptWidget> Prompt;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> MessagePanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageText;

	UPROPERTY(EditDefaultsOnly, Category = "Hud")
	TSubclassOf<UHudChannelEntryWidget> ChannelEntryClass;
#pragma endregion

#pragma region "Protected Functions"
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<UGameClockSubsystem> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UWeatherSubsystem> Weather;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHudChannelEntryWidget>> ChannelEntries;

	//화면에 표시 중인 값. 바뀐 것만 다시 씀
	int32 ShownMinutes = INDEX_NONE;

	int64 ShownMoney = INDEX_NONE;

	TOptional<bool> bShownNight;

	TOptional<EStreamWeather> ShownWeather;

	double MessageEndTime = 0.0;
#pragma endregion

#pragma region "Private Functions"
	void RefreshTime();

	void RefreshMoney();

	void RefreshChannels();
#pragma endregion
};
