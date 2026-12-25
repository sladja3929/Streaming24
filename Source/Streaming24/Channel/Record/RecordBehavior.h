//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/ChannelBehavior.h"
#include "RecordBehavior.generated.h"

class URecordDefinition;

//레코드판 채널 규칙. 게이지는 남은 재생 시간이고, 판을 바꾸면 남은 시간과 관계없이 새 판으로 다시 시작
UCLASS()
class STREAMING24_API URecordBehavior : public UChannelBehavior
{
	GENERATED_BODY()

public:
#pragma region "Public Variables"
	//같은 장르를 다시 올릴 수 있는 남은 재생 시간의 상한. 새 판의 재생 시간에 대한 비율이고, 넘게 남았으면 실수로 버리지 않도록 거부
	UPROPERTY(EditAnywhere, Category = "Record", meta = (ClampMin = "0", ClampMax = "1"))
	float ReplayLimit = 0.5f;
#pragma endregion

#pragma region "Public Functions"
	//장르 목록의 순서가 바뀌어도 이미 튼 판이 달라지지 않도록 처음 올려 둔 장르도 기록
	virtual void PrepareState(const UChannelDefinition& Definition, FChannelState& State) const override;

	virtual bool UseMaterial(const FChannelContext& Context, FChannelState& State, const UChannelMaterialDefinition& Material) const override;
	virtual float GetViewerMultiplier(const FChannelContext& Context, const FChannelState& State) const override;

	//클립 이벤트 조건의 선택지는 장르의 MaterialId
	virtual bool HasChoice(const FChannelContext& Context, const FChannelState& State, FName Choice) const override;

	//기계에 올라가 있는 판. 기록이 없거나 없어진 장르면 채널의 첫 장르, 레코드가 하나도 없으면 nullptr
	static const URecordDefinition* FindLoadedRecord(const UChannelDefinition& Definition, const FChannelState& State);
#pragma endregion
};
