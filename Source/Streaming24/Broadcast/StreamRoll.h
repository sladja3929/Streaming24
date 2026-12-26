//Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

//시드·채널·시각만으로 정해지는 추첨. 호출 순서나 저장·로드에 영향받지 않음
namespace StreamRoll
{
	//0 이상 1 미만. Salt는 같은 시각의 서로 다른 용도를 구분하는 값
	STREAMING24_API float Make(int32 Seed, FName ChannelId, int32 TotalMinutes, uint32 Salt);
}
