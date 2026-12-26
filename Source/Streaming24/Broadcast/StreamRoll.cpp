//Fill out your copyright notice in the Description page of Project Settings.

#include "Broadcast/StreamRoll.h"
#include "Misc/Crc.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogStreamRoll, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogStreamRoll, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//이웃한 입력도 서로 무관한 값이 되도록 비트를 섞음 (MurmurHash3 finalizer)
	uint32 MixBits(uint32 Value)
	{
		Value ^= Value >> 16;
		Value *= 0x85ebca6b;
		Value ^= Value >> 13;
		Value *= 0xc2b2ae35;
		Value ^= Value >> 16;
		return Value;
	}
}

float StreamRoll::Make(int32 Seed, FName ChannelId, int32 TotalMinutes, uint32 Salt)
{
	//FName 해시는 실행마다 달라지므로 채널은 글자로 구분하고, FName처럼 대소문자는 무시
	const uint32 Channel = FCrc::StrCrc32(*ChannelId.ToString().ToLower());
	//용도를 시각과 바로 XOR하면 가까운 시각의 다른 용도와 값이 겹치므로 따로 섞음
	const uint32 Hash = MixBits(static_cast<uint32>(Seed) ^ MixBits(Channel ^ MixBits(Salt ^ MixBits(static_cast<uint32>(TotalMinutes)))));
	return static_cast<float>(Hash >> 8) / static_cast<float>(1 << 24);
}
