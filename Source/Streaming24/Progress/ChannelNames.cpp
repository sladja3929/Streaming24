// Fill out your copyright notice in the Description page of Project Settings.

#include "Progress/ChannelNames.h"
#include "Data/ChannelDefinition.h"
#include "Progress/ChannelState.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChannelNames, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChannelNames, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

namespace
{
	//화면에 그려지지 않아 이름이 빈 것처럼 보이게 하는 글자. 이모지를 잇는 글자(U+200D)는 남김
	bool IsInvisible(TCHAR Character)
	{
		switch (Character)
		{
		case 0x00AD:
		case 0x115F:
		case 0x1160:
		case 0x200B:
		case 0x200C:
		case 0x200E:
		case 0x200F:
		case 0x2060:
		case 0x3164:
		case 0xFEFF:
		case 0xFFA0:
			return true;
		default:
			return Character >= 0x202A && Character <= 0x202E;
		}
	}
}

FString ChannelNames::Clean(const FString& Text, int32 MaxLength)
{
	FString Cleaned;
	Cleaned.Reserve(Text.Len());

	for (const TCHAR Character : Text)
	{
		//붙여 넣은 글의 줄바꿈과 탭은 낱말 사이의 공백으로 남김
		if (FChar::IsWhitespace(Character))
		{
			Cleaned.AppendChar(TEXT(' '));
		}
		else if (!FChar::IsControl(Character) && !IsInvisible(Character))
		{
			Cleaned.AppendChar(Character);
		}
	}

	Cleaned.TrimStartAndEndInline();

	if (Cleaned.Len() > MaxLength)
	{
		//글자 하나가 둘로 나뉘어 저장되는 이모지의 앞쪽만 남지 않도록 함
		const bool bSplitsPair = StringConv::IsHighSurrogate(Cleaned[MaxLength - 1]);
		Cleaned.LeftInline(bSplitsPair ? MaxLength - 1 : MaxLength);
		Cleaned.TrimEndInline();
	}

	return Cleaned;
}

FText ChannelNames::GetDefaultName(const UChannelDefinition& Definition)
{
	return Definition.DefaultChannelName.IsEmpty() ? Definition.DisplayName : Definition.DefaultChannelName;
}

FText ChannelNames::GetDefaultTitle(const UChannelDefinition& Definition)
{
	return Definition.BroadcastTitle.IsEmpty() ? Definition.DisplayName : Definition.BroadcastTitle;
}

FText ChannelNames::GetName(const UChannelDefinition& Definition, const FChannelState* State)
{
	if (!State)
	{
		return Definition.DisplayName;
	}

	return State->ChannelName.IsEmpty() ? GetDefaultName(Definition) : FText::FromString(State->ChannelName);
}

FText ChannelNames::GetTitle(const UChannelDefinition& Definition, const FChannelState* State)
{
	return State && !State->BroadcastTitle.IsEmpty() ? FText::FromString(State->BroadcastTitle) : GetDefaultTitle(Definition);
}
