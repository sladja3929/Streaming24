// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/StreamProgressSubsystem.h"
#include "Broadcast/BroadcastSimulation.h"
#include "Clock/GameClockSubsystem.h"
#include "Data/ChannelDefinition.h"
#include "Data/StreamTuningData.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Progress/ChannelNames.h"
#include "Progress/ChannelTrend.h"
#include "Progress/StreamSaveGame.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamProgressSubsystem, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamProgressSubsystem, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	const TCHAR* const SaveSlotName = TEXT("StreamProgress");
	constexpr int32 SaveUserIndex = 0;

	//게임 오버 뒤 돌아갈 수 있는 날의 수. 연체한 다음 날로 돌아가 다시 벌 수 있도록 상환 간격만큼 남김
	constexpr int32 WakeSlotCount = 5;

	FString GetWakeSlotName(int32 SlotIndex)
	{
		return FString::Printf(TEXT("%sWake%d"), SaveSlotName, SlotIndex + 1);
	}

	double RoundToCents(double Amount)
	{
		return FMath::RoundToDouble(Amount * 100.0) / 100.0;
	}

	FLoanTerms GetLoanTerms()
	{
		const UStreamTuningData* Tuning = UStreamTuningData::Get();
		return { Tuning->LoanPayments, Tuning->LoanIntervalDays, Tuning->LoanFirstPaymentDay };
	}
}

void UStreamProgressSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	const UStreamTuningData* Tuning = UStreamTuningData::Get();
	//새 게임은 막 일어난 상태에서 시작
	WakeMinutes = Tuning->NewGameStartHour * GameTime::MinutesPerHour;
	WeatherSeed = FMath::Rand32();
}

bool UStreamProgressSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UStreamProgressSubsystem::AddMoney(double Amount)
{
	Money = RoundToCents(Money + Amount);
	OnMoneyChanged.Broadcast(Money);
}

FLoanPayment UStreamProgressSubsystem::GetNextPayment() const
{
	return LoanRules::GetNextPayment(GetLoanTerms(), Loan);
}

void UStreamProgressSubsystem::RecordDay(int32 FinishedDay)
{
	for (FChannelState& Channel : Channels)
	{
		ChannelTrend::RecordMidnight(Channel, FinishedDay);
	}
}

void UStreamProgressSubsystem::Settle(int32 TotalMinutes)
{
	const FLoanTerms Terms = GetLoanTerms();
	LastSettlement = FDailySettlement();
	LastSettlement.TotalMinutes = TotalMinutes;
	LastSettlement.Revenue = RoundToCents(PendingRevenue);
	PendingRevenue = 0.0;

	if (Missions.bTutorial)
	{
		//튜토리얼을 마친 뒤 돈을 벌 시간이 남도록 첫 상환을 미룸
		const int32 FirstPayment = LoanRules::GetFirstPaymentMinutes(Terms, TotalMinutes);

		if (Loan.NextPaymentMinutes != INDEX_NONE && Loan.NextPaymentMinutes < FirstPayment)
		{
			Loan.NextPaymentMinutes = FirstPayment;
			LastSettlement.LoanResult = ELoanResult::Postponed;
		}
	}
	else
	{
		LastSettlement.LoanResult = LoanRules::Settle(Terms, TotalMinutes, Money + LastSettlement.Revenue, Loan, LastSettlement.LoanPaid);
		const UStreamTuningData* Tuning = UStreamTuningData::Get();

		for (const FChannelState& Channel : Channels)
		{
			if (BroadcastSimulation::IsGoingStale(*Tuning, Channel))
			{
				LastSettlement.StaleChannels.Add(Channel.ChannelId);
			}
		}
	}

	LastSettlement.NextPayment = GetNextPayment();
	AddMoney(LastSettlement.Revenue - LastSettlement.LoanPaid);
	DEBUG_LOG(TEXT("%d일차 정산: 수익 %.2f, 상환 %s %.2f, 잔액 %.2f"), TotalMinutes / GameTime::MinutesPerDay, LastSettlement.Revenue, *UEnum::GetValueAsString(LastSettlement.LoanResult), LastSettlement.LoanPaid, Money);

	//알림을 받는 쪽이 정산 결과를 바꾸는 일이 없도록 복사본을 넘김
	const FDailySettlement Settlement = LastSettlement;
	OnSettled.Broadcast(Settlement);

	if (Settlement.LoanResult == ELoanResult::Foreclosed)
	{
		OnGameOver.Broadcast();
	}
}

int32 UStreamProgressSubsystem::CalculateLaunchEnd(const UChannelDefinition& Definition) const
{
	if (Definition.LaunchDays <= 0)
	{
		return 0;
	}

	const UWorld* World = GetWorld();
	const UGameClockSubsystem* Clock = World ? World->GetSubsystem<UGameClockSubsystem>() : nullptr;
	return (Clock ? Clock->GetTotalMinutes() : 0) + Definition.LaunchDays * GameTime::MinutesPerDay;
}

const FChannelState* UStreamProgressSubsystem::FindChannel(FName ChannelId) const
{
	return Channels.FindByPredicate([ChannelId](const FChannelState& State) { return State.ChannelId == ChannelId; });
}

FChannelState* UStreamProgressSubsystem::FindChannel(FName ChannelId)
{
	return Channels.FindByPredicate([ChannelId](const FChannelState& State) { return State.ChannelId == ChannelId; });
}

bool UStreamProgressSubsystem::AddEquipment(const UChannelDefinition& Definition)
{
	if (Definition.ChannelId.IsNone() || FindOpenOrClosedChannel(Definition.ChannelId))
	{
		return false;
	}

	FChannelState& Added = ClosedChannels.AddDefaulted_GetRef();
	Added.ChannelId = Definition.ChannelId;
	Added.bNeverOpened = true;
	Definition.PrepareState(Added);

	DEBUG_LOG(TEXT("장비 들임: %s"), *Definition.ChannelId.ToString());
	OnEquipmentAdded.Broadcast(Definition.ChannelId);
	return true;
}

bool UStreamProgressSubsystem::OpenChannel(const UChannelDefinition& Definition)
{
	const FName ChannelId = Definition.ChannelId;

	if (ChannelId.IsNone() || FindChannel(ChannelId) || IsGameOver())
	{
		return false;
	}

	AddEquipment(Definition);
	const int32 Index = ClosedChannels.IndexOfByPredicate([ChannelId](const FChannelState& State) { return State.ChannelId == ChannelId; });
	FChannelState& State = Channels.Add_GetRef(MoveTemp(ClosedChannels[Index]));
	ClosedChannels.RemoveAt(Index);
	//폐쇄했던 채널도 이름과 아이콘까지 처음 개설할 때처럼 기본값에서 시작
	State.ChannelName.Reset();
	State.BroadcastTitle.Reset();
	State.Icon = FChannelIcon();
	State.Subscribers = 0.0;
	ChannelTrend::Reset(State);
	State.LaunchEndMinutes = CalculateLaunchEnd(Definition);
	State.LaunchScale = State.bNeverOpened ? 1.0 : UStreamTuningData::Get()->ReopenLaunchScale;
	State.bNeverOpened = false;
	State.Freshness = 1.0;
	Definition.PrepareState(State);

	DEBUG_LOG(TEXT("채널 개설: %s, 초반 유입 %.2f"), *ChannelId.ToString(), State.LaunchScale);
	OnChannelOpened.Broadcast(ChannelId);
	return true;
}

bool UStreamProgressSubsystem::IsChannelClosed(FName ChannelId) const
{
	return ClosedChannels.ContainsByPredicate([ChannelId](const FChannelState& State) { return State.ChannelId == ChannelId; });
}

const FChannelState* UStreamProgressSubsystem::FindOpenOrClosedChannel(FName ChannelId) const
{
	const FChannelState* Opened = FindChannel(ChannelId);
	return Opened ? Opened : ClosedChannels.FindByPredicate([ChannelId](const FChannelState& State) { return State.ChannelId == ChannelId; });
}

FChannelState* UStreamProgressSubsystem::FindOpenOrClosedChannel(FName ChannelId)
{
	return const_cast<FChannelState*>(AsConst(*this).FindOpenOrClosedChannel(ChannelId));
}

bool UStreamProgressSubsystem::NameChannel(FName ChannelId, const FString& Name)
{
	FChannelState* State = FindChannel(ChannelId);

	if (!State)
	{
		return false;
	}

	State->ChannelName = ChannelNames::Clean(Name, ChannelNames::MaxNameLength);
	OnChannelProfileChanged.Broadcast(ChannelId);
	return true;
}

bool UStreamProgressSubsystem::SetChannelProfile(FName ChannelId, const FString& Title, const FChannelIcon& Icon)
{
	FChannelState* State = FindChannel(ChannelId);

	if (!State)
	{
		return false;
	}

	State->BroadcastTitle = ChannelNames::Clean(Title, ChannelNames::MaxTitleLength);
	State->Icon = Icon;
	OnChannelProfileChanged.Broadcast(ChannelId);
	return true;
}

FText UStreamProgressSubsystem::GetChannelName(const UChannelDefinition& Definition) const
{
	return ChannelNames::GetName(Definition, FindChannel(Definition.ChannelId));
}

FText UStreamProgressSubsystem::GetBroadcastTitle(const UChannelDefinition& Definition) const
{
	return ChannelNames::GetTitle(Definition, FindChannel(Definition.ChannelId));
}

FChannelIcon UStreamProgressSubsystem::GetChannelIcon(FName ChannelId) const
{
	const FChannelState* State = FindChannel(ChannelId);
	return State ? State->Icon : FChannelIcon();
}

bool UStreamProgressSubsystem::CloseChannel(FName ChannelId)
{
	const int32 Index = Channels.IndexOfByPredicate([ChannelId](const FChannelState& State) { return State.ChannelId == ChannelId; });

	if (Index == INDEX_NONE || !CanCloseChannels())
	{
		return false;
	}

	FChannelState& Closed = ClosedChannels.Add_GetRef(MoveTemp(Channels[Index]));
	Channels.RemoveAt(Index);
	Closed.BroadcastState = EBroadcastState::Offline;
	Closed.Viewers = 0.0;
	Closed.RevenuePerHour = 0.0;
	Closed.ClipInflow = 0.0;
	Closed.ActiveClipEvent = FActiveClipEvent();
	DEBUG_LOG(TEXT("채널 폐쇄: %s"), *ChannelId.ToString());
	OnChannelClosed.Broadcast(ChannelId);
	return true;
}

void UStreamProgressSubsystem::AddPurchase(FName ItemId)
{
	++Purchases.FindOrAdd(ItemId);
	OnItemPurchased.Broadcast(ItemId);
}

double UStreamProgressSubsystem::GetTotalRevenue() const
{
	double Total = 0.0;

	for (const FChannelState& Channel : Channels)
	{
		Total += Channel.TotalRevenue;
	}

	for (const FChannelState& Channel : ClosedChannels)
	{
		Total += Channel.TotalRevenue;
	}

	return Total;
}

UStreamSaveGame* UStreamProgressSubsystem::CreateSave() const
{
	const UGameClockSubsystem* Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();
	UStreamSaveGame* SaveGame = NewObject<UStreamSaveGame>();
	SaveGame->Version = UStreamSaveGame::CurrentVersion;
	SaveGame->TotalMinutes = Clock->GetTotalMinutes();
	SaveGame->Money = Money;
	SaveGame->PendingRevenue = PendingRevenue;
	SaveGame->LastSettlement = LastSettlement;
	SaveGame->Channels = Channels;
	SaveGame->ClosedChannels = ClosedChannels;
	SaveGame->Purchases = Purchases;
	SaveGame->Loan = Loan;
	SaveGame->WeatherSeed = WeatherSeed;
	SaveGame->WakeMinutes = WakeMinutes;
	SaveGame->Missions = Missions;
	SaveGame->WeatherOverrides = WeatherOverrides;
	SaveGame->ActionCounts = ActionCounts;
	return SaveGame;
}

bool UStreamProgressSubsystem::SaveProgress() const
{
	if (IsGameOver())
	{
		return false;
	}

	const UGameClockSubsystem* Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();
	const bool bSaved = UGameplayStatics::SaveGameToSlot(CreateSave(), SaveSlotName, SaveUserIndex);
	DEBUG_LOG(TEXT("저장 %s: %d일차 %02d:%02d, 돈 %.2f, 채널 %d개"), bSaved ? TEXT("완료") : TEXT("실패"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), Money, Channels.Num());
	return bSaved;
}

bool UStreamProgressSubsystem::SaveWake() const
{
	if (IsGameOver())
	{
		return false;
	}

	TArray<const UStreamSaveGame*> Slots;

	for (int32 Index = 0; Index < WakeSlotCount; ++Index)
	{
		Slots.Add(ReadSlot(GetWakeSlotName(Index)));
	}

	UStreamSaveGame* SaveGame = CreateSave();
	const int32 SlotIndex = UStreamSaveGame::PickWakeSlot(Slots, SaveGame->WeatherSeed, SaveGame->TotalMinutes);
	const bool bSaved = UGameplayStatics::SaveGameToSlot(SaveGame, GetWakeSlotName(SlotIndex), SaveUserIndex);
	DEBUG_LOG(TEXT("기상 저장 %s: %d번 자리"), bSaved ? TEXT("완료") : TEXT("실패"), SlotIndex + 1);
	return bSaved;
}

TArray<FWakeSave> UStreamProgressSubsystem::FindWakeSaves() const
{
	const int32 Now = GetWorld()->GetSubsystem<UGameClockSubsystem>()->GetTotalMinutes();
	TArray<FWakeSave> Result;

	for (int32 Index = 0; Index < WakeSlotCount; ++Index)
	{
		const UStreamSaveGame* Slot = ReadSlot(GetWakeSlotName(Index));

		if (Slot && Slot->WeatherSeed == WeatherSeed && Slot->TotalMinutes <= Now)
		{
			Result.Add({ Index, Slot->TotalMinutes, Slot->Money, Slot->Channels.Num() });
		}
	}

	Result.Sort([](const FWakeSave& A, const FWakeSave& B) { return A.TotalMinutes > B.TotalMinutes; });
	return Result;
}

bool UStreamProgressSubsystem::LoadWakeSave(int32 SlotIndex)
{
	return LoadSlot(GetWakeSlotName(SlotIndex));
}

UStreamSaveGame* UStreamProgressSubsystem::ReadSlot(const FString& SlotName)
{
	UStreamSaveGame* SaveGame = UGameplayStatics::DoesSaveGameExist(SlotName, SaveUserIndex) ? Cast<UStreamSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, SaveUserIndex)) : nullptr;
	return SaveGame && SaveGame->IsReadable() ? SaveGame : nullptr;
}

bool UStreamProgressSubsystem::HasSavedProgress() const
{
	return UGameplayStatics::DoesSaveGameExist(SaveSlotName, SaveUserIndex);
}

void UStreamProgressSubsystem::StartNewGame(const FNewGameStart& Start, bool bTutorial)
{
	RestoreProgress(*UStreamSaveGame::MakeNewGame(Start, bTutorial, FMath::Rand32()));
}

bool UStreamProgressSubsystem::LoadProgress()
{
	return LoadSlot(SaveSlotName);
}

bool UStreamProgressSubsystem::LoadSlot(const FString& SlotName)
{
	const UStreamSaveGame* SaveGame = ReadSlot(SlotName);

	if (!SaveGame)
	{
		DEBUG_LOG(TEXT("저장 데이터가 없거나 버전이 달라 읽을 수 없음: %s (현재 버전 %d)"), *SlotName, UStreamSaveGame::CurrentVersion);
		return false;
	}

	return RestoreProgress(*SaveGame);
}

bool UStreamProgressSubsystem::RestoreProgress(const UStreamSaveGame& SaveGame)
{
	UGameClockSubsystem* Clock = GetWorld()->GetSubsystem<UGameClockSubsystem>();

	if (!Clock->RestoreTime(SaveGame.TotalMinutes))
	{
		return false;
	}

	Money = SaveGame.Money;
	PendingRevenue = SaveGame.PendingRevenue;
	LastSettlement = SaveGame.LastSettlement;
	Channels = SaveGame.Channels;
	ClosedChannels = SaveGame.ClosedChannels;
	Purchases = SaveGame.Purchases;
	Loan = SaveGame.Loan;
	WeatherSeed = SaveGame.WeatherSeed;
	WakeMinutes = SaveGame.GetWakeMinutes();
	Missions = SaveGame.Missions;
	WeatherOverrides = SaveGame.WeatherOverrides;
	ActionCounts = SaveGame.ActionCounts;

	//새 게임과 대출이 없던 이전 저장
	if (Loan.NextPaymentMinutes == INDEX_NONE)
	{
		Loan.NextPaymentMinutes = LoanRules::GetFirstPaymentMinutes(GetLoanTerms(), SaveGame.TotalMinutes);
	}

	DEBUG_LOG(TEXT("진행 복원: %d일차 %02d:%02d, 돈 %.2f, 채널 %d개"), Clock->GetDay(), Clock->GetHour(), Clock->GetMinute(), Money, Channels.Num());
	//돈 변경 알림을 받는 화면이 채널 상태까지 복원된 뒤 읽도록 나중에 발행
	OnProgressLoaded.Broadcast();
	OnMoneyChanged.Broadcast(Money);
	return true;
}
