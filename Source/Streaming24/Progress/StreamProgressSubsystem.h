// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Mission/MissionProgress.h"
#include "Progress/ChannelState.h"
#include "Progress/DailySettlement.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weather/WeatherSchedule.h"
#include "StreamProgressSubsystem.generated.h"

class UChannelDefinition;
class UStreamSaveGame;
struct FNewGameStart;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMoneyChanged, double, NewMoney);
DECLARE_MULTICAST_DELEGATE(FOnProgressLoaded);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnChannelOpened, FName);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnChannelClosed, FName);
DECLARE_MULTICAST_DELEGATE(FOnGameOver);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnSettled, const FDailySettlement&);

//되돌아갈 수 있는 기상 저장 하나
struct FWakeSave
{
	int32 SlotIndex = INDEX_NONE;
	int32 TotalMinutes = 0;
	double Money = 0.0;
	int32 ChannelCount = 0;
};

//저장 대상이 되는 진행 상태(돈, 채널별 상태, 구매 기록)의 원본이자 저장·로드 진입점
UCLASS()
class STREAMING24_API UStreamProgressSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	UPROPERTY(BlueprintAssignable, Category = "Progress")
	FOnMoneyChanged OnMoneyChanged;

	//로드로 상태 전체가 교체된 뒤 발행
	FOnProgressLoaded OnProgressLoaded;

	//새로 개설했거나 폐쇄된 채널을 재개설한 뒤 발행
	FOnChannelOpened OnChannelOpened;

	//채널이 폐쇄되어 GetChannels에서 빠진 뒤 발행
	FOnChannelClosed OnChannelClosed;

	//대출을 갚지 못해 집을 잃었을 때 OnSettled 다음에 발행
	FOnGameOver OnGameOver;

	//하루 정산이 끝나 잔액까지 바뀐 뒤 발행
	FOnSettled OnSettled;
#pragma endregion

#pragma region "Public Functions"
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category = "Progress")
	double GetMoney() const { return Money; }

	//지출은 음수. 잔액은 센트 단위로 맞추며 0 아래로도 내려감
	void AddMoney(double Amount);

	//다음 정산 때 받을 수익
	double GetPendingRevenue() const { return PendingRevenue; }

	void AddPendingRevenue(double Amount) { PendingRevenue += Amount; }

	//모인 수익을 잔액에 더하고, 상환일이면 대출금을 냄
	void Settle(int32 TotalMinutes);

	const FDailySettlement& GetLastSettlement() const { return LastSettlement; }

	const FLoanState& GetLoan() const { return Loan; }

	void SetLoan(const FLoanState& InLoan) { Loan = InLoan; }

	//다 갚았으면 IsValid가 false
	FLoanPayment GetNextPayment() const;

	//개설한 채널만 들어 있음
	const TArray<FChannelState>& GetChannels() const { return Channels; }

	//개설하지 않은 채널이면 nullptr. 포인터는 다음 채널 개설이나 로드 전까지만 유효
	const FChannelState* FindChannel(FName ChannelId) const;
	FChannelState* FindChannel(FName ChannelId);

	//이미 개설했거나 폐쇄된 채널이거나 ChannelId가 없으면 false 반환
	bool OpenChannel(const UChannelDefinition& Definition);

	const TArray<FChannelState>& GetClosedChannels() const { return ClosedChannels; }

	bool IsChannelClosed(FName ChannelId) const;

	//튜토리얼은 정해진 채널로 진행하므로 폐쇄할 수 없음
	bool CanCloseChannels() const { return !Missions.bTutorial && !IsGameOver(); }

	//방송을 끝내고 장비와 재고만 남김. 폐쇄할 수 없거나 열려 있지 않으면 false 반환
	bool CloseChannel(FName ChannelId);

	//폐쇄된 채널을 구독자 0명부터 다시 시작. 장비·재고·누적 수익은 유지하고 초반 유입은 처음보다 약함
	//게임 오버이거나 폐쇄된 채널이 아니면 false 반환
	bool ReopenChannel(const UChannelDefinition& Definition);

	//대출을 갚지 못해 집을 잃었는지 여부
	bool IsGameOver() const { return Loan.bForeclosed; }

	//상점 항목별 구매 횟수
	int32 GetPurchaseCount(FName ItemId) const { return Purchases.FindRef(ItemId); }

	void AddPurchase(FName ItemId);

	//폐쇄된 채널까지 더한 누적 수익
	double GetTotalRevenue() const;

	//기후 일정을 정하는 시드. 새 게임마다 무작위
	int32 GetWeatherSeed() const { return WeatherSeed; }

	//마지막으로 깨어난 시각 (1일차 0시부터 누적한 게임 분)
	int32 GetWakeMinutes() const { return WakeMinutes; }

	void SetWakeMinutes(int32 InWakeMinutes) { WakeMinutes = InWakeMinutes; }

	//임무 진행. 규칙은 MissionRules, 바꾸는 곳은 UMissionSubsystem
	FMissionProgress& GetMissions() { return Missions; }
	const FMissionProgress& GetMissions() const { return Missions; }

	//추첨한 기후 대신 쓰는 구간. 바꿀 때는 UWeatherSubsystem::SetScheduleOverrides 사용
	const TArray<FWeatherPeriod>& GetWeatherOverrides() const { return WeatherOverrides; }

	void SetWeatherOverrides(TArray<FWeatherPeriod> Overrides) { WeatherOverrides = MoveTemp(Overrides); }

	//채널과 관계없이 세는 행동의 횟수 (StreamAction의 이름)
	int32 GetActionCount(FName Action) const { return ActionCounts.FindRef(Action); }

	void RecordAction(FName Action) { ++ActionCounts.FindOrAdd(Action); }

	//게임 오버에서는 이어할 저장을 덮어쓰지 않도록 저장하지 않고 false 반환
	UFUNCTION(BlueprintCallable, Category = "Progress")
	bool SaveProgress() const;

	//깨어난 때의 진행을 따로 저장. 최근 며칠만 남기고, 게임 오버에서는 저장하지 않음
	bool SaveWake() const;

	//이 게임에서 지금보다 앞선 기상 저장. 최근 것부터
	TArray<FWakeSave> FindWakeSaves() const;

	bool LoadWakeSave(int32 SlotIndex);

	//저장 파일이 있는지 여부. 버전이 달라 읽지 못할 수도 있음
	bool HasSavedProgress() const;

	//진행 전체를 새 게임의 처음 상태로 교체. 저장 파일은 건드리지 않음
	void StartNewGame(const FNewGameStart& Start, bool bTutorial);

	//저장이 없거나 읽을 수 없으면 현재 상태를 그대로 두고 false 반환
	UFUNCTION(BlueprintCallable, Category = "Progress")
	bool LoadProgress();
#pragma endregion

protected:
#pragma region "Protected Functions"
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
#pragma endregion

private:
#pragma region "Private Variables"
	double Money = 0.0;

	double PendingRevenue = 0.0;

	FDailySettlement LastSettlement;

	TArray<FChannelState> Channels;

	TArray<FChannelState> ClosedChannels;

	TMap<FName, int32> Purchases;

	FLoanState Loan;

	int32 WeatherSeed = 0;

	int32 WakeMinutes = 0;

	FMissionProgress Missions;

	TArray<FWeatherPeriod> WeatherOverrides;

	TMap<FName, int32> ActionCounts;
#pragma endregion

#pragma region "Private Functions"
	//지금 여는 채널의 초반 유입이 끝나는 시각. 그런 기간이 없는 채널이면 0
	int32 CalculateLaunchEnd(const UChannelDefinition& Definition) const;

	//저장이 없거나 버전이 다르면 nullptr
	static UStreamSaveGame* ReadSlot(const FString& SlotName);

	bool LoadSlot(const FString& SlotName);

	//현재 진행 전체를 담은 저장 객체
	UStreamSaveGame* CreateSave() const;

	//진행 전체를 교체하고 알림. 시각이 올바르지 않으면 그대로 두고 false 반환
	bool RestoreProgress(const UStreamSaveGame& SaveGame);
#pragma endregion
};
