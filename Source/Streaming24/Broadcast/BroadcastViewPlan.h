// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

//방송 화면 하나를 다시 찍을 시점 판단에 쓰는 값
struct FBroadcastFeedTiming
{
	//마지막으로 찍은 뒤 지난 시간
	float ElapsedSeconds = 0.f;

	float Interval = 0.1f;

	//카메라가 켜져 있는지 여부. 꺼져 있으면 찍지 않음
	bool bOnAir = false;

	//담긴 화면이 있는지 여부. 없으면 간격을 기다리지 않음
	bool bHasPicture = false;
};

//여러 방송 화면의 갱신 순서와 채널 배정 규칙. 월드 없이 테스트할 수 있도록 계산만 담당
namespace BroadcastViewPlan
{
	//찍기까지 기다릴 시간. 프레임 단위로만 찍을 수 있으므로 Interval에 가장 가까운 프레임에서 찍히게 반 프레임을 뺌
	//빼지 않으면 프레임 시간이 조금만 흔들려도 한 프레임씩 밀려 화면이 끊겨 보임
	STREAMING24_API float GetDueSeconds(float Interval, float FrameSeconds);

	//본 화면이 목표 프레임에 못 미칠 때 찍는 간격에 곱할 값(1 이상). FrameSeconds는 고르게 만든 프레임 시간
	//FrameLimit는 프레임 제한(0은 무제한). 60fps를 넘는 제한에는 못 미쳐도 60fps만 지키면 두 배까지만 늘림
	STREAMING24_API float GetSlowdown(float FrameSeconds, float FrameLimit);

	//이번 프레임에 찍을 화면 하나. 비용이 한 프레임에 겹치지 않도록 항상 하나만 고름. 찍을 것이 없으면 INDEX_NONE
	STREAMING24_API int32 PickNext(TConstArrayView<FBroadcastFeedTiming> Feeds);

	//화면 Count개에 개설된 채널을 배정. 보던 채널은 유지하고 빈 화면은 앞에서부터 채움. 채널이 모자라면 화면 수가 줄어듦
	STREAMING24_API void AssignChannels(TConstArrayView<FName> Opened, int32 Count, TArray<FName>& InOutSlots);

	//SlotIndex의 화면을 다음(Direction이 음수면 이전) 채널로 바꿈. 다른 화면이 보는 채널은 건너뜀. 바뀌지 않으면 false 반환
	STREAMING24_API bool StepChannel(TConstArrayView<FName> Opened, int32 SlotIndex, int32 Direction, TArray<FName>& InOutSlots);
}
