// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

enum class EChannelAdvice : uint8;
struct FChannelState;

//채널의 지금 형편과 할 일을 알리는 말. 방송 화면과 분석 화면이 함께 써서 서로 다른 말을 하지 않게 함
//신선도는 플레이어에게 숨긴 값이므로 숫자나 이름을 쓰지 않고, 보이는 추이로만 말함
namespace ChannelAdviceText
{
	//지금 형편을 짧게 말하는 제목
	FText Headline(EChannelAdvice Advice);

	FText Body(EChannelAdvice Advice, const FChannelState& State);

	//구독자나 시청자가 빠지고 있어 눈에 띄게 알릴 것인지 여부
	bool IsWarning(EChannelAdvice Advice);
}
