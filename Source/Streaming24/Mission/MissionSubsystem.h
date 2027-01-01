// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Mission/MissionRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "UI/MissionListWidget.h"
#include "MissionSubsystem.generated.h"

class AStreamPlayerCharacter;
class UBroadcastSimSubsystem;
class UGameClockSubsystem;
class UMissionCatalog;
class UStreamProgressSubsystem;
class UWeatherSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnMissionsChanged, const FMissionGroup&);

//새 게임의 처음 상태를 적용하고 임무를 진행시키며, 튜토리얼 동안의 비와 클립 이벤트를 일으킴
//진행은 UStreamProgressSubsystem에 보관하고 판정은 MissionRules에 맡김
UCLASS()
class STREAMING24_API UMissionSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//화면에 보일 묶음이나 진행 수가 바뀔 때마다 발행
	FOnMissionsChanged OnMissionsChanged;

	//튜토리얼을 마쳐 상점 제한과 고정한 날씨가 풀릴 때 발행. 건너뛰거나 불러올 때는 발행하지 않음
	FSimpleMulticastDelegate OnTutorialFinished;

	//새 게임의 처음 상태로 바뀐 뒤 발행. 저장을 불러올 때는 발행하지 않음
	FSimpleMulticastDelegate OnNewGameStarted;
#pragma endregion

#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	virtual void Tick(float DeltaTime) override;

	virtual TStatId GetStatId() const override;

	//레벨이 시작되는 중에 불러도 채널이 모두 등록된 뒤에 적용. 그전에 저장을 불러오면 취소
	void StartNewGame(bool bTutorial);

	//지금 보일 묶음. 없으면 비어 있음
	const FMissionGroup& GetDisplay() const { return Display; }

	//남은 임무를 하려면 지금 눌러야 하는 키 (FGetMissionKeys의 이름)
	TArray<FName> GetHintKeys(const AStreamPlayerCharacter& Character) const;

	//지금 띄운 묶음을 다 한 것으로 처리. 디버그용
	void CompleteActiveGroup();
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	UPROPERTY(Transient)
	TObjectPtr<const UMissionCatalog> Catalog;

	UPROPERTY(Transient)
	TObjectPtr<UGameClockSubsystem> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UStreamProgressSubsystem> Progress;

	UPROPERTY(Transient)
	TObjectPtr<UWeatherSubsystem> Weather;

	UPROPERTY(Transient)
	TObjectPtr<UBroadcastSimSubsystem> Simulation;

	FMissionGroup Display;

	//적용을 기다리는 새 게임. 값은 튜토리얼 여부
	TOptional<bool> PendingStart;

	//새 게임을 시작했거나 저장을 불러왔는지 여부. 타이틀 배경에서는 임무를 진행하지 않음
	bool bStarted = false;

	float CheckCountdown = 0.f;
#pragma endregion

#pragma region "Private Functions"
	TOptional<FChannelContext> FindChannel(FName ChannelId) const;

	void AdvanceMissions();

	//남은 줄에 적힌 클립 이벤트를 때맞춰 일으킴
	void UpdateClipScript();

	void ScheduleRain();

	//맑게 고정한 구간을 다음 추첨 단위에서 끝냄
	void ReleaseWeather();

	void SetDisplay(const FMissionGroup& NewDisplay);

	void HandleProgressLoaded();
#pragma endregion
};
