//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/ChannelBehavior.h"
#include "CampfireBehavior.generated.h"

//지금 불을 붙일 수 없는 이유
enum class EIgniteBlock : uint8
{
	None,
	AlreadyLit,
	NoFuel,
	Rain
};

//모닥불 채널 규칙. 게이지는 남은 연료이고, 불이 붙어 있을 때만 줄어듦
//연료가 바닥나거나, 비에 다 젖거나, 직접 끄면 꺼지고, 장작을 넣어도 따로 불을 붙이기 전에는 타지 않음
UCLASS()
class STREAMING24_API UCampfireBehavior : public UChannelBehavior
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//연료가 가득한 불이 비를 전혀 말리지 못한다고 칠 때, 가장 센 비에 다 젖어 꺼지기까지의 게임 시간
	//실제로는 (비 세기 - 견디는 세기)만큼만 젖으므로 이보다 오래 걸림
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "1", Units = "min"))
	float FullFireSoakMinutes = 20.f;

	//연료가 거의 없는 불이 같은 조건에서 꺼지기까지의 게임 시간. 작은 불은 적은 물에도 식음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "1", Units = "min"))
	float LowFireSoakMinutes = 10.f;

	//연료가 가득한 불이 계속 견디는 비의 세기. 이보다 약한 비에는 젖지 않고, 젖었던 것도 마름
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "0", ClampMax = "1"))
	float FullFireRainTolerance = 0.5f;

	//연료가 거의 없는 불이 계속 견디는 비의 세기
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "0", ClampMax = "1"))
	float LowFireRainTolerance = 0.05f;

	//이보다 센 비가 내리는 동안에는 불을 붙일 수 없음
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Campfire", meta = (ClampMin = "0", ClampMax = "1"))
	float MaxIgniteRain = 0.3f;
#pragma endregion

#pragma region "Public Functions"
	virtual void AdvanceMinute(const FChannelContext& Context, FChannelState& State) const override;
	virtual bool IsMainOff(const FChannelContext& Context, const FChannelState& State) const override;

	//꺼진 불에도 넣을 수 있지만 불이 붙지는 않음
	virtual bool Refill(const FChannelContext& Context, FChannelState& State, int32 GaugeIndex, float Amount) const override;

	EIgniteBlock GetIgniteBlock(const FChannelContext& Context, const FChannelState& State) const;

	//붙일 수 없으면 상태를 바꾸지 않고 false 반환
	bool Ignite(const FChannelContext& Context, FChannelState& State) const;

	//이미 꺼져 있으면 false 반환
	static bool PutOut(FChannelState& State);

	//꺼 두었거나 연료가 없는 상태
	static bool IsOut(const FChannelState& State);
#pragma endregion

private:
#pragma region "Private Functions"
	//게이지가 여럿이면 가장 적은 쪽
	static float GetFuel(const FChannelState& State);
#pragma endregion
};
