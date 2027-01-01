// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Channel/ChannelBehavior.h"
#include "Weather/StreamWeather.h"

class UMissionCatalog;
class UStreamProgressSubsystem;
struct FMissionCondition;
struct FMissionGroup;
struct FMissionGroupDefinition;
struct FMissionProgress;

//임무 판정에 필요한 외부 조건. 한 번의 판정 동안만 사용
struct FMissionContext
{
	const UStreamProgressSubsystem& Progress;

	int32 TotalMinutes = 0;

	EStreamWeather Weather = EStreamWeather::Clear;

	//레벨에 없는 채널이면 빈 값 반환
	TFunctionRef<TOptional<FChannelContext>(FName)> FindChannel;

	//0~1. 예보가 바뀐 뒤에도 비는 서서히 잦아듦
	float RainStrength = 0.f;
};

//임무의 판정과 진행 순서. 월드를 모르므로 게임과 테스트가 같은 코드를 사용
namespace MissionRules
{
	//조건의 현재 횟수. 횟수가 없는 조건은 맞으면 1
	STREAMING24_API int32 GetCount(const FMissionCondition& Condition, const FMissionContext& Context);

	//횟수가 없는 조건은 1
	STREAMING24_API int32 GetRequired(const FMissionCondition& Condition);

	STREAMING24_API bool IsMet(const FMissionCondition& Condition, const FMissionContext& Context);

	STREAMING24_API bool CanStart(const FMissionGroupDefinition& Group, const FMissionContext& Context);

	//띄운 묶음의 줄을 확인하고, 다 끝난 묶음이면 다음 묶음으로 넘어감
	//다 끝난 상태로 한 번 돌려준 뒤 다음 호출에서 넘어가므로 화면이 마지막 완료를 보여 줄 수 있음
	STREAMING24_API void Advance(const UMissionCatalog& Catalog, const FMissionContext& Context, FMissionProgress& Missions);

	//띄운 묶음의 화면 표시. 없으면 빈 묶음
	STREAMING24_API FMissionGroup MakeDisplay(const UMissionCatalog& Catalog, const FMissionContext& Context, const FMissionProgress& Missions);

	//튜토리얼의 비를 예약할 줄이 끝났는지 여부
	STREAMING24_API bool WantsRain(const UMissionCatalog& Catalog, const FMissionProgress& Missions);
}
