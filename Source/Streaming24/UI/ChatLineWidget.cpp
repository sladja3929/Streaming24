// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/ChatLineWidget.h"
#include "Broadcast/LiveChat.h"
#include "Components/TextBlock.h"
#include "UI/Theme/ThemeWidgets.h"

#define ENABLE_DEBUG_LOG 1

#if ENABLE_DEBUG_LOG
	DEFINE_LOG_CATEGORY_STATIC(LogChatLineWidget, Log, All);
#define DEBUG_LOG(Format, ...) UE_LOG(LogChatLineWidget, Warning, Format, ##__VA_ARGS__)
#else
#define DEBUG_LOG(Format, ...)
#endif

void UChatLineWidget::SetMessage(const FChatMessage& Message)
{
	const FString Author = Message.Author.ToString();
	AuthorText->SetText(Message.Author);
	MessageText->SetText(Message.Text);
	InitialText->SetText(FText::FromString(Author.Left(1).ToUpper()));

	if (!AvatarColors.IsEmpty())
	{
		Avatar->SetBrushColor(AvatarColors[FCrc::StrCrc32(*Author) % AvatarColors.Num()]);
	}
}
