//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/ChannelBehavior.h"
#include "RecordBehavior.generated.h"

class URecordDefinition;
struct FRecordDeckState;

//GetStatusCount로 읽는 레코드판 상태의 이름
namespace RecordStatus
{
	//플래터의 면이 다 끝나 멈췄으면 1
	inline const FName Finished(TEXT("Finished"));

	//튀고 있으면 1
	inline const FName Skipping(TEXT("Skipping"));

	//기계에 넣은 판의 수
	inline const FName LoadedRecords(TEXT("LoadedRecords"));

	inline const FName OwnedRecords(TEXT("OwnedRecords"));
}

//레코드판 채널 규칙. 게이지는 지금 면의 남은 재생 시간이고, 판을 올리면 보이는 면을 처음부터 재생
//면이 끝나면 기계가 뒤집거나 멈추고, 먼지가 쌓인 면일수록 자주 튐
UCLASS()
class STREAMING24_API URecordBehavior : public UChannelBehavior
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//판을 올린 뒤 바늘이 첫 곡에 닿을 때까지의 현실 시간. 음악 길이에 더해 한 면의 길이가 됨
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "s"))
	float LeadInSeconds = 7.f;

	//마지막 곡이 끝난 뒤 면이 끝날 때까지의 현실 시간. 게이지가 1분 단위로 줄어 곡 끝이 잘리는 것을 막음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "s"))
	float TailSeconds = 2.f;

	//방금 닦은 면이 가장 더러워지기까지 걸리는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0.1", Units = "Hours"))
	float DustHours = 24.f;

	//깨끗한 면이 평균 몇 게임 시간에 한 번 튀는지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0.1", Units = "Hours"))
	float CleanSkipHours = 12.f;

	//가장 더러운 면이 평균 몇 게임 시간에 한 번 튀는지
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0.1", Units = "Hours"))
	float DirtySkipHours = 2.5f;

	//판을 올리거나 바늘을 옮긴 뒤 다시 튀지 않는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "min"))
	int32 SkipGapMinutes = 60;

	//튀는 판을 그대로 두었을 때 시청자 배율이 내려가는 하한
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", ClampMax = "1"))
	float SkipViewerMultiplier = 0.7f;

	//튀기 시작해 하한까지 내려가는 데 걸리는 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "1", Units = "min"))
	int32 SkipFallMinutes = 60;

	//잠들기 전 이 시간 안에 닦은 면은 자는 동안 튀지 않음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "Hours"))
	float SleepCleanHours = 2.f;

	//틀던 판을 집은 뒤 방송 사고가 되기까지의 게임 시간
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Record", meta = (ClampMin = "0", Units = "min"))
	int32 EmptyGraceMinutes = 30;
#pragma endregion

#pragma region "Public Functions"
	//처음 연 채널은 첫 장르를 가진 채 빈 플래터로 시작. 장르 목록의 순서가 바뀌어도 이미 튼 판이 달라지지 않도록 올려 둔 장르도 기록
	virtual void PrepareState(const UChannelDefinition& Definition, FChannelState& State) const override;

	virtual void AdvanceMinute(const FChannelContext& Context, FChannelState& State) const override;

	//면이 끝났거나, 판을 집은 채 유예 시간이 지났으면 true
	virtual bool IsMainOff(const FChannelContext& Context, const FChannelState& State) const override;

	//받침대에 그 판의 재킷을 세워 두었으면 언제든 그 자리에 넣을 수 있음. 앞면이 위를 봄
	//트는 자리이거나 기계가 멈춰 있으면 바로 처음부터 시작하고, 다른 판을 트는 중이면 차례를 기다림
	virtual bool UseMaterial(const FChannelContext& Context, FChannelState& State, const UChannelMaterialDefinition& Material) const override;
	virtual float GetViewerMultiplier(const FChannelContext& Context, const FChannelState& State) const override;

	//클립 이벤트 조건의 선택지는 장르의 MaterialId
	virtual bool HasChoice(const FChannelContext& Context, const FChannelState& State, FName Choice) const override;

	//이름은 RecordStatus
	virtual int32 GetStatusCount(const FChannelContext& Context, const FChannelState& State, FName Status) const override;

	//그 자리의 판을 꺼냄. 트는 판이면 차례를 기다리던 판으로 넘어감. 판이 없으면 false 반환
	bool TakeOffRecord(const FChannelContext& Context, FChannelState& State, int32 Slot) const;

	//기계에 넣은 판의 윗면을 정함. 넣지 않은 판이면 아무것도 하지 않음
	void SetBackSide(FChannelState& State, FName MaterialId, bool bBackSide) const;

	//새 재킷이 들어갈 자리. 빈자리가 있으면 가장 앞의 빈자리, 없으면 바라보는 자리
	//꺼낼 수 있는 판이 자리 수까지라 플레이 중에는 빈자리가 항상 있고, 어긋난 상태에서도 재킷을 세울 수 있도록 바라보는 자리를 남겨 둠
	int32 FindJacketTarget(const FChannelContext& Context, const FChannelState& State, int32 AimedSlot) const;

	//재킷을 그 자리에 세움. 세워 둔 재킷은 치우고, 넣어 둔 판은 새 판을 넣을 때까지 그대로 둠
	void PlaceJacket(FChannelState& State, int32 Slot, FName MaterialId) const;

	//판에 씌우려고 재킷을 받침대에서 뺌. 그 자리에 다른 판이 있으면 그 판의 재킷을 다시 세우고, 없으면 자리를 비움
	void TakeJacket(FChannelState& State, FName MaterialId) const;

	//불러온 뒤 호출. 들고 있던 판은 모두 책장으로 돌아갔으므로 판 없이 서 있는 재킷을 같은 규칙으로 정리
	void ReturnAllJackets(FChannelState& State) const;

	//책장에서 판을 더 꺼낼 수 있는지 여부. 기계에 넣은 판과 밖에 든 판(HeldCount)을 합쳐 기계의 자리 수까지
	static bool CanTakeOutRecord(const FChannelContext& Context, const FChannelState& State, int32 HeldCount);

	//재생 중인 면이 튀기 시작함. 재생 중이 아니거나 이미 튀고 있으면 false 반환
	bool StartSkip(const FChannelContext& Context, FChannelState& State) const;

	//바늘을 옮겨 튐을 멈춤. 튀고 있지 않으면 false 반환
	bool FixSkip(const FChannelContext& Context, FChannelState& State) const;

	//먼지(0~1)에 따른 1분당 튈 확률
	float GetSkipChance(const FChannelContext& Context, float Dust) const;

	//자기 전에 닦아 둔 면이라 자는 동안 튀지 않는지 여부
	bool IsSafeWhileAsleep(const FChannelContext& Context, float Dust) const;

	static int32 GetSlotCount(const FChannelContext& Context);

	//없으면 INDEX_NONE
	static int32 FindJacketSlot(const FRecordDeckState& Deck, FName MaterialId);
	static int32 FindDiscSlot(const FRecordDeckState& Deck, FName MaterialId);

	//플래터에 올라 있는 판의 자리인지 여부. 다 틀고 멈춘 판도 포함
	static bool IsPlaySlot(const FRecordDeckState& Deck, int32 Slot);

	//지금 올린 면이 재생되는 게임 시간(분). 음악이 없는 면은 게이지 정의의 시간
	float GetSideMinutes(const FChannelContext& Context, const URecordDefinition& Record, const FRecordDeckState& Deck) const;

	//지금 면의 남은 재생 시간에서 음악의 재생 위치(현실 초)를 구함. 첫 곡이 시작되기 전이면 음수
	float GetMusicSeconds(const URecordDefinition& Record, const FRecordDeckState& Deck, float Gauge) const;

	//기계에 올라가 있는 판. 기록이 없거나 없어진 장르면 채널의 첫 장르, 비어 있거나 레코드가 하나도 없으면 nullptr
	static const URecordDefinition* FindLoadedRecord(const UChannelDefinition& Definition, const FChannelState& State);

	//없으면 nullptr
	static const URecordDefinition* FindRecord(const UChannelDefinition& Definition, FName MaterialId);
#pragma endregion

private:
#pragma region "Private Functions"
	//지금 면이 시작된 뒤 첫 곡까지의 현실 시간
	float GetLeadInSeconds(const FRecordDeckState& Deck) const;

	//그 자리의 판을 플래터에 올려 처음부터 시작
	void LoadSlot(const FChannelContext& Context, FChannelState& State, int32 Slot, float Gauge) const;

	//지금 자리 다음부터 돌아가며 아직 틀지 않은 판을 찾아 올림. 없으면 false 반환
	bool LoadNextSlot(const FChannelContext& Context, FChannelState& State) const;

	void AddDust(const FChannelContext& Context, FChannelState& State) const;

	//지금 면의 튐을 1분 진행하고 새로 추첨
	void AdvanceSkip(const FChannelContext& Context, FChannelState& State, const URecordDefinition& Record) const;

	void ClearSkip(const FChannelContext& Context, FRecordDeckState& Deck) const;
#pragma endregion
};
