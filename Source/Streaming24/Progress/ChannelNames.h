// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"

class UChannelDefinition;
struct FChannelState;

//플레이어가 지은 채널 이름과 방송 이름. 짓지 않은 이름은 비어 있고 채널 정의의 기본 이름으로 표시
namespace ChannelNames
{
	constexpr int32 MaxNameLength = 20;
	constexpr int32 MaxTitleLength = 40;

	//앞뒤 공백과 줄바꿈 같은 제어 문자를 빼고 최대 길이에 맞춰 자름
	FString Clean(const FString& Text, int32 MaxLength);

	FText GetDefaultName(const UChannelDefinition& Definition);

	FText GetDefaultTitle(const UChannelDefinition& Definition);

	//State가 nullptr이면 아직 개설하지 않은 채널이므로 종류 이름
	FText GetName(const UChannelDefinition& Definition, const FChannelState* State);

	FText GetTitle(const UChannelDefinition& Definition, const FChannelState* State);
}
